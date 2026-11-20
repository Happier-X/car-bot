# 诊断 E3/E4：显示动作组合与原始 idle 还原

日期：2026-11-19
目的：在 E1/E2 单独排除“状态文字”和“清空聊天”后，验证：
1. E3：两条显示动作同时发生是否足够触发黑屏；
2. E4：完全还原原始 WiFi=1 idle 行为是否复现黑屏。

每个镜像烧录一次，各做 2 次整机断电 15 秒后的冷启动，每次观察 190 秒。

> **2026-11-20 后续更正**：重烧同一 Diag A 冻结镜像后 2/2 常亮，早期 A 的 2/2 黑屏没有复现。因此 A/E4 的差异不是黑屏根因，更可能是早期断电/面板状态或首启黑屏。详见 `hardware-tests/diagA-reflash-consistency-20261120-01/validation.md`。

## 结论

**E3 两次都亮，E4 两次也都亮。**

- E3：`SetStatus(STANDBY)` + `ClearChatMessages()`，唤醒词关闭 → 2/2 一直亮。
- E4：E3 再打开唤醒词，行为上等于原始 WiFi=1 idle → 2/2 一直亮。
- 因此，在当前构建和 15 秒断电协议下，“原始 idle 行为”本身不足以复现黑屏。
- 这与之前 Diag A 的 2/2 黑屏冲突；E4 虽然行为等价，但不是逐字相同：
  - E4 少了原始分支的 `last_error_message_.empty()` 判空；
  - E4 在 `SetEmotion` 前多了一行 `ESP_LOGI`，可能改变刷新时序。
- E4 第 1 次启动串口出现 `AFE_CONFIG: wakenet model not found`，说明这次唤醒词模型没有加载成功；因此 E4 不能作为“唤醒词有效参与”的可靠证明。

## 配置

| 项目 | E3 | E4 |
|---|---|---|
| `CAR_ROBOT_ENABLE_WIFI` | 1 | 1 |
| `CAR_ROBOT_DIAG_SKIP_NETWORK` | 1 | 1 |
| `CAR_ROBOT_DIAG_WIFI0_IDLE` | 1 | 1 |
| `CAR_ROBOT_DIAG_STANDBY_STATUS` | 1 | 1 |
| `CAR_ROBOT_DIAG_CLEAR_CHAT` | 1 | 1 |
| `CAR_ROBOT_DIAG_WAKE_WORD` | 0 | 1 |

## 构建与镜像

| 项目 | E3 | E4 |
|---|---|---|
| 构建 | `Project build complete`，`CHILD_EXIT_CODE=0`，stderr **0 字节** | 同左 |
| `xiaozhi.bin` | 2,628,224 字节，SHA256 `4715d3a7...e53f4b50` | 2,628,240 字节，SHA256 `3833191f...df5ca5dc` |
| 冻结目录 | `hardware-tests/diagE3-display-combo-20261119-01` | `hardware-tests/diagE4-original-idle-20261119-01` |

## 烧录

- 偏移：`0x0 / 0x8000 / 0xd000 / 0x20000 / 0x800000`
- E3、E4 各烧录一次：`CHILD_EXIT_CODE=0`，5 个区 `Wrote`、5 个 `Hash of data verified`
- 烧录 stderr：111 字节，仅 esptool deprecated 包装器告警
- 未全片擦除，未读取或改动 NVS/eFuse
- 每次冷启动前均断电 15 秒以上

## 上板结果

| 镜像 | 第 1 次 | 第 2 次 | 串口 |
|---|---|---|---|
| E3 | 一直亮 | 一直亮 | free SRAM 154,971；无 Brownout、无 Display off |
| E4 | 一直亮 | 一直亮 | free SRAM 153,143；无 Brownout、无 Display off；第 1 次有 `wakenet model not found` |

E3/E4 串口都持续 FaceView，状态进入 idle，没有重启、Guru Meditation 或 Backtrace。

## 与 Diag A 的矛盾

Diag A 是 WiFi=1 + 跳过网络，使用原始 idle 分支，当时记录为 2/2 黑屏。E4 行为上应等价，但本次 2/2 常亮。

可能解释：

1. 早期 Diag A 的断电时间或面板状态与本次不同；3 秒断电不足以释放面板状态，15 秒才够；
2. E4 与 A 的二进制布局不同，刷新/内存时序不同；
3. E4 少了判空、多了日志，恰好改变了关键时序；
4. 早期 A 的黑屏包含“烧录后首次启动黑屏”，与运行中变黑混在一起。

在完成 A/E4 同协议对照前，不能把黑屏归因于 idle 行为，也不能继续沿用“唤醒词已排除”的结论。

## 下一步

1. **重烧已冻结的 Diag A 镜像**（`hardware-tests/diagA-no-network-20261119-01`，SHA256 `dd8eeec3...f15ddc72`），在完全相同条件下做 2 次 15 秒冷启动、每次 190 秒。
   - A 仍黑：说明 A 与 E4 的代码/布局/时序差异是关键，下一步对比两者二进制与链接映射。
   - A 变亮：说明早期 A 的黑屏来自断电协议或首启面板状态，需要修正之前“WiFi=1 运行中必黑”的结论。
2. 若需要，再做 E5：完全照抄原始 idle 分支（无额外日志、保留判空），验证是否那行日志/判空改变了时序。
3. 在复现条件稳定前，不继续激活、BOOT 对话或声音验证；不通过关闭欠压检测绕过。

## 当前状态

- 板子当前运行 E4（WiFi=1 代码、无网络、屏幕常亮）。
- 固件源码已恢复 `CAR_ROBOT_ENABLE_WIFI 0`，所有诊断开关默认关闭。
- 本轮没有继续激活、BOOT 对话或声音验证。

## 边界

- 未修改触摸、`face_view`、云协议实现或欠压检测。
- 未读取或改动 NVS/eFuse。
- 原始串口日志仍在 `tmp/`；本记录保留副本。
