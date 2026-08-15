# 风险清单

> 来源:A01 代码基线审计 + 项目方案 + FLRC 实测数据。每个风险标注严重度、影响、缓解措施、责任阶段。
> 严重度:高 / 中 / 低。

---

## 一、代码层风险(A01 审计确认)

### R1. sysid 相同导致飞机被去重 — 高
- **描述**:`MultiVehicleManager::_vehicleHeartbeatInfo()` 里 `getVehicleById(vehicleId)` 去重(`MultiVehicleManager.cc:129`)。若两架 PX4 的 `MAV_SYS_ID` 相同,只会生成 1 个 Vehicle。
- **影响**:集群直接少飞机,且无显式报错。
- **缓解**:4 架 PX4 必须设置互不相同的 `MAV_SYS_ID`(1/2/3/4)。作为硬性验收项。
- **责任阶段**:S3/S4(模拟多机)、H2/H3(真实多机)。

### R2. 自动串口连接默认波特率 ≠ FLRC 实际 — 高
- **描述**:`LinkManager.cc:912` 自动连接默认 57600(SiK)/ 115200(Pixhawk)。当前 FLRC 已验证波特率是 115200,未来目标 460800;若依赖 autoconnect 默认值会连不上或连错。
- **影响**:链路静默失败,难以排查。
- **缓解**:FLRC 链路显式 `setBaud(...)`(当前 115200,未来 460800),或关闭 autoconnect 走手动配置。**禁止硬编码波特率。**
- **责任阶段**:S1/H1。

### R3. 多机能力被开关整体关闭 — 中
- **描述**:`multiVehicleEnabled`(默认 true)与 `enableMultiVehiclePanel`(默认 true)两个开关控制多机。定制固件若重写为 false,多机整体失效。
- **影响**:多机/多选/批量动作全部消失。
- **缓解**:基线审计确认本仓库用默认值;后续换固件/配置先核对开关。
- **责任阶段**:全程。

### R4. selectedVehicles 与 activeVehicle 语义混淆 — 中
- **描述**:`activeVehicle` 是单机主视角,`selectedVehicles` 是多选集合,二者独立、不会自动同步。批量动作只作用于 `selectedVehicles`。
- **影响**:UI 上用户以为在控制"当前飞机",实际命令发给了"选中集",导致误操作。
- **缓解**:UI 明确显示选中集(如 Fleet 面板 "3/4 已选");SwarmManager 内部统一用 `selectedVehicles` 作为集群执行集。
- **责任阶段**:S4/S5。

### R5. DTR 被无条件拉高 — 中(A02 已处理)
- **描述**:`SerialLink.cc:315` 连接成功后无条件 `setDataTerminalReady(true)`,桌面端**从不调用 RTS**。
- **影响**:FLRC 模组若需要 DTR Low / RTS 使能,原行为不满足。
- **缓解**:A02 已新增 `Force DTR Low` 配置项(默认 false,普通 QGC 行为不变)。RTS 待硬件明确。
- **责任阶段**:S1(已做)。

### R6. RTS 桌面端无调用 — 中(待硬件明确)
- **描述**:桌面端无任何 `setRequestToSend` 调用,仅 Android 后端有。
- **影响**:若 FLRC 需要 RTS/CTS 硬件流控,当前代码无法支持。
- **缓解**:等 FLRC 固件把 DTR/RTS 需求定型后再决定是否加 `rts` 配置项,不提前硬编码。
- **责任阶段**:H1/H2。

### R7. mavlink channel 位图有限 — 低
- **描述**:`LinkManager::allocateMavlinkChannel()` 用 `_mavlinkChannelsUsedBitMask` 位图,channel 上限为 `MAVLINK_COMM_NUM_BUFFERS`。
- **影响**:4 条链路 + 其他链路共用有限 channel,极端情况下可能分配冲突。
- **缓解**:4 条 FLRC 足够;不要为集群改 `allocateMavlinkChannel`。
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
- **描述**:透明 FLRC 固件的平均时延、95%/99% 时延、抖动、丢包率、四路同时吞吐都未完整实测。
- **影响**:V2 集中式 Leader-Follower 的下发频率无法确定。
- **缓解**:V2 之前先测全这些指标,再决定 Offboard setpoint 频率。
- **责任阶段**:H4(四路 RF stress),V2 前。

### R9. PX4 Offboard proof-of-life ≥ 2Hz — 高(阻塞 V2)
- **描述**:PX4 Offboard 要求持续收到外部控制 proof-of-life,低于要求且超 `COM_OF_LOSS_T` 会退出 Offboard。
- **影响**:编队若下发频率不足或链路抖动,飞机会掉出 Offboard,编队失效甚至危险。
- **缓解**:编队频率必须结合 R8 实测结果设计,并加超时/备用长机策略。
- **责任阶段**:V2。

