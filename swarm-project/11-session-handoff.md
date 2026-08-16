# 会话摘要(无损恢复 / 维持框架)

> 用途:让 LLM 在上下文丢失后恢复对话、维持原有开发框架。记录本会话全部关键决策、进度、bug、git 状态。

---

## 1. 项目目标

- **QGC 集群地面站**:在 QGC 上开发 4 架 PX4 无人机集群地面站,4 条独立 FLRC 数传链路承载集群数据(原装 ELRS RC 遥控链路独立、人工遥控优先)。实现:多机发现、Fly 页多机显示、单选/多选、单机控制(Arm/Takeoff/Hold/Mission/RTL/Land)、集群控制(Group Arm/Takeoff/Hold/Mission/RTL/Land)、故障管理(Link/Vehicle/Heartbeat/Command 分类,单机故障不阻塞其他机)、日志。V2 再做 Leader/Follower 编队。
- **固件(数传)**:自研 BAYCKRC 2.4G 半双工点对点透明 UART 数传(ESP8285 + SX1281 FLRC + 对称 TDD + Go-Back-N ARQ),对接 MAVLink/QGC;目标双向 goodput ≥2500 B/s(实测 ~37 kbps/direction)。

## 2. 项目双轨

两个仓库:

```text
QGC 地面站    C:\code\desktop_develop\qgroundcontrol   分支 swarm-qgc-base-5.0
固件(数传)   C:\github\ExpressLRS                       (FLRC 数传,基于 ExpressLRS)
```

硬件部署(已确认):

```text
地面端 B 板(SLAVE)  COM22 → QGC
天空端 A 板(MASTER) COM32 → PX4 / stub
```

## 3. 关键工程决策(已冻结,不可推翻)

1. **不重写 MAVLink 路由器 / Vehicle 管理器**,直接在 QGC 已有 `LinkManager → MAVLinkProtocol → MultiVehicleManager → Vehicle` 上开发。
2. **双基线**:`UPSTREAM_BASE = 8bff9e5e31ddf6fd8604a2266acd49cb39e638e2`(永久,审计参考);`INTEGRATION_BRANCH = swarm-qgc-base-5.0`;每个 Agent 用 `WORKING_BASE = 当前 INTEGRATION_HEAD`。
3. **双轨开发**:软件轨(模拟器驱动)/ 硬件轨(真实 FLRC),最后 System Integration 合并。
4. **状态模型四类不可混**:Transport / RF / Vehicle / Command。
5. **D-017:FLRC 降级为 Radio Backend**:业务层只认 `RADIO-n / DataLink-n`,后端(2.4G FLRC / 915M / ZLSN2018)是配置;禁止业务层频段判断。
6. **波特率**:当前 115200,未来 460800;禁止硬编码。
7. **SwarmManager V1 范围**:Selection / Groups / Command orchestration / Mission orchestration / Per-vehicle execution state / Health aggregation;**不含 Leader/Follower**(V2)。
8. **Group Command 用 selection snapshot + 复用 Vehicle 现有 command API**,不重建 MAVLink command engine。
9. **Health 拆两阶段**:A08H(基础 alive/online/controllable)→ A11(完整 Transport/RF/Heartbeat/Command/Offboard)。
10. **A12 ZLSN2018 配置优先**:TCP→TCPLink / UDP→UDPLink / 虚拟COM→SerialLink,能配置不写代码。
11. **不硬编码 `RADIO-n = SysID n`**:SysID 来自 observed HEARTBEAT,EXPECTED/OBSERVED 不一致时显示 MISMATCH。
12. **SR-001 RC Manual Override**:人工遥控优先(可测试)。
13. **V1 加第 9 项需求:MAVLink 带宽管理**(FLRC 实测 goodput 有限:双向 ~37 kbps/direction,遮挡 <1KB/s)。

文档在 `swarm-project/`(00-README / 01-requirements / 02-architecture / 03-development-phases / 04-acceptance / 05-risks / 06-environment / 07-facts / 08-decisions / 09-current-state / 10-handoff-template)。

## 4. 任务进度

