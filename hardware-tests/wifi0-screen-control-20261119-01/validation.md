# WiFi=0 屏幕对照验证记录（含 2026-11-19 更正）

日期：2026-11-19
目的：判定烧录 WiFi=1 镜像后黑屏，是 WiFi=1 软件路径问题，还是屏幕/排线硬件问题。

## 结论（已更正）

> 后续 3 轮重复对照见 `hardware-tests/screen-blackout-20261119-01/validation.md`：烧录后黑屏两种镜像都会偶发；WiFi=1 整机重上电后仍会运行中变黑，WiFi=0 不会。

**屏幕、背光和排线本身正常；WiFi=1 的黑屏不是永久性故障，重新上电后同一镜像可以恢复显示。**

- WiFi=0 对照镜像烧录后，用户确认能看到表情/眼睛。
- WiFi=1 镜像首次启动后曾黑屏，但串口仍有面板初始化、LVGL、FaceView 眨眼采样和背光 75%。
- 用户随后对同一 WiFi=1 镜像**重新上电**，屏幕恢复，顶部显示时间。
- 时间只在 `LvglDisplay::UpdateStatusBar()` 满足“设备 idle + 系统时间 ≥ 2025”时显示；这证明 WiFi=1 至少有一次完成联网校时并进入 idle，屏幕和网络都工作过。
- 因此此前“WiFi=1 路径必然导致黑屏”的结论过强。当前证据只能说明：**烧录/复位后的首次启动存在面板未点亮的时序问题，整机断电重上电可以恢复；尚不能确定它只发生在 WiFi=1。**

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
| 屏幕实物（烧录/复位后） | **用户确认正常，看到表情/眼睛** | **用户确认全黑** |
| 屏幕实物（整机重新上电后） | 未单独复测 | **恢复，显示表情/眼睛和顶部时间** |
| 时间显示 | 无，日志为 `System time not set (tm_year=70)` | 有 `HH:MM`，说明已联网校时并进入 idle |
| 空闲 SRAM | 约 154,971 字节 | 约 104,555 字节 |

对照串口日志：`serial-control.log`

## 下一步结论

1. 黑屏不是屏幕/排线硬件损坏，也不是 WiFi=1 永久不兼容；优先按“烧录/软复位后的面板初始化或供电时序”排查。
2. 先做可重复的对照，每种镜像至少 3 次，记录“烧录后不重新上电”和“整机重新上电”两种状态：
   - WiFi=1：烧录后观察是否黑屏 → 整机断电重上电 → 观察是否恢复并显示时间。
   - WiFi=0：同样流程。
   - 若只有 WiFi=1 在烧录后黑、重新上电恢复，重点查 WiFi=1 启动时序与面板初始化的竞态；若两种镜像都会偶发，重点查烧录后 RTS 复位与 AMOLED 供电/复位时序。
3. 对照时同步采集串口，确认 `esp_lcd_panel_reset/init`、`draw_bitmap` 是否有错误返回，以及黑屏时 FaceView 是否仍在刷新。
4. 在原因定位前保持 `CAR_ROBOT_ENABLE_WIFI 0`；不要为了“能亮”去关闭欠压检测或改面板初始化参数。
5. 屏幕稳定后再恢复 WiFi=1，继续激活绑定、协议 hello、BOOT 对话和声音验证。

## 边界

- 未修改触摸、`face_view`、云协议实现或欠压检测。
- 未读取或改动 NVS/eFuse。
- 本轮只做 WiFi=0 对照与屏幕判定，没有继续激活、BOOT 对话或语音识别。
