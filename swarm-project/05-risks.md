# 风险清单

> 来源:A01 代码基线审计 + 项目方案。每个风险标注严重度、影响、缓解措施、责任阶段。
> 严重度:高 / 中 / 低。

---

## 一、代码层风险(A01 审计确认)

### R1. sysid 相同导致飞机被去重 — 高
- **描述**:`MultiVehicleManager::_vehicleHeartbeatInfo()` 里 `getVehicleById(vehicleId)` 去重(`MultiVehicleManager.cc:129`)。若两架 PX4 的 `MAV_SYS_ID` 相同,只会生成 1 个 Vehicle。
- **影响**:集群直接少飞机,且无显式报错。
- **缓解**:4 架 PX4 必须设置互不相同的 `MAV_SYS_ID`(1/2/3/4)。在 D3–D5 阶段作为硬性验收项。
- **责任阶段**:D3(单机)/ D4(两机)/ D5(四机)。

### R2. 自动串口连接默认波特率不是 460800 — 高
- **描述**:`LinkManager.cc:912` 自动连接默认 57600(SiK)/ 115200(Pixhawk)。FLRC 用 460800 若走 autoconnect 会连不上。
- **影响**:链路静默失败,难以排查。
- **缓解**:FLRC 链路显式 `setBaud(460800)`,或关闭 autoconnect 走手动配置。A02 测试用例 T02 覆盖。
- **责任阶段**:D1/D2。

### R3. 多机能力被开关整体关闭 — 中
- **描述**:`multiVehicleEnabled`(默认 true)与 `enableMultiVehiclePanel`(默认 true)两个开关控制多机。定制固件若重写为 false,多机整体失效。
- **影响**:多机/多选/批量动作全部消失。
- **缓解**:基线审计确认本仓库用默认值;后续若换固件/配置,先在 App Settings 里核对这两个开关。
- **责任阶段**:全程。

### R4. selectedVehicles 与 activeVehicle 语义混淆 — 中
- **描述**:`activeVehicle` 是单机主视角,`selectedVehicles` 是多选集合,二者独立、不会自动同步。批量动作只作用于 `selectedVehicles`。
- **影响**:UI 上用户以为在控制"当前飞机",实际命令发给了"选中集",导致误操作(尤其多人/多机场景)。
- **缓解**:集群 UI 必须让用户明确看清"选中了哪些飞机";SwarmManager 内部统一用 `selectedVehicles` 作为集群执行集,不混用 `activeVehicle`。
- **责任阶段**:D6/D7。

### R5. DTR 被无条件拉高 — 中(A02 处理)
- **描述**:`SerialLink.cc:315` 连接成功后无条件 `setDataTerminalReady(true)`,桌面端**从不调用 RTS**。
- **影响**:FLRC 模组若需要 DTR Low / RTS 使能,当前行为可能不满足。
- **缓解**:D2 新增 `Force DTR Low` 配置项,把 L315 改为 `setDataTerminalReady(!forceDtrLow)`,普通 QGC 串口行为不变。
- **责任阶段**:D2。

### R6. RTS 桌面端无调用 — 中(待硬件明确)
- **描述**:桌面端无任何 `setRequestToSend` 调用,仅 Android 后端有。
- **影响**:若 FLRC 需要 RTS/CTS 硬件流控,当前代码无法支持。
- **缓解**:等 FLRC 固件把 DTR/RTS 需求定型后再决定是否在 `SerialConfiguration` 加 `rts` 配置项,不提前硬编码。
- **责任阶段**:D2(仅 DTR);RTS 待硬件明确。

### R7. mavlink channel 位图有限 — 低
- **描述**:`LinkManager::allocateMavlinkChannel()` 用 `_mavlinkChannelsUsedBitMask` 位图,channel 上限为 `MAVLINK_COMM_NUM_BUFFERS`。
- **影响**:4 条链路 + 其他链路共用有限 channel,极端情况下可能分配冲突。
- **缓解**:4 条 FLRC 足够;不要为了集群去改 `allocateMavlinkChannel`。
- **责任阶段**:全程(仅监控)。

---

## 二、绝对不能大改的文件(改动风险)