| 编号 | 任务 | 状态 |
| --- | --- | --- |
| A01 | QGC 基线审计 | ✅ 完成(结果在 `agents/A01-baseline-audit-RESULT.md`) |
| A02 | Generic Radio Serial Link(Force DTR Low) | ✅ 合入 base;T02 硬件验收待做(硬件已就绪 COM22/115200) |
| A03 | Radio Link Status UI | ✅ 状态显示 PASS(4 条 RADIO-n 独立显示 CONNECTED/OFFLINE);多链路 Connect/Disconnect 控制 NOT IMPLEMENTED(连接管理用 QGC Comm Links,见下方 KNOWN UX ISSUE) |
| A04S | 4-UAV MAVLink 模拟器 | ✅ 重构:4 独立 UDP(14650-14653)+ console 故障注入 + 单实例防护 + 固定 heading;故障注入实测有效 |
| A05S | MultiVehicle 验证(模拟) | ✅ PASS(4 Vehicle + 故障注入实测,见 07-facts MEASURED) |
| A06 | Fleet 多机 UI | ✅ 重写为极简卡片(active/selected 分离),验收通过 |
| A07 | 单选/多选逻辑 | ✅ active≠selected 分离验证通过,冻结 |
| A08 | SwarmManager Core | ✅ PASS(feat/swarm-manager-v2 @ 8d578f7ff):vehicleCount/selectedCount/allSelected/selectedSysIds + fleetChanged/selectionChanged,不发命令、无第二套 selection;验收含 mute 掉线(vehicleCount 保持 4,健康判断留 A11) |
| A08H | Basic Health | 🔶 代码已写(SwarmHealthManager),但 Fleet 极简版移除了 Health 列,后续接回 |
| A09 | Group Command | ✅ PASS(feat/swarm-command):ARM/DISARM/RTL/LAND/HOLD 五动作群组命令,immutable selection snapshot + 逐机 ACK(SUCCESS/REJECTED/TIMEOUT),单机失败不阻塞其余 |
| A10-A12, V2 | 后续 | 待启动 |

**KNOWN UX ISSUE(A03.1)**:Link Status 页面点一条 Connect 后整页进入加载态、无法继续操作其他链路。当前定界:A03 只做状态显示,多链路 Connect/Disconnect 由 QGC 原生 Comm Links 承担。后续产品化再做 `A03.1 Multi-Link Connection Controls`(每行独立 Idle/Connecting/Connected/Error + Connect/Disconnect 按钮),不阻塞 A08。

**A01 审计核心结论**:QGC 5.0 已原生具备多机地图显示 / 多选 UI / 批量 Arm/Disarm/Start/Pause / 460800 / 多 Vehicle 自动创建;`vehicles`/`selectedVehicles` 都是 `QmlObjectListModel`,`activeVehicle`(单机主视角)与 `selectedVehicles`(多选执行集)独立。

## 5. Git 分支与关键 commit

### base(swarm-qgc-base-5.0)提交历史(从远端基线起)

```text
8bff9e5    origin 基线
c4695eb31  构建配置(Gitee 镜像)
eddb6f8e3  swarm-project 文档
9b920cbf3  风险 + A01 审计结论
b209ec168  A02 文档精化
1c1ca9b8e  文档同步(115200 + 双轨)
5fd4944ea  merge A04S
c3c0109b2  merge A03
e07e01592  文档(Radio 抽象)
42462be25  文档(当前状态)
af8a90a22  merge A02
d68f2d881  文档(硬件部署)
ef0b90e96  merge A06
367aa1a96  merge A07
76cc5b768  merge A08
ccaf1d267  A07 fix(绑定改内联)
65db99521  A07 简化(去 active-click)
4492cf098  A07 视觉勾选框
3c2afa109  A07 MouseArea 移到顶层
bc1999631  A07 直接强类型绑定
8690e98a8  A08 移除 armedChanged 连接(修段错误)
b3921a743  A07 全限定直接绑定
b1860e957  A07 重写(TapHandler + 显式状态)
5f68c01f4  A07 恢复 QGCCheckBox(当前 HEAD)
```

### feature 分支(已合入 base)

