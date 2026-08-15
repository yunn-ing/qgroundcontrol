# swarm_sim — 4-UAV MAVLink simulator for QGC acceptance testing

A standalone Python MAVLink simulator that fakes 4 independent multirotors
(`sysid` 1 / 2 / 3 / 4) over a single UDP link, so QGroundControl can connect
once and see all 4 vehicles. It has no coupling to real FLRC hardware and does
not modify or build any QGC source.

This is a **non-production test tool**.

## Files

| File | Purpose |
| --- | --- |
| `swarm_sim.py` | The simulator. Spawns 4 vehicles, streams telemetry, answers PARAM / COMMAND / MISSION requests, and supports fault injection. |
| `selftest.py` | End-to-end self-test. Acts as a mock GCS and verifies heartbeats, params, COMMAND_ACK, mission download, and all 4 fault injections. |
| `README.md` | This file. |

## Dependencies

`pymavlink` (Python 3).

```bash
pip install pymavlink
```

Verified with pymavlink 2.4.49 / Python 3.13.

If `pymavlink` cannot be installed in your environment, the tool can be
re-implemented with a pure-Python MAVLink v2 encoder/decoder (manually packing
payload bytes + CRC-16/MCRF4XX with the per-message `crc_extra`, and reading the
`MAVLINK_MSG_ID_*` / field layouts from the MAVLink XML definitions). That is
more work and easier to get subtly wrong, so `pymavlink` is strongly preferred
and is assumed by the code in this directory.

## Quick start

```bash
cd tools/swarm_sim
python swarm_sim.py --target 127.0.0.1:14550
```

Leave it running, then start QGC and add the UDP link described below. Press
`q` (or Ctrl-C) to stop.

## QGC link configuration (UDP)

The simulator opens an **outbound** UDP socket (`udpout`) toward QGC's
**listening port**. QGC is the UDP listener; the simulator is the sender that
also receives QGC's replies on the same socket.

1. QGC → **Application Settings → Comm Links → Add**.
2. Type = **UDP**.
3. **Listening Port** = `14550` (must match the `--target` port, the default).
4. **Target Host** / **Target Port**: leave **blank**. QGC replies to the
   source address of the last received packet, so no target is needed.
5. Click **OK**, then **Connect** on the link.

QGC will then show 4 vehicles (sysid 1, 2, 3, 4).

Notes:

- With QGC's **default settings** (auto-connect on UDP 14550), simply running
  `python swarm_sim.py` with no arguments is usually enough — QGC already
  listens on 14550 and will auto-detect the 4 vehicles.
- If 14550 is busy (e.g. another GCS or SITL), pick another port on both sides:
  `python swarm_sim.py --target 127.0.0.1:14560` and set QGC Listening Port =
  `14560`.
- For a remote QGC (simulator and QGC on different machines), run the simulator
  with `--target <QGC-IP>:14550` and ensure the UDP port is reachable.

## Telemetry & protocol behavior

Each vehicle (`sysid` 1..4) periodically sends:

| Message | Rate |
| --- | --- |
| `HEARTBEAT` | 1 Hz |
| `SYS_STATUS` | 1 Hz |
| `BATTERY_STATUS` | 1 Hz |
| `GPS_RAW_INT` | 1 Hz |
| `GLOBAL_POSITION_INT` | 5 Hz |
| `ATTITUDE` | 5 Hz |

Vehicles are placed in a ~10 m square around the home position (default
`39.9087, 116.3975`, configurable with `--lat/--lon/--alt`).

Requests from QGC are handled as follows:

- `PARAM_REQUEST_LIST` → a stream of `PARAM_VALUE` (10 parameters).
- `PARAM_REQUEST_READ` → the single `PARAM_VALUE`.
- `PARAM_SET` → updates the value and echoes `PARAM_VALUE`.
- `COMMAND_LONG` → `COMMAND_ACK` with `MAV_RESULT_ACCEPTED` (unless ACK timeout
  is active, see below).
