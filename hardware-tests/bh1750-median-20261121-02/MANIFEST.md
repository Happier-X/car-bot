# BH1750 中位数 + 窗口自检镜像 bh1750-median-20261121-02

- 日期：2026-11-21
- 固件仓库提交：`7dd9b4f`（`feat(car-robot): add one-shot BH1750 window diagnostic`）
- 上一提交：`6e16e7e`（5 点中位数）
- 目标板：car-robot（ESP32-S3-N16R8，16MB Flash）
- 开关：`CAR_ROBOT_ENABLE_WIFI=1`、`CAR_ROBOT_HOLIDAY_TEST_DAY=0`、`CAR_ROBOT_HOLIDAY_TEST_CYCLE=0`、音量固定 80
- 状态：**已烧录**；窗口滑动/中位数已通过启动日志确认，亮度跟随等待有效光照重测（见 VERIFICATION.md）

## 本轮改动

- 写指针 `lux_window_write_` 每次循环前进，样本计数 `lux_window_count_` 封顶到 5。
- 5 点滑动中位数；窗口未满时不做亮度判断。
- 读失败样本不进入窗口（读取失败直接返回，不写入）。
- 新增一次性窗口自检：连续 6 个相同样本时打印 `write`、`count`、5 个窗口值和当前中位数，每个启动周期只打一次。
- 保留：差值 > 8 才改、间隔 ≥ 2000ms、开机 5 秒不接管、手动优先 60 秒、lux > 2000 不低于 85、饱和给 100。
- 未改表情、触摸、音频、WiFi、音量、闹钟、NVS/eFuse。

## 构建证据

- 真实子进程 `CHILD_EXIT_CODE=0`
- `BUILD_COMPLETE=True`
- 构建 stderr：`0 B`
- stdout 包含 `Project build complete.`
- 已确认 `car_robot_board.cc.obj` 参与编译
- 增量构建 stdout 无 warning / error / CMake NOTE

## 镜像大小

- app `xiaozhi.bin`：2,650,192 B（0x287050）；ota_0 分区 4,128,768 B，余 1,478,576 B（36%）
- assets `generated_assets.bin`：4,793,655 B；余 3,594,953 B

## 烧录偏移

| 偏移 | 文件 |
|---|---|
| `0x0` | `bootloader.bin` |
| `0x8000` | `partition-table.bin` |
| `0xd000` | `ota_data_initial.bin` |
| `0x20000` | `xiaozhi.bin` |
| `0x800000` | `generated_assets.bin` |

不做全片擦除；不碰 NVS 凭据 / eFuse。

## SHA256

- `xiaozhi.bin`：`ecfa013cbb8d07748cc8399b2d370a044ee613e9c9b2a0dceca56dcad02b807e`
- `generated_assets.bin`：`7347648d36a26f379ca143037f6ff84a9104d68dec289db2ff4d6d9bfdafced9`

## 附文件

- `config.h` / `car_robot_board.cc`：构建时源码快照
- `build-stdout.log` / `build-stderr.log`：真实构建日志
- `flash-stdout.log` / `flash-stderr.log`：真实烧录日志
- `serial-normal-30s.log`：烧录后 30 秒启动与窗口自检日志
- `serial-lightcycle-180s.log`：180 秒光照循环尝试日志
- `git-commit.txt` / `git-status.txt`：冻结时提交与工作区快照
- `VERIFICATION.md`：构建与实测记录
