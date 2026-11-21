# BH1750 自动亮度镜像 bh1750-auto-brightness-20261121-01

- 日期：2026-11-21
- 固件仓库提交：`94a57a3`（`feat(car-robot): add BH1750 ambient light auto brightness`）
- 上一提交：`768ec86`（BH1750 + 舵机自检）
- 目标板：car-robot（ESP32-S3-N16R8，16MB Flash）
- 开关：`CAR_ROBOT_ENABLE_WIFI=1`、`CAR_ROBOT_HOLIDAY_TEST_DAY=0`、`CAR_ROBOT_HOLIDAY_TEST_CYCLE=0`、音量固定 80
- 自检宏 `CAR_ROBOT_SELFTEST_PERIPH` 已移除；本版不含舵机自检
- 状态：构建完成，**未烧录**；等待单独烧录授权

## 构建证据

- 真实子进程 `CHILD_EXIT_CODE=0`
- `BUILD_COMPLETE=True`
- 构建 stderr：`0 B`（`build-stderr.log`）
- 构建 stdout 包含：`Project build complete.`
- 已确认 `car_robot_board.cc.obj` 参与编译
- 构建 stdout 有一条既有警告：`Warning: Emoji collection directory not found in png/ or gif/: twemoji_64`

## 镜像大小

- app `xiaozhi.bin`：2,649,728 B（0x286e80）；ota_0 分区 4,128,768 B，余 1,480,064 B（36%）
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

- `xiaozhi.bin`：`8514e64d72293c1a76f575891b6f7c2db987790bcf64a5d8db009e33a8397b3c`
- `generated_assets.bin`：`7347648d36a26f379ca143037f6ff84a9104d68dec289db2ff4d6d9bfdafced9`

## 本轮实现范围

- 上电扫描 I2C1 0x08–0x77，逐个打印地址；明确输出 `0x23 命中` / `0x5C 命中` / `未找到`。
- BH1750 支持 0x23 与 0x5C：上电命令 `0x01`、连续高分辨率 `0x10`；初始化等待 500ms，打印首次 lux 与当前亮度。
- 传感器任务每约 2 秒读一次，打印 `BH1750: xx.x lx（均值 xx.x）`。
- 自动亮度：最近 4 次滑动平均，对数映射 5–100；lux > 2000 时不低于 85；原始值 0xFFFF 饱和给 100。
- 防抖：目标与当前差 > 8 才改，两次改动间隔 ≥ 2 秒；开机前 5 秒不接管。
- 手动优先：检测到外部亮度变化后暂停 60 秒；时间戳只存 RAM。
- 读失败保持当前亮度，只打一次错误日志。
- 新增 MCP 工具 `self.sensor.get_light`，返回 valid/lux/brightness/saturated。
- 不碰表情、触摸、驾驶反馈、音量、WiFi 激活逻辑；只写 0x51 背光寄存器。

## 附文件

- `config.h`：构建时开关快照
- `car_robot_board.cc`：本轮源码快照
- `BH1750_AUTO_BRIGHTNESS.md`：接线、映射、防抖与验收
- `build-stdout.log` / `build-stderr.log`：真实构建日志
- `git-commit.txt` / `git-status.txt`：冻结时提交与工作区快照
