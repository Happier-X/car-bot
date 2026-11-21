# 温湿度语音查询验证（2026-11-20）

## 结论

通过。新增 MCP 工具 `self.sensor.get_climate` 后，用户唤醒车机并问“现在温度和湿度是多少”，模型先调用该工具，再用语音回答；回答中的温度/湿度与同一时刻 SHT30 串口读数一致。

本轮按要求**没有改屏幕、表情、触摸、音频、WiFi、音量（固定 80）和 NVS/eFuse**。只改 `car_robot_board.cc`：缓存 SHT30 最近一次有效温湿度，并注册一个只读 MCP 工具。

## 改动

文件：`firmware/xiaozhi-esp32/main/boards/car-robot/car_robot_board.cc`

- 新增缓存字段：`temperature_c_`、`humidity_pct_`、`climate_valid_`，与现有 `sensor_summary_` 共用 `sensor_mutex_`。
- SHT30 每 2 秒读取成功后更新缓存；读取失败或 CRC 失败时把 `climate_valid_` 置 false，不沿用上一次值冒充当前值。
- 新增 `InitializeTools()`，注册 `self.sensor.get_climate`：
  - 无参数。
  - 有效时返回 `{"valid":true,"temperature_c":15.3,"humidity_percent":62.6}`。
  - 未就绪时返回 `{"valid":false}`。
- 工具通过 `McpServer::AddTool` 注册，模型可见；未改公共 `McpServer`、显示或音频代码。

## 构建证据

- 命令：`powershell -NoProfile -ExecutionPolicy Bypass -File tmp/build_climate_tool_20261120.ps1`
- 真实子进程：`CHILD_EXIT_CODE=0`
- 构建标记：`Project build complete`（`tmp/climate-tool-build-20261120-stdout.log` 第 292 行）
- stderr：`0` 字节，`0` 行
- 应用大小：`0x281d80`（2,628,992 字节），最小 app 分区 `0x3f0000`，剩余 `0x16e280`（36%）
- `xiaozhi.bin` 中可检索到 `self.sensor.get_climate`

镜像 SHA256：

| 文件 | 字节 | SHA256 |
|---|---:|---|
| `xiaozhi.bin` | 2,628,992 | `f1c8558fd309056f9bee905c2f82400f6ea829f202bc10157314658ad888956a` |
| `generated_assets.bin` | 1,578,891 | `070aa0e50b2cf822e91129e3060d87b6946076fb9f5a15572c6ec2b6a4fb0aa0` |

## 烧录证据

- 端口：`COM6`，用户单独确认烧录并授权。
- 偏移：`0x0` bootloader、`0x8000` partition-table、`0xd000` ota_data_initial、`0x20000` xiaozhi、`0x800000` generated_assets。
- 真实子进程：`CHILD_EXIT_CODE=0`，stderr `0` 字节。
- 5 个区域均出现 `Hash of data verified`。
- 未全片擦除；未写 NVS/eFuse。

## 上电与屏幕

用户将整机断电 ≥15 秒后重新上电，确认屏幕正常。本轮没有修改显示路径，因此屏幕行为应与音量 80 正式镜像一致。

## 语音查询实测

串口采集：`tmp/serial-climate-voice-20261120-01.log`，窗口 20.898–90.538 秒；烧录后的启动早期日志在采集开始前，未包含在本文件中。

关键行（脱敏日志行号）：

- L61 `I (38188) Application: Wake word detected: 你好小智 (state: 3)`
- L62 `StateMachine: State: idle -> connecting`
- L73 `StateMachine: State: connecting -> listening`
- L108 `I (46258) Application: >> [speech redacted]`（用户问温度/湿度）
- L112 `I (47248) CarRobotBoard: 温湿度：温度=15.31℃ 湿度=62.60% 校验通过`
- L114 `I (47368) Application: << % self.sensor.get_climate...`（模型调用工具）
- L120 `I (48768) Application: << [speech redacted]`（语音回复）
- L136 `StateMachine: State: speaking -> listening`

语音回复中的数值为温度 `15.3℃`、湿度 `62.6%`；与 L112 的 `15.31℃ / 62.60%` 一致。用户确认“听到了，两个数字都合理”。

## 未测边界

- 只测了一次语音查询；未统计连续多次提问。
- 未人为制造 SHT30 读取失败，因此 `valid:false` 的语音表现未实测。
- 采集从启动后约 20.9 秒开始，未包含本轮烧录后的完整启动日志；屏幕正常由用户目视确认。
- 未改屏幕，因此没有新的屏幕截图或布局验证。

## 隐私处理

- 提交的日志已把 `>>`/`<<` 的识别/回复文本替换为 `[speech redacted]`；保留 `self.sensor.get_climate` 工具调用行作为证据。
- 日志中未出现 SSID、IP、主机名或 MAC；已用正则回扫，0 泄漏。
- 原始未脱敏日志仅保留在本机 `tmp/serial-climate-voice-20261120-01.log`，未提交。

## 文件

- `xiaozhi.bin`
- `generated_assets.bin`
- `bootloader.bin`
- `partition-table.bin`
- `ota_data_initial.bin`
- `build-stdout.log`
- `build-stderr.log`
- `build-receipt.txt`
- `build-script.ps1`
- `flash-stdout.log`
- `flash-stderr.log`
- `flash-script.ps1`
- `car_robot_board.cc`
- `config.h`
- `serial-climate-voice-01.sanitized.log`
- `capture-script.py`
- `manifest.json`
- `validation.md`
