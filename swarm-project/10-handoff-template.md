# Agent 交付 / 交接模板(Handoff Template)

> 每个 Agent 完成后,集成负责人按此模板核对交付物;模板本身也用于给下一个 Agent 写提示词。

## 一、Agent 交付物清单

```text
1. 分支名 + commit hash
2. UPSTREAM_BASE 与 WORKING_BASE(建 branch 时的 INTEGRATION_HEAD)
3. 修改文件列表(逐一)
4. 每个改动的原因
5. 完整 git diff
6. 编译结果(pass / fail + 若 fail 的确切错误)
7. 配置/数据持久化方式(如涉及)
8. UI 改动位置(file:line)
9. 测试方法(对应 Test Case)
10. 已知风险
```

## 二、硬性禁止清单(所有 Agent)

```text
- 直接往 swarm-qgc-base-5.0 写代码
- 修改 MAVLinkProtocol / Vehicle / MultiVehicleManager / LinkManager 内部
- 重建 MAVLink command engine(应复用 Vehicle 现有 command API)
- 硬编码波特率 / 端口 / FLRC-n = SysID n
- 大改 SerialLink 线程模型
- 把项目管理文档混进功能 commit
```

## 三、交接格式示例(给下一个 Agent 的提示词开头)

```text
你是 QGC 集群地面站项目的 AXX —— <任务名>。

UPSTREAM_BASE = 8bff9e5e31ddf6fd8604a2266acd49cb39e638e2
WORKING_BASE  = <当前 swarm-qgc-base-5.0 HEAD>
必须新建分支:  <feat/xxx>

任务目标:<一句话>

禁止:<...>

交付:<按 一 的清单>
```

## 四、验收回传格式(集成负责人给测试)

```text
<编号> Hardware/Software Acceptance
Commit: <hash>
<Test-01> ... PASS / FAIL
...
<Test-NN> ... PASS / FAIL
异常现象:无 / 描述
截图:如有异常
```

通过标准:`N / N PASS` 才 merge 回 INTEGRATION_HEAD。
