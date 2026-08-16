#!/usr/bin/env python3
"""4-UAV MAVLink swarm simulator (A04S).

Simulates four independent multirotors on four independent UDP transports
(UAV1 -> 14550, UAV2 -> 14551, UAV3 -> 14552, UAV4 -> 14553), each with a unique
SYSID. This models four separate MAVLink transports (RADIO-1..4 -> UAV1..4), not
one shared transport.

It does NOT emulate COMMAND_ACK (that is added when A09 Group Command needs it).
Fault injection is interactive, via a console command loop.
"""

import math
import random
import socket
import threading
import time

from pymavlink import mavutil


_instance_guard = None


def acquire_single_instance():
    global _instance_guard

    guard = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        guard.bind(("127.0.0.1", 19090))
        guard.listen(1)
    except OSError:
        print("ERROR: another swarm_sim.py instance is already running")
        raise SystemExit(1)

    _instance_guard = guard


class SimUav:
    def __init__(self, sysid, qgc_port, lat, lon):
        self.sysid = sysid
        self.qgc_port = qgc_port

        self.lat = lat
        self.lon = lon
        self.alt_m = 20.0
        self.heading_deg = (sysid - 1) * 90.0

        self.battery = 90
        self.gps_fix = 3

        self.drop_rate = 0.0

        self.heartbeat_enabled = True
        self.telemetry_enabled = True
        self.muted = False

        # A09S: per-vehicle COMMAND_ACK behavior.
        self.ack_policy = "accept"   # accept / deny / timeout
        self.armed = False

        # A10.2S: flight mode state (set via SET_MODE).
        self.base_mode = mavutil.mavlink.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED
        self.custom_mode = 0
        self.mode_policy = "accept"   # accept / timeout

        # A10S: per-vehicle mission upload policy + bookkeeping.
        self.mission_policy = "accept"   # accept / deny / timeout
        self.mission_items = []
        self._mission_upload_items = []
        self._mission_expected_count = 0
        self._mission_next_seq = 0
        self._mission_upload_active = False

        self.running = True

        self.start_time = time.monotonic()

        self.connection = mavutil.mavlink_connection(
            f"udpout:127.0.0.1:{qgc_port}",
            source_system=sysid,
            source_component=mavutil.mavlink.MAV_COMP_ID_AUTOPILOT1,
        )
        # udpout creates an unbound socket (send-only, recvfrom fails with
        # WinError 10022). Bind a local port so we can also receive QGC's
        # COMMAND_LONG on the same socket.
        self.connection.port.bind(("0.0.0.0", qgc_port + 1000))

    def _drop(self):
        return self.muted or random.random() < self.drop_rate

    def _send_heartbeat(self):
        if self._drop():
            return

        base_mode = (
            self.base_mode
            & ~mavutil.mavlink.MAV_MODE_FLAG_SAFETY_ARMED
        )
        if self.armed:
            base_mode |= mavutil.mavlink.MAV_MODE_FLAG_SAFETY_ARMED

        self.connection.mav.heartbeat_send(
            mavutil.mavlink.MAV_TYPE_QUADROTOR,
            mavutil.mavlink.MAV_AUTOPILOT_PX4,
            base_mode,
            self.custom_mode,
            mavutil.mavlink.MAV_STATE_ACTIVE,
        )

    def _send_attitude(self, t):
        if self._drop():
            return

        roll = 0.0
        pitch = 0.0
        yaw = math.radians(self.heading_deg)

        self.connection.mav.attitude_send(
            int(t * 1000),
            roll,
            pitch,
            yaw,
            0.0,
            0.0,
            0.0,
        )

    def _send_position(self, t):
        if self._drop():
            return

        lat = int(self.lat * 1e7)
        lon = int(self.lon * 1e7)

        self.connection.mav.global_position_int_send(
            int(t * 1000),
            lat,
            lon,
            int(self.alt_m * 1000),
            int(self.alt_m * 1000),
            0,
            0,
            0,
            int(self.heading_deg * 100),
        )

    def _send_gps(self, t):
        if self._drop():
            return

        self.connection.mav.gps_raw_int_send(
            int(t * 1_000_000),
            self.gps_fix,
            int(self.lat * 1e7),
            int(self.lon * 1e7),
            int(self.alt_m * 1000),
            80,
            120,
            0,
            0,
            14 if self.gps_fix >= 3 else 0,
        )

    def _send_sys_status(self):
        if self._drop():
            return

        self.connection.mav.sys_status_send(
            0,
            0,
            0,
            200,
            16000,
            500,
            self.battery,
            0,
            0,
            0,
            0,
            0,
            0,
        )

    def run(self):
        next_hb = 0.0
        next_att = 0.0
        next_pos = 0.0
        next_gps = 0.0
        next_status = 0.0

        while self.running:
            now = time.monotonic()
            t = now - self.start_time

            self._recv_commands()

            if self.heartbeat_enabled and t >= next_hb:
                self._send_heartbeat()
                next_hb = t + 1.0

            if self.telemetry_enabled:
                if t >= next_att:
                    self._send_attitude(t)
                    next_att = t + 0.1

                if t >= next_pos:
                    self._send_position(t)
                    next_pos = t + 0.2

                if t >= next_gps:
                    self._send_gps(t)
                    next_gps = t + 0.5

                if t >= next_status:
                    self._send_sys_status()
                    next_status = t + 1.0

            time.sleep(0.01)

    def _recv_commands(self):
        try:
            msg = self.connection.recv_match(blocking=False)
            while msg:
                msg_type = msg.get_type()
                if msg_type == "COMMAND_LONG":
                    self._handle_command_long(msg)
                elif msg_type == "SET_MODE":
                    self._handle_set_mode(msg)
                elif msg_type == "MISSION_COUNT":
                    self._handle_mission_count(msg)
                elif msg_type == "MISSION_ITEM_INT":
                    self._handle_mission_item_int(msg)
                elif msg_type == "MISSION_CLEAR_ALL":
                    self._handle_mission_clear_all(msg)
                msg = self.connection.recv_match(blocking=False)
        except ConnectionResetError:
            # Windows UDP: an ICMP port-unreachable (e.g. sending before QGC
            # has bound its port) surfaces as WSAECONNRESET (10054).
            pass

    def _handle_command_long(self, msg):
        if msg.target_system != self.sysid and msg.target_system != 0:
            return  # not addressed to this vehicle

        print(
            "RX COMMAND uav=%d command=%d target_system=%d target_component=%d "
            "source_system=%d source_component=%d"
            % (self.sysid, msg.command, msg.target_system, msg.target_component,
               msg.get_srcSystem(), msg.get_srcComponent()),
            flush=True,
        )

        if self.muted:
            print("ACK SUPPRESSED uav=%d mute=on" % self.sysid, flush=True)
            return

        if self.ack_policy == "timeout":
            print("ACK SUPPRESSED uav=%d policy=timeout" % self.sysid, flush=True)
            return  # deliberately no ACK

        if self.ack_policy == "deny":
            self.connection.mav.command_ack_send(msg.command, mavutil.mavlink.MAV_RESULT_DENIED)
            print("TX ACK uav=%d command=%d result=DENIED" % (self.sysid, msg.command), flush=True)
            return

        self.connection.mav.command_ack_send(msg.command, mavutil.mavlink.MAV_RESULT_ACCEPTED)
        print("TX ACK uav=%d command=%d result=ACCEPTED" % (self.sysid, msg.command), flush=True)

        if msg.command == mavutil.mavlink.MAV_CMD_COMPONENT_ARM_DISARM:
            self.armed = (msg.param1 == 1.0)

    def _handle_set_mode(self, msg):
        target_system = int(getattr(msg, "target_system", 0))

        if target_system not in (0, self.sysid):
            return

        print(
            f"RX SET_MODE uav={self.sysid} "
            f"base_mode={int(msg.base_mode)} "
            f"custom_mode={int(msg.custom_mode)} "
            f"policy={self.mode_policy}",
            flush=True,
        )

        if self.muted:
            print(f"SET_MODE SUPPRESSED uav={self.sysid} mute=on", flush=True)
            return

        if self.mode_policy == "timeout":
            print(
                f"SET_MODE SUPPRESSED uav={self.sysid} "
                f"policy=timeout",
                flush=True,
            )
            return

        # SET_MODE does not control armed state; that stays with
        # COMMAND_LONG (MAV_CMD_COMPONENT_ARM_DISARM).
        self.base_mode = (
            int(msg.base_mode)
            & ~mavutil.mavlink.MAV_MODE_FLAG_SAFETY_ARMED
        )
        self.custom_mode = int(msg.custom_mode)

        print(
            f"MODE UPDATED uav={self.sysid} "
            f"base_mode={self.base_mode} "
            f"custom_mode={self.custom_mode}",
            flush=True,
        )

    # -- mission protocol (A10S) ------------------------------------------
    def _mission_target_ok(self, msg):
        target_system = getattr(msg, "target_system", self.sysid)
        target_component = getattr(msg, "target_component", 0)

        return (
            target_system in (0, self.sysid)
            and target_component in (0, mavutil.mavlink.MAV_COMP_ID_AUTOPILOT1)
        )

    def _mission_src(self, msg):
        return msg.get_srcSystem(), msg.get_srcComponent()

    def _send_mission_ack(self, msg, result):
        dst_system, dst_component = self._mission_src(msg)

        self.connection.mav.mission_ack_send(
            dst_system,
            dst_component,
            result,
        )

        print(f"TX MISSION_ACK uav={self.sysid} result={result}", flush=True)

    def _request_mission_item(self, msg, seq):
        dst_system, dst_component = self._mission_src(msg)

        self.connection.mav.mission_request_int_send(
            dst_system,
            dst_component,
            seq,
        )

        print(f"TX MISSION_REQUEST_INT uav={self.sysid} seq={seq}", flush=True)

    def _handle_mission_count(self, msg):
        if not self._mission_target_ok(msg):
            return

        count = int(msg.count)

        print(
            f"RX MISSION_COUNT uav={self.sysid} count={count} "
            f"policy={self.mission_policy}",
            flush=True,
        )

        if self.muted:
            print(f"MISSION SUPPRESSED uav={self.sysid} mute=on", flush=True)
            return

        if self.mission_policy == "timeout":
            print(f"MISSION SUPPRESSED uav={self.sysid} policy=timeout", flush=True)
            return

        if self.mission_policy == "deny":
            self._send_mission_ack(msg, mavutil.mavlink.MAV_MISSION_DENIED)
            return

        # ACCEPT
        self._mission_upload_items = []
        self._mission_expected_count = count
        self._mission_next_seq = 0
        self._mission_upload_active = True

        # MISSION_COUNT=0 clears the mission.
        if count == 0:
            self.mission_items = []
            self._mission_upload_active = False
            self._send_mission_ack(msg, mavutil.mavlink.MAV_MISSION_ACCEPTED)
            return

        self._request_mission_item(msg, 0)

    def _handle_mission_item_int(self, msg):
        if not self._mission_target_ok(msg):
            return

        if not self._mission_upload_active:
            return

        seq = int(msg.seq)

        print(
            f"RX MISSION_ITEM_INT uav={self.sysid} "
            f"seq={seq}/{self._mission_expected_count}",
            flush=True,
        )

        if self.muted:
            return

        if self.mission_policy == "timeout":
            return

        if self.mission_policy == "deny":
            self._send_mission_ack(msg, mavutil.mavlink.MAV_MISSION_DENIED)
            self._mission_upload_active = False
            return

        # Out-of-sequence: re-request the expected item.
        if seq != self._mission_next_seq:
            print(
                f"MISSION OUT OF SEQUENCE uav={self.sysid} "
                f"got={seq} expected={self._mission_next_seq}",
                flush=True,
            )
            self._request_mission_item(msg, self._mission_next_seq)
            return

        # Store an independent copy (not a pymavlink temp object reference).
        self._mission_upload_items.append(msg.to_dict())

        self._mission_next_seq += 1

        if self._mission_next_seq < self._mission_expected_count:
            self._request_mission_item(msg, self._mission_next_seq)
            return

        # Only replace the old mission once every item has been received.
        self.mission_items = list(self._mission_upload_items)
        self._mission_upload_active = False

        self._send_mission_ack(msg, mavutil.mavlink.MAV_MISSION_ACCEPTED)

        print(
            f"MISSION UPLOAD COMPLETE uav={self.sysid} "
            f"count={len(self.mission_items)}",
            flush=True,
        )

    def _handle_mission_clear_all(self, msg):
        if not self._mission_target_ok(msg):
            return

        print(
            f"RX MISSION_CLEAR_ALL uav={self.sysid} "
            f"policy={self.mission_policy}",
            flush=True,
        )

        if self.muted:
            return

        if self.mission_policy == "timeout":
            print(f"MISSION CLEAR SUPPRESSED uav={self.sysid}", flush=True)
            return

        if self.mission_policy == "deny":
            self._send_mission_ack(msg, mavutil.mavlink.MAV_MISSION_DENIED)
            return

        self.mission_items = []
        self._mission_upload_items = []
        self._mission_upload_active = False

        self._send_mission_ack(msg, mavutil.mavlink.MAV_MISSION_ACCEPTED)


