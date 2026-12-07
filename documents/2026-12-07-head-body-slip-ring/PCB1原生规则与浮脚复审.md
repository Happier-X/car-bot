# PCB1 原生规则与浮脚复审

复审依据为 aec67e4f93cf1d06c525fdf5dc7da2b5b70c7c2c 的 [原生检查源快照](原生检查源快照.csv)。PCB1 源为 `C:/code/car-bot/eda-project/bot/pcb/PCB1.epcb2`，源文件、系统 TEMP 新副本及上一轮可见窗口副本均核对 SHA-256 `58d2480c15a46d4dba6e4d3e5a67337b994da642efd845c38a9b5e1fb40e1763`。DRC 范围为 PCB1 UUID `48339909dc065e1a`，嘉立创专业版 4.1.126 的原生规则 `自定义配置2`。此前 PCB2 的零分类结论仍按其原始证据适用，PCB1 历史违规报告来自另一份哈希。 [上一轮结果](双板原生规则与装配复核.md)

## 原生入口与重放

脚本只读取源、复制到新目录或复用经哈希核实的独立副本，并通过本机 3030 MCP 调用 EDA。复用窗口要求会话 ID、路径、状态和 PCB1 UUID 均匹配。Grade/规则集保持原配置。源 PCB 的 RULE_TEMPLATE 和运行 API 均为自定义配置2。逐阶段验证活动板、就绪和规则集，SDK 详检接口只暴露 includeGroups 参数。详检启用 includeGroups，保留请求和回包。未收到详检明细时，原生缓存的 passed/failed 和零数仅供诊断。

```powershell
$ev = 'documents/2026-12-07-head-body-slip-ring/evidence'
python -u "$ev/pcb1-native-replay.py" "$env:TEMP/carbot-pcb1-fresh.json"
python -u "$ev/pcb1-native-replay.py" "$env:TEMP/carbot-pcb1-attached.json" tmp/eda-native-review/workspace-copy/review.eprj3 725ddae5-8b04-4100-ae4a-3241ac9edfb4
```

| 入口 | 观测 |
| --- | --- |
| 新副本 headless=true、false | 分别 20.852、22.625 s，均在 DRC 前返回 BRIDGE_NOT_READY，命令空间在 20 s 内未就绪。HTTP 连接可用。 [回包](evidence/pcb1-native-rerun.json) |
| 现有独立可见窗口首次附着 | session.list 路径匹配且 JS 返回 42。openDocument 的 invoke 预算 22 s，实际返回 REQUEST_TIMEOUT（内部 21.75 s），后续结果可能被丢弃。此处超时发生在打开 PCB 阶段。 [回包](evidence/pcb1-native-attached.json) |
| 现有可见窗口二次附着 | 先读活动 UUID，尝试复用已有 tab。确认 activate=true、ready=true、活动 PCB1 及自定义配置2 后才启动详检。详检预算 300,000 ms，HTTP 315 s。300.618 s 收到 REQUEST_TIMEOUT（内部 299.75 s），缓存从旧 passed 到 checking，时间戳 1796654544146 未变。没有完成回包。 [回包](evidence/pcb1-native-extended.json) |
| 后续缓存 | state=failed，checkedAt=1796655783090，totalCount=0、failedItems=0、空明细，无分组。该缓存证明状态变化，实际违规计数未知。 [回包](evidence/pcb1-native-later-cache.json) |
| 延迟取回探针 | 计划把 Promise 完成结果保留在渲染进程，绕开 MCP 的单次等待上限。会话能确认活动板，但读规则集时返回 SESSION_DEAD / render-process-gone: oom，延迟调用未启动。 [回包](evidence/pcb1-native-deferred.json) |
| 桌面入口 | Orca Computer Use 探测 EDA 窗口被 Windows 拦截 runtime.ps1，错误为 accessibility_error / ScriptContainedMaliciousContent。 [窗口](evidence/pcb1-gui-window.json) · [能力](evidence/pcb1-gui-capabilities.json) |

