# A01 审计结论 — QGC 集群二开代码地图

审计基线:`8bff9e5e3`(HEAD `eddb6f8e3`,源码与基线一致)。

---

## 一、14 个关键问题结论

### A. SerialLink 如何打开 QSerialPort
- `LinkManager::createConnectedLink` → `link->_connect()`(LinkManager.cc:182)
- `SerialLink::_connect()`(SerialLink.cc:437)→ 排队调用 `connectToPort`
- `SerialWorker::setupPort()`(L209)在 worker 线程 `new QSerialPort`(L212)
- `SerialWorker::connectToPort()`(L229):`setPortName` → 检测 bootloader → **`_port->open(QIODevice::ReadWrite)`**(L249)
- `_onPortConnected()`(L311)设置 DTR/baud/dataBits/flowControl/stopBits/parity(L315-320)

### B. DTR / RTS 在哪里设置
- **DTR**:唯一调用点 `SerialLink.cc:315` — `_port->setDataTerminalReady(true)`(在 `_onPortConnected()` 内)
- **RTS**:桌面端**没有任何 `setRequestToSend` 调用**(只存在于 Android 后端)
- 默认 `flowControl = NoFlowControl`(SerialLink.h:95)
- 结论:QGC 连接成功后无条件拉高 DTR,不碰 RTS。D2 要改的就是 L315 这一处。

### C. SerialConfiguration 的 Q_PROPERTY(共 8 个)
`baud` / `dataBits` / `flowControl` / `stopBits` / `parity` / `portName` / `portDisplayName` / `usbDirect`
(另继承 LinkConfiguration 的 `name/link/linkType/dynamic/autoConnect/settingsURL/settingsTitle/highLatency`)

### D. 460800 波特率
**已支持**,`SerialConfiguration::supportedBaudRates()`(SerialLink.cc:110-172),460800 在 **L149**,全平台无条件支持。500000 / 921600 也同样无条件支持。

### E. MAVLink 数据从 Link 进入 Vehicle 的完整路径
```
SerialWorker::_onPortReadyRead → dataReceived
  → SerialLink::_onDataReceived → bytesReceived
  → MAVLinkProtocol::receiveBytes (mavlink_parse_char → _logData → _updateStatus)
  → emit messageReceived(link, message)
  → Vehicle::_mavlinkMessageReceived (按 sysid 过滤 → 分发到各子系统 → handleMessage switch)
```

### F. HEARTBEAT 在哪里创建 Vehicle
- `MultiVehicleManager::_vehicleHeartbeatInfo()`(MultiVehicleManager.cc:92-174)
- **L144**:`new Vehicle(link, vehicleId, componentId, ...)`
- 门控:只认 `MAV_COMP_ID_AUTOPILOT1`(L94)、排除 GCS/ONBOARD/GIMBAL/ADSB(L114-123)、受 `multiVehicleEnabled()` 门控(默认 true)、**`getVehicleById` 去重**(L129)
- 创建后 append(L149)、发 GCS 心跳(L152)、首台设 activeVehicle(L158-162)

### G. vehicles 类型
`QmlObjectListModel*`(存 `Vehicle*`),Q_PROPERTY 在 MultiVehicleManager.h:35。

### H. selectedVehicles 类型
同样 `QmlObjectListModel*`(存选中的 `Vehicle*`),MultiVehicleManager.h:36。

### I. activeVehicle 与 selectedVehicles 的关系
**相互独立,非包含关系**:
- `activeVehicle`:单个 `Vehicle*`,语义是"UI 主视角当前飞机",由 `setActiveVehicle()` 设置。
- `selectedVehicles`:多选集合,由 `selectVehicle()/deselectVehicle()/deselectAllVehicles()` 维护。
- **批量动作(MV Arm/Disarm/Start/Pause)遍历的是 `selectedVehicles`,不是 `activeVehicle`。**
- 二者不会自动同步;选了几架不会自动改 activeVehicle。

### J. FlyView 地图是否已显示多 Vehicle
**是**。FlyViewMap.qml L275-284 `MapItemView { model: multiVehicleManager.vehicles; delegate: VehicleMapItem }`,另有 ProximityRadarMapView(L286)与 PlanMapItems(L311)。

### K. 是否已有多选 Vehicle UI
**是,已完整**:
- `MultiVehicleList.qml`:toggle 选中(L81)、selectAll/deselectAll(L89/L100)、选中高亮(L133)
- `FlyViewTopRightPanel.qml`:Select All/Deselect All(L146-157)、Arm/Disarm/Start/Pause(L170-204)
- `MultiVehicleSelector.qml`:切换 activeVehicle
- 开关 `enableMultiVehiclePanel` 默认 true

