# 外设自检镜像 periph-selftest-20261121-01

- 日期：2026-11-21
- 固件仓库提交：`768ec86`（`feat(car-robot): add peripheral self-test for BH1750 and yaw servo`）
- 构建时该改动尚未提交；冻结后提交的内容与构建工作区一致，提交 diff 为 198 行新增、0 行删除
- 上一提交：`324cab0`（本地闹钟）
- 目标板：car-robot（ESP32-S3-N16R8，16MB Flash）
- 开关：`CAR_ROBOT_ENABLE_WIFI=1`、`CAR_ROBOT_HOLIDAY_TEST_DAY=0`、`CAR_ROBOT_HOLIDAY_TEST_CYCLE=0`、`CAR_ROBOT_SELFTEST_PERIPH=1`、音量固定 80
- 状态：**已烧录并完成 150 秒自检观察**；结论见 VERIFICATION.md

## 构建证据

- 真实子进程 `CHILD_EXIT_CODE=0`
- `BUILD_COMPLETE=True`
- 构建 stderr：`0 B`（`build-stderr.log`）
- 构建 stdout 包含：`Project build complete.`
- 已确认 `car_robot_board.cc.obj` 参与编译
- 构建 stdout 有一条既有警告：`Warning: Emoji collection directory not found in png/ or gif/: twemoji_64`

## 镜像大小

- app `xiaozhi.bin`：2,648,480 B（0x2869a0）；ota_0 分区 4,128,768 B，余 1,480,288 B（36%）
- assets `generated_assets.bin`：4,793,655 B；assets 分区 8,388,608 B，余 3,594,953 B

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

见 `SHA256SUMS.txt`。关键文件：

- `xiaozhi.bin`：`7843b62dd97e40557053056083364e666a15b1e171ecd18f4e0eb00e008303c5`
- `generated_assets.bin`：`7347648d36a26f379ca143037f6ff84a9104d68dec289db2ff4d6d9bfdafced9`

## 本轮实现范围

全部代码包在 `#if CAR_ROBOT_SELFTEST_PERIPH` 内，默认宏为 0，不进入正式固件路径。

- 上电扫描 I2C1 的 0x08–0x77，逐个打印地址；0x23/0x5C、0x44、0x6B 缺失时分别明确报错或警告。
- BH1750 支持 0x23 与 0x5C：上电命令 `0x01`，连续高分辨率模式 `0x10`，等待 180ms。
- 传感器任务沿用现有 50ms 节拍，每 40 轮（约 2 秒）读取并打印一次 `BH1750: xx.x lx`；失败首次和每 30 次打印一次，不刷屏。
- 自检只读 lux，不接管亮度。
- yaw 舵机 GPIO17：1400 → 1600 → 1500us，各停 400ms，重复 3 轮；结束后保持 1500us PWM 输出，不调用 `ledc_stop`。
- pitch GPIO18 不参与自检。
- 不改 face_view / 表情 / 触摸 / 音量 / WiFi 激活逻辑。

## 默认关闭回归构建

宏改回 0 后重新构建：

- `CHILD_EXIT_CODE=0`、`BUILD_COMPLETE=True`、stderr `0 B`
- app 2,645,680 B（0x285eb0），余 1,483,088 B（36%）
- app SHA256：`15fbb21baae51c65124308099e16ece75c6a7ed23581f49162f065a7021ff483`
- 与闹钟镜像同为 2,645,680 B，但 hash 不同；两次独立构建内嵌的构建信息不同，不能互相替代或据此宣称等价

## 实测结果

- 5 区烧录全部 `Hash of data verified`，未全片擦除
- I2C 扫描到 0x23 / 0x44 / 0x5A / 0x6B；0x5C 无；0x23 在位
- BH1750 就绪 0x23；150 秒读数 0.0 lx，用户确认关灯，不是读失败
- 舵机三轮 1400→1600→1500us 完成，最后保持 1500us PWM，无报错
- BOD / Brownout / ESP_ERROR / Backtrace / 重启：无
- 扫描期 1 条 I2C probe 超时（328ms），比首次舵机动作（1668ms）早 1340ms
- 闹钟 4 个工具注册，无 Alarm 错误
- 默认宏=0 镜像 15fbb21b 未冻结，重建 SHA 会变；板子暂时停留在自检镜像

## 附文件

- `config.h`：构建时宏=1 的开关快照
- `car_robot_board.cc`：本轮源码快照
- `PERIPHERAL_SELFTEST.md`：接线、上电行为、验收步骤
- `build-stdout.log` / `build-stderr.log`：宏=1 的真实构建日志
- `default-build-stdout.log` / `default-build-stderr.log`：宏=0 回归构建日志
- `git-commit.txt` / `git-status.txt`：冻结时提交与工作区快照
- `flash-stdout.log` / `flash-stderr.log`：真实烧录日志
- `serial-selftest-01.log`：150 秒冷启动/自检串口日志
- `serial-lightcheck-02.log`：40 秒光照确认日志
