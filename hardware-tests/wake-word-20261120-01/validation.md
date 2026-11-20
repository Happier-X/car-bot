# 唤醒词与音量 80 BOOT 对话验证（2026-11-20）

## 结论

在正式 WiFi=1 + 音量 80 镜像上：

- 启动时模型正常加载，未出现 `wakenet model not found`。
- “你好小智”唤醒 3/3 成功，均从 `idle` 进入 `connecting -> listening`，并完成 `>>` 识别、`<<` 回复、音频输出打开。
- 唤醒后可以直接说话，不需要按 BOOT；第一轮唤醒后直接问“你叫什么名字”得到回复。
- BOOT 单击对话通过：`idle -> connecting -> listening`，`>>` 识别、`<<` 回复、`AudioCodec: Set output enable to true` 均出现；用户确认听到声音，音量 80 无破音。
- 全程无 Brownout、无 Backtrace、无 `ESP_ERROR`。

本轮只打开 COM6 抓串口，**未构建、未烧录、未改代码**，未触碰 NVS/eFuse，未改音量。

## 测试镜像

板子运行的是已冻结的音量 80 正式镜像：

| 文件 | 字节 | SHA256 |
|---|---:|---|
| `xiaozhi.bin` | 2,628,160 | `8d8b4b8b3951f806e6a2aa6b1ddddf8439a04e863999e46c84430dd429cb2f03` |
| `generated_assets.bin` | 1,578,891 | `070aa0e50b2cf822e91129e3060d87b6946076fb9f5a15572c6ec2b6a4fb0aa0` |

对应冻结目录：`hardware-tests/volume80-20261121-01/`。当前 `firmware/xiaozhi-esp32/build/xiaozhi.bin` 的 SHA256 与上表一致，启动日志也确认 `Car robot output volume fixed to 80`。

## 测试方法

- 端口：COM6，115200。
- 抓取脚本：`capture-script.py`，打开串口后拉低再释放 RTS 触发启动，随后连续记录。
- 启动日志显示 `rst:0x1 (POWERON)`；本轮没有物理断电或烧录，属于串口复位后的重新启动。
- 两组日志：
  - `serial-wakeword-02.sanitized.log`：冷启动 + 连续 3 次唤醒 + 唤醒后直接对话。
  - `serial-boot-voice-03.sanitized.log`：冷启动 + BOOT 单击对话（音量 80）。
- 原始日志在 `tmp/`；本目录保存的是脱敏副本，SSID / IP / 主机名 / MAC 已替换为占位符，`>>` / `<<` 语音文本替换为 `[speech redacted]`。

## 结果

### 1. 启动模型加载：通过

`serial-wakeword-02.sanitized.log`：

```text
L195  I (11978) MODEL_LOADER: Successfully load srmodels
L238  I (18578) AFE_CONFIG: Set WakeNet Model: wn9_nihaoxiaozhi_tts
```

`serial-boot-voice-03.sanitized.log`：

```text
L163  I (3768) MODEL_LOADER: Successfully load srmodels
L203  I (9548) AFE_CONFIG: Set WakeNet Model: wn9_nihaoxiaozhi_tts
```

两次启动均没有 `wakenet model not found`，与只读排查结论一致：正式联网路径会先从 assets 加载 `srmodels.bin`，再初始化 AFE。

### 2. 唤醒词 3 次：通过（3/3）

`serial-wakeword-02.sanitized.log` 中 3 次实际唤醒（每次检测会打印两行，一行带 state，一行在连接后再次打印）：

| 次数 | 检测时间 | 状态链 | 识别/回复 |
|---|---|---|---|
| 1 | 72,168 ms | `idle -> connecting -> listening -> speaking` | `L451 >>`、`L458 <<`、`L461` 输出打开 |
| 2 | 97,118 ms | `idle -> connecting -> listening -> speaking` | `L580 >>`、`L585 <<` |
| 3 | 106,868 ms | `idle -> connecting -> listening -> speaking` | `L642 >>`、`L649 <<` |

每次唤醒后都自动进入聆听，没有按 BOOT 才开始。用户在设备旁确认屏幕进入“聆听中/Listening”，并听到回复。

第一轮唤醒后，用户直接问了一个问题：

```text
L489  I (80768) Application: >> [speech redacted]
L490  I (80768) StateMachine: State: listening -> speaking
L492  I (81318) Application: << [speech redacted]
```

说明唤醒后可以直接说话并得到回复，不需要额外按 BOOT。

补充：`-02` 在第三次唤醒后 175,378 ms 还有一次 `listening -> speaking` 和 `<<`，但前面没有新的 `>>`，属于服务器在长时间静默后主动收尾，不计入唤醒次数。

### 3. 连续唤醒的边界：符合当前配置

第二次、第三次唤醒前，用户短按 BOOT 回到待机；日志中对应：

```text
L541  I (92948) StateMachine: State: listening -> idle
L612  I (103978) StateMachine: State: listening -> idle
```

`sdkconfig` L1155 为：

```text
# CONFIG_WAKE_WORD_DETECTION_IN_LISTENING is not set
```

所以“聆听中”不会继续检测唤醒词，需要回到 idle 才能再次唤醒。这是当前配置的预期行为，不是唤醒失败。

### 4. BOOT 单击对话 + 音量 80：通过

`serial-boot-voice-03.sanitized.log`：

```text
L85   I (1648) CarRobotBoard: Car robot output volume fixed to 80
L400  I (62708) StateMachine: State: idle -> connecting
L409  I (62948) StateMachine: State: connecting -> listening
L422  I (65908) Application: >> [speech redacted]
L428  I (66688) Application: << [speech redacted]
L429  I (66848) AudioCodec: Set output enable to true
L440  I (70328) StateMachine: State: speaking -> listening
```

之后用户在聆听中继续说了一句，日志同样出现 `>>` / `<<`：

```text
L466  I (76938) Application: >> [speech redacted]
L467  I (76938) StateMachine: State: listening -> speaking
L473  I (77708) Application: << [speech redacted]
```

用户确认：听到声音，音量合适，没有明显破音。音量 80 的运行时串口确认由此补齐。

## 未测 / 边界

- 未测“聆听中继续说唤醒词”：当前 `CONFIG_WAKE_WORD_DETECTION_IN_LISTENING` 未开，按配置本来就不检测。
- 未做长时间连续对话或多次断电冷启动的重复性统计；本轮重点是模型加载、3 次唤醒和音量 80 的 BOOT 对话。
- 未做物理断电 15 秒后的首启黑屏对照；本轮启动用于验证模型加载与语音链路。

## 关键证据文件

| 文件 | 字节 | SHA256 |
|---|---:|---|
| `serial-wakeword-02.sanitized.log` | 73,310 | `c0b1f761cddcede082e3897f78ebfb80a3a1c4dc8843bf1e930f98fd91a42ce7` |
| `serial-boot-voice-03.sanitized.log` | 42,136 | `5a5f3dba777d96387ac348bdbd621fac1d5af1cb80975e85a33ddbd551123b29` |
| `capture-script.py` | 2,126 | `253d959b1898b4d1ae60b6ce3440d2613bb8a351ec5d8071d3d51d4076257a53` |