### L. 是否已有多机 Arm/Disarm/Start/Pause
**是,已完整实现**。`GuidedActionsController.qml` 的 `actionMVArm(31)/actionMVDisarm(32)/actionMVStartMission(19)/actionMVPause(18)`,在 `executeAction()` 里遍历 `selectedVehicles` 批量执行。

### M. 新增 SwarmManager 的推荐接入方式(6 步)
1. `src/Swarm/SwarmManager.{h,cc}`,`class SwarmManager : public QObject`,`Q_APPLICATION_STATIC` + `static instance()`
2. `init()` 订阅 `MultiVehicleManager` 的 `vehicleAdded/vehicleRemoved/activeVehicleChanged`,读 `vehicles()/selectedVehicles()/activeVehicle()`
3. `registerQmlTypes()` 用 `qmlRegisterUncreatableType<SwarmManager>("QGroundControl",1,0,"SwarmManager","Reference only")`
4. `QGroundControlQmlGlobal.h` 加 `Q_PROPERTY(SwarmManager* swarmManager READ swarmManager CONSTANT)` + getter
5. `QGCApplication.cc` 的 `init()` 里并列 `SwarmManager::instance()->init()`
6. SwarmManager 作为 `Q_APPLICATION_STATIC` 单例,**不要 parent 到任何单个 Vehicle**

### N. 绝对不能为了集群功能大改的文件
1. `MAVLinkProtocol.*` — 协议解析/转发/日志汇聚点
2. `LinkInterface.*` — 抽象基类,改签名波及所有链路
3. `LinkManager.*` — mavlink channel 位图分配核心
4. `SerialLink.*` — 串口 worker/线程模型(仅允许 DTR/RTS/波特率定点改动)
5. `Vehicle.*` — 单机状态机 + 命令队列,集群应在外部循环调用
6. MAVLink 生成头文件 — 禁止手改
7. `MultiVehicleManager.*` — 已具备多机能力,应"读+订阅"而非重写
8. `QGCApplication.cc` 初始化主干 — 只允许加一行 init
9. `GuidedActionsController.qml` 主 switch — 新增走 custom action 扩展点(L210)

---

## 二、QGC 集群二开代码地图

### 可直接复用(无需改动)
| 能力 | 位置 |
|---|---|
| 多条独立串口链路(4× FLRC) | `LinkManager::createConnectedLink` / `SerialLink` |
| 460800 波特率 | `SerialConfiguration::supportedBaudRates`(SerialLink.cc:149) |
| 多 Vehicle 自动创建 | `MultiVehicleManager::_vehicleHeartbeatInfo`(L92) |
| 多 Vehicle 地图显示 | `FlyViewMap.qml` L275-327 |
| 多选 UI | `MultiVehicleList.qml` + `FlyViewTopRightPanel.qml` |
| 批量 Arm/Disarm/Start/Pause | `GuidedActionsController.qml` actionMV* |
| 单机命令 API | `Vehicle` 的 Q_INVOKABLE(`armed`/`startMission`/`pauseVehicle`/`forceArm`/`sendMavCommand`) |
| 切换主视角 | `MultiVehicleSelector.qml` |
| Link→Vehicle 数据通路 | 问题 E 完整链路 |

### 需要新增
1. **SwarmManager**(核心新增):集群状态机 / 同步起飞 / 队形 / 任务编排
2. **集群专用 QML 面板**:经 `FlyViewCustomLayer` 注入,不改 FlyView 主体
3. **(可选)编队可视化**:FlyViewMap 之上新增独立 MapItemView

### 需要小改(仅当硬件/需求强制)
1. `SerialLink.cc:315` 附近:DTR/RTS 控制(这就是 A02/D2)
2. `QGroundControlQmlGlobal.h` + `QGCApplication.cc`:各加一行暴露 SwarmManager
3. (可选)`SerialConfiguration`:新增 rts/dtr 配置项

---

## 三、关键风险提示(落地必看)

1. **4 架 PX4 必须设置互不相同的 MAVLink sysid**,否则 `MultiVehicleManager.cc:129` 会按 `getVehicleById` 去重,只生成 1 个 Vehicle。
2. **自动串口连接默认波特率是 57600(SiK)/115200(Pixhawk)**,见 `LinkManager.cc:912`;FLRC 用 460800 需显式 `setBaud` 或关 autoconnect 走手动配置。
3. 多机能力受两个开关控制:`multiVehicleEnabled`(默认 true)与 `enableMultiVehiclePanel`(默认 true);定制固件若重写为 false 会整体关闭多机。
4. 批量动作只作用于 `selectedVehicles`,与 `activeVehicle` 无关;UI 需让用户明确"选中了哪些飞机"。
