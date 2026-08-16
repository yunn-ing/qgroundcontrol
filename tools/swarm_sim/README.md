# swarm_sim — 4-UAV MAVLink swarm simulator (A04S)

A standalone Python MAVLink simulator that fakes 4 independent multirotors
(`sysid` 1 / 2 / 3 / 4) over **four independent UDP transports**
(UAV1 → 14550, UAV2 → 14551, UAV3 → 14552, UAV4 → 14553). This models four
separate MAVLink transports (`RADIO-1..4 → UAV1..4`), not one shared transport.

It has no coupling to real FLRC hardware and does not modify or build any QGC
source. This is a **non-production test tool**.

## Files

| File | Purpose |
| --- | --- |
| `swarm_sim.py` | The simulator. 4 vehicles on 4 UDP ports + interactive fault injection. |
| `selftest.py` | Self-test: drives the SimUav threads directly and verifies heartbeat per port + mute fault. |
| `requirements.txt` | `pymavlink`. |
| `README.md` | This file. |

## Dependencies

```bash
pip install -r requirements.txt
```

Verified with pymavlink 2.4.49 / Python 3.13.

## QGC link configuration (4 UDP links)

The simulator opens four **outbound** UDP sockets (`udpout`). QGC must listen on
the four matching ports:

1. QGC → **Application Settings → Comm Links → Add**, Type = **UDP**.
2. Add four links, Listening Port = `14550`, `14551`, `14552`, `14553`.
3. Leave Target Host / Target Port blank.
4. Connect all four.

QGC will then show 4 vehicles (sysid 1, 2, 3, 4), one per link.

## Quick start

```bash
cd tools/swarm_sim
python swarm_sim.py
```

An interactive `swarm>` console appears:

```text
loss <id> <0.0-1.0>    random drop rate
heartbeat <id> on|off  stop sending HEARTBEAT
telemetry <id> on|off  stop attitude/gps/position (heartbeat keeps going)
mute <id> on|off       stop sending everything
battery <id> <0-100>
gps <id> <0-3>         gps fix type (0 = no fix)
ack <id> accept|deny|timeout   COMMAND_ACK policy
recover <id>           reset all faults
status
quit
```

## Telemetry

Each vehicle periodically sends `HEARTBEAT` (1 Hz), `ATTITUDE` (10 Hz),
`GLOBAL_POSITION_INT` (5 Hz), `GPS_RAW_INT` (2 Hz), `SYS_STATUS` (1 Hz).

## COMMAND / COMMAND_ACK (A09S)

Each UAV receives `COMMAND_LONG` addressed to its own `target_system` and replies
according to its per-vehicle ACK policy:

- `accept`  → `COMMAND_ACK` with `MAV_RESULT_ACCEPTED`; ARM/DISARM also flips the
  `armed` state (reflected in the next HEARTBEAT base_mode).
- `deny`    → `COMMAND_ACK` with `MAV_RESULT_DENIED`; armed state unchanged.
- `timeout` → no `COMMAND_ACK` is sent.

A `COMMAND_LONG` addressed to a different `target_system` is ignored. A
broadcast `target_system=0` is treated as addressed to every UAV (recorded
behavior; QGC normally sends a concrete sysid).

## Self-test

```bash
cd tools/swarm_sim
python selftest.py
```

Verifies each of the 4 ports delivers its own SYSID's HEARTBEAT, the mute fault
path, and the COMMAND/ACK accept/deny/timeout policies plus target_system
filtering. Exit code 0 = all checks passed.

## Known limitations / risks

- **Static positions** (tiny attitude wobble), no physics / RC / arming state
  machine beyond the constant HEARTBEAT fields.
- **No MAVLink signing, autopilot component only** (`comp_id=1`).
- **One QGC per port** is expected; a second listener on the same UDP port will
  conflict.
