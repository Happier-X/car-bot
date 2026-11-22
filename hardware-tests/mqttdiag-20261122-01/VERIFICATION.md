# A/B/C 整改记录（mqttdiag-20261122-01）

日期：2026-11-22
镜像：`mqttdiag-20261122-01`，SHA256 `6cdf4df8a3a91b346b0205224740666b9c3715b1e3235261d9c5ed5b06d89c12`
app 2,687,696 B，ota_0 余 1,441,072 B
包含：时间修复（6ca5c85）+ 天气 URL/pending 改动 + 首次 publish 堆诊断。

## A. MQTT/TLS 首次 publish 崩溃：10 次冷启动未复现

方式：每次 RTS 复位（非物理断电，CH343 无电源控制），间隔 15 秒，串口抓 40 秒：

| # | panic | MQTT 连接 | free | largest8 | largest_int | min_free |
|---|---|---|---|---|---|---|
| 1 | 无 | 1 | 4,238,815 | 4,128,768 | 34,816 | 4,196,640 |
| 2 | 无 | 1 | 4,238,807 | 4,128,768 | 34,816 | 4,196,632 |
| 3 | 无 | 1 | 4,238,799 | 4,128,768 | 34,816 | 4,196,640 |
| 4 | 无 | 1 | 4,238,811 | 4,128,768 | 34,816 | 4,196,640 |
| 5 | 无 | 1 | 4,238,811 | 4,128,768 | 34,816 | 4,196,640 |
| 6 | 无 | 1 | 4,238,699 | 4,128,768 | 34,816 | 4,196,640 |
| 7 | 无 | 1 | 4,675,123 | 4,587,520 | 32,768 | 4,633,556 |
| 8 | 无 | 2 | 4,238,791 | 4,128,768 | 34,816 | 4,196,632 |
| 9 | 无 | 1 | 4,238,823 | 4,128,768 | 34,816 | 4,196,640 |
| 10 | 无 | 1 | 4,238,815 | 4,128,768 | 34,816 | 4,196,652 |

- 首次 publish 长度 191 字节，堆水位在 publish 前一刻采样。
- **内部 RAM 最大连续块 32–34 KB**，TLS 写缓冲通常几 KB，不存在“最大块小于所需”的情况。
- 10 次全部：Guru=0、LoadProhibited=0、Backtrace=0；boot-8 出现一次 MQTT 重连（mqtt=2），也未崩。
- 结论：**本轮 10 次未复现**。之前那一次无法用“堆不足/碎片”解释；没有找到可复现根因，按你的要求不硬改代码。
- 唯一的代码改动是加了一行一次性诊断日志（`MqttDiag: first publish ...`），不影响行为。
- 这段诊断保留在固件里便于下次抓现场，确认无用后可删。

## B. 时间修复（已在 6ca5c85，本轮镜像回归）

### B1 时钟
```text
I (6228) Ota: time set: epoch=1795320246 UTC=2026-11-22 04:04:06 local=2026-11-22 12:04:06
```
PC 同时刻 12:04（UTC 04:04），local = UTC+8。

### B2 闹钟准点
```text
TARGET=12:18 PC_UTC=1795320983 PC_LOCAL=12:16:23
RESP={"ok":true,"id":1,"next_fire":1795321080,"time_synced":true}|200
I (340808) Alarm: fire id=1 at 12:18
POST /api/alarm/stop -> {"ok":true}|200
GET  /api/alarm/list -> {"ok":true,"time_synced":true,"count":0,"alarms":[]}|200
```

### B3 next_fire vs UTC epoch
```text
next_fire 1795321080 - PC UTC 1795320983 = 97 秒
（设置时刻 12:16:23，目标 12:18:00，正好 97 秒）
偏移 0，没有 28800。
```

### B4 MQTT / OTA / TLS
```text
I (6238) MQTT: Connecting to endpoint api.tenclass.net:8883
I (8558) MQTT: Connected to endpoint
I (6228) Ota: Current is the latest version
```
10 次启动全部连接成功（boot-8 一次重连）。

### B5 小程序
`pages/alarm/alarm.js` 的 `formatFire()` 用 `getHours/getMinutes/getDate` 本地解析。

## C. 天气三项

### C1 请求 URL（含日期与时区）
```text
I (201128) Weather: weather url:
https://api.open-meteo.com/v1/forecast?latitude=36.67&longitude=117.00
&daily=temperature_2m_max,temperature_2m_min,weather_code
&timezone=Asia%2FShanghai&start_date=2026-11-22&end_date=2026-11-23
```
- `start_date/end_date` 由 `localtime_r`（TZ=CST-8）取当天/次日，不是从 epoch 里猜日期。
- `timezone=Asia/Shanghai`，不依赖设备时钟。

### C2 首次查询不再阻塞
```text
POST /api/weather/city {"auto":true} -> {"ok":true,"source":"ip"}|200
GET  /api/weather (首次) -> {"ok":true,"pending":true,"city":"济南","region":"山东","source":"ip"}|200 t=0.34s
GET  /api/weather (+6s) -> {"ok":true,...,"cached":true}|200 t=0.33s
GET  /api/weather (再)  -> {"ok":true,...,"cached":true}|200 t=0.26s
```
串口只出现 **一次** `weather url` 与一次 `天气：...`，说明后两次是纯缓存，没有打网络。
HTTP 超时由 5 秒降到 3 秒。

### C3 失败输出不含任何“像数据”的字段
```text
POST /api/weather/city {"city":"火星"}        -> {"ok":false,"error":"unknown_city"}|400
POST /api/weather/city {"lat":999,"lon":0}    -> {"ok":false,"error":"invalid_coords"}|400
POST /api/weather/city {}                     -> {"error":"missing city or coords"}|400
```
`/api/weather` 失败时只有 `{"ok":false,"error":"..."}`；MCP 返回“天气暂时查不到（{json}）”，同样不含温度或天气文字。
`city_not_set` 与 `network`/`parse` 无法在不擦 NVS、不切断网络的前提下制造，本轮没有实测样本，只核对代码路径。

## D. 语音问天气端到端

未做。需要唤醒词进入对话并由云端发起 tools/call；本轮没有打这条链路，不能用“工具已注册”代替。

## 备注

本轮 10 次启动里，boot-8 出现了一次 MQTT 重连（日志里两条 Connected），未崩溃。之前那次崩在首次 publish 的 TLS 写入，本轮没能复现。
