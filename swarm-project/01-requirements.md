# 冻结的产品需求

## 链路分离(不可变更)

两条链路完全分离:

- **原装 ELRS RC**:只负责人工遥控。
- **4 条独立 Radio 数传链路**:承载集群数据。后端可换:2.4G FLRC / 916M / ZLSN2018,上层无感。

四机最终是四条独立点对点数传链路(逻辑身份 RADIO-n,不绑定物理频段):

```text
RADIO-1 <-> PX4 UAV1
RADIO-2 <-> PX4 UAV2
RADIO-3 <-> PX4 UAV3
RADIO-4 <-> PX4 UAV4
```

## 安全原则(可测试)

> **SR-001 RC Manual Override(人工遥控优先)**

```text
无人机执行 Group Mission
   ↓
飞手切换 RC mode / takeover
   ↓
该 UAV 立即退出集群自动控制
   ↓
QGC 标记 MANUAL OVERRIDE
   ↓
SwarmManager 停止对该 UAV 自动发控制命令
   ↓
其他 UAV 不受影响
```

这不是文档口号,是最终验收必须验证的行为。

## Radio UART 波特率(已与固件状态对齐)

```text
当前已验证集成波特率:115200
未来目标:460800(等 radio 侧验证后)
```

**规则:波特率是 SerialConfiguration 的普通 Link 参数,禁止在代码中硬编码 460800(也不硬编码 115200)。**

## 状态模型(四类,不可混用)

```text
Transport State   端点打开(SerialLink CONNECTED 仅代表传输层,不代表无线连通)
RF State          地面↔机载无线链路质量(UNKNOWN,直到有可靠来源)
Vehicle State     MAVLink HEARTBEAT 存活 / 在线
Command State     逐命令 ACK / timeout
```

A03 的 UI 只显示 Transport State,**不显示 RF/RSSI/LQ**(当前无可靠来源,见 08-decisions)。

## V1 必须实现(9 项)

```text
QGC 集群地面站 V1
│
├── 1. FLRC 链路管理
├── 2. MAVLink 多机发现
├── 3. Fly 页面(显示/单选/多选/全选)
├── 4. 飞机状态
├── 5. 单机控制
├── 6. 多机控制
├── 7. 故障管理
├── 8. 日志/调试信息
└── 9. MAVLink 带宽管理(新增)
```

### 9. MAVLink Bandwidth Management

```text
├── 每架飞机 telemetry budget
├── MAVLink message rate profile(CRITICAL / NORMAL / LOW)
├── Parameter download 流量控制
├── Mission transfer 流量控制
├── Link degraded 时降低非关键遥测
├── FIFO / queue overflow 监控
└── 四链路并发带宽测试
```

背景(实测依据):FLRC 双向 ~37 kbps/direction(良好条件),遮挡时 < 1 KB/s;radio FIFO 1024B。**UART 波特率 ≠ 无线 goodput**。

## V2 再实现(禁止提前开发)

```text
Leader / Follower
编队构型
实时编队目标计算
Offboard setpoint
备用长机
动态切换长机
```

**规则:V1 验收通过前,禁止任何 Agent 开发 V2。**

## 功能模块(落地视图,已更新)

1. **FLRC 链路管理**:端点(COM/TCP/UDP)、波特率、连接/断开、连接状态、收发字节数、错误信息、断线检测、重连。复用 QGC `SerialLink`/`TCPLink`/`UDPLink`,不新增底层协议。
2. **链路身份管理(LinkRegistry)**:建立 `FLRC-n ↔ endpoint` 逻辑映射,以后换 ZLSN2018 时上层 UI 不变。**不硬绑 COM,不硬编码 FLRC-n = SysID n。**
3. **多飞机自动发现**:不自己写,走 `HEARTBEAT → MultiVehicleManager → Vehicle`;通过 observed HEARTBEAT 记录 SysID,而非代码绑定。
4. **Fly 页面多机显示**:地图多机 + 名称/SysID/连接状态/GPS/高度/速度/电量/飞行模式 + Fleet 面板。
5. **单选 / 多选**:`activeVehicle`(主视角)≠ `selectedVehicles`(执行集),UI 必须让用户看清选中集。
6. **SwarmManager(V1)**:
   ```text
   Selection / Groups / Command orchestration / Mission orchestration /
   Per-vehicle execution state / Health aggregation
   ```
   **V1 不含 Leader/Follower**(归 V2 的 FormationManager)。
7. **集群任务(V1)**:离散式 Group Arm/Takeoff/Hold/RTL/Land/Mission Start,地面站协调,PX4 闭环。
8. **Leader-Follower / 编队(V2)**。

## 每架飞机状态

```text
ControlAuthority:
MANUAL / MISSION / GUIDED / OFFBOARD / FAILSAFE / UNKNOWN
```

SwarmManager 执行前检查「Vehicle is controllable」,而不是只看「Vehicle online」。
