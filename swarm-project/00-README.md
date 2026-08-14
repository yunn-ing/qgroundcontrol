# QGC 无人机集群地面站 — 项目管理文档

本目录是整个集群地面站二次开发项目的**唯一事实来源**,所有 Agent 的提示词、需求、架构、阶段划分、验收流程都归档在这里。

## 文档索引

| 文件 | 内容 |
| --- | --- |
| `01-requirements.md` | 冻结的产品需求(V1 / V2) |
| `02-architecture.md` | 软件架构、代码组织、模块职责 |
| `03-development-phases.md` | 开发阶段(D0–D9 / A01–A14)、团队任务拆分、Git 分支规则 |
| `04-acceptance-and-testing.md` | 验收流程、测试用例 |
| `05-risks.md` | 风险清单(代码层 / 禁止改动文件 / 硬件链路 / 系统安全) |
| `agents/A01-baseline-audit.md` | A01 代码基线审计 Agent 完整提示词 |
| `agents/A01-baseline-audit-RESULT.md` | A01 审计结论(代码地图 + 14 问定位) |
| `agents/A02-flrc-link.md` | A02 FLRC Serial Link Agent 完整提示词 |

## 固定基线

- 仓库:`qgroundcontrol`
- commit:`8bff9e5e31ddf6fd8604a2266acd49cb39e638e2`
- 分支:`swarm-qgc-base-5.0`
- 平台:Windows x64 / Qt 6.8.3 / MSVC v143 14.44 / CMake + Ninja

## 关键工程决策

1. **不重写 MAVLink 路由器、不重写 Vehicle 管理器**,直接在 QGC 已有的 `LinkManager → MAVLinkProtocol → MultiVehicleManager → Vehicle` 上开发集群功能。
2. 集群业务代码统一放 `src/Swarm/`,尽量不污染 QGC 原代码。
3. 原装 ELRS RC 遥控链路完全独立,人工遥控优先级最高(安全原则)。
4. 集群数据由 4 条独立 FLRC 2.4G 半双工数传链路承载。