```text
feat/flrc-link       @ e653129fc   (A02 Force DTR Low)
feat/flrc-link-ui    @ c1e25c768   (A03 Link Status)
feat/swarm-sim       @ 4898bc9cb   (A04S 模拟器)
feat/fleet-panel     @ 8a31c0887   (A06 Fleet UI)
feat/fleet-selection @ 64cf4ef42   (A07 选择)
feat/swarm-manager   @ f4ebd8fd0   (A08 SwarmManager)
```

## 6. QGC 侧已完成的关键实现

- **A02 Force DTR Low**:`SerialConfiguration` 加 `forceDtrLow` Q_PROPERTY(默认 false),`SerialLink.cc:315` 改 `setDataTerminalReady(!forceDtrLow())`,UI 在 `SerialSettings.qml` 的 Advanced Settings。
- **A03 LinkStatusModel**:`src/Swarm/LinkStatusModel.{h,cc}` + `LinkStatusSettings.qml`,轮询 LinkManager 显示 Transport 状态(RX/TX 字节)。
- **A04S 模拟器**:`tools/swarm_sim/`(swarm_sim.py + selftest.py + README),4 机 sysid 1-4,UDP 14550,支持故障注入。
- **A06 FleetPanel**:`src/Swarm/qml/FleetPanel.qml` + `FleetVehicleItem.qml`,挂载在 `FlyViewWidgetLayer.qml`(z = zOrderWidgets)。
- **A08 SwarmManager**:`src/Swarm/SwarmManager.{h,cc}`,Q_APPLICATION_STATIC 单例,`selectAll/clearSelection/armSelected/disarmSelected/pauseSelected/rtlSelected/landSelected`,ExecState 枚举 + 逐机 QHash + ACK 超时定时器(2s),暴露为 `QGroundControl.swarmManager`。

## 7. 关键 bug 与修复(重要!)

### 7.1 段错误(exit 139)—— 已修复并验证

- **根因**:`SwarmManager::_vehicleAdded` 里对每个 `Vehicle` 的 `armedChanged` 信号做 lambda 连接导致段错误(模拟器车辆触发)。
- **定位**:隔离测试(A08 禁用 init → 150s 不崩;恢复 armedChanged 连接 → 崩)。
- **修复**:移除该 armedChanged 连接,arm/disarm 状态改由 `_ackTimeout` 定时器跟踪。**已知遗留**:arm/disarm 成功确认(armedChanged)留到 A09 用 slot 方式重做,当前会走 AckTimeout 而非 Success。
- **验证**:150s 无崩溃。

### 7.2 复选框/行选中同步 —— 反复返工中(当前状态见 §8)

演进:
1. A06 原版:`QGCCheckBox { checked: panel.vehicleSelected(id); onClicked: toggleSelect }` —— 用户反馈"复选框可以选中"(打钩能用),但 `checked` 绑定(函数调用)不跟踪,蓝框不刷新。
2. 我多次改:内联绑定 → 视觉 Rectangle(去掉 QGCCheckBox)→ TapHandler → 显式 `_selected` + Connections。
3. 用户反馈"打不了钩"(因为我把 QGCCheckBox 换成了纯视觉方块,没了可点击控件)。
4. **当前(5f68c01f4)恢复 QGCCheckBox**,用 `_selected` + `refreshSelected()` + `Connections(onCountChanged)` 同步 checkbox.checked 和行的蓝色边框。

### 7.3 层覆盖假设(未解决)

用户假设"层与层之间覆盖"导致点击点不到 Fleet 面板行。FleetPanel 挂载 `z: QGroundControl.zOrderWidgets`;FlyViewWidgetLayer 里 GuidedActionConfirm/VirtualJoystick/VehicleWarnings 用 `zOrderTopMost`(更高)。**若恢复 QGCCheckBox 后仍打不了钩,需查 z 层级覆盖。**

## 8. 固件侧(ExpressLRS @ C:\github\ExpressLRS)已完成

### 8.1 PHY 解耦(RadioPhy 抽象)

