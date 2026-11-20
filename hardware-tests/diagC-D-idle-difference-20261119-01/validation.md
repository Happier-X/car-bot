# 诊断 C/D：idle 分支差异定位记录

日期：2026-11-19
目的：在 A/B 排除 WiFi 射频和时间栏之后，进一步缩小 WiFi=1 idle 分支中导致黑屏的具体差异。

> **2026-11-20 后续更正**：E3/E4 也是 2/2 常亮，且重烧 Diag A 后 2/2 常亮。C/D 说明三处 idle 差异不足以解释黑屏；早期“剩余候选”不再成立。详见 `hardware-tests/diagA-reflash-consistency-20261120-01/validation.md`。

## 结论

**强制 idle 走 WiFi=0 行为后，屏幕稳定；单独打开唤醒词检测仍然稳定。**

- 诊断 C：WiFi=1 代码、跳过网络、idle 强制使用 WiFi=0 行为（空白状态、`SetChatMessage("system","")`、关闭唤醒词）。重上电后观察 190 秒，**一直亮**。
- 诊断 D：在 C 基础上只打开唤醒词检测。重上电后观察 190 秒，**仍然一直亮**。
- 因此“唤醒词/AFE”不是黑屏原因。
- 剩余差异只在两条显示路径：
  1. `SetStatus(STANDBY)` 显示“待机”文字；
  2. `ClearChatMessages()` 清空聊天气泡。
- WiFi=1 原始 idle 分支是：`SetStatus("待机")` + `ClearChatMessages()` + 唤醒词开；C/D 已排除唤醒词，所以下一步只需分离前两条。

## 诊断镜像

| 项目 | C | D |
|---|---|---|
| `CAR_ROBOT_ENABLE_WIFI` | 1 | 1 |
| `CAR_ROBOT_DIAG_SKIP_NETWORK` | 1 | 1 |
| `CAR_ROBOT_DIAG_WIFI0_IDLE` | 1 | 1 |
| `CAR_ROBOT_DIAG_WAKE_WORD` | 0 | 1 |
| idle 状态文字 | 空白 | 空白 |
| 聊天 | `SetChatMessage("system","")` | 同左 |
| 唤醒词 | 关 | 开 |
| 构建 | `Project build complete`，`CHILD_EXIT_CODE=0`，stderr 0 字节 | 同左 |
| `xiaozhi.bin` | 2,628,240 字节，SHA256 `8af30d4732bea1e49f6a2dd911e416567503cc07929381502350d7f2068e9248` | 2,628,240 字节，SHA256 `16714cf6179c2436e7fe15d65dd7761a911a77b7af06ea79109750a3e8019cef` |
| 冻结目录 | `hardware-tests/diagC-wifi0-idle-20261119-01` | `hardware-tests/diagD-wake-word-20261119-01` |

## 上板结果

| 镜像 | 观察 | 屏幕 | 串口 |
|---|---|---|---|
| C | 断电 15 秒后上电，全程盯 190 秒 | 一直亮 | FaceView 持续；无 WiFi；`System time not set`；free SRAM 154,971；无 Brownout、无 Display off |
| D | 断电 15 秒后上电，全程盯 190 秒 | 一直亮 | FaceView 持续；无 WiFi；`System time not set`；free SRAM 153,143；无 Brownout、无 Display off |

两次都没有出现 Brownout、重启、Guru Meditation 或 Backtrace。

## 烧录

- 偏移：`0x0 / 0x8000 / 0xd000 / 0x20000 / 0x800000`
- C、D 各一次：`CHILD_EXIT_CODE=0`，5 个区 `Wrote`、5 个 `Hash of data verified`
- 烧录 stderr：111 字节，仅 esptool deprecated 包装器告警
- 未全片擦除，未读取或改动 NVS/eFuse
- 每次烧录后均断电 15 秒再上电，再开始观察

## 判断

已排除：

- WiFi 射频；
- 时间/状态栏时间更新；
- 唤醒词/AFE；
- 固件崩溃、ESP32 Brownout、固件主动关屏。

剩余候选：

- `SetStatus(STANDBY)`：在顶部状态栏写入“待机”；
- `ClearChatMessages()`：清空聊天气泡，可能触发整屏/局部刷新路径。

## 下一步

1. **诊断 E1**：C 的基础上只把状态文字改成 `SetStatus(STANDBY)`，聊天仍用 `SetChatMessage`，唤醒词保持关闭。
   - 若黑：问题在状态栏文字/刷新路径。
   - 若亮：问题不在状态文字。
2. **诊断 E2**：C 的基础上只把聊天改成 `ClearChatMessages()`，状态保持空白，唤醒词关闭。
   - 若黑：问题在清空聊天气泡/刷新路径。
   - 若亮：两条都排除，需要重新检查原始 WiFi=1 分支是否还有未注意的差异。
3. 每次烧录后仍然必须断电 15 秒以上再观察至少 3 分钟。
4. 找到具体触发点后再决定是修显示刷新、改 idle 行为，还是调整面板初始化；不要用关闭欠压检测绕过。

## 当前状态

- 板子当前运行诊断 D（WiFi=1 代码、无网络、屏幕常亮），屏幕正常。
- 固件源码已恢复 `CAR_ROBOT_ENABLE_WIFI 0`，诊断开关默认全部关闭。
- 本轮只做屏幕定位，没有继续激活、BOOT 对话或声音验证。

## 边界

- 未修改触摸、`face_view`、云协议实现或欠压检测。
- 未读取或改动 NVS/eFuse。
- 原始串口日志仍在 `tmp/`；本记录保留副本。
