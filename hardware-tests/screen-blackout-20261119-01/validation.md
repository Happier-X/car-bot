# 屏幕黑屏重复对照验证记录

日期：2026-11-19
目的：重复验证 WiFi=1 / WiFi=0 镜像在“烧录后不重新上电”和“整机断电重上电”两种状态下的屏幕表现，区分面板初始化/供电时序问题与 WiFi 路径问题。

> **2026-11-20 更正**：同一 Diag A 冻结镜像重烧后，在 15 秒断电、190 秒观察条件下 **2/2 一直亮**，早期 A 的 2/2 黑屏没有复现。因此本记录第 2 条“WiFi=1 在整机重上电后仍会运行中变黑”不再成立；早期 WiFi=1 3/3 黑、WiFi=0 0/3 亮的对照可能混入了首启黑屏或断电不足。详见 `hardware-tests/diagA-reflash-consistency-20261120-01/validation.md`。第 1 条“烧录后首启黑屏与 WiFi 无关、断电可恢复”仍然成立。

## 结论

**屏幕、背光、排线和 ESP32 固件都没有坏；本轮确认了两个独立现象。**

1. **烧录后的首次启动黑屏与 WiFi 无关。**
   - WiFi=1 有 2/3 次、WiFi=0 有 2/3 次在烧录后首次启动时黑屏，合计 4/6。
   - 同一镜像整机断电重上电后可以恢复，说明不是镜像永久损坏，也不是面板/排线损坏。
   - 这更像烧录/软复位后面板没有正确复位或初始化的时序问题，后续所有屏幕测试都必须先整机断电重上电。

2. **WiFi=1 在整机重上电后仍会运行中变黑；WiFi=0 不会。**
   - WiFi=1 三轮重上电后全部在约 30–60 秒内从“有画面”变成黑屏。
   - WiFi=0 三轮重上电后分别持续 180 秒、120 秒、120 秒一直亮，没有变黑。
   - 黑屏时串口仍在持续输出 FaceView 眨眼和声源换向，设备状态为 idle，没有崩溃、重启或 Brownout。
   - 串口里没有 `Display off`、`Set brightness to 0`、面板 sleep 命令；因此不是固件主动关屏，也不是 ESP32 低压复位。
   - 目前最可疑的是 WiFi 射频/供电/干扰影响 AMOLED 面板，或 WiFi 启动路径带来的显示链路问题；还不能最终区分“WiFi 代码/内存占用”与“射频电流/干扰”。

## 测试矩阵

| 镜像 | 轮次 | 烧录后、不重新上电 | 整机断电重上电后 | 串口关键状态 |
|---|---|---|---|---|
| WiFi=1 | 1 | 正常，有表情和顶部时间 | 先亮，约 30–60 秒后黑，仍黑 | 3.6 秒连上 WiFi，9.9 秒 idle；黑屏后 FaceView 仍刷新 |
| WiFi=1 | 2 | 黑屏 | 先亮，约 30–60 秒后黑，仍黑 | 6.1 秒拿到 IP，10.5 秒 idle；无 Brownout |
| WiFi=1 | 3 | 黑屏 | 先亮，过一会儿又黑，仍黑 | 15.1 秒连上 WiFi，19.8 秒 idle；无 Brownout |
| WiFi=0 | 1 | 黑屏 | 180 秒一直亮 | 1.75 秒进入 idle；无 WiFi 时间，FaceView 持续 |
| WiFi=0 | 2 | 黑屏 | 120 秒一直亮 | 1.75 秒进入 idle；无 Brownout |
| WiFi=0 | 3 | 正常，有表情，无顶部时间 | 120 秒一直亮 | 1.75 秒进入 idle；无 Brownout |

统计：

- 烧录后首次启动黑屏：WiFi=1 2/3，WiFi=0 2/3，合计 4/6。
- 整机重上电后运行中变黑：WiFi=1 3/3，WiFi=0 0/3。
- 所有轮次均未出现 Brownout、低压重启、Guru Meditation 或 Backtrace。

## 镜像与烧录

