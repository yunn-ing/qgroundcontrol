#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
swarm_sim.py - 4-UAV MAVLink swarm simulator for QGroundControl acceptance testing.

Simulates 4 independent multirotors (sysid 1..4) over a single UDP link so that
QGroundControl can connect once and see all 4 vehicles at the same time. Each
vehicle periodically emits HEARTBEAT / SYS_STATUS / GLOBAL_POSITION_INT /
ATTITUDE / BATTERY_STATUS / GPS_RAW_INT, answers the MAVLink parameter protocol,
ACKs COMMAND_LONG, and answers basic mission download/upload requests.

This is a NON-PRODUCTION test tool. It has no coupling to real FLRC hardware.

Fault injection
---------------
CLI flags (initial state at startup):
  --fault-uav1-low-battery     UAV1 reports low battery (BATTERY_STATUS/SYS_STATUS)
  --fault-uav2-heartbeat       UAV2 stops sending HEARTBEAT (heartbeat loss)
  --fault-uav3-ack-timeout     UAV3 stops replying COMMAND_ACK (ack timeout)
  --fault-uav4-disconnect      UAV4 stops sending ALL messages (disconnect)

Runtime keys (press in the simulator terminal; see README.md):
  h  toggle UAV2 heartbeat loss
  a  toggle UAV3 COMMAND_ACK timeout
  d  toggle UAV4 disconnect
  b  toggle UAV1 low battery
  s  print per-vehicle status
  q  quit

