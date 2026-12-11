# PCB1 本机原生复跑即时核验

2026-12-08 07:27（UTC+08），隔离工作区分支 `docs/head-body-slip-ring-bench`，基线 `deb0c76b777047425a6aac708ea8b2340dcdc457`。本机即时放行条件未满足，PCB1 全量原生 DRC、U15 候选原生重开、六字段对照和 P1 原生复检均未执行。

| 只读检查 | 现场证据 |
| --- | --- |
| Windows 会话与身份 | `quser` 仅见 `zhf52` 的活动 console 1，`qwinsta` 另见系统 services 0。命令身份为 `happier-pc\zhf52`，进程也在会话 1。启用的 CodexSandboxOffline 和 CodexSandboxOnline 均未出现在交互会话清单。现场无已提供的独立标准用户会话。 |
| EDA 版本与缓存 | 安装版 `4.1.126.e878aa07.837f8b`。11 个 LCEDA Pro 进程均归 `zhf52` 会话 1，其中 9 个进程命令行标注 `LCEDA-Pro\cache.x64.3`，横跨 PID 27012 与 6376 两棵进程树。当前账户的该缓存目录存在。 |
| 配置、数据库与 IPC | 当前账户 Documents 下的 `LCEDA-Pro/config.json` 和 `LCEDA-Pro/database/web.db` 均存在。实测 `127.0.0.1:3030` 监听归 PID 17184（父进程 27012）。先前安装代码复核表明 CLI 命名管道由应用名和 user-data 路径散列定位。现场无独立进程树可回读配置、数据库、命名管道或端口归属，隔离未获证实。 |
| 物理与提交余量 | 07:27:05 的 Windows 性能计数器显示物理可用 1,590 MiB，已提交 31,466,811,392 B，上限 63,384,268,800 B，剩余 31,917,457,408 B（29.73 GiB）。物理余量低于此前约 6 GiB 的保守试跑参考值。完整 DRC 峰值未知，本次无法确认资源充足。 |

只读核对 SHA-256，两项均与派发目标一致。

- PCB1 原稿 `C:/code/car-bot/eda-project/bot/pcb/PCB1.epcb2` 为 `58d2480c15a46d4dba6e4d3e5a67337b994da642efd845c38a9b5e1fb40e1763`。
- 既有 U15 候选 `tmp/eda-native-review/u15-binding-review-k6qwd5yt/sch/Schematic2/P1.esch2` 为 `05588d72d7733cefac1f3d475b52023a464bfc9ea1a6468204e52dcf60992087`。

负责人只需提供一个已登录、可用的独立 Windows 标准用户会话，并自行释放本机负载，为试跑留出可用物理内存。复跑前在该会话核对 EDA 缓存、配置、数据库、命名管道与端口归属，并重测物理内存和 commit。原下午任务已撤销，本次即时核验没有启动或附着 EDA。 [既往隔离与 OOM 证据](PCB1独立DRC与U15绑定复核.md)
