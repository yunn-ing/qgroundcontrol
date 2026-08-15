#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
selftest.py - End-to-end self-test for swarm_sim.py.

Acts as a mock QGC/GCS: it launches swarm_sim.py as a subprocess, listens on
the same UDP port, and verifies the expected behavior (heartbeats, parameter
protocol, COMMAND_ACK, mission download, and the four fault injections).

Run:  python selftest.py
Exit code 0 = all checks passed, non-zero = at least one check failed.
"""

import os
import subprocess
import sys
import time

from pymavlink import mavutil

MAV = mavutil.mavlink
HERE = os.path.dirname(os.path.abspath(__file__))
SIM = os.path.join(HERE, "swarm_sim.py")

FAILURES = []


def check(name, ok, detail=""):
    status = "PASS" if ok else "FAIL"
    print("  [%s] %s%s" % (status, name, (" - " + detail) if detail else ""))
    if not ok:
        FAILURES.append(name)


def spawn_sim(port, extra_args=()):
    cmd = [sys.executable, SIM, "--target", "127.0.0.1:%d" % port, "--no-keys"] + list(extra_args)
    return subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)


def recv_until(conn, pred, timeout):
    end = time.time() + timeout
    while time.time() < end:
        msg = conn.recv_match(blocking=True, timeout=0.2)
        if msg and pred(msg):
            return msg
    return None


def collect(conn, duration):
    """Collect all messages for `duration` seconds, grouped by srcSystem."""
    seen_types = {}  # sysid -> set of message types
    end = time.time() + duration
    while time.time() < end:
        msg = conn.recv_match(blocking=True, timeout=0.2)
        if msg:
            seen_types.setdefault(msg.get_srcSystem(), set()).add(msg.get_type())
    return seen_types


def test_clean(port):
    print("Run 1: clean simulator (no faults) on UDP port %d" % port)
    proc = spawn_sim(port)
    time.sleep(0.8)
    gcs = mavutil.mavlink_connection("udpin:127.0.0.1:%d" % port)

    hb_sysids = set()
    end = time.time() + 3.0
    while time.time() < end:
        msg = gcs.recv_match(blocking=True, timeout=0.2)
        if msg and msg.get_type() == "HEARTBEAT":
            hb_sysids.add(msg.get_srcSystem())

    check("4 vehicles emit HEARTBEAT (sysid 1/2/3/4)",
          hb_sysids == {1, 2, 3, 4}, "got %s" % sorted(hb_sysids))

    # Parameter protocol: request list from UAV1.
    gcs.mav.param_request_list_send(1, 1)
    pv = recv_until(gcs, lambda m: m.get_type() == "PARAM_VALUE" and m.get_srcSystem() == 1, 3.0)
    check("PARAM_REQUEST_LIST -> PARAM_VALUE from UAV1", pv is not None,
          "param_id=%s count=%d" % (getattr(pv, "param_id", b"?"), getattr(pv, "param_count", 0)) if pv else "")

    # COMMAND_LONG -> COMMAND_ACK (success).
    gcs.mav.command_long_send(1, 1, MAV.MAV_CMD_NAV_TAKEOFF, 0, 0, 0, 0, 0, 0, 0, 0)
    ack = recv_until(gcs, lambda m: m.get_type() == "COMMAND_ACK" and m.get_srcSystem() == 1, 3.0)
    check("COMMAND_LONG -> COMMAND_ACK (success) from UAV1", ack is not None and ack.result == 0,
          "result=%s" % getattr(ack, "result", "?") if ack else "")

    # Mission download: MISSION_REQUEST_LIST -> MISSION_COUNT.
    gcs.mav.mission_request_list_send(1, 1)
    mc = recv_until(gcs, lambda m: m.get_type() == "MISSION_COUNT" and m.get_srcSystem() == 1, 3.0)
    check("MISSION_REQUEST_LIST -> MISSION_COUNT from UAV1", mc is not None and mc.count == 2,
          "count=%s" % getattr(mc, "count", "?") if mc else "")

    proc.terminate()
    proc.wait(timeout=5)
    print()


def test_faults(port):
    print("Run 2: fault injection on UDP port %d" % port)
    proc = spawn_sim(port, [
        "--fault-uav1-low-battery",
        "--fault-uav2-heartbeat",
        "--fault-uav3-ack-timeout",
        "--fault-uav4-disconnect",
    ])
    time.sleep(0.8)
    gcs = mavutil.mavlink_connection("udpin:127.0.0.1:%d" % port)

    types_by_sysid = collect(gcs, 3.0)

    hb = {s for s, t in types_by_sysid.items() if "HEARTBEAT" in t}
    check("UAV2 heartbeat loss (no HEARTBEAT from sysid 2)", 2 not in hb, "HB from %s" % sorted(hb))
    check("UAV2 still sends other messages (SYS_STATUS)",
          "SYS_STATUS" in types_by_sysid.get(2, set()))
    check("UAV4 disconnect (no messages at all from sysid 4)", 4 not in types_by_sysid,
          "sysid 4 types: %s" % sorted(types_by_sysid.get(4, set())))

    # UAV1 low battery: BATTERY_STATUS.battery_remaining must be low.
    bs = recv_until(gcs, lambda m: m.get_type() == "BATTERY_STATUS" and m.get_srcSystem() == 1, 3.0)
    check("UAV1 low battery (BATTERY_STATUS remaining <= 15%%)",
          bs is not None and bs.battery_remaining <= 15,
          "remaining=%s" % getattr(bs, "battery_remaining", "?") if bs else "")

    # UAV3 COMMAND_ACK timeout: send command, expect no ACK within window.
    gcs.mav.command_long_send(3, 1, MAV.MAV_CMD_NAV_TAKEOFF, 0, 0, 0, 0, 0, 0, 0, 0)
    ack3 = recv_until(gcs, lambda m: m.get_type() == "COMMAND_ACK" and m.get_srcSystem() == 3, 2.0)
    check("UAV3 COMMAND_ACK timeout (no ACK)", ack3 is None)

    proc.terminate()
    proc.wait(timeout=5)
    print()


def main():
    print("=" * 60)
    print("swarm_sim selftest")
    print("=" * 60)
    test_clean(15550)
    test_faults(15551)
    print("=" * 60)
    if FAILURES:
        print("FAILED checks (%d): %s" % (len(FAILURES), ", ".join(FAILURES)))
        return 1
    print("ALL CHECKS PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())
