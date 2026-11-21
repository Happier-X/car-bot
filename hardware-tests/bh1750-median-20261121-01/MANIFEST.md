# BH1750 五点中位数镜像 bh1750-median-20261121-01

- 日期：2026-11-21
- 固件仓库提交：`6e16e7e`（`fix(car-robot): use 5-sample median for BH1750 auto brightness`）
- 上一提交：`94a57a3`（BH1750 自动亮度）
- 目标板：car-robot（ESP32-S3-N16R8，16MB Flash）
- 开关：`CAR_ROBOT_ENABLE_WIFI=1`、`CAR_ROBOT_HOLIDAY_TEST_DAY=0`、`CAR_ROBOT_HOLIDAY_TEST_CYCLE=0`、音量固定 80
- 状态：**已烧录并完成 240 秒冷启动采集**；低光映射通过，亮光回升、尖峰与闹钟 5 项待补测

## 本轮改动

- 4 点滑动平均改为 **5 点滑动中位数**。
- 修复原实现窗口装满后写指针不再前进的问题：新增 `lux_window_write_`，每次采样后循环前进。
- 窗口未填满（前 5 个样本）时只打印 `窗口 n/5`，保持当前亮度，不做判断。
- 中位数对单点尖峰免疫；保留差值 > 8 才改、两次改动间隔 ≥ 2000ms、开机前 5 秒不接管、手动优先 60 秒、lux > 2000 不低于 85、饱和给 100。
- 未改表情、触摸、音频、WiFi、音量、闹钟、NVS/eFuse。

## 构建证据

- 真实子进程 `CHILD_EXIT_CODE=0`
- `BUILD_COMPLETE=True`
- 构建 stderr：`0 B`（`build-stderr.log`）
- 构建 stdout 包含：`Project build complete.`
- 已确认 `car_robot_board.cc.obj` 参与编译
- 本次为增量构建，stdout 无 warning / error / CMake NOTE

## 镜像大小

- app `xiaozhi.bin`：2,649,888 B（0x286f20）；ota_0 分区 4,128,768 B，余 1,478,880 B（36%）
- assets `generated_assets.bin`：4,793,655 B；assets 分区 8,388,608 B，余 3,594,953 B
- bootloader：16,736 B（0x4160）；余 16,032 B（49%）

## 烧录记录

- 烧录前核对 `xiaozhi.bin` SHA256 = `41be3864d7725187368718116dba54517ebf676196b7a771f4e4b028241b4345`，与冻结记录一致。
- 五区全部 `Hash of data verified`；烧录子进程 `CHILD_EXIT_CODE=0`，stderr 0 B。
- 烧完断电 ≥15 秒再上电，冷启动 `rst:0x1 (POWERON)`。
- 串口日志：`serial-lightcycle-240s.log`（78,197 B，240 秒）。
- 结果摘要：I2C 扫描到 `0x23 / 0x44 / 0x5A / 0x6B`；BH1750 `0x23` 命中；窗口 `2/5 → 3/5 → 4/5 → 5/5`；5 个 0.0 lx 样本后亮度 75% → 5%；之后 117 条读数仍全部 0.0 lx，光照未变化。
- 无 Brownout / BOD / ESP_ERROR / Backtrace；开机扫描有 1 条 `i2c.master: probe device timeout`，扫描继续完成，后续无 I2C 读错误。

| 偏移 | 文件 | 校验 |
|---|---|---|
| `0x0` | `bootloader.bin` | `Hash of data verified` |
| `0x8000` | `partition-table.bin` | `Hash of data verified` |
| `0xd000` | `ota_data_initial.bin` | `Hash of data verified` |
| `0x20000` | `xiaozhi.bin` | `Hash of data verified` |
| `0x800000` | `generated_assets.bin` | `Hash of data verified` |

不做全片擦除；不碰 NVS 凭据 / eFuse。

## SHA256

见 `SHA256SUMS.txt`。关键文件：

- `xiaozhi.bin`：`41be3864d7725187368718116dba54517ebf676196b7a771f4e4b028241b4345`
- `generated_assets.bin`：`7347648d36a26f379ca143037f6ff84a9104d68dec289db2ff4d6d9bfdafced9`

## 附文件

- `config.h` / `car_robot_board.cc`：构建时源码快照
- `build-stdout.log` / `build-stderr.log`：真实构建日志
- `flash-stdout.log` / `flash-stderr.log`：真实烧录日志
- `serial-lightcycle-240s.log`：240 秒冷启动与光照采集
- `git-commit.txt`：冻结时提交
- `VERIFICATION.md`：构建、烧录与验证记录
