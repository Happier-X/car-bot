# BH1750 自动亮度验证记录 20261121-01

## 结论

构建、烧录、冷启动和 60 秒串口观察均已完成。

- 构建：真实通过（`CHILD_EXIT_CODE=0`、`Project build complete`、stderr 0 B）
- 烧录：5 个区域全部 `Hash of data verified`，未全片擦除，未碰 NVS/eFuse
- 冷启动：`rst:0x1 (POWERON)`，I2C 扫描到 0x23 / 0x44 / 0x5A / 0x6B，BH1750 0x23 命中
- 自动亮度：41.7 lx 时从 75% 调到 43%，与对数映射一致
- 串口：无 Brownout / BOD / ESP_ERROR / Backtrace；有 1 条扫描期 I2C probe 超时
- 未做：语音查询 get_light、长时间遮挡/强光循环、手动亮度 60 秒优先的实测

## 构建证据

```
CHILD_EXIT_CODE=0
BUILD_COMPLETE=True
STDERR_BYTES=0
STDERR_LINES=0
```

```
[6/13] Building CXX object esp-idf/main/CMakeFiles/__idf_main.dir/boards/car-robot/car_robot_board.cc.obj
xiaozhi.bin binary size 0x286e80 bytes. Smallest app partition is 0x3f0000 bytes. 0x169180 bytes (36%) free.
Project build complete. To flash, run:
```

既有警告：

```
Warning: Emoji collection directory not found in png/ or gif/: twemoji_64
```

## 烧录证据

- 端口：COM6
- 偏移：`0x0` / `0x8000` / `0xd000` / `0x20000` / `0x800000`
- 5 个区域均有 `Hash of data verified`
- 最后一行：`Hard resetting via RTS pin...`
- 烧录 stderr：0 B
- 未执行 `erase-flash`；未写 NVS 凭据；未动 eFuse

## 冷启动与 I2C 扫描

串口日志：`serial-boot-01.log`（冷启动，POWERON）。

I2C 扫描原始输出行：

```
I (318) CarRobotBoard: I2C scan: 0x23
I (318) CarRobotBoard: I2C scan: 0x44
E (328) i2c.master: probe device timeout. Please check if xfer_timeout_ms and pull-ups are correctly set up
I (328) CarRobotBoard: I2C scan: 0x5A
I (328) CarRobotBoard: I2C scan: 0x6B
I (328) CarRobotBoard: I2C scan done: 4 device(s)
I (338) CarRobotBoard: BH1750 探测：0x23 命中
```

结论：

- 0x23 = BH1750，命中
- 0x44 = SHT30，命中
- 0x5A = CST9217 触摸，命中
- 0x6B = QMI8658，命中
- 扫描期在 0x44 与 0x5A 之间有一次 probe 超时（10ms 超时），不影响四个设备后续读取；之后 60 秒内没有重复 I2C 错误

## 首次 lux 与对应亮度

```
I (2018) CarRobotBoard: BH1750 首次读数：41.7 lx，当前亮度 1%
I (2018) CarRobotBoard: BH1750 就绪：地址 0x23，连续高分辨率模式（1 lx，约 120ms）
I (2488) CarRobotBoard: BH1750: 41.7 lx（均值 41.7）
I (4618) CarRobotBoard: BH1750: 41.7 lx（均值 41.7）
I (6648) CarRobotBoard: BH1750: 41.7 lx（均值 41.7）
I (6648) Backlight: Set brightness to 43
I (6648) CarRobotBoard: 自动亮度：41.7 lx → 43%（原 75%）
```

说明：

- 首次读数时亮度 1% 是开机亮度从 0→75% 的渐变中间值，不是自动亮度结果；自动逻辑按设计等到开机 5 秒后才接管。
- 2488ms / 4618ms 两次读数没有单独打印亮度；6648ms 自动调整前的 `原 75%` 可以确认接管时亮度已经是 75%。
- 映射核对：`5 + 95 × log10(41.7) / log10(10000) ≈ 43.5`，取整 43，与实测一致。

## 动态响应（第二次 60 秒观察）

串口日志：`serial-steady-02.log`（板子已运行，未重启）。

```
I (75808) CarRobotBoard: BH1750: 13.3 lx（均值 34.6）
I (77838) CarRobotBoard: BH1750: 487.5 lx（均值 153.1）
I (77838) Backlight: Set brightness to 57
I (77838) CarRobotBoard: 自动亮度：153.1 lx → 57%（原 45%）
I (79878) CarRobotBoard: BH1750: 41.7 lx（均值 41.7）
I (79878) Backlight: Set brightness to 43
I (79878) CarRobotBoard: 自动亮度：41.7 lx → 43%（原 57%）
```

说明：遮挡/强光变化能驱动亮度调整；单次 487.5 lx 的采样把 4 次均值拉到 153.1，亮度升到 57%，2 秒后回到 43%。符合当前“4 次均值 + 差 >8 + 间隔 ≥2 秒”的参数，但单次尖峰对均值影响明显，是否需要中位数或连续确认留待下一轮评估。

