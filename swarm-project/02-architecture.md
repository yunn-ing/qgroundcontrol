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
        ┌──────────────┼──────────────┐
        │              │              │
     RADIO-1        RADIO-2        RADIO-N
        │              │              │
   Radio Backend  Radio Backend  Radio Backend
        │              │              │
      UAV1           UAV2           UAVN
```

- **RADIO-n 是逻辑身份**,不是物理频段。`RADIO-1` 今天走 BAYCKRC_2G4,以后可换 BAYCKRC_916 或 ZLSN2018,上层 Fleet/Swarm 不变。
- **Radio Backend 只是业务标签/Profile**,不是新的 QGC `LinkInterface` 子类。底层继续复用 `SerialLink` / `TCPLink` / `UDPLink`。
- `BAYCKRC_2G4` / `BAYCKRC_916` / `ZLSN2018` 都是 backend 标签,不是新 Link 类型。

## 核心抽象:Radio 身份 / Profile / Metrics

### RadioLinkIdentity(逻辑身份)

```cpp
RadioLinkIdentity {
    logicalId       // RADIO-1
    displayName
    backendType     // BAYCKRC_2G4 / BAYCKRC_916 / ZLSN2018_TCP ...
    endpoint        // COM7 或 ip:port
    baud            // 115200 / 460800(配置决定,不硬编码)
    state           // Transport State
    vehicleSysId    // 由 observed HEARTBEAT 得到,非代码绑定
    lastRxTime / lastTxTime
}
```

- `RADIO-1 → UAV1` 是稳定映射;底层介质变了,上层不变。
- **不硬编码 `RADIO-n = SysID n`**:SysID 来自 observed HEARTBEAT;EXPECTED 与 OBSERVED 不一致时显示 MISMATCH,不静默绑定错机。

### RadioBackendProfile(后端参数)

```text
BAYCKRC_2G4:    baud=115200, force_dtr_low=?, rts=?
BAYCKRC_916:    baud=?,       force_dtr_low=?, rts=?
ZLSN2018:       transport=TCP/UDP, ...
```

- `?` = UNKNOWN,真实测试后填。
- 不允许 `if (isFlrc) baud=115200;` 或 `if (is916M) baud=460800;`,全部由 Profile/配置决定。
- DTR/RTS 是 Backend 参数,不是全局一刀切。

### RadioLinkMetrics(统一 RF 指标,第一版不做)

```cpp
struct RadioLinkMetrics {
    bool rssiValid;        float rssiDbm;
    bool snrValid;         float snrDb;
    bool packetLossValid;  float packetLossPercent;
    uint64_t rxBytes, txBytes;
    uint32_t timeoutCount;
};
```

- 某后端没有某项 → `*Valid = false`,UI 据此决定显不显示。
- **第一版仍不做 RSSI/SNR**(无线固件提供方式未定型,见 D-007)。

## 新增代码目录(统一放 `src/Swarm/`)

```text
src/Swarm/
├── CMakeLists.txt
├── SwarmManager.h / .cc
├── SwarmTypes.h
├── RadioLinkRegistry.h / .cc       ← 业务层映射模型(RadioLinkIdentity,非新 QGC Link)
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

## 状态模型(四类)

```text
Transport State   端点打开(SerialLink CONNECTED = 传输层,不代表无线连通)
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
- **SwarmCommandDispatcher 不重新实现 MAVLink command engine**:复用 Vehicle 现有 command API,dispatcher 只做 orchestration + per-vehicle state + 聚合 + timeout UX。
- **批量命令必须做 selection snapshot**:命令创建时复制 `selectedVehicles`,执行中 UI 变化不影响 transaction。
- **业务层禁止出现频段判断**:`if (link->name().contains("FLRC"))` 在 SwarmManager/CommandDispatcher/MissionManager/HealthManager 里都算架构异味。健康逻辑用 `physicalLinkLost`,不用 `flrcLost`。

## 每架飞机 Control Authority

```text
MANUAL / MISSION / GUIDED / OFFBOARD / FAILSAFE / UNKNOWN
```

SwarmManager 执行前检查 controllability,不只是 online。
