# 验收流程与测试

## 统一验收流程

```text
Agent开发
   ↓
编译成功
   ↓
提交 Commit
   ↓
把 Diff 发给我(技术负责人)
   ↓
Code Review
   ↓
给你 Test Case
   ↓
实际测试
   ↓
PASS
   ↓
Merge
```

任何一步失败:**不 Merge**。

## A02 完成后的测试用例(FLRC Serial Link)

测试对象:`USB-UART → FLRC Ground Module`(不接飞机)。

构建/启动:

```bat
git switch feat/flrc-link
cmake --build build
build\Debug\QGroundControl.exe
```

| 编号 | 操作 | 预期 |
| --- | --- | --- |
| T02-01 | 未插 USB-UART,进入 Application Settings → Comm Links | QGC 正常运行,不崩溃 |
| T02-02 | 插 USB-UART,记录 COM?,创建 FLRC-1 / Serial / COM? / 460800 | 保存成功 |
| T02-03 | Connect | Connected,无闪退,无串口异常 |
| T02-04 | Disconnect | 正常断开,可再次连接 |
| T02-05 | 连接状态下物理拔 USB | QGC 不崩溃,Link 进入 Disconnected/Error,其他 UI 正常 |
| T02-06 | 重新插 USB | COM 重新出现,重新 Connect 成功 |

通过标准:`6 / 6 PASS` 后才合并。

## D1 + D2 第一版目标

> 让 QGC 创建名为 `FLRC-1` 的 Serial Link,使用 USB-UART + 460800 + 8N1 + No Flow Control + Force DTR Low,能够稳定 Connect / Disconnect / 拔插恢复。

第一批只碰 `src/Comms/SerialLink.h` / `SerialLink.cc` 及对应 QML 配置项。
