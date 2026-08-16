#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
selftest.py - Self-test for swarm_sim.py (A04S).

Drives the four SimUav threads directly (not via the interactive console) and
verifies each independent UDP transport delivers a HEARTBEAT with the correct
SYSID, plus the mute fault-injection path.

Run:  python selftest.py
Exit code 0 = all checks passed, non-zero = at least one check failed.
"""

import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from pymavlink import mavutil

import swarm_sim


def recv_until(conn, pred, timeout):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        msg = conn.recv_match(blocking=False)
        if msg and pred(msg):
            return msg
        time.sleep(0.05)
    return None


def main():
    ports = [14550, 14551, 14552, 14553]
    fleet = swarm_sim.create_fleet()

    checks = 0
    fails = 0

    def check(name, ok):
        nonlocal checks, fails
        checks += 1
        print("  [%s] %s" % ("PASS" if ok else "FAIL", name))
        if not ok:
            fails += 1

    # Each independent transport must deliver its own SYSID's HEARTBEAT.
    for sysid, port in zip(range(1, 5), ports):
        gcs = mavutil.mavlink_connection("udpin:127.0.0.1:%d" % port)
        hb = recv_until(
            gcs,
            lambda m: m.get_type() == "HEARTBEAT" and m.get_srcSystem() == sysid,
            3.0,
        )
        check("UAV%d HEARTBEAT on port %d" % (sysid, port), hb is not None)
        gcs.close()

    # Fault injection: mute UAV2 -> its HEARTBEAT stops.
    fleet[2].muted = True
    gcs2 = mavutil.mavlink_connection("udpin:127.0.0.1:14551")
    hb2 = recv_until(
        gcs2,
        lambda m: m.get_type() == "HEARTBEAT" and m.get_srcSystem() == 2,
        1.5,
    )
    check("UAV2 muted -> no HEARTBEAT", hb2 is None)
    gcs2.close()
    fleet[2].muted = False

    for uav in fleet.values():
        uav.running = False

    print()
    if fails:
        print("FAILED checks: %d / %d" % (fails, checks))
        return 1
    print("ALL %d CHECKS PASSED" % checks)
    return 0


if __name__ == "__main__":
    sys.exit(main())
