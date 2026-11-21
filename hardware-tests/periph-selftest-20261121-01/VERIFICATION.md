# 外设自检验证记录 20261121-01

## 结论

构建、烧录、冷启动和 150 秒串口观察已完成；舵机三轮动作完整，BH1750 读路径正常。

- 构建：真实通过（`CHILD_EXIT_CODE=0`、`Project build complete`、stderr 0 B）
- 烧录：5 个区域全部 `Hash of data verified`，未全片擦除，未碰 NVS/eFuse
- I2C：0x23 / 0x44 / 0x5A / 0x6B；0x5C 无；0x23 在位
- BH1750：就绪 0x23；读数 0.0 lx 是用户关灯后的真实值，不是读失败
- 舵机：三轮 1400→1600→1500us 完成，最后保持 1500us PWM
- BOD / Brownout / ESP_ERROR / Backtrace / 重启：无；只有开头一次 `rst:0x1 (POWERON)`
- I2C：扫描期 1 条 probe 超时（328ms），最近舵机动作在 1668ms，差 1340ms，不在舵机动作期间
- 闹钟：4 个工具注册，无 Alarm 错误

## 构建证据

```
CHILD_EXIT_CODE=0
BUILD_COMPLETE=True
STDERR_BYTES=0
```

```
[6/13] Building CXX object esp-idf/main/CMakeFiles/__idf_main.dir/boards/car-robot/car_robot_board.cc.obj
xiaozhi.bin binary size 0x2869a0 bytes. Smallest app partition is 0x3f0000 bytes. 0x169660 bytes (36%) free.
Project build complete.
```

既有警告：

```
Warning: Emoji collection directory not found in png/ or gif/: twemoji_64
```

## 烧录证据

- 端口：COM6
- 偏移：0x0 / 0x8000 / 0xd000 / 0x20000 / 0x800000
- 5 个区域均有 `Hash of data verified`
- 最后一行：`Hard resetting via RTS pin...`
- 烧录 stderr：0 B
- 未执行 `erase-flash`；未写 NVS 凭据；未动 eFuse

## I2C 扫描原始行

```
I (318) CarRobotBoard: I2C scan: 0x23
I (318) CarRobotBoard: I2C scan: 0x44
E (328) i2c.master: probe device timeout. Please check if xfer_timeout_ms and pull-ups are correctly set up
I (328) CarRobotBoard: I2C scan: 0x5A
I (328) CarRobotBoard: I2C scan: 0x6B
I (328) CarRobotBoard: I2C scan done: 4 device(s)
I (338) CarRobotBoard: BH1750 探测：0x23 命中
```

- 0x23=BH1750，0x44=SHT30，0x5A=触摸，0x6B=QMI8658
- 0x5C 没有响应，0x23 正常
- 1 条 probe 超时发生在 0x44 与 0x5A 之间，是 10ms 扫描超时；四个设备后续读取正常

## BH1750

```
I (518) CarRobotBoard: BH1750 就绪：地址 0x23，连续高分辨率模式（1 lx，约 120ms）
I (638) CarRobotBoard: BH1750: 0.0 lx
I (2668) CarRobotBoard: BH1750: 0.0 lx
I (4698) CarRobotBoard: BH1750: 0.0 lx
...
I (149058) CarRobotBoard: BH1750: 0.0 lx
```

150 秒内全部为 0.0 lx。用户确认“确实是我关灯了”，所以这是暗环境真实读数，不是传感器读失败；本轮不据此判断映射曲线。

## 舵机三轮

| 轮次 | 1400us | 1600us | 1500us |
|---|---|---|---|
| 第 1 轮 | 1668ms | 2078ms | 2478ms |
| 第 2 轮 | 2878ms | 3278ms | 3678ms |
| 第 3 轮 | 4078ms | 4478ms | 4878ms |

```
I (5278) CarRobotBoard: 舵机自检完成：yaw 回中 1500us，PWM 保持输出
```

三轮均完成，无舵机报错；pitch 不参与自检。

## BOD / I2C 错误

- BOD / Brownout：0 条
- ESP_ERROR / Backtrace / Guru Meditation：0 条
- 重启：只有开头一次 `rst:0x1 (POWERON)`
- I2C：扫描期 1 条 probe 超时（328ms）；没有 BH1750 读取失败
- 没有 BOD，因此不存在 BOD 与舵机动作的时间差；最近一次舵机动作在 1668ms，扫描超时比它早 1340ms，二者无关

## 闹钟启动行

```
I (1648) MCP: Add tool: self.alarm.set
I (1648) MCP: Add tool: self.alarm.list
I (1658) MCP: Add tool: self.alarm.cancel
I (1658) MCP: Add tool: self.alarm.stop
```

- 没有 “Alarm:” 错误或警告
- 没有 “Alarm: loaded N alarm(s)” 属正常：NVS 里当前没有保存的闹钟
- 本轮没有动闹钟逻辑，也没有触发响铃

## 采集说明

- 主采集 150 秒完整结束，无串口异常；日志 `serial-selftest-01.log`
- 为确认 0.0 lx 另做 40 秒采集；用户确认关灯，日志 `serial-lightcheck-02.log`
- 两次日志分开保存，没有覆盖

## 默认正式镜像说明

目标默认宏=0 回归镜像 SHA256 为 `15fbb21b...f483`，但它没有冻结到 `hardware-tests`，当前 `build/` 也已被后续构建覆盖。

- 重建宏=0 镜像会改变内嵌编译时间，SHA256 不会等于 15fbb21b
- 因此本轮没有自行重建并烧回；板子后来已直接烧回冻结的自动亮度正式镜像（见下方 2026-11-21 补充）
- 已确认：不重建；直接烧回冻结的 bh1750-auto-brightness-20261121-01（8514e64d...8397b3c）

## 未实测项

- 自动亮度（本版只读 lux，不接管亮度）
- 闹钟设置、响铃、停止
- 强光/遮挡下的 lux 变化（本轮用户关灯，只有 0.0 lx）

## 下一步

1. 已恢复：直接烧回冻结的 8514e64d，不再重建（已完成）。
2. 自动亮度正式版已上板（8514e64d）（已完成）。
3. 待办：闹钟实测（见 BH1750 目录 TODO）。

## 补充结论：舵机不是当前欠压的元凶（2026-11-21）

- 自检三轮 yaw 1400 → 1600 → 1500us 全部完成，最后回中 1500us 并保持 PWM。
- 全程使用电脑 USB 口供电，无 BOD / Brownout / ESP_ERROR / Backtrace / 重启。
- 唯一一次 I2C probe 超时在 328ms；最近一次舵机动作在 1668ms，相差 1340ms，不在舵机动作期间。
- 结论：小角度空载下舵机电流可控，**舵机不是当前欠压的元凶**；后续欠压排查不应首先归因舵机。
- 边界：只覆盖小角度空载自检；带载、堵转和长时间往复未测。

## 恢复正式镜像（2026-11-21 23:03）

- 不再重建宏=0 回归镜像；直接烧回冻结的 `bh1750-auto-brightness-20261121-01` 五区（`xiaozhi.bin` SHA256 `8514e64d72293c1a76f575891b6f7c2db987790bcf64a5d8db009e33a8397b3c`）。
- 5 区全部 `Hash of data verified`，未全片擦除，未碰 NVS/eFuse。
- 串口确认 `rst:0x1 (POWERON)`、I2C 0x23/0x44/0x5A/0x6B、无 `舵机自检` 行、自动亮度 0.0 lx → 5%、无 BOD。
- 板子当前运行该镜像，作为当前正式版。
