# QGC 无人机集群地面站 — 项目管理文档

本目录是整个集群地面站二次开发项目的**唯一事实来源**,所有 Agent 的提示词、需求、架构、阶段划分、验收流程都归档在这里。

## 文档索引

| 文件 | 内容 |
| --- | --- |
| `01-requirements.md` | 冻结的产品需求(V1 9 项 / V2) |
| `02-architecture.md` | 软件架构、代码组织、职责边界 |
| `03-development-phases.md` | 双轨开发(Software/Hardware)、团队任务拆分、Git 分支规则 |
| `04-acceptance-and-testing.md` | 验收流程、测试用例 |
| `05-risks.md` | 风险清单(代码层 / 禁止改动文件 / 硬件链路 / 系统安全) |
| `06-environment.md` | 开发/构建环境配置(工具链、路径、Gitee 镜像、构建脚本) |
| `07-facts-and-unknowns.md` | 已确认 / 已实测 / 推断 / 未知 |
| `08-decisions.md` | 工程决策记录(含依据) |
| `09-current-state.md` | 当前项目状态(每阶段进度) |
| `10-handoff-template.md` | Agent 交付/交接模板 |
| `agents/A01-baseline-audit.md` | A01 代码基线审计 Agent 完整提示词 |
| `agents/A01-baseline-audit-RESULT.md` | A01 审计结论(代码地图 + 14 问定位) |
| `agents/A02-flrc-link.md` | A02 FLRC Serial Link Agent 完整提示词 |

## 双基线(防止 Agent 分叉)

```text
UPSTREAM_BASE   = 8bff9e5e31ddf6fd8604a2266acd49cb39e638e2   (永久不变,源码审计/原始 QGC 参考)
INTEGRATION_BRANCH = swarm-qgc-base-5.0                     (本地集成分支)
INTEGRATION_HEAD   = 当前实际最新 commit                     (随每个 PASS 的 Agent 变化)
```

每个 Agent 的提示词必须写清 `UPSTREAM_BASE` 和 `WORKING_BASE(当前 INTEGRATION_HEAD)`,不要只给一个 commit。

## 关键工程决策

1. **不重写 MAVLink 路由器、不重写 Vehicle 管理器**,直接在 QGC 已有的 `LinkManager → MAVLinkProtocol → MultiVehicleManager → Vehicle` 上开发集群功能。
2. 集群业务代码统一放 `src/Swarm/`,尽量不污染 QGC 原代码。
3. 原装 ELRS RC 遥控链路完全独立,人工遥控优先级最高(SR-001,可测试)。
4. 集群数据由 4 条独立 FLRC 2.4G 半双工数传链路承载。
5. **双轨开发**:软件功能验收(模拟器驱动)与真实无线链路验收分开两条 Gate,硬件不足时上层照常推进。
6. **状态模型四类不可混**:Transport / RF / Vehicle / Command。
