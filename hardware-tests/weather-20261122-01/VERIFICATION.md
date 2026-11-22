# B/C 实测记录：律动开关 + 天气预报（weather-20261122-01）

日期：2026-11-22
镜像：`weather-20261122-01`，`xiaozhi.bin` SHA256 `469767a842f84badadcbaa0ee5b3539f7472f17b98dc306a717f2f5a90a844ab`
app 2,681,424 B，ota_0 余 1,447,344 B

## B. 律动开关

新增 `GET /api/groove`，回读当前状态（默认关闭、重启保持关闭）。

```text
GET  /api/groove          -> {"ok":true,"on":false}|200
POST /api/groove {"on":true}  -> {"ok":true,"on":true}|200
GET  /api/groove          -> {"ok":true,"on":true}|200
POST /api/groove {"on":false} -> {"ok":true,"on":false}|200
GET  /api/groove          -> {"ok":true,"on":false}|200
```

小程序首页：进页面只 GET 回读，不主动改状态；拨动开关才 POST，失败回滚并提示。
`/api/look` 仍会顺手关律动（手动转头优先），参数未改。

## C. 天气预报

- 数据源：Open-Meteo，HTTPS + 证书 bundle，超时 5 秒。
- 城市表（固定，未编造坐标）：济南 36.65/117.12、北京、上海、广州、深圳、杭州、成都、武汉、西安、南京、重庆、天津、苏州、青岛、郑州、长沙、沈阳、大连、厦门、福州；另接受 `"lat,lon"` 输入。
- 城市存 NVS：namespace `weather`，键 `city`。
- 缓存 30 分钟；`cached` 字段标识是否命中缓存。
- 请求放在独立任务里，MCP/界面不会因为 5 秒网络卡住。

### 实际拿到的数据（济南）

```text
POST /api/weather/city {"city":"济南"} -> {"ok":true,"city":"济南"}|200 t=0.32s
GET  /api/weather -> {"ok":true,"city":"济南",
  "today":{"date":"2026-11-22","tmax":12,"tmin":1,"weather":"阴"},
  "tomorrow":{"date":"2026-11-23","tmax":10,"tmin":2,"weather":"阴"},
  "cached":false}|200 t=5.24s
GET  /api/weather -> 同上，cached:true|200 t=1.89s
POST /api/weather/city {"city":"火星"} -> {"ok":false,"error":"unknown_city"}|400
```

### 失败路径

- 未设城市：`{"ok":false,"error":"city_not_set"}`（HTTP 503）
- 网络/超时：`{"ok":false,"error":"network"}`
- 解析失败：`{"ok":false,"error":"parse"}`
- 不显示任何假数据；小程序里显示“天气不可用”并给出原因。

### MCP

新增 `self.weather.today`，启动日志有 `MCP: Add tool: self.weather.today`。
返回一句话，例如“济南今天阴，1~12℃；明天阴，2~10℃”。
**未做语音端到端验证**：需要唤醒词进入对话并由云端发起 tools/call，本轮没有打这条链路。

## 启动崩溃观察（如实记录）

首次烧录后冷启动出现一次 Guru Meditation（LoadProhibited），栈在
`esp_mbedtls_write → ssl_write → esp_mqtt_client_publish → MqttProtocol::SendText`，
即 MQTT 连接建立后第一次发布 MCP 工具列表时写 TLS 崩了。
随后同一镜像重启一次完全正常（MQTT 连上、LanApi 监听、无 Guru），之后所有 B/C 测试均在同一进程完成，无再复现。

判定：**与天气/律动代码无直接关系**（崩溃发生在天气任务创建之前，栈里没有 weather/groove 帧），
更像原有 MQTT/TLS 重连路径的间歇问题；本轮不现场改，单独记录待查。

## 未做

- 语音问天气的端到端验证（需要云端 tools/call）。
- 小程序界面只能在微信开发者工具里目视验收，本轮只做了语法/JSON 校验。
