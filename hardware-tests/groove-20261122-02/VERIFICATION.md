# A/B/C 实测记录：/api/look 加固 + 供电归因 + 音乐律动

日期：2026-11-22
镜像：`groove-20261122-02`，`xiaozhi.bin` SHA256 `538f20bce89ea41beccc68b4b9723a0c2c8f0686082125346dafa69e8d02298b`
设备：car-robot（ESP32-S3-N16R8），IP `192.168.1.121`

## A1. 舵机调用点（只读排查结论）

| 调用点 | 所在任务 | 说明 |
|---|---|---|
| `LanApi::LookHandler` -> `SetHeadServoPulse` | httpd 任务（旧） | 直接写 LEDC，是上一轮 7 次复位的嫌疑点 |
| `SetHeadServoPulse`（板级实现） | 任意调用者 | 现在只剩 esp_timer 与 EnableHeadServos 会进 |
| `EnableHeadServos` -> `SetHeadServoPulse` | 旧：httpd；新：esp_timer | 只在中位时调用 |
| `InitializeServo` -> `ledc_timer_config/channel_config` | 启动任务 | 上电只初始化一次 |
| 声源定位 | 不写舵机 | 只驱动 FaceView 注视，无舵机写入 |

`LoadProhibited` 那次的调用栈落在音频任务 malloc，不是舵机对象；但 httpd 直接写 LEDC 确实是多任务写外设，本轮一并改掉。

**改法**：新增 `Board::SetHeadPanTarget(pan)`，httpd 只写目标角度；新的 `head_pan` esp_timer（20ms、2°/tick）独占 PWM 写入。HTTP 立刻返回 200，到位异步。相同目标直接返回，不重复驱动。

## A3. 复测（PS_NONE，10 轮 ±60）

日志：`../look-guard-20261122-01/serial-a3-10rounds.log`、`serial-a3-rounds5-10.log`

```text
Brownout=0  rst:=0  Guru=0  Cache error=0
```

每轮串口都有 `头部偏航目标：pan=±60` -> `头部偏航到位：pan=±60 yaw=1600/1400us`，共 20 次到位。
结论：限速逼近消除了全速反向的电流冲击，A2 是解药。

## B. 供电归因

| 实验 | 配置 | 结果 |
|---|---|---|
| B1 | WIFI_PS_NONE，舵机静止 5 分钟 | BOD 0，rst 0 |
| B2 | WIFI_PS_MIN_MODEM，10 轮 ±60 | BOD 0，rst 0，20 次到位 |
| B3 | WIFI_PS_NONE，10 轮 ±60 | BOD 0，rst 0（同 A3） |

- B1 日志：`../look-guard-20261122-01/serial-b1-psnone-idle-5min.log`
- B2 日志：`../look-guard-psmin-20261122-01/serial-b2-10rounds.log`

**结论：本轮没有复现 BOD。** 上一轮的 BOD 来自旧代码的全速反向（1600us 直接跳 1400us），不是 WiFi 省电模式。B1 抬起 WiFi 峰值电流后仍为 0，说明 PS_NONE 本身不触发欠压。

**MIN_MODEM 的副作用实测**：`CARBOT_DISCOVER` 广播到 `192.168.1.255` 连发 6 次仍 `NO_REPLY`；PS_NONE 下同一测试立即回包。
所以本轮保留 `WIFI_PS_NONE`，不改设备主动广播的方案（报文格式仍等你确认，本轮未实现）。

## C1. 取音点（重要修正）

`audio_service.cc` 的 `audio_engine_->OnOutput(...)` 只在 `kVoiceProcessingEnabled` 时回调（`AfeAudioEngine::HandleVoiceResult`），待机只有唤醒词，拿不到数据。
实际取音点改为 **音频输入任务的原始 PCM**：`AudioService::SetInputMonitor()`，在 `AudioInputTask` 的 `ReadAudioData` 之后、`Feed()` 之前调用。

串口证据（待机状态）：

```text
I (2918) Groove: 麦克风数据已接入：16000Hz，1 声道
```

待机时持续有数据（车载板一直开着输入电平监测）。

## C2/C3. 节拍与动作

- 每 10ms 一帧算 RMS，慢速均值（系数 0.02）作基准。
- 起音：`rms > 350` 且 `rms/avg > 1.5`，或低通支路 `low > 200` 且 `low/avg > 1.6`。
- 冷却 300ms；双二阶低通 120Hz（Q=0.707）专门取鼓点，避开舵机高频噪声。
- 摆动：单次起音 ±(6~15)°，500ms 正弦包络衰减回中，全部走 A2 限速通道（20ms/2°），上限 15°。

## C5. 开关

运行期开关：`POST /api/groove {"on":true|false}`，默认关闭（正式固件零行为变化，重启保持关闭）。`/api/look` 会顺手关律动，手动转头优先。

```text
groove on  {"ok":true,"on":true}|200
groove off {"ok":true,"on":false}|200
```

## C6. 实测

### 60 秒音乐（PC 扬声器，120BPM 鼓点）

日志：`serial-groove-60s.log`，开头：

```text
I (129018) Groove: 律动开启
I (130308) Groove: level rms=162 avg=310 low=82 lowavg=218
I (130498) Groove: energy=383 avg=280 amp=11 low=357 lowavg=198
I (130878) Groove: energy=506 avg=260 amp=15 low=464 lowavg=199
I (131208) Groove: energy=525 avg=308 amp=13 low=517 lowavg=264
I (131598) Groove: energy=479 avg=282 amp=10 low=383 lowavg=240
I (131898) Groove: energy=1006 avg=353 amp=15 low=818 lowavg=265
```

舵机确实在动：

```text
I (130518) CarRobotBoard: 律动摆动：pan=-1 yaw=1499us
I (131018) CarRobotBoard: 律动摆动：pan=8  yaw=1513us
I (131538) CarRobotBoard: 律动摆动：pan=-4 yaw=1494us
I (132038) CarRobotBoard: 律动摆动：pan=-8 yaw=1487us
```

33 拍 / 64 秒。偏低原因：笔记本扬声器放不出 45~110Hz 底鼓，低通支路只有 200~800；车内低频更强应更密。

### 5 分钟连续摆动

日志：`serial-groove-5min.log`（320 秒）

```text
Brownout=0  rst:=0  Guru=0  Cache error=0  ESP_ERROR=0
Groove: energy 行 558 条
律动摆动 行 478 条
```

折合约 1.7 拍/秒，与 120BPM 同量级，没有自激（舵机噪音没有反过来触发）。

## 回归

- `/api/look 60/-60` -> `{"ok":true,"pan":60/-60}|200`
- `/api/status` -> `pan:-60`、`volume:80`、`emotion:"idle"`
- `POST /api/groove {"on":false}` 后停摆
- 全程无 BOD / ESP_ERROR / Backtrace

## 未做 / 待确认

- 设备主动广播 IP 的发现方案：等你确认报文格式后再实现。
- 真车低频环境下的节拍密度：需要车内实测。
- VAD 仲裁实测：目前靠设备状态（离开 idle 即停摆）保证互斥；待机时 AFE 不做 VAD，声音本身不会单独停律动。
