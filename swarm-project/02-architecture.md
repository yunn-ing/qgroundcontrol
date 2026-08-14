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
├── Command/
│   ├── SwarmCommandDispatcher.h / .cc
│   ├── SwarmCommandTransaction.h / .cc
├── Mission/
│   ├── SwarmMissionManager.h / .cc
├── Health/
│   ├── SwarmHealthManager.h / .cc
└── Formation/                     ← V2 暂不写
    ├── FormationController.h / .cc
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

## 职责边界(所有 Agent 必须遵守)

```text
Comms               只管通信
Vehicle             只代表单架飞机
MultiVehicleManager 只管理多 Vehicle
SwarmManager        只做集群业务
QML                 只负责显示/操作
```

- **禁止 SwarmManager 直接访问 COM。**
- 不创建新的 MAVLink 协议、不创建新的 Vehicle、不创建新的 FLRC 底层 Link 类型;优先扩展现有 `SerialConfiguration`。
