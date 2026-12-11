# PCB1 独立 DRC 与 U15 绑定复核

基线 `29933531a5037309c9ed4f5bcc8b96761a20049f`。本轮交付独立运行阻塞证据和 U15 可审查差异。PCB1 完整原生 DRC、U15 原生重开及告警复检均待执行。

## PCB1 独立运行条件

### 2026-12-08 本机窗口复核

本机先后测到物理可用 2,005 MiB 和 1,464 MiB，后者为 07:15:25（Asia/Shanghai），当时已提交 31,262,662,656 B、提交上限 63,384,268,800 B，余 30.01 GiB。仅有当前用户的交互会话，11 个运行中 LCEDA Pro 进程均属此用户和会话，其中 9 个命令行标注现用 `LCEDA-Pro/cache.x64.3`，包括既有 `--owner` 渲染器。同版安装仍为 `4.1.126.e878aa07.837f8b`，MCP `127.0.0.1:3030` 归现有 PID 17184。启用本地帐号的存在无法证明有可用的独立 EDA 会话。独立用户、缓存、配置、数据库和 IPC 均未通过核验，物理余量还会下降。**本轮未启动或附着 EDA，PCB1 完整原生 DRC、U15 重开、六字段对照和复检均待执行。**

只读复核项目原稿 PCB1 SHA-256 为 `58d2480c15a46d4dba6e4d3e5a67337b994da642efd845c38a9b5e1fb40e1763`，与目标一致。工作区正式版同名文件 SHA-256 为 `5fa96e9d8d5f1ffacd1c1d7727bcbd96a6657017e027ffe40c754a7fe17edbbc`，后续从已验证的原稿制作一次性副本并复核哈希。原稿 PCB2/P1、U15 差异补丁和既有候选副本的哈希均与下文基线相符。

**建议下一窗口为 2026-12-08 12:30–14:00（Asia/Shanghai，未排定）。** 协调者只需确认本机可闲置一段时间并提供已有、可用的独立 Windows 标准用户会话，凭据由用户自行输入。请用户自行决定何时释放可暂停的重负载；现有应用由用户控制。拟用该账户下的本地临时副本、专用 EDA 用户配置以及单独 MCP 端口。开跑前核验 SID/会话、工程与缓存/配置/数据库的实际路径、应用所有者标记、命名管道归属及端口进程树，确保原生入口只见副本。重测物理可用与提交余量、确认低负载且余量稳定。建议以物理可用约 6 GiB 作为本机试跑的保守排程目标，依据是上轮渲染器约 1 GiB 私有内存时仍发生 OOM，完整 DRC 峰值未知。以运行采样和退出原因校正，若无法留足余量或入口仍共享，协调者另约窗口。本轮未设轮询或定时。

2026-12-07 晚间（UTC+08）本机有 15.53 GiB 可见物理 RAM，Windows commit 上限为 68,213,731,328 B（63.53 GiB）。首轮内存计数器为 433 MiB 可用、55,234,711,552 B 已提交、12,979,019,776 B 提交余量。同期 OS 快照最低仅 132,136 KiB（129 MiB）空闲物理内存。`23:20:12` 复测只有 228 MiB 可用、12.32 GiB 提交余量。`23:24:09–12` 连续四次为 1,102、1,086、1,101、1,146 MiB 可用，提交余量为 14.87–14.91 GiB。现有渲染器 PID 13136 的 private bytes 已达约 1,016 MiB。提交余量无法代替持续的物理内存余量，上一轮也没有记录完整 DRC 的峰值。

安装目录 `C:/Program Files/lceda-pro` 的 `resources/app/version.txt` 为 `4.1.126.e878aa07.837f8b`，运行中 Crashpad 标注 `4.1.126.e878aa07`，Electron 标注 `41.2.1-jlc-sa-win-x64.6`。`127.0.0.1:3030` 监听者 PID 17184 是 MCP 入口 PID 27012 的 CLI 子进程。进程命令行显示，PID 27012 的 GPU 与网络进程和既有 `--owner` PID 6376 的渲染器共用 `%LOCALAPPDATA%/LCEDA-Pro/cache.x64.3`。安装包的 `app.js` 在普通启动中以 home 派生该缓存目录并调用 `app.setPath("userData", …)`，另有 Documents 派生的 `LCEDA-Pro/config.json`、`database/web.db` 和项目目录。CLI 在启动 MCP 后以应用名和 user-data 路径散列定位本机命名管道。改 MCP 端口只能区分 HTTP 监听，单独项目目录或仅加 Chromium 参数尚不能证明隔离。当前未确认同版独立进程和独立配置下可工作的原生入口，本轮仅读取进程、监听、计数器、事件和安装包，未启动或附着 EDA。

