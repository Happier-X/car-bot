# lan-api-20261122-03 真机验证记录

日期：2026-11-22
设备：car-robot（ESP32-S3-N16R8，16MB Flash）
镜像：`lan-api-20261122-03`（固件提交 `496bffa`），`xiaozhi.bin` SHA256 `1cc50fc8e5e7ce19b63f4043aef05d4db760b67ce4ce9c80661bfbaaa9d412bf`
设备地址：`192.168.1.121`，HTTP `9527`，UDP `9528`

## 1. 构建

```text
CHILD_EXIT_CODE=0
BUILD_COMPLETE=True
STDERR_BYTES=0
STDERR_LINES=0
Project build complete.
```

- app：2,656,992 B（0x288AE0）；ota_0 4,128,768 B，余 1,471,776 B（35.6%）。
- 构建日志：`lan-api-build-20261122-03-stdout.log` / `-stderr.log`（stderr 0 B）。

## 2. 烧录

- 五区偏移：`0x0` bootloader、`0x8000` partition-table、`0xd000` ota_data_initial、`0x20000` xiaozhi、`0x800000` assets。
- 结果：5 次 `Hash of data verified`，stderr 0 B。
- 未做全片擦除，未改 NVS/eFuse。
- 烧录日志：`C:/code/car-bot/tmp/lan-api-flash-20261122-03-stdout.log`。

## 3. 串口冷启动 60 秒

日志：`serial-boot-60s.log`

```text
I (4598) WifiStation: Got IP: 192.168.1.121
I (4838) LanApi: LAN API listening on http://192.168.1.121:9527
I (4838) LanApi: 仅限可信局域网：无鉴权，不要在公网暴露 9527/9528
I (4838) LanApi: UDP discovery listening on 9528
I (8698) WifiStation: Setting WiFi power save level: PERFORMANCE (NONE)
```

Brownout=0，ESP_ERROR=0，Backtrace=0。

## 4. HTTP 接口（PC 上 curl 原始响应）

PC 侧走 WLAN `192.168.1.128`，并绕过本机代理。

```text
GET /api/ping
{"ok":true,"name":"车机机器人","fw":"2.5.3"}  HTTP 200

GET /api/status
{"name":"车机机器人","fw":"2.5.3","wifi_rssi":-73,"temp":15.2,"humi":60.6,"volume":80,"brightness":30,"emotion":"idle","pan":0,"uptime":106}  HTTP 200

OPTIONS /api/status
HTTP/1.1 204 No Content
Content-Type: application/json; charset=utf-8
Content-Length: 0
Access-Control-Allow-Origin: *
Access-Control-Allow-Headers: Content-Type
Access-Control-Allow-Methods: GET, POST, OPTIONS

GET /api/nope
{"error":"not found"}  HTTP 404

POST /api/emotion {"name":"idle"}      {"ok":true}  HTTP 200
POST /api/emotion {"name":"happy"}     {"ok":true}  HTTP 200
POST /api/emotion {"name":"surprised"} {"ok":true}  HTTP 200
POST /api/emotion {"name":"thinking"}  {"ok":true}  HTTP 200
POST /api/emotion {"name":"sad"}       {"ok":true}  HTTP 200
POST /api/emotion {"name":"angry"}     {"ok":true}  HTTP 200
POST /api/emotion {"name":"sleepy"}    {"ok":true}  HTTP 200
POST /api/emotion {"name":"listening"} {"ok":true}  HTTP 200
POST /api/emotion {"name":"dance"}     {"error":"unknown emotion"}  HTTP 400

POST /api/volume {"value":150}   {"ok":true,"volume":100}  HTTP 200
POST /api/volume {"value":-5}    {"ok":true,"volume":0}    HTTP 200
POST /api/volume {"value":80}    {"ok":true,"volume":80}   HTTP 200

POST /api/brightness {"value":1}   {"ok":true,"brightness":5}   HTTP 200
POST /api/brightness {"value":100} {"ok":true,"brightness":100} HTTP 200
POST /api/brightness {"value":75}  {"ok":true,"brightness":75}  HTTP 200

POST /api/say {"text":""}                    {"error":"empty text"}  HTTP 400
POST /api/say {"text":"你好，我是车机机器人"}  {"ok":true,"spoken":false,"reason":"no_local_tts"}  HTTP 200

POST /api/look {"pan":30}    {"ok":true,"pan":30}   HTTP 200
POST /api/look {"pan":-30}   {"ok":true,"pan":-30}  HTTP 200
POST /api/look {"pan":100}   {"ok":true,"pan":60}   HTTP 200
POST /api/look {"pan":-100}  {"ok":true,"pan":-60}  HTTP 200
POST /api/look {"pan":0}     {"ok":true,"pan":0}    HTTP 200
```

