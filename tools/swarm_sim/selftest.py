#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
selftest.py - Self-test for swarm_sim.py (A04S + A09S).

Drives the four SimUav threads directly (not via the interactive console) and
verifies:
  - each independent UDP transport delivers its own SYSID's HEARTBEAT
  - the mute fault-injection path
  - COMMAND_LONG -> COMMAND_ACK for accept / deny / timeout policies
  - target_system filtering

Run:  python selftest.py
Exit code 0 = all checks passed, non-zero = at least one check failed.
"""

import os
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from pymavlink import mavutil

import swarm_sim


def recv_until(conn, pred, timeout):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        try:
            msg = conn.recv_match(blocking=False)
        except (ConnectionResetError, OSError):
            # Windows UDP: ICMP port-unreachable surfaces as WSAECONNRESET.
            continue
        if msg and pred(msg):
            return msg
        time.sleep(0.05)
    return None


def main():
    fleet = swarm_sim.create_fleet()  # UAV1..4 -> 14650..14653

    checks = 0
    fails = 0

    def check(name, ok):
        nonlocal checks, fails
        checks += 1
        print("  [%s] %s" % ("PASS" if ok else "FAIL", name))
        if not ok:
            fails += 1

    # --- HEARTBEAT per independent transport ---
    for sysid in range(1, 5):
        gcs = mavutil.mavlink_connection("udpin:127.0.0.1:%d" % (14650 + sysid - 1))
        hb = recv_until(gcs, lambda m: m.get_type() == "HEARTBEAT" and m.get_srcSystem() == sysid, 3.0)
        check("UAV%d HEARTBEAT on port %d" % (sysid, 14650 + sysid - 1), hb is not None)
        gcs.close()

    # --- mute fault ---
    fleet[2].muted = True
    gcs2 = mavutil.mavlink_connection("udpin:127.0.0.1:14651")
    hb2 = recv_until(gcs2, lambda m: m.get_type() == "HEARTBEAT" and m.get_srcSystem() == 2, 1.5)
    check("UAV2 muted -> no HEARTBEAT", hb2 is None)
    gcs2.close()
    fleet[2].muted = False

    # --- COMMAND/ACK policies (UAV1 on 14650) ---
    gcs = mavutil.mavlink_connection("udpin:127.0.0.1:14650")
    hb = recv_until(gcs, lambda m: m.get_type() == "HEARTBEAT" and m.get_srcSystem() == 1, 3.0)
    check("UAV1 HEARTBEAT (bidirectional)", hb is not None)

    def arm():
        gcs.mav.command_long_send(1, 1, mavutil.mavlink.MAV_CMD_COMPONENT_ARM_DISARM, 0, 1.0, 0, 0, 0, 0, 0, 0)

    # ACCEPT
    fleet[1].ack_policy = "accept"
    arm()
    ack = recv_until(gcs, lambda m: m.get_type() == "COMMAND_ACK", 2.0)
    check("ARM -> COMMAND_ACK ACCEPTED + armed", ack is not None and ack.result == mavutil.mavlink.MAV_RESULT_ACCEPTED and fleet[1].armed)

    # DENY
    fleet[1].ack_policy = "deny"
    arm()
    ack = recv_until(gcs, lambda m: m.get_type() == "COMMAND_ACK", 2.0)
    check("DENY -> COMMAND_ACK DENIED (armed unchanged)", ack is not None and ack.result == mavutil.mavlink.MAV_RESULT_DENIED and fleet[1].armed)

    # TIMEOUT
    fleet[1].ack_policy = "timeout"
    arm()
    ack = recv_until(gcs, lambda m: m.get_type() == "COMMAND_ACK", 1.5)
    check("TIMEOUT -> no COMMAND_ACK", ack is None)

    # target filter: wrong sysid ignored
    fleet[1].ack_policy = "accept"
    gcs.mav.command_long_send(2, 1, mavutil.mavlink.MAV_CMD_COMPONENT_ARM_DISARM, 0, 1.0, 0, 0, 0, 0, 0, 0)
    ack = recv_until(gcs, lambda m: m.get_type() == "COMMAND_ACK", 1.5)
    check("target_system=2 ignored by UAV1", ack is None)

    # mute overrides ACK: even with accept, no ACK is sent while muted
    fleet[1].ack_policy = "accept"
    fleet[1].armed = False  # known start state
    fleet[1].muted = True
    arm()
    ack = recv_until(gcs, lambda m: m.get_type() == "COMMAND_ACK", 1.5)
    check("mute overrides ACK (no ACK, armed unchanged)", ack is None and not fleet[1].armed)
    fleet[1].muted = False
    gcs.close()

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
