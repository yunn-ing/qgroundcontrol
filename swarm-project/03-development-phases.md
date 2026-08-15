# 开发阶段与团队任务

## 双基线定义(重要,防止 Agent 分叉)

```text
UPSTREAM_BASE   = 8bff9e5e31ddf6fd8604a2266acd49cb39e638e2   (永久不变,源码审计/原始 QGC 参考)
INTEGRATION_BRANCH = swarm-qgc-base-5.0                     (本地集成分支)
INTEGRATION_HEAD   = 当前实际最新 commit                     (随每个 PASS 的 Agent 变化)
```

每个 Agent 的提示词必须写清两者:

```text
UPSTREAM_BASE = 8bff9e5...
WORKING_BASE  = <当前 swarm-qgc-base-5.0 HEAD>
```

**不要只给一个 `8bff9e5`**,否则不同 Agent 从不同 base 建 branch,构建脚本 / Gitee 依赖 / 已合并修改会不一致。

## 双轨开发(硬件不足时上层照常推进)

```text
Software Track(模拟器驱动)
  S0   QGC baseline
  S1   Link integration
  S2   4-UAV MAVLink simulator
  S3   MultiVehicle discovery
  S4   Fleet UI
  S5   Selection
  S6   SwarmManager
  S7   Basic Health
  S8   Group Command
  S9   Group Mission
  S10  Failure Injection

Hardware Track(真实 FLRC)
  H0   FLRC 协议完成
  H1   一对真实 FLRC + QGC            (基本完成)
  H2   两对真实 FLRC
  H3   四对真实 FLRC
  H4   四路并发吞吐/干扰
  H5   ZLSN2018

Software PASS + Hardware PASS  →  System Integration
```

## 任务拆分表(Agent / 分支)

| 编号 | 任务 | 分支 | 状态 |
| --- | --- | --- | --- |
| A01 | QGC 代码基线审计 | `research/qgc-baseline` | ✅ 完成 |
| A02 | Generic Radio Serial Link(Force DTR Low) | `feat/flrc-link` | 冻结(code review PASS,待硬件验收) |
| A03 | Radio Link Status UI | `feat/flrc-link-ui` | 下一步 |
| A04S | 4-UAV MAVLink 模拟器 + 故障注入 | `feat/swarm-sim` | 与 A03 并行 |
| A05S | MultiVehicle 验证(模拟) | `test/multi-vehicle` | A04S 后 |
| A06 | Fleet 多机 UI | `feat/fleet-panel` | A05S 后 |
| A07 | 单选/多选逻辑 | `feat/fleet-selection` | A06 后 |
| A08 | SwarmManager Core | `feat/swarm-manager` | A07 后 |
| A08H | Basic Vehicle Health(alive/online/controllable) | `feat/swarm-health` | A08 后 |
| A09 | Group Command(逐机跟踪 + selection snapshot) | `feat/swarm-command` | A08H 后 |
| A10 | Group Mission | `feat/swarm-mission` | A09 后 |
| A11 | Advanced Health / Fault Injection | `feat/swarm-health-adv` | A09 后 |
| A12 | ZLSN2018 Transport Integration(配置优先) | `feat/zlsn2018` | 硬件明确后 |
| A12B | BAYCKRC 916 Radio Profile(可选) | `feat/radio-916` | 硬件明确后 |
| V2 | Leader/Follower 编队 | `feat/formation` | V1 全 PASS 后 |

## 关键顺序调整

```text
A08(SwarmManager Core)
   ↓
A08H(Basic Health:heartbeat alive / online / control eligibility)
   ↓
A09(Group Command)
```

**理由**:发 Group Command 之前至少得知道「哪架飞机当前 alive」,不能等批量命令写完才考虑 Health。A11 再补 Transport/RF/Heartbeat/Command/Offboard 的完整故障分类。

## A03 定位(改名)

```text
A03 = Link Endpoint / Transport Status UI(不是 RF 状态 UI)
```

第一版只显示:

```text
FLRC-1
COM7
Serial
115200
OPEN
RX bytes
TX bytes
```

**不显示 RF Connected / RSSI / LQ**,直到有可靠来源。

## A04S:4-UAV MAVLink 模拟器(非 production code)

放在 `tools/swarm_sim/`,升级 FLRC 项目已有的 `mavlink_stub.py`:

```text
UAV1 sysid=1 ... UAV4 sysid=4
每架模拟:HEARTBEAT / GPS / GLOBAL_POSITION_INT / ATTITUDE /
         BATTERY_STATUS / SYS_STATUS / COMMAND_ACK / PARAM / MISSION
故障注入:UAV2 heartbeat loss / UAV3 COMMAND_ACK timeout /
         UAV4 disconnect / UAV1 low battery
```

## A12 定位(改名)

```text
A12 = ZLSN2018 Transport Integration(不是"新协议开发")
```

原则:**能配置解决就不写代码。**

```text
输出 TCP  → 复用 QGC TCPLink
输出 UDP  → 复用 QGC UDPLink
虚拟 COM  → 复用 SerialLink
```

只有设备确有专有管理协议时才新增适配代码。

## Git 分支规则

```text
swarm-qgc-base-5.0 (INTEGRATION)
  ├── feat/flrc-link
  ├── feat/flrc-link-ui
  ├── feat/swarm-sim
  ├── feat/fleet-panel
  ├── feat/fleet-selection
  ├── feat/swarm-manager
  ├── feat/swarm-health
  ├── feat/swarm-command
  ├── feat/swarm-mission
  ├── feat/swarm-health-adv
  ├── feat/zlsn2018
  └── feat/formation
```

一个 Agent 的交付要求:

```text
只操作自己的 branch
只完成一个功能
必须能编译
必须给 git diff
必须给修改文件列表
必须给测试步骤
必须给风险
```

**绝对禁止 Agent 直接往 `swarm-qgc-base-5.0` 写代码。** 每个 PASS 的 Agent 由集成负责人 merge 回 base,`INTEGRATION_HEAD` 随之更新,下一个 Agent 从新的 head 开始。
