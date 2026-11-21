# BH1750 五点中位数自动亮度验证记录 20261121-01

## 结论

- 已把 4 点滑动平均改为 5 点滑动中位数，并修复窗口装满后写指针不再前进的问题。
- 构建真实通过：`CHILD_EXIT_CODE=0`、`Project build complete`、stderr 0 B。
- 镜像已冻结；**未烧录**，遮挡/强光与闹钟实测等待烧录授权。

## 改动范围

- `car_robot_board.cc`：新增 `kLuxWindowSize = 5` 与独立写指针 `lux_window_write_`。
- 每次采样写入当前槽后，写指针 `(index + 1) % 5` 前进，窗口满后继续覆盖最旧样本。
- 满 5 个样本后复制到临时数组做插入排序，取中间值作为中位数。
- 窗口未满时只打印 `BH1750: xx.x lx（窗口 n/5）` 并保持当前亮度，不做判断。
- 保留：差值 > 8 才改、两次改动间隔 ≥ 2000ms、开机前 5 秒不接管、手动优先 60 秒、lux > 2000 不低于 85、饱和给 100。
- 未改：表情、触摸、音频、WiFi、音量（固定 80）、闹钟、NVS/eFuse。

## 构建证据

```text
CHILD_EXIT_CODE=0
BUILD_COMPLETE=True
STDERR_BYTES=0
STDERR_LINES=0
```

```text
[4/10] Building CXX object esp-idf/main/CMakeFiles/__idf_main.dir/boards/car-robot/car_robot_board.cc.obj
xiaozhi.bin binary size 0x286f20 bytes. Smallest app partition is 0x3f0000 bytes. 0x1690e0 bytes (36%) free.
Project build complete. To flash, run:
```

本次增量构建 stdout 未出现 warning / error / CMake NOTE；stderr 为 0 B。

## 镜像与 SHA256

- `xiaozhi.bin`：2,649,888 B，SHA256 `41be3864d7725187368718116dba54517ebf676196b7a771f4e4b028241b4345`
- `generated_assets.bin`：4,793,655 B，SHA256 `7347648d36a26f379ca143037f6ff84a9104d68dec289db2ff4d6d9bfdafced9`
- 固件提交：`6e16e7e`；工作区干净

## 未做

- 未烧录，未做冷启动串口采集。
- 未实测单点尖峰（如 487.5 lx）是否被中位数滤掉。
- 未跑闹钟 5 项：定时响铃、BOOT 停止、daily 跨天、对话中补响、同分钟双闹钟。
- 以上都需要烧录后在同一镜像上验证。

## 烧录计划（待授权）

- 五区：`0x0` / `0x8000` / `0xd000` / `0x20000` / `0x800000`
- 不做全片擦除，不碰 NVS/eFuse
- 烧完断电 ≥15 秒再上电，先抓冷启动与 I2C 扫描，再做遮挡/强光和闹钟
