# 诊断 A/B 黑屏定位验证记录

日期：2026-11-19
目的：在已确认“烧录后黑屏”和“WiFi=1 运行中黑屏”之后，分离 WiFi 射频、时间/状态栏和 WiFi=1 代码路径。

> **2026-11-20 更正**：同一 Diag A 冻结镜像重烧后，在 15 秒断电、190 秒观察条件下 **2/2 一直亮**，早期 A 的 2/2 黑屏没有复现。因此“WiFi 射频和时间/状态栏都不是必要条件；问题落在 WiFi=1 编译路径本身”中的后半句不成立；A 的黑屏更可能来自早期断电/面板状态或首启黑屏。B 的 30–60 秒黑屏只测过一次，也需要在相同协议下重测。详见 `hardware-tests/diagA-reflash-consistency-20261120-01/validation.md`。

## 结论

**WiFi 射频和时间/状态栏都不是黑屏的必要条件；问题落在 WiFi=1 编译路径本身。**

- 诊断 A 保留 WiFi=1 代码和内存占用，但完全不启动网络；连续两次整机重上电后仍然黑屏。
- 诊断 B 正常联网，但关闭时间/状态栏更新；重上电后仍在约 30–60 秒变黑。
- 两次诊断的串口都持续输出 FaceView 眨眼和声源换向，设备没有崩溃、重启或 Brownout。
- 串口没有 `Display off`、`Set brightness to 0` 或面板 sleep 命令。
- 因此可以排除：
  - “必须有 WiFi 射频才会黑”；
  - “必须是顶部时间/状态栏才会黑”。
- 剩下的差异集中在 WiFi=1 编译时的 idle 代码路径（`CAR_ROBOT_ENABLE_WIFI=1` 走了通用 idle 分支），或代码/链接/内存布局。A 的空闲 SRAM 为 153,143 字节，和 WiFi=0 接近，单纯 SRAM 耗尽的可能较低，但 DMA/PSRAM/链接布局仍未排除。

## 诊断镜像

| 项目 | 诊断 A | 诊断 B |
|---|---|---|
| `CAR_ROBOT_ENABLE_WIFI` | 1 | 1 |
| `CAR_ROBOT_DIAG_SKIP_NETWORK` | 1 | 0 |
| `CAR_ROBOT_DIAG_SKIP_CLOCK` | 0 | 1 |
| 网络 | 不启动 | 正常联网 |
| 时间/状态栏 | 无网络时间 | 关闭时间更新 |
| 构建 | `Project build complete`，`CHILD_EXIT_CODE=0`，stderr 0 字节 | 同左 |
| `xiaozhi.bin` | 2,628,128 字节，SHA256 `dd8eeec3d70a9110c2f2a53582475c9e8350d17a73fdbc14918843a3f15ddc72` | 2,620,640 字节，SHA256 `3efe8661e40e9209fb9b220f5bad91cd2d01e66207fe40e8ff2e60002d13a3fa` |
| 冻结目录 | `hardware-tests/diagA-no-network-20261119-01` | `hardware-tests/diagB-no-clock-20261119-01` |

## 上板结果

| 镜像 | 重上电后观察 | 屏幕 | 串口 |
|---|---|---|---|
| A 第 1 次 | 200 秒后查看 | 已黑 | FaceView 持续；无 WiFi 日志；`System time not set` 每秒出现；free SRAM 153,143 |
| A 第 2 次 | 全程盯 190 秒 | 从重上电起一直黑 | 同上；无 Brownout、无重启、无 Display off |
| B 第 1 次 | 全程盯 190 秒 | 约 30–60 秒变黑 | WiFi 正常；无 `System time not set`（时间更新已关闭）；free SRAM 92,943；无 Brownout |

说明：A 第 1 次没有全程盯着，只能确认 200 秒时已黑；A 第 2 次是全程观察，确认从重上电起就是黑屏。

## 烧录

- 偏移：`0x0 / 0x8000 / 0xd000 / 0x20000 / 0x800000`
- A、B 各一次：`CHILD_EXIT_CODE=0`，5 个区 `Wrote`、5 个 `Hash of data verified`
- 烧录 stderr：111 字节，仅 esptool deprecated 包装器告警
- 未全片擦除，未读取或改动 NVS/eFuse
- 烧录后均按要求整机断电重上电后再观察

## 代码差异

WiFi=1 与 WiFi=0 在 `Application::HandleStateChangedEvent()` 的 idle 分支不同：

WiFi=0 分支：

- `display->SetStatus("")`
- `display->SetChatMessage("system", "")`
- `SetEmotion("neutral")`
- `EnableVoiceProcessing(false)`
- `EnableWakeWordDetection(false)`

WiFi=1 通用分支：

- `display->SetStatus(STANDBY)`（显示“待机”）
- `display->ClearChatMessages()`
- `SetEmotion("neutral")`
- `EnableVoiceProcessing(false)`
- `EnableWakeWordDetection(true)`

诊断 A 没有网络、没有时间，仍然黑屏，因此下一轮应优先验证这组 idle 差异，尤其是 `EnableWakeWordDetection(true)` 和 `ClearChatMessages()`/`SetStatus()`。

## 下一步

1. **诊断 C**：WiFi=1、跳过网络，但强制走 WiFi=0 的 idle 分支（空白状态、`SetChatMessage`、关闭唤醒词）。
   - 若 C 一直亮：问题在通用 idle 分支的三处差异之一。
   - 若 C 仍黑：问题在 WiFi=1 的代码/链接/内存布局，而不是 idle 分支。
2. 若 C 通过，再做 **诊断 D**：保留 WiFi=0 idle 分支，但单独打开唤醒词检测，区分“唤醒词/AFE”与“状态栏/聊天清空”。
3. 每次烧录后仍然必须整机断电重上电，再观察至少 3 分钟；烧录后首次启动黑屏是独立问题，不能作为本轮判据。
4. 屏幕稳定前不要继续激活、BOOT 对话和声音验证；当前保持 `CAR_ROBOT_ENABLE_WIFI 0`。

## 收尾

- 诊断结束后重新烧录 WiFi=0 常亮镜像；烧录后断电 3 秒再上电仍然黑屏，断电 **15 秒**再上电后恢复，屏幕显示表情。
- 说明烧录后的面板状态不能只靠 3 秒断电保证释放；后续测试统一使用 15 秒以上断电，或先确认屏幕已亮再开始计时。
- 当前板子已恢复为 WiFi=0 镜像，屏幕正常。

## 边界

- 串口中的 WiFi SSID、设备 IP 和主机名已替换为占位符；原始日志仍在 `tmp/`。
- 未修改触摸、`face_view`、云协议实现或欠压检测。
- 未读取或改动 NVS/eFuse。
- 本轮只做 A/B 屏幕定位，没有继续语音对话验证。