- 审计结论:6 个纯软件模块(frame_codec/arq/byte_fifo/command_shell/radio_stats/radio_config)无硬件依赖;SX1280 只被 `main.cpp` + `board/bayckrc_target.h` 触碰。
- 新增 `src/src/custom_radio/phy/radio_phy.h`(RadioPhy 接口:init/setTxDoneCb/setRxDoneCb/tx/startRx/getLastRssi/getRxBuffer)+ `phy/phy_sx1281_flrc.h/.cpp`(SX1281 FLRC 后端)。
- `main.cpp` 改用 `gPhy` 指针调用接口(-27 行)。
- **4 角色(TX/RX/MASTER/SLAVE)全部编译通过**(RAM 39.7% / Flash 27.3%)。
- 换 915M = 新建 `phy_sx1276_gfsk.cpp` + 改 `gPhy` 一行 + 加 900 board(fork 里已有 SX127xDriver)。

### 8.2 2.4G 完整验证通过

- 烧录重构固件:MASTER→COM32、SLAVE→COM22(hash 校验)。
- **byte-perfect:10000 字节 0 错误,100%,88.49 kbps**(与重构前 89.21 kbps 一致)。
- MAVLink 端到端:stub(COM32)→ A 板 → 无线 → B 板 → QGC,看到 sysid=1 载具,roll/pitch 微动(±2°/±1°),位置/地速/高度常量(悬停仿真预期)。

### 8.3 固件改动未提交

```text
M  src/src/custom_radio/main.cpp        (改用 gPhy)
A  src/src/custom_radio/phy/            (radio_phy.h + phy_sx1281_flrc.h/.cpp)
A  tools/mavlink_stub/README.md         (stub 操作文档)
M  docs/09-进度摘要.md                   (PHY 解耦 + 端到端验证记录)
?? 操作指南.md                           (用户自己的文件)
```

### 8.4 915M 讨论结论

- 915M 贝壳是 SX1276(无 FLRC),2.4G 是 SX1281(FLRC);换频段需重写 PHY(FLRC→GFSK)+ board + 时序重标定,上层 Frame/ARQ/FIFO/TDD/UART 全部复用。
- 决策:先以 2.4G 打样做好解耦,后续只换 board/PHY backend。

## 9. 当前待办 / 下一步

1. **【阻塞中】用户验证**:恢复 QGCCheckBox 后,用户测试 Fleet 面板能否打钩(变蓝 + 勾选框同步)。若仍不行 → 查 z 层级覆盖(FleetPanel 的 z-order)。
2. **A08H Basic Vehicle Health**(heartbeat alive / online / controllable)。
3. **A09 Group Command**(selection snapshot + 逐机 ACK/timeout,重做 armedChanged 成功确认)。
4. **A02 T02 硬件验收**(COM22/115200/Force DTR Low,6/6 PASS)。

## 10. 环境关键信息

- Windows 11 x64 / Git Bash;Qt 6.8.3(msvc2022_64);MSVC `C:\Program Files\Microsoft Visual Studio\18\Community\...\vcvars64.bat`;CMake 3.30.5;Ninja 1.12.1;Python 3.13.7;PlatformIO 6.1.19。
- QGC 构建:`build_build.bat` / `build_configure.bat`(或 `MSYS_NO_PATHCONV=1 cmd /c 'call "...vcvars64.bat" >nul 2>&1 & cmake --build .../build --config Debug'`)。
- 依赖走 Gitee 镜像(`gitee.com/yunying-xinyi/*`)。
- 乱码 untracked 文件 `e -File -Include *.cmake,CMakeLists.txt`(误操作产生,用户要求保留,勿提交)。
- 模拟器:`python tools/swarm_sim/swarm_sim.py --target 127.0.0.1:14550 --no-keys`。
- stub:`python -u tools/mavlink_stub/mavlink_stub.py --port COM32 --baud 115200`(在 ExpressLRS 仓库)。

## 11. 用户偏好(重要)

- **自主推进,少问**:用户明确要求"自己测试、只汇报最终结果""有疑惑再来告诉我,没有疑惑就一直进行""一个一个的做"(串行)。
- **强调解耦**:反复强调"一定要做好解耦""后续只是更改板子的问题"。
- **对交互理解直接**:用户把"点行变绿(active)"当成困惑,倾向"点行/勾选框都=选中"的简单心智。
- **测试由用户做最终 GUI 验收**(我起进程、编代码,画面由用户确认)。