### R10. RF 状态报告机制未定型 — 中
- **描述**:当前透明 FLRC 固件如何把 RSSI/SNR/RF 状态提供给地面站尚未定型;`AT+STAT?` 需进 Command Mode(`+++BFR` + 前后静默 500ms),会打断 MAVLink 数据流,不能当实时遥测轮询。
- **影响**:A03 若提前做 RSSI 会白做。
- **缓解**:A03 只做 Transport State;RF 状态等以后 in-band status frame 或 radio management channel 方案定型后再做。
- **责任阶段**:H1 之后。

### R11. ZLSN2018 接入方式未定 — 中
- **描述**:以后从 USB-UART 换成 ZLSN2018(TCP/UDP endpoint),上层链路身份映射需要平滑切换。
- **影响**:若把 FLRC 身份与 COM 端口硬绑死,换 ZLSN2018 时要返工。
- **缓解**:LinkRegistry 建立 `FLRC-n ↔ endpoint` 逻辑映射;A12 配置优先(TCP→TCPLink / UDP→UDPLink / 虚拟COM→SerialLink),能配置就不写代码。
- **责任阶段**:H5(A12)。

---

## 四、系统 / 安全风险

### R12. 人工遥控优先原则被破坏 — 高
- **描述**:集群批量命令可能与人工遥控(ELRS RC)冲突。
- **影响**:安全事件。
- **缓解**:固定 SR-001 RC Manual Override(可测试),SwarmManager 在执行前检查 Control Authority,人工接管时停止自动控制。
- **责任阶段**:全程(安全原则)。

### R13. 批量命令 fire-and-forget — 高(A09 必须解决)
- **描述**:现有 `GuidedActionsController` 的批量动作是"for 循环发送,不跟踪结果"。照搬会导致一架失败被误判"全部成功/失败"。
- **影响**:无法定位单机故障,违背"单机故障不阻塞其他飞机"。
- **缓解**:A09 逐机 Sent→ACK→SUCCESS/Timeout 跟踪,UI 逐机显示;复用 Vehicle 现有 command API,不重建 MAVLink command engine。
- **责任阶段**:S8。

### R14. 单机故障不阻塞集群 — 高(A08H/A11 必须解决)
- **描述**:Link 断开 / Vehicle 失联 / HEARTBEAT 超时 / Command ACK 超时四类故障若混为一谈,无法排障。
- **影响**:一机故障拖垮整个集群逻辑。
- **缓解**:A08H 先做 Basic Health(alive/online/controllable);A11 再补 Transport/RF/Heartbeat/Command/Offboard 完整分类,逐机状态机隔离。
- **责任阶段**:S7/S10。

### R15. 集群命令作用域不透明 — 中
- **描述**:批量动作只作用于 `selectedVehicles`,用户若没看清选中集就会误发。
- **影响**:误操作(同 R4)。
- **缓解**:UI 明确显示选中集,命令前二次确认;A09 用 selection snapshot 冻结执行目标。
- **责任阶段**:S5/S8。

### R16. MAVLink 流量超过 RF goodput — 高(有实测依据)
- **描述**:UART 波特率 ≠ 无线 goodput。当前 FLRC 实测双向约 37 kbps/direction(良好),遮挡时可跌到 < 1 KB/s;radio FIFO 1024B。
- **影响**:PX4 高码率遥测、参数下载、任务传输、四机并发流量可能溢出 radio 队列 → 延迟升高 → HEARTBEAT 延迟 → QGC 误判飞机掉线。
- **缓解**:定义 per-vehicle MAVLink bandwidth profile;测 FIFO high-water / drop / retry / latency;rate-limit 非关键遥测;做 1/2/4 机并发流量测试。
- **责任阶段**:S2 起(带宽管理是 V1 第 9 项需求),H4 实测。

### R17. Transport 状态被当成 RF 连通性 — 高
- **描述**:`SerialLink CONNECTED` 只说明 `PC ↔ Ground module` 的 UART 打开,不代表 `Ground RF ↔ Air RF` 通。若 UI 显示 `FLRC-1 CONNECTED ✓`,飞机可能已飞出范围。
- **影响**:危险误判。
- **缓解**:状态模型强制分 Transport / RF / Vehicle / Command 四类;A03 只显示 Transport,不显示 RF 连通性直到有可靠来源。
- **责任阶段**:S3 起。

---

## 风险总览(按严重度)

| 严重度 | 编号 |
| --- | --- |
| 高 | R1, R2, R8, R9, R12, R13, R14, R16, R17 |
| 中 | R3, R4, R5, R6, R10, R11, R15 |
| 低 | R7 |
