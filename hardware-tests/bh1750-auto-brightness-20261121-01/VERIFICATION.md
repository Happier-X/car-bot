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
