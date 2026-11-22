# C 改进版实测：IP 定位 + 手动覆盖（weather-20261122-02）

日期：2026-11-22
镜像：`weather-20261122-02`，`xiaozhi.bin` SHA256 `0fbe9a96e2b5b9c56ff2dc95cc9a4d883f2fcc83b38b6ceca1c257b4076f0858`
app 2,685,856 B，ota_0 余 1,442,912 B

## 本轮改动（相对 01）

- 定位改为 **IP 定位优先**（ip-api.com），结果写 NVS，30 天复用；失败只报 `locate_failed`，不回落假城市。
- 手动覆盖：`{"city":...}` / `{"lat","lon"}` 置 `manual=1`；`{"auto":true}` 清除覆盖并立即重新定位。
- 新增 `GET /api/weather/locate`；`/api/status` 增加 `city` / `city_source`。
- 旧版本只存了城市名（没有坐标）时，按固定表补齐并标为手动，不冒充 IP 定位。
- ip-api 返回英文城市名时，按中英对照表归一成中文（Jinan → 济南）。
- `resolved_at` 只在系统时间有效时写入，未校时写 0。

## 定位原始响应

```text
POST /api/weather/city {"auto":true} -> {"ok":true,"source":"ip"}|200
GET  /api/weather/locate -> {"ok":true,"city":"济南","region":"山东","source":"ip",
     "lat":36.668,"lon":116.997,"resolved_at":1795347572}|200

POST /api/weather/city {"city":"上海"} -> {"ok":true,"city":"上海","source":"manual"}|200
GET  /api/weather/locate -> {"ok":true,"city":"上海","region":"上海","source":"manual",
     "lat":31.23,"lon":121.47,"resolved_at":1795347591}|200

POST /api/weather/city {"lat":39.90,"lon":116.41}
     -> {"ok":true,"city":"39.90,116.41","source":"manual"}|200
GET  /api/weather/locate -> {"ok":true,"city":"39.90,116.41","region":"","source":"manual",
     "lat":39.9,"lon":116.41,"resolved_at":1795347594}|200

POST /api/weather/city {"auto":true} -> {"ok":true,"source":"ip"}|200
GET  /api/weather/locate -> 回到 {"city":"济南","region":"山东","source":"ip"}|200
```

串口：`Weather: IP 定位：山东 济南 (36.668, 116.997)`、`Weather: 手动覆盖城市：上海`。

## /api/status

```json
{"name":"车机机器人","fw":"2.5.3","wifi_rssi":-72,"temp":16.7,"humi":58.2,
 "volume":80,"brightness":45,"emotion":"idle","pan":0,
 "city":"济南","city_source":"ip","uptime":127}
```

## 天气

```text
GET /api/weather -> {"ok":true,"city":"济南","region":"山东","source":"ip",
 "today":{"date":"2026-11-22","tmax":12,"tmin":1,"weather":"阴"},
 "tomorrow":{"date":"2026-11-23","tmax":10,"tmin":3,"weather":"阴"},
 "cached":false}|200 t=4.29s
```

30 分钟缓存、5 秒超时、失败码 `locate_failed / city_not_set / unknown_city / invalid_coords / network / parse`。

## 启动

```text
I (1508) MCP: Add tool: self.weather.today
I (2038) Weather: 定位：济南（手动/ip），...
I (8718) MQTT: Connected to endpoint
Guru=0  Brownout=0  ESP_ERROR=0  Backtrace=0
```

## 已知限制

`WEATHER.md` 已写：手机热点/运营商出口可能把 IP 定位报成运营商所在城市，属于 IP 定位固有限制，只能用手动覆盖解决。

## 未做

- 语音问天气的端到端（需要云端 tools/call）。
- 小程序界面目视验收（只做了 JS/JSON 语法校验）。