| 文件 | 为什么不能动 | 允许的定点改动 |
| --- | --- | --- |
| `MAVLinkProtocol.*` | 协议解析/转发/日志汇聚点 | 无 |
| `LinkInterface.*` | 抽象基类,改签名波及所有链路 | 无 |
| `LinkManager.*` | mavlink channel 位图 + 链路生命周期 | 无(通过公开 API 调用) |
| `SerialLink.*` | 串口 worker/线程模型底层 | 仅 DTR/RTS/波特率(L315 附近) |
| `Vehicle.*` | 单机状态机 + 命令队列 | 无(外部循环调用 Q_INVOKABLE) |
| MAVLink 生成头 | 自动生成 | 无 |
| `MultiVehicleManager.*` | 已具备多机能力 | 只"读+订阅",不重写语义 |
| `QGCApplication.cc` 初始化主干 | 启动顺序 | 仅加一行 `SwarmManager::init()` |
| `GuidedActionsController.qml` 主 switch | 导引/起飞/任务动作汇聚 | 新增走 custom action 扩展点(L210) |

**原则**:集群业务尽量不污染 QGC 原代码,改动面最小化。

---

## 三、硬件 / 链路风险

### R8. FLRC 时延/抖动/丢包/吞吐未知 — 高(阻塞 V2)
- **描述**:透明 FLRC 固件的平均时延、95%/99% 时延、抖动、丢包率、四路同时吞吐都未实测。
- **影响**:V2 集中式 Leader-Follower 的下发频率无法确定。
- **缓解**:V2 之前先测全这些指标(见 04 验收流程),再决定 Offboard setpoint 频率。
- **责任阶段**:D9 前(D5 后启动链路测量)。

### R9. PX4 Offboard proof-of-life ≥ 2Hz — 高(阻塞 V2)
- **描述**:PX4 Offboard 要求持续收到外部控制 proof-of-life,低于要求且超 `COM_OF_LOSS_T` 会退出 Offboard。
- **影响**:编队若下发频率不足或链路抖动,飞机会掉出 Offboard,编队失效甚至危险。
- **缓解**:编队频率必须结合 R8 实测结果设计,并加超时/备用长机策略。
- **责任阶段**:D9(V2)。

### R10. DTR/RTS 策略未定型 — 中
- **描述**:当前透明 FLRC 固件如何把 RSSI/SNR、DTR/RTS 提供给地面站尚未定型。
- **影响**:A03 若提前做 RSSI 会白做;D2 的 DTR 策略可能需要调整。
- **缓解**:第一版只做 Link Name / Endpoint / Connected,不做 RSSI;DTR 用配置项开关,不硬编码。
- **责任阶段**:D2/D3。

### R11. ZLSN2018 接入方式未定 — 中
- **描述**:以后从 USB-UART 换成 ZLSN2018(TCP/UDP endpoint),上层链路身份映射需要平滑切换。
- **影响**:若现在把 FLRC 身份与 COM 端口硬绑死,换 ZLSN2018 时要返工。
- **缓解**:建立 `FLRC-n ↔ endpoint` 逻辑映射层,上层 UI 不感知物理介质变化。
- **责任阶段**:D5 后(硬件明确时,A12)。

---

## 四、系统 / 安全风险

### R12. 人工遥控优先原则被破坏 — 高
- **描述**:集群批量命令可能与人工遥控(ELRS RC)冲突。
- **影响**:安全事件。
- **缓解**:整个软件系统固定"人工遥控优先级最高";集群命令设计时要预留人工接管路径。
- **责任阶段**:全程(安全原则)。

### R13. 批量命令 fire-and-forget — 高(A09 必须解决)
- **描述**:现有 `GuidedActionsController` 的批量动作是"for 循环发送,不跟踪结果"。A09 若照搬,一架失败会导致用户误判"全部失败"或"全部成功"。
- **影响**:无法定位单机故障,违背"单机故障不阻塞其他飞机"。
- **缓解**:A09 必须实现逐机 Sent→ACK→SUCCESS/Timeout 跟踪,UI 逐机显示结果。
- **责任阶段**:D7/D8。

### R14. 单机故障不阻塞集群 — 高(A11 必须解决)
- **描述**:Link 断开 / Vehicle 失联 / HEARTBEAT 超时 / Command ACK 超时四类故障若混为一谈,无法排障。
- **影响**:一机故障拖垮整个集群逻辑。
- **缓解**:A11 的 HealthManager 必须区分四类故障(Physical Link / Heartbeat / Command / Offboard),逐机状态机隔离。
- **责任阶段**:D7 之后(A11)。

### R15. 集群命令作用域不透明 — 中
- **描述**:批量动作只作用于 `selectedVehicles`,用户若没看清选中集就会误发。
- **影响**:误操作(同 R4)。
- **缓解**:UI 明确显示选中集(如 Fleet 面板 "3/4 已选"),命令前二次确认。
- **责任阶段**:D6/D7。

---

## 风险总览(按严重度)

| 严重度 | 编号 |
| --- | --- |
| 高 | R1, R2, R8, R9, R12, R13, R14 |
| 中 | R3, R4, R5, R6, R10, R11, R15 |
| 低 | R7 |
