# 车板输出音量调校记录

日期：2026-11-21
目的：解决 BOOT 语音回复偏小的问题，同时避免破音。

## 结论

**最终采用软件音量 80。**

- 原始默认是 70：声音偏小，但没有破音。
- 100：明显变响，但出现破音/杂音；第一次冷启动还遇到首启黑屏，重新断电 15 秒后恢复，与音量改动无关。
- 85：仍然破音严重。
- 75：听感和 70 差不多，没有明显变响。
- 80：用户接受为“可接受，无伤大雅”，不再继续调。

用户没有要求继续增大，也没有再报告 80 的严重破音。80 是当前折中值。

## 实现

车板音频仍是 MAX98357A + `NoAudioCodecSimplex`。该驱动的输出音量是平方关系：

| 音量 | 振幅系数 | 相对 70 |
|---:|---:|---:|
| 70 | 0.49 | 0 dB |
| 75 | 0.56 | +1.2 dB |
| 80 | 0.64 | +2.3 dB |
| 85 | 0.72 | +3.4 dB |
| 100 | 1.00 | +6.2 dB |

改动只在车板：

- `config.h` 增加 `CAR_ROBOT_OUTPUT_VOLUME 80`。
- `car_robot_board.cc` 增加 `CarRobotAudioCodec`，重写 `Start()`：
  - 先调用 `AudioCodec::Start()`，保留原有 NVS 读取和初始化；
  - 再把 `output_volume_` 固定为 `CAR_ROBOT_OUTPUT_VOLUME`；
  - 不写 NVS，不影响其他板。
- `GetAudioCodec()` 改用 `CarRobotAudioCodec`。

## 构建与镜像

每个音量值都单独构建、冻结、烧录。

| 音量 | 构建 | stderr | `xiaozhi.bin` SHA256 | 冻结目录 |
|---:|---|---:|---|---|
| 100 | `Project build complete`，`CHILD_EXIT_CODE=0` | 0 字节 | `2cc35448...a34b53f0` | `hardware-tests/volume100-20261121-01` |
| 85 | 同左 | 0 字节 | `a51dee93...ce66b3e0` | `hardware-tests/volume85-20261121-01` |
| 75 | 同左 | 0 字节 | `a0ded8ca...8e550c34` | `hardware-tests/volume75-20261121-01` |
| 80 | 同左 | 0 字节 | `8d8b4b8b...29cb2f03` | `hardware-tests/volume80-20261121-01` |

## 烧录

- 偏移：`0x0 / 0x8000 / 0xd000 / 0x20000 / 0x800000`
- 四个镜像每次都是 `CHILD_EXIT_CODE=0`，5 个区 `Wrote`、5 个 `Hash of data verified`
- 烧录 stderr：111 字节，仅 esptool deprecated 包装器告警
- 未全片擦除，未读取或改动 NVS/eFuse

## 上板听感

| 音量 | 用户反馈 |
|---:|---|
| 70 | 原始：有点小 |
| 100 | 破音/杂音 |
| 85 | 还是破音严重 |
| 75 | 和原来差不多 |
| 80 | 先这样吧，无伤大雅 |

## 串口

- 100 的串口确认启动日志有 `Car robot output volume fixed to 100`，并完成过一轮 `>>`/`<<` 对话。
- 85 的串口确认有 `Car robot output volume fixed to 85`。
- 80 的串口采集启动得太晚，没有抓到启动行和 BOOT 对话，因此没有 `fixed to 80` 的运行时二次确认；音量 80 的依据是构建配置、冻结镜像和 5/5 烧录校验。
- 100 第一次冷启动黑屏时无 Brownout、无崩溃；再次断电 15 秒后恢复，符合已知首启黑屏现象。

## 当前状态

- 板子运行音量 80 + WiFi=1 正式行为，屏幕正常。
- 源码 `CAR_ROBOT_ENABLE_WIFI 1`、`CAR_ROBOT_OUTPUT_VOLUME 80`；所有屏幕诊断开关为 0。
- 本轮没有继续改唤醒词模型、触摸、`face_view`、云协议或欠压检测。

## 后续

- 若仍想更响，优先考虑 MAX98357A 硬件增益/扬声器与腔体，而不是继续把软件音量推到 85 以上。
- 若要保留更大音量又不破音，需要在音频链路加入限幅/动态压缩，而不是简单提高线性增益。
- 音量 80 的 BOOT 对话可以在下一次正常实测时顺带补一次串口确认。
