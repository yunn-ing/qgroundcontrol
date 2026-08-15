# 验收流程与测试

## 统一验收流程

```text
Agent开发
   ↓
编译成功
   ↓
提交 Commit
   ↓
把 Diff 发给集成负责人
   ↓
Code Review
   ↓
给 Test Case
   ↓
实际测试
   ↓
PASS
   ↓
Merge 回 INTEGRATION_HEAD
```

任何一步失败:**不 Merge**。

## 双轨验收

```text
Software Track:用 4-UAV MAVLink 模拟器(tools/swarm_sim/)验证上层逻辑
Hardware Track:用真实 FLRC 硬件验证无线链路
最终:System Integration = Software PASS + Hardware PASS
```

软件功能验收不依赖四套 FLRC 硬件,用模拟器注入 HEARTBEAT/遥测/ACK/故障即可。

---

## A02 验收测试(FLRC Serial Link / Force DTR Low)

测试对象:`USB-UART → 地面 FLRC 模块`(不接机载 FLRC,不接 PX4)。

**波特率注意**:当前 FLRC 已验证集成波特率是 **115200**(不是 460800,460800 是未来目标)。

### T02-01 基本回归
不插 USB-UART 启动 QGC。预期:正常启动,Comm Links / Fly 正常,无崩溃。

### T02-02 配置持久化
插 USB-UART,建 `FLRC-1 / Serial / COM? / 115200`,`Advanced Settings → Force DTR Low = ON`。彻底退出重启,确认 Name/Port/Baud(115200)/Force DTR Low 四项都保留。

### T02-03 Connect
Connect,观察 30s。预期:不崩溃,串口打开。当前无 PX4 → 无 Vehicle 属正常。

### T02-04 连续连接
Connect/Disconnect 连续 5 次,必须 5/5 成功。

### T02-05 物理拔插
Connected 状态下拔 USB,预期 QGC 不崩溃、Link 掉线、UI 正常;重新插入后能恢复 Connect。

### T02-06 普通 Serial 回归
建 `NormalSerial`,Force DTR Low=OFF,确认可创建/保存/连接,证明未破坏原 QGC 串口。

通过标准:`6 / 6 PASS` 才 merge。

### 可选 T02-07(非硬性)
逻辑分析仪/万用表:Force DTR Low OFF → DTR HIGH;ON → DTR LOW。

---

## A02 硬件验收回传格式

```text
A02 Hardware Acceptance
Commit: e653129fcc0e7183818699abb2e37fe5817949d5
USB-UART 型号：
COM：COMx
Ground FLRC 型号：
T02-01 QGC启动                    PASS / FAIL
T02-02 配置持久化                 PASS / FAIL
T02-03 FLRC Connect               PASS / FAIL
T02-04 5次Connect/Disconnect      PASS / FAIL
T02-05 USB拔插恢复                PASS / FAIL
T02-06 Normal Serial回归          PASS / FAIL
异常现象：无 / 描述
```

---

## 软件轨验收(后续 A03 起)

用 `tools/swarm_sim/` 的 4-UAV 模拟器 + 故障注入验证 Fleet UI / Selection / SwarmManager / Group Command / Health,不依赖真实 FLRC。具体 Test Case 由每个 Agent 交付时给出。