## 异常检查

- `Brownout`：0 条
- `BOD`：0 条
- `ESP_ERROR` / `Backtrace` / `Guru Meditation`：0 条
- 重启：只有开头一次 `rst:0x1 (POWERON)`，之后没有重启
- I2C：扫描期 1 条 `probe device timeout`；BH1750/SHT30/QMI/触摸的周期读取没有报错

## 串口采集说明

- 第一次冷启动采集在约 38.5 秒时遇到 `PermissionError(13, '拒绝访问。')`，脚本停止；冷启动和全部关键日志已抓到。
- 第二次单独采集 60 秒完整结束（`CAPTURE_DONE`），无异常。
- 两次日志分别保存为 `serial-boot-01.log` 和 `serial-steady-02.log`，没有覆盖。

## 与闹钟镜像合并

本镜像提交为 `94a57a3`，父提交 `768ec86`；但 `git diff 324cab0 94a57a3` 只有 4 个文件、294 行新增，全部是 BH1750 + 文档，舵机自检代码已全部移除。也就是说，镜像内容等价于「324cab0（含闹钟）+ BH1750」，没有丢失闹钟能力。

启动日志中 alarm 相关原始行：

```
I (1488) MCP: Add tool: self.alarm.set
I (1488) MCP: Add tool: self.alarm.list
I (1488) MCP: Add tool: self.alarm.cancel
I (1498) MCP: Add tool: self.alarm.stop
```

- 没有 `Alarm:` 错误或警告
- 没有 `Alarm: loaded N alarm(s)`：NVS 里当前没有保存的闹钟，`Load()` 在空状态直接返回，属正常

## 前 3 次实际映射决策

1. 6648ms：41.7 lx → 43%（原 75%）
2. 77838ms：153.1 lx（4 次均值）→ 57%（原 45%）
3. 79878ms：41.7 lx（4 次均值）→ 43%（原 57%）

首次读数 41.7 lx 时打印的 1% 是开机亮度渐变中间值，不计入映射决策。

## 未实测项

- 语音问“现在多亮”触发 `self.sensor.get_light`
- 手动设亮度后 60 秒内不被自动改回
- 长时间反复遮挡/强光是否出现肉眼可见频闪
- 自动亮度变化期间语音链路、表情刷新是否完全不受影响
- 掉电重启后自动接管是否符合预期（时间戳只存 RAM）

## 下一步

1. 让用户确认屏幕亮度随遮挡/强光变化的观感，是否可接受。
2. 需要时补语音查询和手动优先的实测。
3. 如果单次尖峰导致的 2 秒亮度跳变被认为太灵敏，再评估中位数/连续确认；本轮不改参数。


## 复烧与 120 秒遮挡采集（2026-11-21 22:34–22:42）

### 烧录

- 镜像：`bh1750-auto-brightness-20261121-01`，与首次烧录同一份冻结文件
- 冻结目录 `xiaozhi.bin` 现算 SHA256：`8514e64d72293c1a76f575891b6f7c2db987790bcf64a5d8db009e33a8397b3c`，与 MANIFEST 记录一致；烧录脚本指向同一路径
- 5 个区域全部 `Hash of data verified`，`CHILD_EXIT_CODE=0`，stderr 0 B
- 偏移 `0x0` / `0x8000` / `0xd000` / `0x20000` / `0x800000`；未全片擦除，未碰 NVS/eFuse
- 烧录日志：`flash-reflash-02-stdout.log` / `flash-reflash-02-stderr.log`

### 冷启动与 I2C 扫描

日志：`serial-reflash-03.log`（150 秒，从上电开始）。

```text
I (318) CarRobotBoard: I2C scan: 0x23
I (318) CarRobotBoard: I2C scan: 0x44
I (328) CarRobotBoard: I2C scan: 0x5A
I (328) CarRobotBoard: I2C scan: 0x6B
I (328) CarRobotBoard: I2C scan done: 4 device(s)
I (338) CarRobotBoard: BH1750 探测：0x23 命中
I (2018) CarRobotBoard: BH1750 首次读数：15.0 lx，当前亮度 1%
I (2018) CarRobotBoard: BH1750 就绪：地址 0x23，连续高分辨率模式（1 lx，约 120ms）
```

- 0x23 / 0x44 / 0x5A / 0x6B 全部命中；本次扫描没有 probe 超时
- 首次读数 15.0 lx 时亮度 1% 仍是开机亮度渐变中间值；1508ms 已 `Set brightness to 75`

### 亮度跟随记录（至少 5 条）

```text
I (2488)   BH1750: 15.0 lx（均值 15.0）
I (4568)   BH1750: 15.0 lx（均值 15.0）
I (6598)   BH1750: 15.0 lx（均值 15.0）
I (6598)   Backlight: Set brightness to 33
I (6598)   自动亮度：15.0 lx → 33%（原 75%）
I (134738) BH1750: 14.2 lx（均值 14.8）
I (144888) BH1750: 0.0 lx（均值 11.2）
I (173308) BH1750: 0.0 lx（均值 11.2）   ← 遮挡采集开始
I (291048) BH1750: 0.0 lx（均值 11.2）   ← 120 秒采集结束
```

