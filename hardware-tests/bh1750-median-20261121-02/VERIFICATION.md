# BH1750 中位数 + 窗口自检验证记录 20261121-02

## 构建

```text
CHILD_EXIT_CODE=0
BUILD_COMPLETE=True
STDERR_BYTES=0
STDERR_LINES=0
```

```text
[4/10] Building CXX object esp-idf/main/CMakeFiles/__idf_main.dir/boards/car-robot/car_robot_board.cc.obj
xiaozhi.bin binary size 0x287050 bytes. Smallest app partition is 0x3f0000 bytes. 0x168fb0 bytes (36%) free.
Project build complete. To flash, run:
```

- 固件提交：`7dd9b4f`；工作区干净
- `xiaozhi.bin` SHA256：`ecfa013cbb8d07748cc8399b2d370a044ee613e9c9b2a0dceca56dcad02b807e`

## 窗口逻辑

- 写指针与计数分离：`lux_window_write_` 每次 `(index + 1) % 5`，`lux_window_count_` 封顶到 5。
- 满 5 个样本后排序取中位数；未满 5 个只打印 `窗口 n/5`，不做亮度判断。
- 读失败直接返回，不写入窗口。
- 一次性自检：连续 6 个相同样本时打印窗口内容，每个启动周期只打一次。

## 实测

待烧录后补充：正常光照 30 秒、遮挡 60 秒、放开 60 秒，以及窗口自检原始行。

## 烧录

- 烧录前核对 `xiaozhi.bin` SHA256 = `ecfa013cbb8d07748cc8399b2d370a044ee613e9c9b2a0dceca56dcad02b807e`。
- 5 区全部 `Hash of data verified`，`CHILD_EXIT_CODE=0`，stderr 0 B；未全片擦除，未碰 NVS/eFuse。
- 日志：`flash-stdout.log` / `flash-stderr.log`。

## 启动与窗口自检（`serial-normal-30s.log`）

```text
rst:0x1 (POWERON),boot:0x8 (SPI_FAST_FLASH_BOOT)
I (2488) CarRobotBoard: BH1750: 0.0 lx（窗口 2/5）
I (4638) CarRobotBoard: BH1750: 0.0 lx（窗口 3/5）
I (6688) CarRobotBoard: BH1750: 0.0 lx（窗口 4/5）
I (8828) CarRobotBoard: BH1750: 0.0 lx（中位数 0.0）
I (8828) Backlight: Set brightness to 5
I (8828) CarRobotBoard: 自动亮度：0.0 lx → 5%（原 75%）
I (12898) CarRobotBoard: BH1750 窗口自检：连续 6 次 0.0 lx，write=2 count=5 window=[0.0, 0.0, 0.0, 0.0, 0.0] 中位数=0.0
```

- `write=2` 证明窗口满 5 个后写指针继续 0 → 1 → 2，不再冻在 0。
- 5 个样本满后才做亮度判断；前 4 个样本只打印进度。

## 180 秒光照循环尝试（`serial-lightcycle-180s.log`）

- 全程 89 条读数都是 `0.0 lx（中位数 0.0）`，亮度保持 5%，没有出现上升或下降。
- 说明采集期间传感器始终无光或被遮住；30 秒正常光 / 60 秒遮挡 / 60 秒放开的光照变化没有实际发生。
- 无 Brownout / BOD / ESP_ERROR / Backtrace / Guru Meditation。

## 结论

- 窗口滑动、5 点中位数、满 5 个才判断：已由启动日志证明。
- 读失败样本不入窗口：代码路径存在，但本轮没有制造读失败，未实测。
- 亮度跟随：仍未得到有效光照变化验证；需要用户把传感器露出或用手电照一下后重跑 30/60/60。
