# 当前项目状态(Current State)

> 每次 Agent 完成 / merge 后更新,保持最新。

## 任务进度

| 编号 | 任务 | 状态 |
| --- | --- | --- |
| A01 | QGC 基线审计 | ✅ 完成 |
| A02 | Generic Radio Serial Link(Force DTR Low) | ✅ 已合入 base,T02 硬件验收待做(硬件已就绪) |
| A03 | Radio Link Status UI | ✅ 完成 + 已合入 base + 软件轨验收通过 |
| A04S | 4-UAV MAVLink 模拟器 | ✅ 完成 + 已合入 base,selftest 9/9 |
| A05S | MultiVehicle 验证(模拟) | ✅ PASS:QGC 实机看到 4 个 Vehicle + Link Status 面板 |
| A06 | Fleet 多机 UI | 下一步 |
| A07 | 单选/多选逻辑 | A06 后 |
| A08 | SwarmManager Core | A07 后 |
| A08H | Basic Vehicle Health | A08 后 |
| A09 | Group Command | A08H 后 |
| A10 | Group Mission | A09 后 |
| A11 | Advanced Health / Fault Injection | A09 后 |
| A12 | ZLSN2018 Transport Integration | 硬件明确后 |
| A12B | BAYCKRC 916 Radio Profile(可选) | 硬件明确后 |
| V2 | Leader/Follower 编队 | V1 全 PASS 后 |

## 硬件部署(已确认)

```text
地面端  B 板(SLAVE)  COM22 → QGC
天空端  A 板(MASTER) COM32 → PX4 / stub
```

- 双向 MAVLink 已实测全通(PING / PARAM×11 / COMMAND_ACK / AUTOPILOT_VERSION + HEARTBEAT / ATTITUDE / GPS / VFR_HUD)。
- QGC 连接:Serial / COM22 / 115200。
- 天空端无飞控时用 stub:`python -u tools/mavlink_stub/mavlink_stub.py --port COM32 --baud 115200`。

## 当前分支

```text
swarm-qgc-base-5.0  @ af8a90a22  (已合入 A02 + A03 + A04S + 全部文档)
feat/flrc-link       @ e653129fc  (A02 已合入 base)
origin/swarm-qgc-base-5.0  @ 8bff9e5  (远端基线)
```

## A02 信息(已合入,待 T02 硬件验收)

```text
Branch:  feat/flrc-link(已 merge 到 base)
Commit:  e653129fcc0e7183818699abb2e37fe5817949d5
变更:    SerialLink.h / SerialLink.cc / SerialSettings.qml (3 文件, +17/-1)
待办:    T02-01 ~ T02-06 硬件验收(Serial COM22 / 115200 / Force DTR Low),6/6 PASS
```

## 软件轨验收基线(已打通)

```text
模拟器 tools/swarm_sim/swarm_sim.py  →  UDP 14550  →  QGC 4 个 Vehicle + Link Status 面板
```

- 启动模拟器:`python tools\swarm_sim\swarm_sim.py`
- QGC 默认自动监听 UDP 14550
- 验证:A04S(4 机)+ A03(Link Status 面板)

## 下一步(按 03-development-phases.md)

1. **A06:Fleet 多机 UI**(feat/fleet-panel)—— 用模拟器 4 机做验证基线
2. A02 的 T02 硬件验收(有硬件时随时补)
