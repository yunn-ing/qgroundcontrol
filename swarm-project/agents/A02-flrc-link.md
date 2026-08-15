# A02 — FLRC Serial Link / Force DTR Low

> 本文件是 A02 Agent 的完整提示词,复制给独立聊天窗口使用。
> A01 通过后启动,是真正的第一处 QGC 源码修改。

## 任务定义

- 任务编号:A02
- 任务名称:FLRC Serial Link / Force DTR Low
- UPSTREAM_BASE:`8bff9e5e31ddf6fd8604a2266acd49cb39e638e2`
- WORKING_BASE:`swarm-qgc-base-5.0`(当前 INTEGRATION_HEAD,见 03-development-phases.md)
- 必须新建分支:`feat/flrc-link`(禁止直接修改 base)

## 目标(一句话)

> 给 SerialConfiguration 增加可配置的 Force DTR Low,并保证默认值不改变原版 QGC 行为。

架构保持:

```text
USB-UART → SerialLink → MAVLinkProtocol → MultiVehicleManager → Vehicle
```

当前没有 PX4 时:`USB-UART → 地面 FLRC → SerialLink Connected` 即算成功。**不要求出现 Vehicle。**

## 禁止做的事

- 不创建 FLRCLink / FLRCProtocol / FLRCVehicle
- 不修改 MAVLinkProtocol / Vehicle / MultiVehicleManager
- 不创建新 MAVLink parser
- 不大改 SerialLink 线程模型
- **不硬编码波特率(460800 或 115200 都不硬编码)**

## 功能需求冻结

Serial Link 配置:

```text
Name            FLRC-1
Port            COMx
Baud            115200(当前验证值;460800 是未来目标,只改配置不改架构)
Data            8 bit
Parity          None
Stop            1
Flow Control    None
Force DTR Low   ON / OFF
```

Force DTR Low 语义:

```text
OFF(默认) → DTR = HIGH → 保持原版 QGC 行为
ON        → DTR = LOW  → FLRC 测试使用
```

## 代码框架

在 `SerialConfiguration` 增加:

```cpp
Q_PROPERTY(bool forceDtrLow READ forceDtrLow WRITE setForceDtrLow NOTIFY forceDtrLowChanged)
bool _forceDtrLow = false;
bool forceDtrLow() const;
void setForceDtrLow(bool forceDtrLow);
// signal
void forceDtrLowChanged(bool forceDtrLow);
```

`SerialWorker` 设置串口时:

```cpp
_port->setDataTerminalReady(!_serialConfig->forceDtrLow());
```

核心原则:不硬编码端口/波特率判断。

## 交付要求(10 项)

1. 修改文件列表
2. 修改原因
3. 完整 git diff
4. 编译结果
5. 新增配置的保存/加载方式
6. 默认值为什么不会影响普通 QGC
7. UI 在哪里增加 Force DTR Low
8. 测试方法
9. 已知风险
10. 最终 commit hash

## 验收测试

见 `../04-acceptance-and-testing.md` 的 T02-01 ~ T02-06,`6/6 PASS` 才 merge。波特率用 **115200**。
