# BH1750 五点中位数镜像 bh1750-median-20261121-01

- 日期：2026-11-21
- 固件仓库提交：`6e16e7e`（`fix(car-robot): use 5-sample median for BH1750 auto brightness`）
- 上一提交：`94a57a3`（BH1750 自动亮度）
- 目标板：car-robot（ESP32-S3-N16R8，16MB Flash）
- 开关：`CAR_ROBOT_ENABLE_WIFI=1`、`CAR_ROBOT_HOLIDAY_TEST_DAY=0`、`CAR_ROBOT_HOLIDAY_TEST_CYCLE=0`、音量固定 80
- 状态：**已构建并冻结，未烧录**；烧录等待单独授权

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

## 烧录偏移（本轮未执行）

| 偏移 | 文件 |
|---|---|
| `0x0` | `bootloader.bin` |
| `0x8000` | `partition-table.bin` |
| `0xd000` | `ota_data_initial.bin` |
| `0x20000` | `xiaozhi.bin` |
| `0x800000` | `generated_assets.bin` |

不做全片擦除；不碰 NVS 凭据 / eFuse。

## SHA256

见 `SHA256SUMS.txt`。关键文件：

- `xiaozhi.bin`：`41be3864d7725187368718116dba54517ebf676196b7a771f4e4b028241b4345`
- `generated_assets.bin`：`7347648d36a26f379ca143037f6ff84a9104d68dec289db2ff4d6d9bfdafced9`

## 附文件

- `config.h` / `car_robot_board.cc`：构建时源码快照
- `build-stdout.log` / `build-stderr.log`：真实构建日志
- `git-commit.txt` / `git-status.txt`：冻结时提交与工作区快照
- `VERIFICATION.md`：构建与验证记录