- `MISSION_REQUEST_LIST` → `MISSION_COUNT` (2-item built-in mission).
- `MISSION_REQUEST` / `MISSION_REQUEST_INT` → `MISSION_ITEM_INT`.
- `MISSION_COUNT` (upload) → `MISSION_REQUEST_INT`, then `MISSION_ACK` after the
  last item.

## Fault injection

There are three equivalent ways to trigger the four faults.

### 1. Command-line flags (initial state at startup)

```bash
python swarm_sim.py --fault-uav1-low-battery \
                    --fault-uav2-heartbeat \
                    --fault-uav3-ack-timeout \
                    --fault-uav4-disconnect
```

### 2. Runtime keys (press in the simulator terminal)

| Key | Fault | Effect |
| --- | --- | --- |
| `h` | UAV2 heartbeat loss | UAV2 stops sending `HEARTBEAT` (other messages continue). QGC flags it as "no communication". |
| `a` | UAV3 COMMAND_ACK timeout | UAV3 receives `COMMAND_LONG` but replies nothing. |
| `d` | UAV4 disconnect | UAV4 stops sending all messages and stops answering. |
| `b` | UAV1 low battery | UAV1 `BATTERY_STATUS`/`SYS_STATUS` report low voltage (14.0 V) and 12% remaining. |
| `s` | — | Print per-vehicle status/fault summary. |
| `q` | — | Quit. |

### 3. MAVLink parameters (via QGC, or `PARAM_SET`)

Each vehicle exposes `SIM_FAULT_*` parameters that mirror the fault flags; set
them to `1` to trigger the fault and `0` to clear it:

- `SIM_FAULT_HB_LOSS` → UAV heartbeat loss
- `SIM_FAULT_ACK_TIMEOUT` → COMMAND_ACK timeout
- `SIM_FAULT_DISCONNECT` → full disconnect
- `SIM_FAULT_LOW_BATT` → low battery

Only the corresponding vehicle's flags change (e.g. setting
`SIM_FAULT_DISCONNECT` on sysid 4 disconnects UAV4).

There is also a global `--ack-mode {success,timeout}` switch that makes **all**
vehicles either ACK or time out on `COMMAND_LONG` (the UAV3 fault overrides it
for that vehicle).

## Self-test

```bash
cd tools/swarm_sim
python selftest.py
```

This launches the simulator twice (once clean, once with all four faults) and
verifies against a mock GCS:

- 4 vehicles emit `HEARTBEAT` (sysid 1/2/3/4).
- `PARAM_REQUEST_LIST` → `PARAM_VALUE`.
- `COMMAND_LONG` → `COMMAND_ACK` (result=0).
- `MISSION_REQUEST_LIST` → `MISSION_COUNT` (count=2).
- UAV2 emits no `HEARTBEAT` but still sends `SYS_STATUS`.
- UAV4 emits nothing at all.
- UAV1 `BATTERY_STATUS` remaining ≤ 15%.
- UAV3 returns no `COMMAND_ACK`.

Exit code 0 = all checks passed.

## Known limitations / risks

- **Single shared UDP link.** All 4 vehicles share one outbound UDP socket and
  are distinguished by `sysid`. This is the intended "one link, 4 vehicles"
  mode. It is not 4 independent links/ports.
- **Not a flight-dynamics simulator.** Positions are static (with tiny attitude
  wobble). No physics, no RC, no arming/mode state machine beyond the constant
  armed/active `HEARTBEAT` fields.
- **Parameter set is synthetic.** The 10 parameters are enough to exercise the
  QGC parameter protocol but are not a real autopilot parameter tree.
- **Mission is a fixed 2-item stub.** Good enough to exercise download/upload
  handshakes, not a real planner round-trip.
- **No MAVLink signing, no component other than autopilot.** `comp_id=1` only.
- **Windows console is the primary target** for runtime key injection
  (uses `msvcrt`); on POSIX it falls back to a best-effort raw-mode stdin read.
- **One QGC at a time** per port is expected. Two listeners on the same UDP
  port will conflict.
