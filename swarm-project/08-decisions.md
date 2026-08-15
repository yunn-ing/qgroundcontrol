# 工程决策记录(Decisions)

> 每条决策:决策 / 依据 / 影响 / 状态(Adopted 已采纳,Proposed 待定)。

## D-001 不重写 MAVLink 路由器 / Vehicle 管理器
- **决策**:直接在 QGC 已有 `LinkManager → MAVLinkProtocol → MultiVehicleManager → Vehicle` 上开发集群功能。
- **依据**:A01 审计证明多机/多选/批量动作已原生具备,重写风险高、收益低。
- **状态**:Adopted。

## D-002 集群代码集中 `src/Swarm/`,不污染 QGC 原代码
- **决策**:新代码放 `src/Swarm/`,职责边界 Comms/Vehicle/MultiVehicleManager/SwarmManager/QML 分开。
- **依据**:以后好改、好删、好维护。
- **状态**:Adopted。

## D-003 双轨开发(Software / Hardware 两条 Gate)
- **决策**:软件功能验收用 4-UAV MAVLink 模拟器,真实无线链路验收用 FLRC 硬件,最后 System Integration 合并。硬件不足时上层照常推进。
- **依据**:当前 FLRC 模块数量不足,不应卡死上层开发。
- **状态**:Adopted。

## D-004 状态模型四类不可混
- **决策**:强制区分 Transport / RF / Vehicle / Command 四类状态。
- **依据**:`SerialLink CONNECTED` 只代表传输层打开,不代表无线连通(R17)。
- **状态**:Adopted。

## D-005 波特率 115200 当前 / 460800 未来,不硬编码
- **决策**:当前验证波特率 115200,460800 留待 radio 侧验证后;波特率保持 SerialConfiguration 普通 Link 参数。
- **依据**:与 FLRC 固件实际状态对齐,避免硬编码返工。
- **状态**:Adopted。

## D-006 双基线(UPSTREAM_BASE / INTEGRATION_HEAD)
- **决策**:`8bff9e5` 为永久源码参考,`swarm-qgc-base-5.0` 当前 HEAD 为每个 Agent 的 WORKING_BASE。
- **依据**:防止不同 Agent 从不同 base 建 branch 导致构建脚本/依赖/已合并修改不一致。
- **状态**:Adopted。

## D-007 A03 只做 Transport 状态,不做 RF RSSI
- **决策**:A03 只显示 Link name / endpoint / transport / baud / open / RX / TX。
- **依据**:RF 状态当前无可靠来源。
- **状态**:Adopted。

## D-008 AT+STAT? 不当实时遥测
- **决策**:不在 MAVLink 运行时周期性 `+++BFR + AT+STAT? + ATO` 轮询 RF 状态。
- **依据**:进 Command Mode 需前后静默 500ms,会打断数据链路。
- **影响**:RF 状态以后走 in-band status frame 或 radio management channel(待设计)。
- **状态**:Adopted。

## D-009 不硬编码 FLRC-n = SysID n
- **决策**:SysID 来自 observed HEARTBEAT;EXPECTED 与 OBSERVED 不一致时显示 MISMATCH,不静默绑定。
- **依据**:换飞机/维护时避免绑定错机(安全)。
- **状态**:Adopted。

## D-010 SwarmManager V1 不含 Leader/Follower
- **决策**:V1 只做 Selection/Groups/Command/Mission/execution-state/Health aggregation;Leader/Follower 归 V2 FormationManager。
- **依据**:避免 A08 Agent 看到 Leader/Follower 后提前写接口。
- **状态**:Adopted。

## D-011 Group Command 用 selection snapshot + 复用 Vehicle command API
- **决策**:批量命令创建时复制 `selectedVehicles` 成 immutable snapshot;SwarmCommandDispatcher 只做 orchestration,复用 Vehicle 现有 command API。
- **依据**:避免执行中选中集变化导致错发;避免重建第二套 MAVLink command engine。
- **状态**:Adopted。

## D-012 Health 拆两阶段(A08H Basic / A11 Advanced)
- **决策**:A08H 先做 heartbeat alive / online / control eligibility;A11 再补 Transport/RF/Heartbeat/Command/Offboard 完整分类。
- **依据**:发 Group Command 前至少得知道哪架 alive。
- **状态**:Adopted。

## D-013 A12 ZLSN2018 配置优先
- **决策**:TCP→TCPLink / UDP→UDPLink / 虚拟 COM→SerialLink,能配置就不写代码,只有专有管理协议才新增适配。
- **依据**:总体架构已要求 FLRC-n ↔ endpoint 不硬绑 COM。
- **状态**:Adopted。

## D-014 新增 SwarmLinkRegistry 业务层映射
- **决策**:`FLRC-n` 是逻辑身份,映射到 endpoint;不是新 QGC Link,底层仍用 LinkInterface。
- **依据**:换传输介质时上层 UI 不变。
- **状态**:Adopted。

## D-015 每架飞机维护 Control Authority 状态
- **决策**:`MANUAL/MISSION/GUIDED/OFFBOARD/FAILSAFE/UNKNOWN`,SwarmManager 执行前检查 controllability。
- **依据**:安全(SR-001),且 V2 编队时尤其重要。
- **状态**:Adopted。

## D-016 V1 增加 MAVLink 带宽管理(第 9 项需求)
- **决策**:冻结带宽管理为正式需求,定义 CRITICAL/NORMAL/LOW 消息档、流量控制、FIFO 监控、四链路并发测试。
- **依据**:FLRC 实测 goodput 有限,带宽会比 UI 更早成为四机瓶颈。
- **状态**:Adopted。

## D-017 FLRC 降级为 Radio Backend(抽象化)
- **决策**:QGC 业务层只认识 `RADIO-n` / `DataLink-n`,不认识 2.4G/916M/FLRC/GFSK。FLRC 从业务概念降级为一种 Radio Backend;底层继续复用 SerialLink/TCPLink/UDPLink,不新建 LinkInterface 子类。
- **依据**:QGC 看到的是 MAVLink 字节流,不应感知物理频段;换频段(2.4G↔916M)时上层不应重写。
- **影响**:新增 `RadioLinkIdentity` / `RadioBackendProfile` / `RadioLinkMetrics`;命名 FLRC→Radio;禁止业务层频段判断(如 `if(link->name().contains("FLRC"))` 属架构异味)。
- **状态**:Adopted。