遮挡采集日志：`serial-cover-04.log`（120 秒，设备时间 171–291 秒）。期间 59 条 BH1750 读数全部为 `0.0 lx（均值 11.2）`，没有出现第二次自动亮度调整。

### 两次调整的时间差

- 本轮 150 + 120 秒只发生 1 次自动调整（6598ms），无法在本轮计算间隔。
- 同一镜像早前的 60 秒稳态记录 `serial-steady-02.log` 有两次连续调整：`77838ms → 57%`、`79878ms → 43%`，间隔 2040ms，满足 ≥2 秒限速。

### 发现的问题：滑动平均窗口没有真正滑动

现象：样本从 15.0 lx 降到 14.2、再降到 0.0 后，均值分别是 14.8 和 11.2，并在随后 146 秒一直停在 11.2，不再下降。

代码原因（`car_robot_board.cc:523-531`）：

```cpp
lux_window_[lux_window_count_ % 4] = lux;
if (lux_window_count_ < 4) {
    ++lux_window_count_;
}
```

`lux_window_count_` 到 4 后不再自增，写入下标 `4 % 4` 永远是 0；窗口里另外 3 个槽一直保留最初填满时的 15.0。均值因此变成 `(当前样本 + 45) / 4`：14.2 → 14.8，0.0 → 11.2，与日志完全吻合。

影响：0 lx 的正确目标亮度是 5%（`LuxToBrightness` 的 `lux <= 1 → 5`），当前 33%，本应触发调整；但均值被冻结在 11.2，目标约 30%，与 33% 只差 3，落在 ±8 死区，所以亮度不降。放开传感器后同样不会正常回升。这是实现缺陷，不是传感器读数问题。

修复方向（本轮未改代码）：给写入索引单独计数，窗口满后继续自增（例如 `lux_window_[lux_window_index_++ % 4] = lux`），均值按 4 个槽计算。修完需要重新构建、烧录并重跑遮挡/强光。

### 异常与闹钟

- `Brownout` / `BOD` / `ESP_ERROR` / `Backtrace` / `Guru Meditation`：两段日志合计 0 条
- 重启：只有开头一次 `rst:0x1 (POWERON)`，之后无重启
- 闹钟启动行（`serial-reflash-03.log`）：

```text
I (1488) MCP: Add tool: self.alarm.set
I (1488) MCP: Add tool: self.alarm.list
I (1488) MCP: Add tool: self.alarm.cancel
I (1498) MCP: Add tool: self.alarm.stop
```

- 无 `Alarm` / `NVS` 错误

## 恢复为当前正式镜像（2026-11-21 23:03）

- 背景：板子此前停在 `periph-selftest-20261121-01`（每次开机摆舵机、不接管亮度）。
- 操作：直接烧冻结的 `bh1750-auto-brightness-20261121-01` 五区，不重建。
- 烧录前核对 `xiaozhi.bin` SHA256 = `8514e64d72293c1a76f575891b6f7c2db987790bcf64a5d8db009e33a8397b3c`，与冻结记录一致。
- 5 区全部 `Hash of data verified`，`CHILD_EXIT_CODE=0`，stderr 0 B；未全片擦除，未碰 NVS/eFuse。
- 烧录日志：`flash-restore-01-stdout.log` / `flash-restore-01-stderr.log`。
- 串口 30 秒：`serial-restore-01.log`。

```text
rst:0x1 (POWERON),boot:0x8 (SPI_FAST_FLASH_BOOT)
I (318) CarRobotBoard: I2C scan: 0x23
I (318) CarRobotBoard: I2C scan: 0x44
I (328) CarRobotBoard: I2C scan: 0x5A
I (328) CarRobotBoard: I2C scan: 0x6B
I (328) CarRobotBoard: I2C scan done: 4 device(s)
I (338) CarRobotBoard: BH1750 探测：0x23 命中
I (1498) CarRobotBoard: 舵机控制就绪：偏航=17 俯仰=18，50Hz，默认无脉冲
I (1508) Backlight: Set brightness to 75
I (2018) CarRobotBoard: BH1750 首次读数：0.0 lx，当前亮度 1%
I (6638) Backlight: Set brightness to 5
I (6638) CarRobotBoard: 自动亮度：0.0 lx → 5%（原 75%）
```

- 无 `舵机自检` / `1400` / `1600` 行，只有 `默认无脉冲`，确认不是自检镜像。
- 无 Brownout / BOD / ESP_ERROR / Backtrace / Guru Meditation。
- 结论：正式镜像已恢复；当前板子运行 `8514e64d...8397b3c`。以本镜像作为当前正式版，宏=0 回归镜像不再重建。
