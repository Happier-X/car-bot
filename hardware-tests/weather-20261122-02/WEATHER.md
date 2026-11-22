# 天气与定位（car-robot）

## 定位顺序

1. **手动覆盖优先**：`manual=1` 时永远用手动城市/坐标，不再被 IP 覆盖。
2. 否则用 **IP 定位**：`http://ip-api.com/json/?fields=status,country,regionName,city,lat,lon`，启动联网后解析一次。
3. 解析结果写 NVS（namespace `weather`：`city` / `region` / `lat_x1000` / `lon_x1000` / `resolved_at` / `manual`），**30 天内复用**，不每次开机都请求。
4. 解析失败只报错（`locate_failed`），不会回落到一个假城市。

坐标只用两种来源：IP 定位返回值，或固定城市表（21 个城市，真实经纬度）/ 用户填的 `lat,lon`。**没有任何猜测坐标的代码。**

## 接口

| 方法 | 路径 | 说明 |
|---|---|---|
| GET | `/api/weather/locate` | `{"ok":true,"city","region","source":"ip|manual","lat","lon","resolved_at"}` |
| GET | `/api/weather` | 今天/明天 最高最低温 + 中文天气现象，30 分钟缓存 |
| POST | `/api/weather/city` `{"city":"济南"}` | 手动城市（查固定表，不在表里返回 `unknown_city`） |
| POST | `/api/weather/city` `{"lat":36.65,"lon":117.12}` | 手动坐标 |
| POST | `/api/weather/city` `{"auto":true}` | 清除手动覆盖，立即按 IP 重新定位 |
| GET | `/api/status` | 含 `city` 与 `city_source` |

失败码：`locate_failed` / `city_not_set` / `unknown_city` / `invalid_coords` / `network` / `parse`。

## 已知限制（重要）

- **手机热点 / 运营商出口会把 IP 定位报到运营商所在城市**，比如随身 WiFi 落在省会、车载热点落在运营商机房。这是 IP 定位的固有限制，不是 bug。
- 解决方式只有**手动覆盖**：小程序天气卡片里填城市并保存，或调 `POST /api/weather/city`。不要指望代码自动“猜”回来。
- 设备时间来自 OTA 的 `server_time`，epoch 比真实 UTC 快 8 小时（`ota.cc` 把 timezone_offset 加进了 UTC 时间戳）。因此 `resolved_at` / `next_fire` 这类导出的时间戳要按 UTC 解析才能得到正确的墙上时间；小程序已按 UTC 处理。

## 天气数据

- 数据源 Open-Meteo，免 key，HTTPS，超时 5 秒。
- 只取 `temperature_2m_max` / `temperature_2m_min` / `weather_code`，转成“晴/多云/阴/小雨/小雪/雷阵雨”等中文。
- 网络请求跑在独立任务里，不阻塞 LVGL、音频和 MCP 所在任务。
- MCP 工具 `self.weather.today` 返回一句话，例如“济南今天阴，1~12℃；明天阴，2~3℃”。
