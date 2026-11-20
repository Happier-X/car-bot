# WiFi=1 语音链路实测记录（未完成）

> **2026-11-20 后续**：重烧同一冻结镜像后，15 秒冷启动 2/2 屏幕常亮；设备已处于 `Activation done`，不需要新激活码；BOOT 单击语音对话已通过（识别、回复、实际声音/口型、下一轮）。本页“未完成/黑屏无法激活”是 2026-11-18 当时的状态，不是最终结论。详见 `hardware-tests/wifi1-formal-voice-20261120-01/validation.md`。

日期：2026-11-18
固件仓库：`C:/code/car-bot/firmware/xiaozhi-esp32`（基线 547b140）
顶层仓库：`C:/code/car-bot`（基线 861a7e6）

## 结论

- `CAR_ROBOT_ENABLE_WIFI=1` 的真实构建通过，`Project build complete`，`CHILD_EXIT_CODE=0`。
- 但构建 stderr **不是空的**：39,476 字节，内容为 Kconfig NOTE 与 ESP-IDF CMake 组件包含目录告警，没有编译错误。因此不能按“stderr 为空”这一条报告为完全通过。
- 镜像已烧录并启动，Wi‑Fi 初始化、配网热点、连接上游 Wi‑Fi、OTA 检查均发生。
- OTA 返回 `Current is the latest version`，没有触发自动升级。
- 设备停在激活/绑定环节；屏幕在烧录 WiFi=1 镜像后变黑，无法在屏上读取激活码。
- 激活码已从串口日志提取到独立文件，未写入本记录：`C:/code/car-bot/tmp/activation-code-20261118.txt`
- 之后板子被断电重插，`COM6` 从系统消失（`Present=False`），无法继续协议、BOOT 对话、识别、回复、声音、口型和唤醒/打断测试。

## 镜像与烧录

冻结目录：`C:/code/car-bot/hardware-tests/wifi1-voice-20261118-01`

| 文件 | 字节数 | SHA-256 |
|---|---:|---|
| xiaozhi.bin | 2,627,968 | 3ef8da97e0d9e403f4c7bc40505bd307225d3f2621885dd36c6a4dffb5db2a87 |
| generated_assets.bin | 1,578,891 | 070aa0e50b2cf822e91129e3060d87b6946076fb9f5a15572c6ec2b6a4fb0aa0 |
| bootloader.bin | 16,736 | 见 manifest.json |
| partition-table.bin | 3,072 | 见 manifest.json |
| ota_data_initial.bin | 8,192 | 见 manifest.json |

烧录记录：

- 第一次烧录用了旧偏移 `0x10000/0x3f0000`，板子进入约 2,414 次软复位循环；日志 `tmp/serial-voice-20261118-01.log`，未见 Brownout。
- 按当前分区表 `0x0 / 0x8000 / 0xd000 / 0x20000 / 0x800000` 重烧同一冻结镜像，`CHILD_EXIT_CODE=0`，stderr 只有 esptool deprecated 告警；日志 `tmp/flash-wifi1-20261118-corrected-stdout.log`。
- 未做全片擦除；未读取或改动 NVS/eFuse。

## 上板观察

| 环节 | 结果 | 证据 |
|---|---|---|
| 启动 | 通过 | `tmp/serial-voice-20261118-03-corrected.log`：单次 POWERON，无 Brownout、无复位循环 |
| 面板初始化 | 日志通过，但实物黑屏 | 同上：`LcdDisplay: Turning display on`、`CO5300局部刷新已启用`、`Backlight: Set brightness to 75`；用户确认屏幕黑 |
| Wi‑Fi PHY | 通过 | 同上：`WifiManager: Initialized`、`phy_init`、Wi‑Fi 启动 |
| 配网热点 | 通过 | 同上：`SSID Xiaozhi-F73D`、`http://192.168.4.1`、Web server started |
| 连接上游 Wi‑Fi | 通过（用户提供凭据） | 后续日志进入 OTA/激活流程 |
| OTA 检查 | 通过，无升级 | `tmp/serial-voice-20261118-05-activation.log`：`Current version: 2.5.3`、`Current is the latest version`、`Running partition: ota_0` |
| 激活/绑定 | 未完成 | 同上：`Alert [link] 激活设备: xiaozhi.me`；屏幕黑，未在服务页绑定 |
| 协议/通道 hello | 未测 | 无 hello 日志 |
| BOOT 按键 → 识别 `>>` | 未测 | 无 |
| 回复 `<<`、声音、口型 | 未测 | 无 |
| 唤醒词、BOOT abort、唤醒重收音 | 未测 | 无 |

## 屏幕黑屏状态

- 离线 WiFi=0 固件时屏幕正常；烧录 WiFi=1 镜像后黑屏。
- 串口显示 LVGL 任务、FaceView 眨眼采样、背光 75% 仍在运行，没有崩溃/Backtrace/Brownout。
- 这是目前语音链路的阻塞点，不能把“屏幕黑”当作已通过。
- 未修改 `face_view`、触摸、云协议或欠压检测。

## 主机测试

命令：

```text
C:/Espressif/tools/python/v6.1/venv/Scripts/python.exe -m unittest discover -s scripts/tests -v
```

实际退出码：1。

```text
Ran 147 tests in 274.509s
FAILED (failures=2, errors=12, skipped=27)
```

- 2 项失败：板菜单自然排序、car-robot/config.json 重复默认 16MB Flash。
- 12 项错误：主要仍是 Windows 临时目录清理（WinError 32/5）、缺少测试所需可执行工具，以及 CI 选择相关测试；未把这些归因于本次 WiFi 开关。
- 完整日志：`C:/code/car-bot/tmp/voice-host-tests-20261118.log`

## 当前阻塞与下一步

1. 重新插好板子 USB，确认 `COM6` 回到系统（当前 `Present=False`）。
2. 解决屏幕黑屏：优先做离线 WiFi=0 镜像对照，判断是 WiFi=1 软件路径还是屏幕/排线硬件问题；对照前不要同时改云服务或音频配置。
3. 屏幕恢复后，用独立文件中的激活码在 `xiaozhi.me` 完成用户自己的绑定。
4. 绑定完成后按顺序测：协议 hello → BOOT 单击 → 识别 `>>` → 回复 `<<` → 实际声音/口型 → 下一轮收音；任何一步缺失就停在该环节。

## 操作备注

- 为排查配网页，曾短暂断开并重连本机 Wi‑Fi；已恢复为原网络 `Happier 的 Xiaomi15`。
- 串口采集每次使用新日志文件，未覆盖旧记录。
- 激活码等敏感内容单独保存，不在聊天或本记录中展开。
