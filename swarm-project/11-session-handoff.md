# 会话摘要(无损恢复 / 维持框架)

> 用途:LLM 上下文丢失后恢复对话。记录项目目标、进度、决策、bug、git 状态。
> 配套机器可读进度:见同目录 `progress.json`。

---

## 1. 项目目标

- **QGC 集群地面站**:在 QGC 上做 4 架 PX4 无人机集群地面站,4 条独立 FLRC 数传链路承载集群数据(原装 ELRS RC 遥控链路独立、人工遥控优先)。
- **V1 范围**:多机发现 / Fly 页多机显示 / 单选多选 / 单机控制(Arm/Takeoff/Hold/Mission/RTL/Land)/ 集群控制 / 故障管理(Link/Vehicle/Heartbeat/Command 分类,单机故障不阻塞)/ 日志 / MAVLink 带宽管理。
- **V2**:Leader/Follower 编队。
- **固件(数传)**:自研 BAYCKRC 2.4G 半双工点对点透明 UART 数传(ESP8285 + SX1281 FLRC + 对称 TDD + Go-Back-N ARQ)。

## 2. 目录结构

```text
QGC 地面站    C:\code\desktop_develop\qgroundcontrol   分支 swarm-qgc-base-5.0
固件(数传)   C:\github\ExpressLRS
swarm-project/  00-README ~ 11-session-handoff.md + progress.json + agents/
src/Swarm/      Swarm 业务代码(C++ + qml)
tools/swarm_sim/ 4-UAV MAVLink 模拟器(非生产测试工具)
```

## 3. 完成的功能(任务进度)

| 编号 | 任务 | 状态 |
| --- | --- | --- |
| A01 | QGC 基线审计 | ✅ 完成(`agents/A01-baseline-audit-RESULT.md`) |
| A02 | Generic Radio Serial Link(Force DTR Low) | ✅ 合入 base;T02 硬件验收待做 |
| A03 | Radio Link Status UI | ✅ 状态显示 PASS(RadioLinkStatusAdapter/RADIO-n);多链路 Connect 控制 NOT IMPLEMENTED(用 QGC Comm Links) |
| A04S | 4-UAV MAVLink 模拟器 | ✅ 4 独立 UDP(14650-14653)+ console 故障注入 + 单实例防护 + 固定 heading + 方阵 |
| A05S | MultiVehicle 验证(模拟) | ✅ PASS(4 Vehicle + 故障注入实测) |
| A06 | Fleet 多机 UI | ✅ 极简卡片(active/selected 分离) |
| A07 | 单选/多选逻辑 | ✅ activeVehicle ≠ selectedVehicles,冻结 |
| A08 | SwarmManager Core | ✅ 框架(vehicleCount/selectedCount/allSelected/selectedSysIds + fleetChanged/selectionChanged),PASS |
| A08H | Basic Health | 🔶 SwarmHealthManager 代码已写,但 Fleet 极简版移除了 Health 列,待接回 |
| A09S | COMMAND/ACK 模拟器 | ✅ accept/deny/timeout + mute 优先 + target 过滤,selftest 11/11 |
| A09 | Group Command | ⏳ 下一步(未开始) |
| A10-A12, V2 | 后续 | 待启动 |

## 4. 正在开发的功能

- **A09:Group Command Dispatcher**(下一步):selection snapshot + 逐机 ACK 跟踪 → `UAV1 SUCCESS / UAV2 REJECTED / UAV3 TIMEOUT`。

## 5. 关键技术(决策 + 实测事实)