- WiFi=1 冻结镜像：`hardware-tests/wifi1-voice-20261118-01`
  - `xiaozhi.bin` SHA256 `3ef8da97e0d9e403f4c7bc40505bd307225d3f2621885dd36c6a4dffb5db2a87`
- WiFi=0 冻结镜像：`hardware-tests/wifi0-screen-control-20261119-01`
  - `xiaozhi.bin` SHA256 `e1a3b5742267b9ce1c07cd766892d5f1e41121c54a45b657de3153c5a5c46d64`
- 烧录偏移：`0x0 / 0x8000 / 0xd000 / 0x20000 / 0x800000`
- 每轮结果：`CHILD_EXIT_CODE=0`，5 个区 `Wrote` 和 5 个 `Hash of data verified`，结束有 `Hard resetting via RTS pin`。
- 烧录 stderr：每轮 111 字节，均为 esptool 包装器 deprecated 告警，不是烧录错误。
- 未做全片擦除，未读取或改动 NVS/eFuse，未关闭欠压检测。

## 串口证据

- 黑屏时串口仍持续输出：
  - `FaceView: 眨眼采样...`
  - `FaceView: 声源换向...`
  - `StateMachine: ... -> idle`
- WiFi=1 黑屏前已经完成：
  - `WifiStation: Got IP`
  - `WifiBoard: Connected to WiFi`
  - `Application: Activation done`
  - `StateMachine: activating -> idle`
  - `WifiStation: Setting WiFi power save level: LOW_POWER (MAX_MODEM)`
- 黑屏前后没有：
  - `Brownout` / `brownout`
  - `Guru Meditation` / `Backtrace`
  - `Display off` / `Set brightness to 0`
  - 面板 sleep 或 CO5300 关屏命令

## 判断

### 已排除

- 面板、背光、排线完全损坏。
- WiFi=1 镜像永久不兼容。
- 黑屏时 ESP32 死机或固件崩溃。
- 固件主动执行关屏/背光 0。
- ESP32 欠压复位。

### 尚未分离

- WiFi=1 运行中黑屏，是 WiFi 射频电流/干扰导致 AMOLED 供电或复位异常，还是 WiFi 启动后的代码/内存/显示链路问题。
- 烧录后首次启动黑屏，是面板复位脚时序、烧录后 RTS 复位状态，还是面板供电未完全掉电。

## 下一步

1. **先修/绕开烧录后黑屏**：以后每次烧录后必须整机断电重上电，再等待至少 3 分钟观察；否则无法区分烧录残留状态和运行中问题。
2. **做 WiFi=1 但不启动网络的诊断镜像**：保留 WiFi=1 代码和内存占用，只跳过 `board.StartNetwork()`，重上电后观察 3 分钟。
   - 若一直亮：问题在 WiFi 启动后的射频/供电，不在显示代码。
   - 若仍黑：问题在 WiFi=1 代码/内存占用或显示链路。
3. 若确认与射频/供电有关：
   - 先测 AMOLED 3.3V 在 WiFi 连接和周期唤醒瞬间的跌落。
   - 再试降低 WiFi 发射功率、关闭 modem sleep 或改用外部供电做对照。
   - 不要用关闭 Brownout 的方式绕过。
4. 若确认与代码/内存有关：
   - 对比 WiFi=1/WiFi=0 的 free SRAM、PSRAM、LVGL flush 和 QSPI DMA 状态。
5. 屏幕稳定前不要继续激活、BOOT 对话和声音验证；当前保持 `CAR_ROBOT_ENABLE_WIFI 0`。

## 边界

- 串口中的 WiFi SSID、设备 IP 和主机名已替换为占位符；原始日志仍在 `tmp/`，未提交。

- 未修改触摸、`face_view`、云协议实现或欠压检测。
- 未读取或改动 NVS/eFuse。
- 本轮只做屏幕黑屏对照，没有继续语音对话验证。
- 当前板子运行 WiFi=0 第 3 轮镜像，屏幕正常；固件仓库 HEAD 仍为 `d6fb36a`。
