# 事实与未知(Facts and Unknowns)

> 区分 CONFIRMED / MEASURED / INFERRED / UNKNOWN,避免 Agent 把推断当事实。

## CONFIRMED(已确认,来自 A01 源码审计)

- QGC 能从 MAVLink HEARTBEAT 创建 Vehicle(`MultiVehicleManager.cc:144`)。
- QGC 5.0 已有多机地图显示(`FlyViewMap.qml:275`)、多选 UI(`MultiVehicleList.qml`)、批量 Arm/Disarm/Start/Pause(`GuidedActionsController.qml`)。
- `vehicles` 与 `selectedVehicles` 都是 `QmlObjectListModel`;`activeVehicle` 是单机主视角,与 `selectedVehicles` 独立。
- 460800 已在 `SerialConfiguration::supportedBaudRates()`(SerialLink.cc:149)。
- DTR 唯一设置点 `SerialLink.cc:315`,桌面端无 `setRequestToSend` 调用。
- `multiVehicleEnabled` / `enableMultiVehiclePanel` 两个开关默认 true。

## MEASURED(已实测,来自 FLRC 进度摘要)

- 单对 FLRC 通过 MAVLink 双向测试(HEARTBEAT / PARAM / COMMAND / telemetry)。
- 单向 Go-Back-N:89.21 kbps。
- 对称 TDD 双向:~37.23 kbps / direction(≈4.65 KB/s)。
- 无线条件变差时:~380–818 B/s。
- 1 MB byte-perfect 通过。
- 当前 radio UART 波特率:115200。
- B 地面(SLAVE)COM22 ↔ A 天空(MASTER)COM32 双向 MAVLink 全通(PING / PARAM / COMMAND_ACK / AUTOPILOT_VERSION + HEARTBEAT / ATTITUDE / GPS / VFR_HUD)。

### QGC 通信丢失行为(swarm_sim 故障注入实测,A04S/A05S)

- `mute`(完全静默,停止所有消息)→ QGC `VehicleLinkManager::communicationLost` 约 3.5s 后置 true → Vehicle 显示失联。
- `heartbeat off`(只停 HEARTBEAT,姿态/GPS/位置仍在发)→ QGC **不判定失联**。根因:`VehicleLinkManager::mavlinkMessageReceived` 对任何 MAVLink 消息都执行 `heartbeatElapsedTimer.restart()`,所以 `communicationLost` 实际是"任何消息超时 3.5s",而非"HEARTBEAT 超时"。
- `telemetry off`(只停遥测,HEARTBEAT 仍在发)→ QGC **不判定失联**,但 Vehicle 坐标/姿态停止更新(数据冻结)。

> 结论(供 A11 SwarmHealthManager):QGC 原生 `communicationLost` 只能表达 "Transport 完全无消息",无法区分 "HeartbeatLost" 与 "TelemetryLost"。A11 要实现 HeartbeatLost 判定,必须自己监听 HEARTBEAT(如 `MAVLinkProtocol::vehicleHeartbeatInfo`),不能复用 `communicationLost`。

## INFERRED(推断,未经实测)

- 四链路并发可能存在 RF 干扰/吞吐下降(未实测)。
- MAVLink 流量在高码率下可能超过 RF goodput(依据 R16 实测数据推断,但四机并发未实测)。

## UNKNOWN(未知,需后续确认)

- 四路 RF 链路并发干扰 / 吞吐 / 丢包。
- FLRC 时延 / 抖动 / 丢包率的完整分布(95% / 99%)。
- ZLSN2018 最终网络模式(TCP / UDP / 虚拟 COM)。
- 生产 RF 状态报告机制(RSSI / SNR 如何提供给地面站)。
- DTR / RTS 在具体 USB-UART 芯片(如 CH340 / CP2102 / FT232 / CH9102)上的极性。
- PX4 实际需要的 MAVLink 数据率 / 参数下载 / 任务传输流量上限。
