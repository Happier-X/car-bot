# 时间 bug 修复与回归（tzfix-20261122-01）

日期：2026-11-22
镜像：`tzfix-20261122-01`，`xiaozhi.bin` SHA256 `92e5ee663ebd36cc0ba59471cdca0d9ac4dd72afd09312f6ed22935a81b2e237`
app 2,686,512 B，ota_0 余 1,442,256 B

## 改动摘要

`main/main.cc`：启动最早处
```c
setenv("TZ", "CST-8", 1);  // POSIX：UTC+8，北京时间无夏令时
tzset();
```

`main/ota.cc`：不再把 `timezone_offset` 叠加到 UTC 时间戳
```diff
-            if (cJSON_IsNumber(timezone_offset)) {
-                ts += (timezone_offset->valueint * 60 * 1000);
-            }
+            // server_time.timestamp 本身就是 UTC 毫秒；timezone_offset 只用于展示
+            (void)timezone_offset;
```
并在设置后打一行 `time set: epoch=... UTC=... local=...`，便于以后回归。

结果：`time()` 返回真实 UTC，`localtime()` 仍是北京时间，屏幕时钟不受影响。

## 回归证据

### 1. 时钟（epoch / UTC / 本地三个值同时打印）

```text
I (6308) Ota: time set: epoch=1795319336 UTC=2026-11-22 03:48:56 local=2026-11-22 11:48:56
```
PC 同一时刻：`PC_UTC_EPOCH=1795319391`、`PC_LOCAL=2026-11-22 11:49:51`（相差 55 秒，属抓取间隔）。
本地时间 = UTC + 8，屏幕上读的就是 local 这一路，显示仍是北京时间。

### 2. 闹钟按墙上时间响

```text
TARGET=11:52 PC_UTC=1795319403 PC_LOCAL=11:50:03
RESP={"ok":true,"id":1,"next_fire":1795319520,"time_synced":true}|200
I (190808) Alarm: fire id=1 at 11:52      ← PC 时间 11:52:04
POST /api/alarm/stop → {"ok":true}|200
GET  /api/alarm/list → {"ok":true,"time_synced":true,"count":0,"alarms":[]}|200
```
once 闹钟响过即从列表移除，符合预期。

### 3. next_fire 是真实 UTC

```text
设置时刻 PC UTC epoch      = 1795319403
目标墙上时间 11:52 (UTC+8)  → 真实 UTC 03:52
返回 next_fire             = 1795319520
1795319520 - 1795319403    = 117 秒 = 1 分 57 秒   ✔ 与“2 分钟后”一致
修复前同一场景会是 +28800 秒，现在没有这个偏移。
```

### 4. MQTT / OTA / TLS

```text
I (6318) MQTT: Connecting to endpoint api.tenclass.net:8883
I (6318) MQTT: Resolved MQTT host api.tenclass.net -> 47.112.110.152
I (8218) MQTT: Connected to endpoint
I (6308) Ota: Current is the latest version
```
8883 是 TLS 端口，握手成功；OTA 版本检查正常返回。时间跳变没有破坏证书校验。

启动全程：Guru=0、Brownout=0、ESP_ERROR=0、Backtrace=0。

### 5. 小程序

`pages/alarm/alarm.js` 的 `formatFire()` 从 `getUTC*` 改回 `getHours/getMinutes/getDate` 等本地解析，
`next_fire` 直接当真实 UTC 秒转本地显示。

## 附带验证

`GET /api/weather` 改后仍正常，日期为本地当天：
`{"ok":true,"city":"济南",...,"today":{"date":"2026-11-22",...},"tomorrow":{"date":"2026-11-23",...}}`

## 未做

- 屏幕时钟的肉眼确认需要用户看板子；串口 local 时间已与手机比对一致。