def create_fleet():
    base_lat = 31.2304
    base_lon = 121.4737

    # Square formation so the four vehicles are visually separable on the map.
    offsets = [
        (0.00000, 0.00000),  # UAV1
        (0.00045, 0.00000),  # UAV2
        (0.00000, 0.00055),  # UAV3
        (0.00045, 0.00055),  # UAV4
    ]

    fleet = {}

    for i in range(4):
        sysid = i + 1
        dlat, dlon = offsets[i]

        uav = SimUav(
            sysid=sysid,
            qgc_port=14650 + i,
            lat=base_lat + dlat,
            lon=base_lon + dlon,
        )

        fleet[sysid] = uav

        thread = threading.Thread(target=uav.run, daemon=True)
        thread.start()

    return fleet


def command_loop(fleet):
    print("""
swarm_sim: 4-UAV MAVLink simulator
  UAV1 -> 127.0.0.1:14650
  UAV2 -> 127.0.0.1:14651
  UAV3 -> 127.0.0.1:14652
  UAV4 -> 127.0.0.1:14653

commands:
  loss <id> <0.0-1.0>   random drop rate
  heartbeat <id> on|off  stop sending HEARTBEAT
  telemetry <id> on|off  stop attitude/gps/position (heartbeat keeps going)
  mute <id> on|off       stop sending everything
  battery <id> <0-100>
  gps <id> <0-3>         gps fix type (0 = no fix)
  ack <id> accept|deny|timeout   COMMAND_ACK policy
  mission <id> accept|deny|timeout   MISSION upload policy
  recover <id>           reset all faults
  status
  quit
""")

    while True:
        try:
            line = input("swarm> ").strip()
        except EOFError:
            break

        if not line:
            continue

        args = line.split()
        cmd = args[0].lower()

        if cmd == "quit":
            break

        if cmd == "status":
            for u in fleet.values():
                print(
                    f"UAV{u.sysid}: armed={u.armed} base_mode={u.base_mode} custom_mode={u.custom_mode} "
                    f"mode_policy={u.mode_policy} "
                    f"ack={u.ack_policy} loss={u.drop_rate:.2f} "
                    f"hb={u.heartbeat_enabled} telemetry={u.telemetry_enabled} "
                    f"mute={u.muted} battery={u.battery} gps={u.gps_fix} "
                    f"mission={u.mission_policy} mission_items={len(u.mission_items)} "
                    f"mission_upload={u._mission_upload_active}"
                )
            continue

        try:
            sysid = int(args[1])
            uav = fleet[sysid]
        except (IndexError, KeyError, ValueError):
            print("invalid args")
            continue

        if cmd == "loss":
            uav.drop_rate = float(args[2])
        elif cmd == "heartbeat":
            uav.heartbeat_enabled = args[2].lower() == "on"
        elif cmd == "telemetry":
            uav.telemetry_enabled = args[2].lower() == "on"
        elif cmd == "mute":
            uav.muted = args[2].lower() == "on"
        elif cmd == "battery":
            uav.battery = int(args[2])
        elif cmd == "gps":
            uav.gps_fix = int(args[2])
        elif cmd == "ack":
            policy = args[2].lower()
            if policy in ("accept", "deny", "timeout"):
                uav.ack_policy = policy
                print(f"UAV{uav.sysid} ack={policy.upper()}")
            else:
                print("invalid ack policy (accept/deny/timeout)")
        elif cmd == "mission":
            policy = args[2].lower()
            if policy in ("accept", "deny", "timeout"):
                uav.mission_policy = policy
                print(f"UAV{uav.sysid} mission={policy.upper()}")
            else:
                print("invalid mission policy (accept/deny/timeout)")
        elif cmd == "mode":
            policy = args[2].lower()
            if policy in ("accept", "timeout"):
                uav.mode_policy = policy
                print(f"UAV{uav.sysid} mode={policy.upper()}")
            else:
                print("invalid mode policy (accept/timeout)")
        elif cmd == "recover":
            uav.drop_rate = 0.0
            uav.heartbeat_enabled = True
            uav.telemetry_enabled = True
            uav.muted = False
            uav.battery = 90
            uav.gps_fix = 3
            uav.ack_policy = "accept"
            uav.armed = False
            uav.mode_policy = "accept"
            uav.mission_policy = "accept"
            uav.mission_items = []
            uav._mission_upload_items = []
            uav._mission_upload_active = False
        else:
            print("unknown command")


def main():
    acquire_single_instance()

    fleet = create_fleet()

    try:
        command_loop(fleet)
    finally:
        for uav in fleet.values():
            uav.running = False


if __name__ == "__main__":
    main()