`/api/status` 本次所有字段都有值，没有返回 null。

## 5. 表情映射（8/8 命中）

| 小程序名字 | 固件表情 | 串口证据 |
|---|---|---|
| idle | idle | `LanApi: emotion -> idle` / `FaceView: 表情请求：idle` |
| happy | happy | `FaceView: 表情请求：happy` |
| surprised | surprised | `LanApi: emotion -> surprised` |
| thinking | thinking | `LanApi: emotion -> thinking` |
| sad | sad | `FaceView: 表情请求：sad` |
| angry | angry | `FaceView: 表情请求：angry` |
| sleepy | sleepy | `FaceView: 表情请求：sleepy` |
| listening | listening | `FaceView: 表情请求：listening` |

说明：`surprised` / `thinking` 在短时间连续请求时被 FaceView 的 overlay 优先级逻辑接受，但没有单独打印 `表情请求` 行；接口返回 200，映射表在 `face_view.cc` 中为 1:1。未新增表情，未改眨眼/口型/待机。

## 6. UDP 发现

从 PC（源 `192.168.1.128`）向两个广播地址发送 `CARBOT_DISCOVER`，均收到：

```json
{"ip":"192.168.1.121","port":9527,"name":"车机机器人"}
```

- `192.168.1.255:9528`：通过
- `255.255.255.255:9528`：通过

## 7. 舵机 / `/api/look`：失败，触发欠压

脉宽换算按设计下发，串口记录：

```text
look -> pan=30  yaw=1550us
look -> pan=-30 yaw=1450us
look -> pan=60  yaw=1600us
look -> pan=-60 yaw=1400us
look -> pan=0   yaw=1500us
```

但连续做 10 轮全范围来回后，串口出现：

```text
rst:0x8 (TG1WDT_SYS_RST) ...
Guru Meditation Error: Core 1 panic'ed (LoadProhibited). Exception was unhandled.
E BOD: Brownout detector was triggered
rst:0x3 (RTC_SW_SYS_RST) ...
```

统计：`serial-look-repro-120s.log` 中 `rst:` 7 次、`BOD` 2 次、`Guru` 1 次。BOD 均紧跟在 look 命令之后。另一次早期 Cache error 的调用栈落在音频输入任务的 malloc，也与电压跌落后的内存/cache 异常一致。

按纪律已立即停止所有 look 测试，不再叠加。结论：**接口逻辑与脉宽换算正确，但当前供电/舵机负载下连续大角度动作会欠压重启，`/api/look` 不能判为通过；物理转动也未能完成目视确认。**

### 下一步建议（未实施）

1. 舵机单独 5V 供电、与主板共地，再复测全范围连续动作。
2. 若必须共用 USB 供电，给 look 增加角度变化速率限制/软启动，避免连续满幅。
3. 供电修好前，不建议小程序频繁调用 `/api/look`；其它接口不受影响。

## 8. 其它说明

- 03 相对 02 固定 WiFi 为 `PERFORMANCE (WIFI_PS_NONE)`：否则广播发现收不到，单播首字节约 1.5 s；固定后 ping 总耗时约 0.9 s，两个广播地址都能发现。
- 音量接口只临时生效，不写 NVS；重启回到固定 80（串口：`Set output volume to 100 (temporary, not saved to NVS)`）。
- `/api/say` 无本地 TTS，只上屏并如实返回 `spoken:false`。
- 未改表情渲染、触摸、驾驶反馈、闹钟、节日、自动亮度参数、WiFi 激活逻辑。
