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

        self.running = True

        self.start_time = time.monotonic()

        self.connection = mavutil.mavlink_connection(
            f"udpout:127.0.0.1:{qgc_port}",
            source_system=sysid,
            source_component=mavutil.mavlink.MAV_COMP_ID_AUTOPILOT1,
        )

    def _drop(self):
        return self.muted or random.random() < self.drop_rate

    def _send_heartbeat(self):
        if self._drop():
            return

        self.connection.mav.heartbeat_send(
            mavutil.mavlink.MAV_TYPE_QUADROTOR,
            mavutil.mavlink.MAV_AUTOPILOT_PX4,
            mavutil.mavlink.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED,
            0,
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
                    f"UAV{u.sysid}: loss={u.drop_rate:.2f} "
                    f"hb={u.heartbeat_enabled} telemetry={u.telemetry_enabled} "
                    f"mute={u.muted} battery={u.battery} gps={u.gps_fix}"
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
        elif cmd == "recover":
            uav.drop_rate = 0.0
            uav.heartbeat_enabled = True
            uav.telemetry_enabled = True
            uav.muted = False
            uav.battery = 90
            uav.gps_fix = 3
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
