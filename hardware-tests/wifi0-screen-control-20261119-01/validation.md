# WiFi=0 屏幕对照验证记录

日期：2026-11-19
目的：判定烧录 WiFi=1 镜像后黑屏，是 WiFi=1 软件路径问题，还是屏幕/排线硬件问题。

## 结论

**屏幕与排线本身正常，黑屏由 WiFi=1 路径触发。**

- WiFi=0 对照镜像烧录后，用户确认屏幕恢复，能看到表情/眼睛。
- WiFi=1 镜像下串口仍显示面板初始化、LVGL、FaceView 眨眼采样和背光 75%，但实物黑屏。
- 因此可以排除“面板/排线/背光完全损坏”这一类硬件故障。
- 尚未区分是 WiFi 初始化代码/内存占用，还是 WiFi 射频电流/干扰导致面板变黑；下一步需要做“WiFi=1 但不启动射频”的对照。

## 构建

- 开关：`main/boards/car-robot/config.h` → `CAR_ROBOT_ENABLE_WIFI 0`
- 命令：`idf.py build`（迁移后的 IDF 6.1，真实子进程等待脚本）
- 结果：
  - `Project build complete`
  - `CHILD_EXIT_CODE=0`
  - stderr **0 字节**（本次为空）
  - `xiaozhi.bin` 大小 0x281790，应用分区余量 0x16e870（36%）
- 日志：`build-stdout.log`、`build-stderr.log`

## 冻结镜像

目录：`C:/code/car-bot/hardware-tests/wifi0-screen-control-20261119-01`

| 文件 | 字节数 | SHA-256 |
|---|---:|---|
| xiaozhi.bin | 2,627,472 | e1a3b5742267b9ce1c07cd766892d5f1e41121c54a45b657de3153c5a5c46d64 |
| generated_assets.bin | 1,578,891 | 070aa0e50b2cf822e91129e3060d87b6946076fb9f5a15572c6ec2b6a4fb0aa0 |
| bootloader.bin | 16,736 | 0f53805b2fee489077e6c3c04c60732328c67f1036f817f5c6e17e6dbd928dda |
| partition-table.bin | 3,072 | 4811619cacae08ef2e0e71b7220c6033a346ca5da7ca179082408c963ef530b5 |
| ota_data_initial.bin | 8,192 | 7d2c7ac4888bfd75cd5f56e8d61f69595121183afc81556c876732fd3782c62f |
| config.h | 4,735 | cb2b2a1fd9cf9cd20523bf98a4d8dcce1d586ec7473251da5b0a98f470e415c2 |

## 烧录

- 授权：用户单独确认后执行。
- 偏移：`0x0 / 0x8000 / 0xd000 / 0x20000 / 0x800000`
- 不做全片擦除，不读取/改动 NVS/eFuse。
- 结果：`CHILD_EXIT_CODE=0`；每个分区 `Hash of data verified`。
- stderr：111 字节，仅 esptool 的 deprecated 包装器告警，不是烧录错误。
- 日志：`flash-stdout.log`、`flash-stderr.log`

## 上板对照

| 项目 | WiFi=0 对照 | WiFi=1 旧镜像 |
|---|---|---|
| 启动 | 单次 POWERON，无 Brownout | 单次 POWERON，无 Brownout |
| 面板初始化 | `Turning display on`、`Set brightness to 75` | 同样有 |
| LVGL/FaceView | 启动并有眨眼采样 | 同样有 |
| 屏幕实物 | **用户确认正常，看到表情/眼睛** | **用户确认全黑** |
| 空闲 SRAM | 约 154,971 字节 | 约 104,555 字节 |

对照串口日志：`serial-control.log`

## 下一步结论

1. 黑屏不是屏幕/排线硬件损坏，问题落在 WiFi=1 路径。
2. 先做最小二分：
   - 构建 WiFi=1、但 `Application::Initialize()` 不调用 `board.StartNetwork()` 的镜像：若仍黑，问题在代码/内存/显示交互；若正常，问题在 WiFi 启动后的射频或供电。
   - 再构建 WiFi=1、启动 WiFi 但不进配网/不连网的镜像，进一步区分“射频开启”与“配网/协议状态切换”。
3. 若只在射频开启后黑，优先测 AMOLED 3.3V 在 WiFi 启动瞬间的跌落；ESP32 没有 Brownout 不等于面板供电没有瞬时跌落。
4. 在这些对照完成前，保持 `CAR_ROBOT_ENABLE_WIFI 0`，避免默认镜像黑屏。

## 边界

- 未修改触摸、`face_view`、云协议实现或欠压检测。
- 未读取或改动 NVS/eFuse。
- 本轮只做 WiFi=0 对照与屏幕判定，没有继续激活、BOOT 对话或语音识别。
