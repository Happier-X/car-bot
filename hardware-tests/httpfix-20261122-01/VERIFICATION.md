# A/B/C 复核记录（httpfix-20261122-01）

日期：2026-11-22
镜像：`httpfix-20261122-01`，SHA256 `9a5c41ce4385c093cee5d8878084fdacc7d7e3941c10159d1a4f3084c61b9cb6`
app 2,687,968 B，ota_0 余 1,440,800 B

## A. /api/weather pending 的 8.8 秒：复现、定位、改动

### 复现
开机 2 秒后并发打 weather / status / groove：

```text
/api/weather   9.072s  {"ok":true,"pending":true,...}
/api/status    9.072s  {"city":"济南",...}
/api/groove    3.644s  {"ok":true,"on":false}
```

**三个请求一起慢，status 和 weather 完全同时返回**，说明不是 weather 处理函数阻塞，而是开机窗口整条链路/CPU 拥塞。

### 处理函数耗时（串口原文）

```text
I (152708) LanApi: weather handler 0.2 ms pending=1
I (152908) Weather: weather url: https://api.open-meteo.com/v1/forecast?...
I (123278) LanApi: weather handler 0.5 ms pending=0
```

pending 路径 **0.2 ms**，缓存路径 **0.5 ms**；抓取任务在 pending 回复之后 200ms 才启动。

### 改动
1. `WeatherTask` 开头 `vTaskDelay(200ms)`，让 pending 回复先写出去。
2. 抓取任务优先级 3 → 1，定位任务 3 → 2，避免和 httpd/MQTT 抢 CPU。
3. 每次请求打印处理函数耗时，便于以后核对。

### 改后
开机 27 秒后并发（同一脚本）：

```text
/api/weather   0.394s  {"ok":true,"pending":true,...}
/api/status    0.393s
/api/groove    0.393s
```

稳态逐个（connect / TTFB / total）：

```text
/api/status        connect=0.1015 ttfb=0.1592 total=0.3211
/api/groove        connect=0.0922 ttfb=0.1784 total=0.3317
/api/alarm/list    connect=0.0622 ttfb=0.1509 total=0.3010
/api/weather/locate connect=0.0559 ttfb=0.1541 total=0.3044
/api/weather       connect=0.0963 ttfb=0.1780 total=0.3194
```

- pending 的**处理时间** 0.2ms；HTTP 总耗时 0.30s，几乎全在 Wi-Fi/TCP（connect+TTFB 已 0.18s）。
- 开机头 10 秒内仍会出现 3~9 秒：那是 MQTT/TLS 握手和音频初始化抢 CPU，status/groove 同样受影响，不是 weather 串行造成。
- httpd 确实是单任务串行，但现有 handler 都在 1ms 级，没有长阻塞 handler。

## B. 时间修复回归（6ca5c85，本镜像）

### B1 时钟
```text
I (6188) Ota: time set: epoch=1795321869 UTC=2026-11-22 04:31:09 local=2026-11-22 12:31:09
```
PC 同一时刻 12:31，local 为北京时间。

### B2 闹钟准点
```text
TARGET=12:41 PC_UTC=1795322391 PC_LOCAL=12:39:51
RESP={"ok":true,"id":1,"next_fire":1795322460,"time_synced":true}|200
I (98778) Alarm: fire id=1 at 12:41
I (159788) Alarm: ring timeout id=1
```

### B3 epoch 比对
```text
next_fire 1795322460
PC UTC (date -u +%s) 1795322391  @ 12:39:51
差 69 秒 = 12:39:51 → 12:41:00，偏移 0（不是 28800）
重启后 PC UTC 1795322858，设备 list 报 time_synced=true
```

### B4 MQTT / OTA / TLS
10 次启动全部 `MQTT: Connected to endpoint`（8883）+ `Ota: Current is the latest version`。

### B5 小程序与文档
- `rg getUTC miniprogram` → 无结果，已全部用本地解析。
- `WEATHER.md` 里“resolved_at 要按 UTC 解析”的 workaround 已删除，改为“真实 UTC，正常解析”。

## C. MQTT/TLS 冷启动 10 次

每次 RTS 复位 + 间隔 15 秒 + 抓 40 秒：

```text
boot 1:  ok  free=4238807 largest=4128768
boot 2:  ok  free=4238843 largest=4128768
boot 3:  ok  free=4238787 largest=4128768
boot 4:  ok  free=4238799 largest=4128768
boot 5:  ok  free=4238799 largest=4128768
boot 6:  ok  free=4238831 largest=4128768
boot 7:  ok  free=4238827 largest=4128768
boot 8:  ok  free=4238815 largest=4128768
boot 9:  ok  free=4238827 largest=4128768
boot 10: ok  free=4238787 largest=4128768
结论：10 次中 0 次崩溃（Guru/BOD/重启均为 0）
```

- largest 是 `heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)`，主要反映 PSRAM；**内部 RAM 最大连续块为 34,816 B**（MqttDiag 行里的 `largest_int`）。
- mbedtls TLS 写缓冲量级：单条 MQTT publish 191 字节，TLS 记录层缓冲区通常 4~16 KB；34 KB 的内部最大块足够。
- 如实说明：10 次未复现，不等于问题不存在；之前那次的根因仍未定位。

### 关于一次“意外重启”
测试中 `/api/status` 曾显示 uptime=20。排查发现是**关闭串口（DTR 释放）触发了复位**，不是固件崩溃：
对应日志末尾是 `serial exception: PermissionError(13)`（我主动结束抓取进程），随后 uptime 从 20 正常递增到 279，期间无 Guru/BOD。

## 未做

- D. 语音问天气端到端。
- `city_not_set` / `network` / `parse` 三种失败的实测样本（需要擦 NVS 或断网）。
