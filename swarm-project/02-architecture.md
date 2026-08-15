# 软件架构

## 顶层架构

```text
                 QGroundControl
                       │
                ┌──────┴──────┐
                │             │
             FlyView      Swarm UI
                │             │
                └──────┬──────┘
                       │
                 SwarmManager
                       │
        ┌──────────────┼──────────────┐
        │              │              │
 CommandDispatcher MissionManager HealthManager
        │              │              │
        └──────────────┼──────────────┘
                       │
              MultiVehicleManager
                       │
         ┌─────────────┼─────────────┐
         │             │             │
      Vehicle1      Vehicle2      VehicleN
         │             │             │
         └─────────────┼─────────────┘
                       │
                MAVLinkProtocol
                       │
                  LinkManager
                       │
        ┌──────────────┼───────────────┐
        │              │               │
     FLRC-1         FLRC-2          FLRC-N
        │              │               │
      PX4-1          PX4-2           PX4-N
```

## 新增代码目录(统一放 `src/Swarm/`)

```text
src/Swarm/
├── CMakeLists.txt
├── SwarmManager.h / .cc
├── SwarmTypes.h
├── SwarmLinkRegistry.h / .cc        ← 业务层映射模型(不是新 QGC Link)
├── Command/
│   ├── SwarmCommandDispatcher.h / .cc
│   └── SwarmCommandTransaction.h / .cc
├── Mission/
│   └── SwarmMissionManager.h / .cc
├── Health/
│   └── SwarmHealthManager.h / .cc
└── Formation/                        ← V2 暂不写
    └── FormationController.h / .cc
```

QML:

```text
src/Swarm/qml/
├── FleetPanel.qml
├── FleetVehicleItem.qml
├── SwarmActionPanel.qml
├── SwarmStatusBar.qml
└── SwarmMissionPanel.qml
```

## SwarmLinkRegistry(业务层映射,非新 Link)

```cpp
LogicalLink {
    logicalId       // FLRC-1
    displayName
    transportType   // Serial / TCP / UDP
    endpoint        // COM7 或 IP:port
    transportState  // Transport State(见下)
    observedSysId   // 由 observed HEARTBEAT 得到,非代码绑定
    vehicle
    lastRxTime / lastTxTime
}
```

- `FLRC-1` 永远是逻辑身份,今天 `FLRC-1 → COM7`,以后 `FLRC-1 → TCP 192.168.x.x:xxxx`,Fleet UI 不变。
- 底层仍用 QGC 原有 `LinkInterface`,**它不是新 QGC Link**,只是业务层映射/观察模型。
- **不硬编码 `FLRC-n = SysID n`**:SysID 来自 observed HEARTBEAT;若 EXPECTED 与 OBSERVED 不一致,显示 MISMATCH 而不是静默绑定错机。

## 状态模型(四类)

```text
Transport State   端点打开(SerialLink CONNECTED = 传输层)
RF State          无线链路质量(UNKNOWN,直到有可靠来源)
Vehicle State     HEARTBEAT 存活
Command State     ACK/timeout
```

## 职责边界(所有 Agent 必须遵守)

```text
Comms               只管通信
Vehicle             只代表单架飞机
MultiVehicleManager 只管理多 Vehicle
SwarmManager        只做集群业务(V1 不含 Leader/Follower)
QML                 只负责显示/操作
```

- **禁止 SwarmManager 直接访问 COM。**
- 不创建新的 MAVLink 协议、不创建新的 Vehicle、不创建新的底层 Link 类型;优先扩展现有配置。
- **SwarmCommandDispatcher 不重新实现 MAVLink command engine**:复用每个 Vehicle 已有的 command API(encode COMMAND / parse ACK / retry 都由 QGC 现有链路完成),dispatcher 只做 orchestration + per-vehicle state + 聚合结果 + timeout UX。
- **批量命令必须做 selection snapshot**:命令创建时复制 `selectedVehicles`,之后 UI 怎么选都不影响正在执行的 transaction。

## 每架飞机 Control Authority

```text
MANUAL / MISSION / GUIDED / OFFBOARD / FAILSAFE / UNKNOWN
```

SwarmManager 执行前检查 controllability,不只是 online。