### 已冻结决策
1. 不重写 MAVLink 路由器 / Vehicle 管理器,直接在 QGC 原生 `LinkManager → MAVLinkProtocol → MultiVehicleManager → Vehicle` 上开发。
2. 新代码集中 `src/Swarm/`,不污染 QGC 原代码。
3. 双基线:`UPSTREAM_BASE = 8bff9e5e`(审计参考);`INTEGRATION_BRANCH = swarm-qgc-base-5.0`。
4. 状态四类不混:Transport / RF / Vehicle / Command。
5. FLRC 降级为 Radio Backend:业务层只认 `RADIO-n / DataLink-n`,禁止频段判断。
6. 波特率是 SerialConfiguration 配置,禁止硬编码(当前 115200,未来 460800)。
7. **SwarmManager 不维护第二套 selectedVehicles**,真值始终是 `MultiVehicleManager.selectedVehicles`。
8. Group Command 用 selection snapshot + 复用 Vehicle command API,不重建 MAVLink command engine。
9. Health 拆两阶段:A08H(基础 alive/online/controllable)→ A11(完整 Transport/RF/Heartbeat/Command/Offboard)。
10. 不硬编码 `RADIO-n = SysID n`,SysID 来自 observed HEARTBEAT。
11. SR-001 RC Manual Override:人工遥控优先。

### 实测事实(MEASURED FACTS,供 A11)
- M01 `mute`(全静默)→ QGC `communicationLost` 约 3.5s 后触发失联。
- M02 `heartbeat off`(只停 HEARTBEAT)→ QGC **不判定失联**(任何消息都重启 `heartbeatElapsedTimer`)。
- M03 `telemetry off`(只停遥测)→ QGC **不判定失联**,但坐标/姿态冻结。
- M04 activeVehicle 与 selectedVehicles 独立。
- M05 4 个唯一 SYSID 1/2/3/4 创建 4 个 Vehicle。
- **核心结论**:QGC 原生 `communicationLost` = "任何消息超时 3.5s",不是 "HEARTBEAT 超时";A11 要区分 HeartbeatLost / TelemetryLost 必须自己监听 HEARTBEAT(`MAVLinkProtocol::vehicleHeartbeatInfo`),不能复用 communicationLost。

### QML 关键坑
- `QmlObjectListModel::clear()`(deselectAllVehicles)发 **modelReset 不发 countChanged**;所有依赖 countChanged 的绑定都要同时监听 modelReset。
- Qt 6 delegate required-property 语义:model role 名(这里是 `object`)与 required property 名(如 `vehicle`)不匹配时不会自动注入,必须在 delegate 里显式 `required property var object` 再 `vehicle: object`。
- 逐机命令跟踪用 `Vehicle::mavCommandResult(vehicleId, component, command, ackResult, failureCode)`;ackResult==MAV_RESULT_ACCEPTED 成功,failureCode==NoResponseToCommand 超时。**不用 armedChanged**(A08 段错误根源)。

### pymavlink / UDP 坑(A09S)
- `udpout:` 创建**未绑定** socket,`recvfrom` 报 `WinError 10022`;解决 = udpout 后 `self.connection.port.bind(("0.0.0.0", qgc_port+1000))`。
- Windows UDP 收到 ICMP port-unreachable 时 `recvfrom` 抛 `WSAECONNRESET(10054)`,需 try/except 吞掉。
- 双向拓扑:`QGC 监听 14650-14653`;`simulator bind 15650-15653` 并 sendto 14650-14653;GCS 需先收到 HEARTBEAT 记录源地址才能 reply。

## 6. 重要文件说明

```text
src/Swarm/SwarmManager.h/.cc              A08 框架(selection/fleet 表面)
src/Swarm/Health/SwarmHealthManager.h/.cc  A08H(已写,未接 UI)
src/Swarm/Link/RadioLinkStatusAdapter.h/.cc A03 只读 Link 状态 Adapter
src/Swarm/qml/FleetPanel.qml               A06/A07(复用 selectedVehicles + selectionEpoch)
src/Swarm/qml/FleetVehicleItem.qml          A06/A07 极简卡片(笨组件)
src/Swarm/qml/RadioLinkStatusPanel.qml/.qml A03 RADIO-n 状态面板
tools/swarm_sim/swarm_sim.py               A04S+A09S(4 UDP + console + COMMAND/ACK)
tools/swarm_sim/selftest.py                11 项自测
src/Comms/SerialLink.h                     A02 forceDtrLow(在 SerialConfiguration)
src/FlightDisplay/FlyViewTopRightPanel.qml 已隐藏(_showStockMultiVehiclePanel=false)
```

