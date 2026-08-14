# 冻结的产品需求

## 链路分离(不可变更)

两条链路完全分离:

- **原装 ELRS RC**:只负责人工遥控。
- **4 条独立 FLRC 2.4G 半双工数传链路**:承载集群数据。

四机最终是四条独立点对点数传链路:

```
FLRC-1 <-> PX4 UAV1
FLRC-2 <-> PX4 UAV2
FLRC-3 <-> PX4 UAV3
FLRC-4 <-> PX4 UAV4
```

## 安全原则(固定)

> 人工遥控优先级最高。

这条作为整个软件系统的安全原则固定下来。

---

## V1 必须实现

```text
QGC 集群地面站 V1
│
├── 1. FLRC 链路管理
│     ├── FLRC-1 / FLRC-2 / FLRC-3 / FLRC-4
│
├── 2. MAVLink 多机发现
│     ├── UAV1/SysID 1 ... UAV4/SysID 4
│
├── 3. Fly 页面
│     ├── 显示所有飞机、地图位置、单选、多选、全选
│
├── 4. 飞机状态
│     ├── 在线状态、GPS、电量、高度、速度、飞行模式、Link 状态
│
├── 5. 单机控制
│     ├── Arm / Takeoff / Hold(Pause) / Mission / RTL / Land
│
├── 6. 多机控制
│     ├── Group Arm / Takeoff / Hold / Mission / RTL / Land
│
├── 7. 故障管理
│     ├── Link断开、Vehicle失联、HEARTBEAT超时、Command ACK超时
│     └── 单机故障不阻塞其他飞机
│
└── 8. 日志/调试信息
      ├── Link / Vehicle / Command / Swarm
```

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

---

## 八大功能模块(落地视图)

1. **FLRC 链路管理**:COM 端口选择、波特率、连接/断开、连接状态、收发字节数、错误信息、断线检测、重新连接。复用 QGC `SerialLink`,不新增底层串口协议。
2. **FLRC 链路身份管理**:建立 `FLRC-n ↔ Port` 逻辑映射,以后换 ZLSN2018 时上层 UI 不变。
3. **多飞机自动发现**:不自己写,走 `FLRC Link → MAVLinkProtocol → HEARTBEAT → MultiVehicleManager → Vehicle`。
4. **Fly 页面多机显示**:地图显示多机 + 名称/SysID/连接状态/GPS/高度/速度/电量/飞行模式 + Fleet 面板。
5. **单选 / 多选**:单机模式与 Swarm 模式,底层复用 `selectedVehicles` / `selectVehicle()` / `deselectVehicle()` / `deselectAllVehicles()`,不维护第二套选择数据。
6. **SwarmManager**:新增核心 C++ 类,只做选择集合、分组、批量命令、Leader/Follower、任务状态、ACK/timeout、故障策略。**不碰 COM/MAVLink 字节/SerialPort。**
7. **集群任务(V1)**:离散式 Group Arm/Takeoff/Hold/RTL/Land/Mission Start,地面站负责任务协调,PX4 负责飞行闭环。
8. **Leader-Follower / 编队(V2)**:集中式长机跟随,必须等链路延迟/抖动/丢包/吞吐实测后再定频率(PX4 Offboard 需 ≥2Hz proof-of-life)。
