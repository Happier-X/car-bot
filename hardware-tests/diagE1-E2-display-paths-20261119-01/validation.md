# 诊断 E1/E2：状态栏文字与清空聊天的单独对照

日期：2026-11-19
目的：在 C/D 排除唤醒词之后，分别验证 WiFi=1 idle 分支剩下的两条显示差异：
1. `SetStatus(STANDBY)` 显示“待机”；
2. `ClearChatMessages()` 清空聊天气泡。

> **2026-11-20 后续更正**：E3/E4 组合也 2/2 常亮，重烧 Diag A 也 2/2 常亮。状态文字和清空聊天不是黑屏触发点；早期“组合路径”不再成立。详见 `hardware-tests/diagA-reflash-consistency-20261120-01/validation.md`。

## 结论

**E1 和 E2 单独运行都一直亮，没有黑屏。**

- E1：只把状态文字改成“待机”，聊天仍用 `SetChatMessage("system","")`，唤醒词关闭 → 用户观察 190 秒，屏幕一直亮。
- E2：只把聊天改成 `ClearChatMessages()`，状态保持空白，唤醒词关闭 → 用户观察 190 秒，屏幕一直亮。

因此不能把黑屏归因于“状态栏文字”或“清空聊天”中的任何单独一条。原始 WiFi=1 idle 分支是三条同时发生的：状态文字 + 清空聊天 + 打开唤醒词。C/D/E1/E2 分别只验证了其中一条或两条，剩下最可能的是三条组合，或仍未发现的代码/时序差异。

## 配置

| 项目 | E1 | E2 |
|---|---|---|
| `CAR_ROBOT_ENABLE_WIFI` | 1 | 1 |
| `CAR_ROBOT_DIAG_SKIP_NETWORK` | 1 | 1 |
| `CAR_ROBOT_DIAG_WIFI0_IDLE` | 1 | 1 |
| `CAR_ROBOT_DIAG_WAKE_WORD` | 0 | 0 |
| `CAR_ROBOT_DIAG_STANDBY_STATUS` | 1 | 0 |
| `CAR_ROBOT_DIAG_CLEAR_CHAT` | 0 | 1 |
| 状态文字 | `SetStatus(STANDBY)` | 空白 |
| 聊天 | `SetChatMessage("system","")` | `ClearChatMessages()` |

## 构建与镜像

| 项目 | E1 | E2 |
|---|---|---|
| 构建 | `Project build complete`，`CHILD_EXIT_CODE=0`，stderr **0 字节** | 同左 |
| `xiaozhi.bin` | 2,628,240 字节，SHA256 `339e4f63...55915fea` | 2,628,224 字节，SHA256 `d71f542d...a060983` |
| 冻结目录 | `hardware-tests/diagE1-standby-status-20261119-01` | `hardware-tests/diagE2-clear-chat-20261119-01` |

## 烧录

- 偏移：`0x0 / 0x8000 / 0xd000 / 0x20000 / 0x800000`
- E1、E2 各一次：`CHILD_EXIT_CODE=0`，5 个区 `Wrote`、5 个 `Hash of data verified`
- 烧录 stderr：111 字节，仅 esptool deprecated 包装器告警
- 未全片擦除，未读取或改动 NVS/eFuse
- 每次烧录后均断电 15 秒再上电

## 上板结果

| 镜像 | 用户观察 | 串口 |
|---|---|---|
| E1 | 190 秒一直亮 | 捕获约 121 秒；FaceView 持续；无 WiFi；`System time not set`；free SRAM 154,971；无 Brownout、无 Display off |
| E2 | 190 秒一直亮 | 捕获 330 秒；FaceView 持续；无 WiFi；`System time not set`；free SRAM 154,971；无 Brownout、无 Display off |

两次串口都没有 Brownout、重启、Guru Meditation 或 Backtrace。

## 判断

已排除单独触发：

- WiFi 射频；
- 时间/状态栏时间更新；
- 唤醒词/AFE（D 单独打开仍亮）；
- 状态栏“待机”文字（E1 单独打开仍亮）；
- `ClearChatMessages()`（E2 单独打开仍亮）。

仍未排除：

- 状态文字 + 清空聊天 + 唤醒词三条同时发生；
- 三条组合导致的刷新时序或内存布局差异；
- 原始 WiFi=1 idle 分支中尚未注意的其他差异。

## 下一步：联合确认

1. **E3**：C 基础上同时打开状态文字和清空聊天，唤醒词关闭。
   - 若黑：两条显示动作组合即可触发。
   - 若亮：显示动作组合不是充分条件。
2. **E4**：E3 再打开唤醒词，即完全还原原始 WiFi=1 idle 分支（仍跳过网络）。
   - 若黑：三条组合复现，可锁定为组合路径。
   - 若亮：说明黑屏还依赖网络/时间/其他未复现因素，需要重新对比原始 WiFi=1 镜像与当前 E4 的完整差异。
3. 每次烧录后仍然断电 15 秒以上，观察至少 190 秒。
4. 不用关闭欠压检测或改面板初始化来绕过；先确定触发条件。

## 当前状态

- 板子当前运行诊断 E2（WiFi=1 代码、无网络、屏幕常亮）。
- 固件源码已恢复 `CAR_ROBOT_ENABLE_WIFI 0`，所有诊断开关默认关闭。
- 本轮没有继续激活、BOOT 对话或声音验证。

## 边界

- 未修改触摸、`face_view`、云协议实现或欠压检测。
- 未读取或改动 NVS/eFuse。
- 原始串口日志仍在 `tmp/`；本记录保留副本。
