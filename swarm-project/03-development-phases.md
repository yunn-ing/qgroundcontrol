# 开发阶段与团队任务

## 十个阶段(不跳做)

1. **D0**:冻结 QGC 基线,保持 `swarm-qgc-base-5.0` + `8bff9e5`,每个功能单独建 feature branch。
2. **D1**:FLRC 单串口 Link,做到创建 `FLRC-1`、打开串口、Connected/Disconnected、拔插处理。
3. **D2**:修正串口控制线,新增 `Force DTR Low` 配置项,普通 QGC 串口行为不变。
4. **D3**:单架 PX4 打通,HEARTBEAT 后出现 UAV1,验证 GPS/姿态/电量/参数下载。
5. **D4**:两机(FLRC-1→UAV1、FLRC-2→UAV2,不同 MAV_SYS_ID)。
6. **D5**:四机,先 USB-UART 再换 ZLSN2018。
7. **D6**:改 FlyView,增加 Fleet 面板、Vehicle 状态卡、单选/多选 UI。
8. **D7**:新增 SwarmManager,Group Arm/Disarm/Hold/RTL/Land + 每机独立执行状态。
9. **D8**:Group Mission,多机任务分配、统一开始/暂停/终止、每机任务状态、部分失败处理。
10. **D9**:Leader-Follower(V2)。

## 任务拆分表(Agent / 分支)

| 编号 | 任务 | 分支 | 执行时机 |
| --- | --- | --- | --- |
| A01 | QGC 代码基线审计 | `research/qgc-baseline` | 现在 |
| A02 | FLRC Serial Link | `feat/flrc-link` | A01 后 |
| A03 | FLRC Link 状态 UI | `feat/flrc-link-ui` | A02 后 |
| A04 | PX4 单机 MAVLink 验证 | `test/single-px4` | A02 后 |
| A05 | 多 Vehicle 验证 | `test/multi-vehicle` | A04 后 |
| A06 | Fleet 多机 UI | `feat/fleet-panel` | A05 后 |
| A07 | 单选/多选逻辑 | `feat/fleet-selection` | A06 后 |
| A08 | SwarmManager 框架 | `feat/swarm-manager` | A07 后 |
| A09 | 批量 Command | `feat/swarm-command` | A08 后 |
| A10 | Group Mission | `feat/swarm-mission` | A09 后 |
| A11 | 故障/Health Manager | `feat/swarm-health` | A09 后 |
| A12 | ZLSN2018 接入 | `feat/zlsn2018` | 硬件明确后 |
| A13 | Leader/Follower | `feat/formation` | V2 |
| A14 | 系统测试 | `test/swarm-system` | 全程 |

## 执行顺序(串行,非并行)

```text
A01 → A02 → 你测试 → A03 → 你测试 → A04 → 你测试 → ...
```

任何功能没有通过测试,不进入下一阶段。

## Git 分支规则

```text
swarm-qgc-base-5.0
  ├── feat/flrc-link
  ├── feat/flrc-link-ui
  ├── feat/fleet-panel
  ├── feat/fleet-selection
  ├── feat/swarm-manager
  ├── feat/swarm-command
  ├── feat/swarm-mission
  ├── feat/swarm-health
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

**绝对禁止 Agent 直接往 `swarm-qgc-base-5.0` 写代码。**