上轮两个新副本窗口在 20 s 内均缺命令空间，返回 `BRIDGE_NOT_READY`。可见副本与正式工程同在 `session.list`。可见副本的 JS 与活动 PCB1 后来就绪，原生详检进入 `checking`，在 300.618 s 返回 MCP 超时，后续缓存为 `failed`，在延迟探针读规则时可见 `SESSION_DEAD / render-process-gone: oom`。安装代码显示该错误取自 Electron 的 renderer 退出原因。Windows 系统事件 2004 于 `23:07:37.304` 另记录系统低虚拟内存，列出的主要占用为 AIBroker 16,026,120,192 B、两个 rustc 进程各 3,797,049,344 B 与 3,477,999,616 B。该事件晚于 failed 缓存时间 `23:03:03.090`，只能辅助判断同一时段存在系统资源压力，无法判定是渲染器堆上限、系统提交不足或其它分配问题首先触发 OOM。上轮缓存空计数没有完整归类明细。 [新副本回包](evidence/pcb1-native-rerun.json) · [附着列表](evidence/pcb1-native-attached.json) · [详检启动](evidence/pcb1-native-extended.json) · [缓存](evidence/pcb1-native-later-cache.json) · [OOM 回包](evidence/pcb1-native-deferred.json)

请项目方安排本机低负载窗口并提供独立 Windows 用户配置，或明确授权项目内的同版专用环境。建议以至少 32 GiB RAM 的空闲环境作为起点，开跑前实测可用 RAM/commit，运行中采样全机提交和 EDA 树的 private bytes/工作集。这个容量是排障建议，所需峰值待首次完整运行测定。确认独立用户的缓存、配置、数据库和 IPC/进程树后，先打开一次性工程副本并确认当前文档 UUID `48339909dc065e1a`、规则 `自定义配置2`，再用同版 GUI 原生「设计 → 检查 DRC」或已确认独立就绪的原生入口检查。PCB1 输入 SHA-256 为 `58d2480c15a46d4dba6e4d3e5a67337b994da642efd845c38a9b5e1fb40e1763`。保留明确完成状态、完整规则覆盖、各分类计数、明细及运行前后输入哈希。若再次退出，保留 Electron 退出原因、退出时间与当时采样。

## U15 可审查差异

安装的原理图模块通过 `sch/getDeviceStandardizationWaitDeterminedRes` 调用器件标准化。UI 模块按 Supplier Part 查询系统库，逐项比较 Supplier Part、Supplier、Comment、Footprint、Manufacturer Part、Manufacturer。其中 Footprint 取当前实例解析出的封装名，对照供应商器件的封装显示名。原生明细只给出 U15/$1I114，因此 C2155775 的原生六字段对照仍需取回。正式型号与采购码为 TI TPS259530DSGR / C2155775。草稿 P1 的 U15 实例 `45660e3958a8ae39` 中 `Footprint` 和 `FootprintName` 均为空。内嵌 TPS259530 器件与 PCB2 U15 均已引用本地封装 UUID `40fcefd0c32dfb36`。 [上轮原生告警](evidence/schematic2-retry.json)

差异草案从 P1 内嵌器件恢复这两条实例字段，其中 `Footprint` 写入实际 UUID，`FootprintName` 复用同一对象的元数据；共享封装标题原样保留。补丁 SHA-256 为 `4adb2d506e7dd22f4d30897b0062d69ec75d99d813d2b60463a6821bd033e3df`。隔离副本已通过 `git -c core.autocrlf=false apply --unidiff-zero` 的应用前核验、应用及反向核验。磁盘重读和逐条 JSON 对比只出现预期的两条记录变化。将原项目目录结构复制到独立位置后再审阅或试用；证据所列临时副本已应用差异。P1 原始 SHA-256 为 `9d7e21d2aff0f8308dc5c094d0b7a43e858c80dbbdf2de3263832848496c11e8`，候选为 `05588d72d7733cefac1f3d475b52023a464bfc9ea1a6468204e52dcf60992087`。 [差异草案](evidence/u15-binding-draft.patch) · [逐文件静态证据](evidence/u15-binding-static.json)

隔离副本中 PCB2 整文件 SHA-256 仍为 `f5b17d652b833233957f08b4586745c8068006e5d05ff3fcf97a220c9d132edf`，因此焊盘、铜、形状与位置字节相同。U15 仍为顶层、坐标 (580, 365)、0°；1–9 网络依次为空、EN_DIV、VBUS_RAW、VBUS_RAW、VBUS、空、U15_ILM、GND、GND，9 为 EP。用户草稿快照中 10 个源文件前后哈希相同，当前隔离工作区受 Git 跟踪的 130 个正式 EDA/CAD 文件前后哈希相同。

独立环境就绪后以同版打开及重开候选，确认 U15 器件、采购码、封装、原理图连接和 PCB2 同步预览，复跑 P1 严格原生 DRC，确认标准化已取得 C2155775 对照项且 U15 告警收敛。若仍报错，按六字段实际差异决定原生修订并再比较 PCB2 九脚、EP、位置、焊盘和铜。原生重开与复检完成前，U15 保持待验证。屏脚、SKU、最终限流仍待定。