## 7. 已知问题

1. **A03 多链路 Connect/Disconnect NOT IMPLEMENTED**:Link Status 页面点一条 Connect 整页进加载态;当前用 QGC Comm Links 连接,记为 A03.1(不阻塞)。
2. **A08H Health UI 未接**:Fleet 极简版移除了 Health 列,SwarmHealthManager 代码保留待接回。
3. **分支基线偏差**:A09S 基于 `feat/swarm-sim-v2`(新版 4-UDP swarm_sim),不是 A08 的 `2f7821d17`(因为 A09S 需新版 SimUav+console)。
4. **MSVC 工具集**:机器装了 14.44 + 14.51 两套,`build_build.bat`/`build_configure.bat` 已加 `-vcvars_ver=14.44` 固定,否则 STL/编译器版本不匹配编译失败。

## 8. 下一步

1. 确认 A09S 基线(是否要改回基于 A08 2f7821d17)。
2. **A09:Group Command Dispatcher**(分支 `feat/swarm-command`,BASELINE = A08 `2f7821d17`):
   - `src/Swarm/Command/SwarmCommandDispatcher.h/.cc` + `SwarmCommandTransaction.h/.cc`
   - `src/Swarm/qml/SwarmActionPanel.qml` + `SwarmCommandResultPanel.qml`
   - 复用 `Vehicle::mavCommandResult` 逐机判定;selection snapshot。
3. A08H 之后接回 Health 列;A11 完整 Health。

## 9. 不能改动 / 注意的约束

- **禁止直接写 `swarm-qgc-base-5.0`**;每个任务独立 feature branch,验收后由集成负责人决定 merge。
- **禁止修改**:`MultiVehicleManager` / `Vehicle` / `MAVLinkProtocol` / `LinkManager` / `SerialLink`(除 A02 已冻结的 forceDtrLow)。
- SwarmManager 不维护第二套 selection;不实现 Arm/Takeoff/RTL/Land/Mission/ACK/HealthManager(A08 框架阶段)。
- activeVehicle ≠ selectedVehicles(已冻结,勿改交互)。
- A09S 只改 `tools/swarm_sim/`,不碰 `src/`。
- 波特率不硬编码;不硬编码 RADIO-n=SysID n。
- 未跟踪文件勿提交:`.claude/`、`e -File -Include *.cmake,CMakeLists.txt`(误操作文件)、`__pycache__/`。

## 10. Git 分支与关键 commit

```text
swarm-qgc-base-5.0        HEAD 5f68c01f4(基线)
feat/swarm-sim-v2         e811a8432(A04S 完整版)
feat/radio-link-status    f58d531d8(A03 + A08H + 稳定点)
feat/swarm-manager-v2     2f7821d17(A08 框架 PASS)= A09 的 BASELINE
test/swarm-command-sim    d3301405d(A09S,基于 feat/swarm-sim-v2)
```

- A09S commit:`ddee02191`(核心)+ `d3301405d`(mute 优先修复)。

## 11. 环境关键信息

- Windows 11 x64 / Git Bash;Qt 6.8.3(msvc2022_64);MSVC `C:\Program Files\Microsoft Visual Studio\18\Community\...\vcvars64.bat`(工具集 14.44);CMake 3.30.5;Ninja;Python 3.13.7 + pymavlink。
- 构建:`build_configure.bat`(CMake 变时)/ `build_build.bat`(增量)。
- 模拟器(新版,console):`python tools/swarm_sim/swarm_sim.py`(UAV1-4 → 14650-14653,`ack <id> accept|deny|timeout` 等命令)。
- QGC 启动:`PATH="C:\Qt\6.8.3\msvc2022_64\bin;$env:PATH" .\build\Debug\QGroundControl.exe`(PowerShell)。