**结论**　PCB1 完整原生 DRC 未取到。能验证的是原规则集、活动板、执行进入 checking、MCP 超时、后续 failed 缓存和渲染器 OOM。待独立会话或运行资源恢复后复跑，保存原生完成事件、各分类和明细。GUI 可选择「设计 → 检查 DRC」。若用「检查 DRC（自定义）」分阶段定位资源消耗，记录每次覆盖组与剩余组，每组完成后才能汇总。 [EDA 官方 DRC 指南](https://prodocs.lceda.cn/cn/pcb/design-check-drc/)

## CHECKFLOATPIN 逐脚处置

对照原生返回的 10 个 primitive、SHA 固定主控图的符号脚名与 NO_CONNECT 标记、PCB1 PAD_NET 和采购 BOM。下表十脚均存在实际焊盘且 PAD_NET 为空。空网只证明设计文件中的电气开路，机械脚定性以原厂针座的触点数和侧边焊片位置为依据。 [静态逐脚抽取](evidence/pin-review.csv)

| 位号脚 | 分类 | 证据与处置 |
| --- | --- | --- |
| J2.4 | 信号触点实际开路，功能待资料 | PCB 实例 71743cded05077f8 pad4。主控图名称 TP1，无此脚 NC 标记。需锁定配对显示模组/FPC 原始图和 pin-1 对接方向，确认模组端 TP1 是内部测试、应悬空还是必接信号。保留待查告警。 |
| J2.18 | 设计意图为 NC，仍待显示模组资料确认 | 同实例 pad18，符号名 NC，无有效 NC 标记。用准确显示模组接口表确认后补显式 NC。 |
| J9.7 | 机械固定 | Molex 505578-0671，第一个固定片 e18，1–6 才是触点。更新库中机械脚分类，或按库规则显式标注机械 NC。 |
| J9.8 | 机械固定 | 同件另一固定片 e17，同处置。 |
| J3.3 | 机械固定 | JST B2B-PH-SM4-TB(LF)(SN) 的第一焊片 e12。两触点是 .1 SPKP / .2 SPKN。更新为机械脚并保留固定焊盘。 |
| J3.4 | 机械固定 | 同件另一焊片 e13。按同规则处置，焊片不接扬声器输出或任意地。 |
| MK1.3 | 机械固定 | JST BM02B-GHS-TBT(LF)(SN) 第一焊片 e11；.1 M1OUT / .2 GND。 |
| MK1.4 | 机械固定 | 同件另一焊片 e12。 |
| MK2.3 | 机械固定 | 同型号第一焊片 e11；.1 M2OUT / .2 GND。 |
| MK2.4 | 机械固定 | 同件另一焊片 e12。 |

J2 的 24 个触点和额外 25–28 固定焊盘在源库分开。历史接线图标 PY206-W38-V2 转接板，零售同型号目录标 24PIN，但两者都缺 FPC 逐触点定义。 [历史屏幕接线](../2026-11-14-实物接线图-屏幕页.png) · [模组公开目录](https://www.ruten.com.tw/item/22635519662962/)通用连接器资料可辅助确认触点身份，无法确定显示模组义务。J9 另有 .5/.6 信号位置带真实 NO_CONNECT，均未在本次告警列表内。MK1/MK2 两对固定焊片同步更新同一库；修正后重跑原理图原生规则，确认有证据的项目收敛而 J2 待查项得到处置。 [原生明细](evidence/schematic1-retry.json) · [J2 系列库](https://lceda.cn/component/e1f23a50ba0a4ef2b1ebb1de7916ea2a) · [Molex 505578 系列原厂图](https://www.molex.com/content/dam/molex/molex-dot-com/products/automated/en-us/salesdrawingpdf/505/505578/5055780971_sd.pdf) · [JST PH 图 pp.2–3](https://www.jst.com/wp-content/uploads/2025/06/ePH.pdf) · [JST GH 图 pp.2–3](https://www.jst-mfg.com/product/pdf/eng/eGH.pdf)

## U15 ATTRMATCHCODE

P1 原生告警指向 U15/$1I114。原理图实例 `45660e3958a8ae39` 的器件为 TPS259530DSGR，PCB2 实例 `20d521c044ffb50e` 的 DeviceName 一致，采购 BOM 锁定 TI TPS259530DSGR/C2155775。PCB 共享封装标题含 `TPS259571DSGR`。两型号 TI DSG WSON-8 的顶视编号和 GND EP 相同，但 530 为 5.7 V 档箝位及 TSD 锁断，571 无过压箝位且自动重试。TI §7.5 在 10 mA 条件对 53x 给出 5.2/5.45/5.7 V，详设按工作条件取上限，保留型号差别。 [原生明细](evidence/schematic2-retry.json) · [TI TPS2595 Rev.C pp.3–4、7 及 DSG0008 land pattern](https://www.ti.com/lit/ds/symlink/tps2595.pdf) · [采购码目录](https://www.lcsc.com/product-detail/C2155775.html)

| 脚 | TI / P1 符号 | PCB2 焊盘号与网络 |
| --- | --- | --- |
| 1 | dVdt | 1 e15 空网，P1 显式 NC，等效最快斜率，J7 候选预留电容 |
| 2 | EN/UVLO | 2 e16 EN_DIV，接 R53/R54 |
| 3 | IN | 3 e17 VBUS_RAW |
| 4 | IN | 4 e18 VBUS_RAW |
| 5 | OUT | 5 e19 VBUS，接 U13 IN1 |
| 6 | FLT 开漏 | 6 e20 空网，P1 显式 NC，候选采 fault |
| 7 | ILM | 7 e21 U15_ILM，R52 681 Ω |
| 8 | GND | 8 e22 GND |
| EP | GND 散热 | 9 e23 GND，库编号为 9，原厂逻辑表记 PAD |

封装源两排各四脚，针距约 0.50 mm，行中心距 1.90 mm，1–8 铜盘 0.25 × 0.50 mm，中央 EP 0.90 × 1.60 mm；板顶层按 TI 顶视编号旋转放置。电气映射对齐；焊膏分窗、散热铜和过孔、Pin 1 丝印和装配库实物方向仍应在制造复审中量定。处置为保持 530 采购码，给其关联无具体芯片型号的 TI DSG0008 封装或受控的 530 专用封装，重新绑定后对比编号、几何、铜与 EMC/热用途，复跑 ATTRMATCHCODE，查明告警具体比对字段后再关闭。
