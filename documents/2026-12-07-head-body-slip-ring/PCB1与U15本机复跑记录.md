# PCB1 与 U15 本机原生复跑记录

2026-12-08 14:12–14:19（UTC+08），`docs/head-body-slip-ring-bench`，基线 `5915486`。本轮从当前 LCEDA Pro 的系统库取回 C2155775。P1 和 PCB1 均未能打开到可检查的画布状态。P1 严格复检和 PCB1 全量 DRC 均未启动，因此没有原生通过状态、条数或分组。

## 副本和原生入口

从 `C:/code/car-bot/eda-project/bot/bot.eprj3` 复制工程描述符及 `pcb/`、`sch/`、`panel/` 全部八个文件，逐文件通过 SHA-256 核验。U15 草案补丁只改变副本 P1，候选 SHA-256 为 `05588d72d7733cefac1f3d475b52023a464bfc9ea1a6468204e52dcf60992087`。PCB1 始终为 `58d2480c15a46d4dba6e4d3e5a67337b994da642efd845c38a9b5e1fb40e1763`。第二份工作区副本使用独有的描述符文件名，复制前后内容一致。结束后核验源工程八个输入及第二份副本八个输入，哈希均与各自前值一致。 [初次逐文件核验](evidence/native-rerun-20261208/inputs.json) · [重开副本核验](evidence/native-rerun-20261208/reopen-inputs.json) · [结束哈希](evidence/native-rerun-20261208/inputs-after.json)

安装版本为 `4.1.126.e878aa07.837f8b`。现有 EDA MCP 可按绝对路径各开一个可见副本窗口，返回不同会话 ID 和 render ID。首个副本能够执行轻量探针，活动原理图为空，单独打开 P1 在 15.85 秒超时。关闭首个副本后，从工作区路径开第二个副本。Windows 窗口标题包含第二份副本的完整路径，SDK 工程目录识别 `carbot-u15-rerun` 并返回预期图页及 PCB UUID。两次 P1 激活流程约 54.8 秒分别超时，PCB1 激活流程同样在约 54.8 秒超时。最后两份目标文档的原生状态都为 `notLoaded`，标签树只有 Start Page；因此本轮无法回读活动 PCB1 的「自定义配置2」。Orca GUI 定位与能力探测均返回 `accessibility_error / ScriptContainedMaliciousContent`，Windows 防病毒拦截了本机 GUI 脚本。仅销毁本次打开且路径核准的两个 CLI 副本窗口，均确认 `closed`。 [请求参数与计时](evidence/native-rerun-20261208/requests.jsonl) · [逐条完整 MCP 回包](evidence/native-rerun-20261208/mcp-raw.jsonl) · [窗口标题](evidence/native-rerun-20261208/windows-observed.json) · [GUI 原始回包](evidence/native-rerun-20261208/gui-windows.json) · [GUI 能力回包](evidence/native-rerun-20261208/gui-capabilities.json)

## U15 六字段对照

候选 P1 磁盘里的实例是 `45660e3958a8ae39`。EDA 的 `LIB_Device.getByLcscIds` 返回 C2155775 条目及封装 UUID，条目内封装名称为空，再通过原生 `LIB_Footprint.get` 按该 UUID 取得封装名。此处比对候选磁盘记录与原生库字段。P1 画布的实例解析结果和标准化回包仍待核验。 [六字段对照](evidence/native-rerun-20261208/u15-six-fields.json)

| 字段 | 候选 P1 磁盘 | C2155775 原生库 |
| --- | --- | --- |
| Supplier Part | C2155775 | C2155775 |
| Supplier | LCSC | LCSC |
| Comment | 无该字段 | 无该字段 |
| Footprint | WSON-8_L2.0-W2.0-P0.50-BL-EP_TPS259571DSGR | WSON-8_L2.0-W2.0-P0.50-TL-EP |
| Manufacturer Part | TPS259530DSGR | TPS259530DSGR |
| Manufacturer | TI(德州仪器) | TI(德州仪器) |

补丁恢复了候选的封装绑定，仍保留本地封装名和 UUID `40fcefd0c32dfb36`。系统库封装 UUID 为 `ff1b854294ea4ce0976b7b0bdcaf3ea1`。名称差异仍可能触发 ATTRMATCHCODE。名称和 UUID 对照不足以判定焊盘或几何差异。PCB2 文件此次逐字节一致。

## 资源与停止原因

运行观察期间采样 117 次。物理可用内存范围 2,117–3,255 MiB，系统 commit 为 26,340,933,632–28,543,930,368 B，上限 63,384,268,800 B。尝试 PCB1 打开前最近一笔物理可用 2,819 MiB，commit 为 26,845,270,016 B。采样中没有 EDA 进程报告无响应，Windows 系统日志未见本次时间段的资源耗尽事件 2004，MCP 也未返回 renderer OOM。此次停止依据为画布未就绪及 GUI 脚本被拦截。全量 DRC 的资源峰值仍未知。 [资源逐次采样](evidence/native-rerun-20261208/resources.jsonl) · [资源事件查询结果](evidence/native-rerun-20261208/resource-events.json)
