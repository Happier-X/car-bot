# 正式 WiFi=1 重烧、激活与 BOOT 语音验证

日期：2026-11-20
目的：重烧正式 WiFi=1 冻结镜像，按 15 秒冷启动协议确认屏幕稳定，然后验证联网、OTA、激活和 BOOT 单击语音对话。

## 结论

**正式 WiFi=1 镜像稳定，联网、OTA、激活和 BOOT 语音对话均通过。**

- 屏幕：2 次真实冷启动，每次观察 190 秒，一直亮。
- WiFi：两次都在约 3.2–3.6 秒拿到 IP，连接到 `{{SSID}}`。
- OTA：版本 2.5.3，返回“当前已是最新版本”，运行分区 `ota_0`。
- 激活：两次都进入 `Activation done`，设备已经绑定，不需要新的激活码。
- BOOT 语音：第二轮完整抓到 `>>` 识别、`<<` 回复、`listening -> speaking`、音频输出打开，随后回到 listening/idle；用户确认实际听到声音并看到口型。
- 下一轮：回复后先回到 listening，再进入 idle；再次单击 BOOT 能重新 `idle -> connecting -> listening` 并完成第二轮识别/回复。

## 镜像核对

| 项目 | 值 |
|---|---|
| 目录 | `hardware-tests/wifi1-voice-20261118-01` |
| `xiaozhi.bin` | 2,627,968 字节 |
| SHA256 | `3ef8da97e0d9e403f4c7bc40505bd307225d3f2621885dd36c6a4dffb5db2a87` |
| 与冻结记录一致 | **是** |
| 预检日志 | `preflight-wifi1-formal-reflash-20261120.log`，`XIAOZHI_MATCH=True` |

## 烧录

- 未重新构建，直接使用冻结镜像。
- 偏移：`0x0 / 0x8000 / 0xd000 / 0x20000 / 0x800000`
- `CHILD_EXIT_CODE=0`，5 个区 `Wrote`、5 个 `Hash of data verified`
- 烧录 stderr：111 字节，仅 esptool deprecated 包装器告警
- 未全片擦除，未读取或改动 NVS/eFuse

## 冷启动与屏幕

| 轮次 | 断电 | 观察 | 屏幕 | 串口 |
|---|---|---|---|---|
| 第 1 次 | 15 秒以上 | 190 秒 | 一直亮 | 启动、联网、OTA、激活、idle 正常 |
| 第 2 次（重做） | 15 秒以上 | 190 秒 | 一直亮 | 从 1,468 ms 启动；联网、OTA、激活、idle 正常 |

说明：第 2 次第一次尝试时，串口显示设备已运行 284 秒，说明没有真正重新上电，未计入；随后重做一次真实断电，串口确认从 1,468 ms 启动，才作为第 2 次有效样本。

## 联网与 OTA

| 项目 | 第 1 次 | 第 2 次 |
|---|---|---|
| WiFi | 约 2.1 秒连接，3.6 秒拿到 IP | 约 3.2 秒拿到 IP |
| OTA 版本 | 2.5.3 | 2.5.3 |
| OTA 结果 | 当前已是最新版本 | 当前已是最新版本 |
| 运行分区 | `ota_0` | `ota_0` |
| 激活 | `Activation done` | `Activation done` |
| 结束状态 | idle | idle |

没有出现 Brownout、低压重启、Guru Meditation 或 Backtrace。

## BOOT 语音对话

第二轮完整捕获：

1. `idle -> connecting -> listening`；
2. `>>` 识别文本出现；
3. `listening -> speaking`；
4. `<<` 回复文本出现；
5. `AudioCodec: Set output enable to true`；
6. `speaking -> listening`；
7. 音频输出关闭，随后回到 idle。

用户确认：实际听到了回复声音，也看到了口型/表情变化。识别文本和回复文本属于隐私内容，串口副本已替换为 `[speech redacted]`，不在本记录展开。

## 下一轮收音

- 第一次回复后状态回到 `listening`，随后进入 `idle`。
- 再次单击 BOOT，状态从 `idle -> connecting -> listening`，第二轮 `>>`/`<<` 再次成功。
- 因此“BOOT 开始下一轮”已验证；不按键的连续跟随对话本轮未测。

## 已知遗留

- 串口多次出现 `AFE_CONFIG: wakenet model not found` 或唤醒词模型相关告警；唤醒词测试前需要单独处理。
- 本轮没有测试唤醒词、语音打断或普通说话打断。
- 没有修改触摸、`face_view`、云协议或欠压检测。

## 当前状态

- 板子运行正式 WiFi=1 镜像，屏幕常亮，已激活并处于 idle。
- 固件源码保持 `CAR_ROBOT_ENABLE_WIFI 0`，诊断开关全部为 0。
- 本轮未改代码，不需要新的固件提交。

## 隐私处理

- 串口副本中的 SSID、IP、主机名、MAC 已替换为占位符。
- `>>`/`<<` 后的识别和回复文本已替换为 `[speech redacted]`。
- 原始日志保留在 `tmp/`，不进入聊天记录。