Dependencies: pymavlink (``pip install pymavlink``).
"""

import argparse
import math
import os
import sys
import time

from pymavlink import mavutil

MAV = mavutil.mavlink  # ardupilotmega dialect (constants + encoder class)

# ---------------------------------------------------------------------------
# Constants
# ---------------------------------------------------------------------------
DEFAULT_QGC_HOST = "127.0.0.1"
DEFAULT_QGC_PORT = 14550

# Message periods (seconds). Position/attitude at 5 Hz, the rest at 1 Hz.
RATE_HEARTBEAT = 1.0
RATE_SYS_STATUS = 1.0
RATE_BATTERY = 1.0
RATE_GPS = 1.0
RATE_POSITION = 0.2
RATE_ATTITUDE = 0.2

# SYS_STATUS sensor bitmask (present / enabled / health).
SENSOR_GYRO = MAV.MAV_SYS_STATUS_SENSOR_3D_GYRO
SENSOR_ACCEL = MAV.MAV_SYS_STATUS_SENSOR_3D_ACCEL
SENSOR_MAG = MAV.MAV_SYS_STATUS_SENSOR_3D_MAG
SENSOR_ABS_PRES = MAV.MAV_SYS_STATUS_SENSOR_ABSOLUTE_PRESSURE
SENSOR_GPS = MAV.MAV_SYS_STATUS_SENSOR_GPS
SENSOR_BATTERY = MAV.MAV_SYS_STATUS_SENSOR_BATTERY
SENSOR_ALL = (
    SENSOR_GYRO | SENSOR_ACCEL | SENSOR_MAG | SENSOR_ABS_PRES | SENSOR_GPS | SENSOR_BATTERY
)

# Per-vehicle formation offsets (north meters, east meters) and heading (deg).
FORMATION = [
    (0, 0, 0),     # UAV1
    (0, 10, 90),   # UAV2
    (10, 0, 180),  # UAV3
    (10, 10, 270), # UAV4
]

CELL_COUNT = 4        # 4S LiPo
CELL_MV_FULL = 4100   # per-cell mV when healthy
CELL_MV_LOW = 3500    # per-cell mV when low-battery fault is active
BATT_REMAIN_HEALTHY = 85
BATT_REMAIN_LOW = 12

BOOT_TIME = time.monotonic()  # global reference for time_boot_ms / time_usec


# ---------------------------------------------------------------------------
# Vehicle model
# ---------------------------------------------------------------------------
class Vehicle:
    """One simulated multirotor with independent state and fault flags."""

    def __init__(self, sysid, home_lat, home_lon, alt_msl, north_m, east_m, yaw_deg):
        self.sysid = sysid
        self.comp_id = MAV.MAV_COMP_ID_AUTOPILOT1
        self.home_lat = home_lat
        self.home_lon = home_lon
        self.alt_msl_m = alt_msl
        self.rel_alt_m = 5.0
        self.yaw_rad = math.radians(yaw_deg)
        self.lat, self.lon = self._offset(home_lat, home_lon, north_m, east_m)

        # GPS state
        self.fix_type = 3  # 3D fix
        self.satellites = 12

        # Battery state
        self.current_ca = 800  # 8.0 A, centi-amps
        self.current_consumed_mah = 0

        # Fault flags (toggled by CLI / keys / SIM_FAULT_* params)
        self.fault_heartbeat_loss = False
        self.fault_ack_timeout = False
        self.fault_disconnect = False
        self.fault_low_battery = False

        # Mission upload bookkeeping
        self._upload_count = None
        self._upload_received = 0

        self.last_send = {}
        self.params = self._build_params()
        self.mission = self._build_mission()

    # -- geometry helpers --------------------------------------------------
    @staticmethod
    def _offset(lat, lon, north_m, east_m):
        dlat = north_m / 111320.0
        dlon = east_m / (111320.0 * math.cos(math.radians(lat)))
        return lat + dlat, lon + dlon

    # -- state helpers -----------------------------------------------------
    def _battery_remaining(self):
        return BATT_REMAIN_LOW if self.fault_low_battery else BATT_REMAIN_HEALTHY

    def _cell_mv(self):
        return CELL_MV_LOW if self.fault_low_battery else CELL_MV_FULL

    def _pack_voltage_mv(self):
        return self._cell_mv() * CELL_COUNT

    def _sensor_health(self):
        if self.fault_low_battery:
            return SENSOR_ALL & ~SENSOR_BATTERY
        return SENSOR_ALL

    # -- parameters / mission ---------------------------------------------
    def _build_params(self):
        # name -> (value, MAV_PARAM_TYPE_*)
        return {
            "SYSID_THISMAV": (float(self.sysid), MAV.MAV_PARAM_TYPE_INT32),
            "WPNAV_SPEED": (500.0, MAV.MAV_PARAM_TYPE_REAL32),
            "RTL_ALT": (3000.0, MAV.MAV_PARAM_TYPE_REAL32),
            "BATT_LOW_VOLT": (14.0, MAV.MAV_PARAM_TYPE_REAL32),
            "BATT_CRT_VOLT": (13.6, MAV.MAV_PARAM_TYPE_REAL32),
            "SIM_ENABLE": (1.0, MAV.MAV_PARAM_TYPE_UINT8),
            "SIM_FAULT_HB_LOSS": (0.0, MAV.MAV_PARAM_TYPE_UINT8),
            "SIM_FAULT_ACK_TIMEOUT": (0.0, MAV.MAV_PARAM_TYPE_UINT8),
            "SIM_FAULT_DISCONNECT": (0.0, MAV.MAV_PARAM_TYPE_UINT8),
            "SIM_FAULT_LOW_BATT": (0.0, MAV.MAV_PARAM_TYPE_UINT8),
        }

    def _build_mission(self):
        # A tiny 2-item mission (takeoff + one waypoint) so mission download works.
        return [
            {
                "command": MAV.MAV_CMD_NAV_TAKEOFF,
                "param1": 0.0, "param2": 0.0, "param3": 0.0, "param4": 0.0,
                "x": int(self.lat * 1e7), "y": int(self.lon * 1e7), "z": self.rel_alt_m,
            },
            {
                "command": MAV.MAV_CMD_NAV_WAYPOINT,
                "param1": 0.0, "param2": 0.0, "param3": 0.0, "param4": 0.0,
                "x": int((self.lat + 0.0001) * 1e7), "y": int(self.lon * 1e7), "z": self.rel_alt_m,
            },
        ]

    # -- scheduling --------------------------------------------------------
    def _due(self, key, interval, now):
        last = self.last_send.get(key, 0.0)
        if now - last >= interval:
            self.last_send[key] = now
            return True
        return False

    @staticmethod
    def _time_boot_ms(now):
        return int((now - BOOT_TIME) * 1000)

    @staticmethod
    def _time_usec(now):
        return int((now - BOOT_TIME) * 1e6)

    def _set_src(self, conn):
        conn.mav.srcSystem = self.sysid
        conn.mav.srcComponent = self.comp_id

    # -- periodic senders --------------------------------------------------
    def send_all(self, conn, now):
        if self.fault_disconnect:
            return
        self.send_heartbeat(conn, now)
        self.send_sys_status(conn, now)
        self.send_battery(conn, now)
        self.send_gps(conn, now)
        self.send_position(conn, now)
        self.send_attitude(conn, now)

    def send_heartbeat(self, conn, now):
        if self.fault_heartbeat_loss or not self._due("hb", RATE_HEARTBEAT, now):
            return
        self._set_src(conn)
        base_mode = MAV.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED | MAV.MAV_MODE_FLAG_SAFETY_ARMED
        conn.mav.heartbeat_send(
            MAV.MAV_TYPE_QUADROTOR,
            MAV.MAV_AUTOPILOT_GENERIC,
            base_mode,
            0,  # custom_mode
            MAV.MAV_STATE_ACTIVE,
        )

    def send_sys_status(self, conn, now):
        if not self._due("ss", RATE_SYS_STATUS, now):
            return
        self._set_src(conn)
        conn.mav.sys_status_send(
            SENSOR_ALL, SENSOR_ALL, self._sensor_health(),
            50,  # load (%)
            self._pack_voltage_mv(),
            self.current_ca,
            self._battery_remaining(),
            0, 0, 0, 0, 0, 0,
        )

    def send_battery(self, conn, now):
        if not self._due("bat", RATE_BATTERY, now):
            return
        self._set_src(conn)
        cell_mv = self._cell_mv()
        voltages = [cell_mv] * CELL_COUNT + [65535] * (10 - CELL_COUNT)
        conn.mav.battery_status_send(
            0,  # id
            MAV.MAV_BATTERY_FUNCTION_ALL,
            MAV.MAV_BATTERY_TYPE_LIPO,
            2500,  # 25 degC (cdegC)
            voltages,
            self.current_ca,
            self.current_consumed_mah,
            0,  # energy_consumed (hJ)
            self._battery_remaining(),
        )

    def send_gps(self, conn, now):
        if not self._due("gps", RATE_GPS, now):
            return
        self._set_src(conn)
        conn.mav.gps_raw_int_send(
            self._time_usec(now),
            self.fix_type,
            int(self.lat * 1e7),
            int(self.lon * 1e7),
            int(self.alt_msl_m * 1000),
            100, 150,  # eph, epv (cm)
            0, 0,      # vel (cm/s), cog (cdeg)
            self.satellites,
        )

    def send_position(self, conn, now):
        if not self._due("pos", RATE_POSITION, now):
            return
        self._set_src(conn)
        conn.mav.global_position_int_send(
            self._time_boot_ms(now),
            int(self.lat * 1e7),
            int(self.lon * 1e7),
            int(self.alt_msl_m * 1000),
            int(self.rel_alt_m * 1000),
            0, 0, 0,  # vx, vy, vz (cm/s)
            int(math.degrees(self.yaw_rad) * 100),
        )

    def send_attitude(self, conn, now):
        if not self._due("att", RATE_ATTITUDE, now):
            return
        self._set_src(conn)
        roll = math.radians(3.0) * math.sin(now * 0.5)
        pitch = math.radians(3.0) * math.sin(now * 0.4 + 1.0)
        conn.mav.attitude_send(
            self._time_boot_ms(now),
            roll, pitch, self.yaw_rad,
            0.0, 0.0, 0.0,
        )

    # -- parameter protocol ------------------------------------------------
    def send_param_list(self, conn):
        self._set_src(conn)
        names = list(self.params.keys())
        for i, name in enumerate(names):
            value, ptype = self.params[name]
            conn.mav.param_value_send(
                name.encode("ascii")[:16], float(value), ptype, len(names), i
            )

    def send_param(self, conn, param_id):
        self._set_src(conn)
        name = _param_name(param_id)
        if name in self.params:
            value, ptype = self.params[name]
            names = list(self.params.keys())
            idx = names.index(name)
            conn.mav.param_value_send(
                name.encode("ascii")[:16], float(value), ptype, len(names), idx
            )

    def set_param(self, conn, param_id, value, ptype):
        self._set_src(conn)
        name = _param_name(param_id)
        if name in self.params:
            self.params[name] = (float(value), ptype)
            self._apply_fault_param(name, value)
        names = list(self.params.keys())
        idx = names.index(name) if name in names else 0
        cur_value, cur_type = self.params.get(name, (float(value), ptype))
        conn.mav.param_value_send(
            name.encode("ascii")[:16], float(cur_value), cur_type, len(names), idx
        )

    def _apply_fault_param(self, name, value):
        on = bool(int(value))
        if name == "SIM_FAULT_HB_LOSS":
            self.fault_heartbeat_loss = on
        elif name == "SIM_FAULT_ACK_TIMEOUT":
            self.fault_ack_timeout = on
        elif name == "SIM_FAULT_DISCONNECT":
            self.fault_disconnect = on
        elif name == "SIM_FAULT_LOW_BATT":
            self.fault_low_battery = on

    # -- command protocol --------------------------------------------------
    def handle_command_long(self, conn, msg, ack_mode):
        if self.fault_disconnect:
            return
        if ack_mode == "timeout" or self.fault_ack_timeout:
            return  # simulated ACK timeout: swallow the command, reply nothing
        self._set_src(conn)
        conn.mav.command_ack_send(msg.command, MAV.MAV_RESULT_ACCEPTED)

    # -- mission protocol --------------------------------------------------
    def handle_mission_request_list(self, conn, target_sys, target_comp):
        self._set_src(conn)
        conn.mav.mission_count_send(target_sys, target_comp, len(self.mission))

    def handle_mission_request(self, conn, target_sys, target_comp, seq):
        self._set_src(conn)
        if 0 <= seq < len(self.mission):
            mi = self.mission[seq]
            conn.mav.mission_item_int_send(
                target_sys, target_comp, seq,
                MAV.MAV_FRAME_GLOBAL_RELATIVE_ALT_INT,
                mi["command"], 0, 1,
                mi["param1"], mi["param2"], mi["param3"], mi["param4"],
                mi["x"], mi["y"], mi["z"],
            )
        else:
            conn.mav.mission_ack_send(target_sys, target_comp, MAV.MAV_MISSION_ACCEPTED)

    def handle_mission_count(self, conn, target_sys, target_comp, count):
        self._set_src(conn)
        self._upload_count = count
        self._upload_received = 0
        conn.mav.mission_request_int_send(target_sys, target_comp, 0)

    def handle_mission_item(self, conn, target_sys, target_comp, seq):
        self._set_src(conn)
        self._upload_received += 1
        if self._upload_count is not None and self._upload_received >= self._upload_count:
            self._upload_count = None
            conn.mav.mission_ack_send(target_sys, target_comp, MAV.MAV_MISSION_ACCEPTED)
        else:
            conn.mav.mission_request_int_send(target_sys, target_comp, seq + 1)


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------
def _param_name(param_id):
    if isinstance(param_id, bytes):
        return param_id.decode("ascii", "ignore").rstrip("\x00")
    return str(param_id).rstrip("\x00")


def _find_vehicle(vehicles, sysid):
    for v in vehicles:
        if v.sysid == sysid:
            return v
    return None


def process_incoming(conn, vehicles, ack_mode):
    """Drain and route all pending incoming MAVLink messages."""
    while True:
        try:
            msg = conn.recv_match(blocking=False)
        except OSError:
            return
        if msg is None:
            return

        mid = msg.get_msgId()
        target_sys = getattr(msg, "target_system", 0)
        if target_sys == 0:
            targets = vehicles
        else:
            veh = _find_vehicle(vehicles, target_sys)
            targets = [veh] if veh else []

        reply_sys = msg.get_srcSystem()
        reply_comp = msg.get_srcComponent()

        if mid == MAV.MAVLINK_MSG_ID_PARAM_REQUEST_LIST:
            for v in targets:
                v.send_param_list(conn)
        elif mid == MAV.MAVLINK_MSG_ID_PARAM_REQUEST_READ:
            for v in targets:
                v.send_param(conn, getattr(msg, "param_id", b""))
        elif mid == MAV.MAVLINK_MSG_ID_PARAM_SET:
            for v in targets:
                v.set_param(conn, getattr(msg, "param_id", b""),
                            getattr(msg, "param_value", 0.0),
                            getattr(msg, "param_type", MAV.MAV_PARAM_TYPE_REAL32))
        elif mid == MAV.MAVLINK_MSG_ID_COMMAND_LONG:
            for v in targets:
                v.handle_command_long(conn, msg, ack_mode)
        elif mid == MAV.MAVLINK_MSG_ID_MISSION_REQUEST_LIST:
            for v in targets:
                v.handle_mission_request_list(conn, reply_sys, reply_comp)
        elif mid in (MAV.MAVLINK_MSG_ID_MISSION_REQUEST, MAV.MAVLINK_MSG_ID_MISSION_REQUEST_INT):
            for v in targets:
                v.handle_mission_request(conn, reply_sys, reply_comp, getattr(msg, "seq", 0))
        elif mid == MAV.MAVLINK_MSG_ID_MISSION_COUNT:
            for v in targets:
                v.handle_mission_count(conn, reply_sys, reply_comp, getattr(msg, "count", 0))
        elif mid in (MAV.MAVLINK_MSG_ID_MISSION_ITEM, MAV.MAVLINK_MSG_ID_MISSION_ITEM_INT):
            for v in targets:
                v.handle_mission_item(conn, reply_sys, reply_comp, getattr(msg, "seq", 0))


# ---------------------------------------------------------------------------
# Keyboard (runtime fault injection)
# ---------------------------------------------------------------------------
def _read_key():
    try:
        if os.name == "nt":
            import msvcrt
            if msvcrt.kbhit():
                ch = msvcrt.getwch()
                return ch.lower()
        else:
            import select
            if select.select([sys.stdin], [], [], 0)[0]:
                return os.read(sys.stdin.fileno(), 1).decode("utf-8", "ignore").lower()
    except Exception:
        pass
    return None


def _enable_raw_mode():
    if os.name != "nt" and sys.stdin.isatty():
        try:
            import termios
            import tty
            fd = sys.stdin.fileno()
            old = termios.tcgetattr(fd)
            tty.setraw(fd)
            return old
        except Exception:
            return None
    return None


def _restore_raw_mode(old):
    if old is not None:
        try:
            import termios
            termios.tcsetattr(sys.stdin.fileno(), termios.TCSADRAIN, old)
        except Exception:
            pass


def _print_status(vehicles):
    print("\n--- vehicle status ---")
    for v in vehicles:
        flags = []
        if v.fault_heartbeat_loss:
            flags.append("HB_LOSS")
        if v.fault_ack_timeout:
            flags.append("ACK_TIMEOUT")
        if v.fault_disconnect:
            flags.append("DISCONNECT")
        if v.fault_low_battery:
            flags.append("LOW_BATT")
        print("  UAV%d sysid=%d batt=%dmV(%d%%) %s" % (
            v.sysid, v.sysid, v._pack_voltage_mv(), v._battery_remaining(),
            ",".join(flags) if flags else "ok",
        ))
    print("------------------------\n")


def apply_key(vehicles, key):
    """Apply a runtime fault-toggle key. Returns 'quit' to stop the loop."""
    if key == "q":
        return "quit"
    if key == "s":
        _print_status(vehicles)
        return None
    if key == "h":
        vehicles[1].fault_heartbeat_loss = not vehicles[1].fault_heartbeat_loss
        print("UAV2 heartbeat loss: %s" % ("ON" if vehicles[1].fault_heartbeat_loss else "OFF"))
    elif key == "a":
        vehicles[2].fault_ack_timeout = not vehicles[2].fault_ack_timeout
        print("UAV3 COMMAND_ACK timeout: %s" % ("ON" if vehicles[2].fault_ack_timeout else "OFF"))
    elif key == "d":
        vehicles[3].fault_disconnect = not vehicles[3].fault_disconnect
        print("UAV4 disconnect: %s" % ("ON" if vehicles[3].fault_disconnect else "OFF"))
    elif key == "b":
        vehicles[0].fault_low_battery = not vehicles[0].fault_low_battery
        print("UAV1 low battery: %s" % ("ON" if vehicles[0].fault_low_battery else "OFF"))
    return None


# ---------------------------------------------------------------------------
# Entry point
# ---------------------------------------------------------------------------
def main():
    parser = argparse.ArgumentParser(
        description="4-UAV MAVLink swarm simulator for QGC acceptance testing.",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=(
            "Example:\n"
            "  python swarm_sim.py --target 127.0.0.1:14550\n"
            "Runtime keys: h=UAV2 HB loss  a=UAV3 ack timeout  "
            "d=UAV4 disconnect  b=UAV1 low battery  s=status  q=quit\n"
        ),
    )
    parser.add_argument("--target", default="%s:%d" % (DEFAULT_QGC_HOST, DEFAULT_QGC_PORT),
                        help="QGC UDP address host:port (default %(default)s)")
    parser.add_argument("--lat", type=float, default=39.9087, help="home latitude (default %(default)s)")
    parser.add_argument("--lon", type=float, default=116.3975, help="home longitude (default %(default)s)")
    parser.add_argument("--alt", type=float, default=50.0, help="home AMSL altitude, meters (default %(default)s)")
    parser.add_argument("--ack-mode", choices=["success", "timeout"], default="success",
                        help="global COMMAND_LONG reply behavior (default %(default)s)")
    parser.add_argument("--fault-uav1-low-battery", action="store_true",
                        help="start with UAV1 low battery")
    parser.add_argument("--fault-uav2-heartbeat", action="store_true",
                        help="start with UAV2 heartbeat loss")
    parser.add_argument("--fault-uav3-ack-timeout", action="store_true",
                        help="start with UAV3 COMMAND_ACK timeout")
    parser.add_argument("--fault-uav4-disconnect", action="store_true",
                        help="start with UAV4 disconnected")
    parser.add_argument("--no-keys", action="store_true",
                        help="disable runtime keyboard fault injection")
    args = parser.parse_args()

    if ":" in args.target:
        host, _, port_s = args.target.rpartition(":")
        try:
            port = int(port_s)
        except ValueError:
            print("Invalid --target port: %r" % port_s)
            sys.exit(2)
    else:
        host, port = args.target, DEFAULT_QGC_PORT

    global BOOT_TIME
    BOOT_TIME = time.monotonic()

    conn = mavutil.mavlink_connection("udpout:%s:%d" % (host, port))

    vehicles = []
    for i, (north, east, yaw) in enumerate(FORMATION):
        vehicles.append(Vehicle(i + 1, args.lat, args.lon, args.alt, north, east, yaw))

    vehicles[0].fault_low_battery = args.fault_uav1_low_battery
    vehicles[1].fault_heartbeat_loss = args.fault_uav2_heartbeat
    vehicles[2].fault_ack_timeout = args.fault_uav3_ack_timeout
    vehicles[3].fault_disconnect = args.fault_uav4_disconnect

    print("=" * 62)
    print("swarm_sim: 4-UAV MAVLink simulator")
    print("  Sending to QGC at %s:%d (udpout)" % (host, port))
    print("  Vehicles: sysid 1/2/3/4 at %.6f, %.6f" % (args.lat, args.lon))
    print("  ACK mode: %s" % args.ack_mode)
    print("-" * 62)
    print("QGC link setup:")
    print("  1. Open QGC > Application Settings > Comm Links > Add > UDP")
    print("  2. Set Listening Port = %d, leave target host/port blank" % port)
    print("  3. Connect. QGC will show 4 vehicles (sysid 1..4).")
    print("-" * 62)
    print("Runtime keys (if not --no-keys):")
    print("  h=UAV2 HB loss  a=UAV3 ack timeout  d=UAV4 disconnect")
    print("  b=UAV1 low batt  s=status  q=quit")
    print("=" * 62)

    old_term = _enable_raw_mode()
    running = True
    try:
        while running:
            now = time.monotonic()
            for v in vehicles:
                v.send_all(conn, now)
            process_incoming(conn, vehicles, args.ack_mode)
            if not args.no_keys:
                key = _read_key()
                if key:
                    if apply_key(vehicles, key) == "quit":
                        running = False
            time.sleep(0.01)
    except KeyboardInterrupt:
        print("\nInterrupted.")
    finally:
        _restore_raw_mode(old_term)
        print("swarm_sim stopped.")


if __name__ == "__main__":
    main()
