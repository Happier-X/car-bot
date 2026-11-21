# BH1750 五点中位数自动亮度验证记录 20261121-01

## 结论

- 镜像已真实烧录：`xiaozhi.bin` SHA256 与冻结记录一致，5 个分区全部 `Hash of data verified`。
- 冷启动通过：I2C 扫描到 4 个地址（`0x23 / 0x44 / 0x5A / 0x6B`），BH1750 `0x23` 命中；窗口从 `2/5` 涨到 `5/5` 后才开始做亮度判断。
- 低光端映射通过：5 个 0.0 lx 样本满窗后，亮度从 75% 降到 5%，日志有 `自动亮度：0.0 lx → 5%（原 75%）`。
- **亮光回升、单点尖峰、两次调整间隔未验证**：240 秒采集期间 117 条读数全部是 `0.0 lx`，说明环境全黑或传感器仍被遮挡，30 秒正常光 / 60 秒遮挡 / 60 秒放开的实际光照变化没有发生。
- **闹钟 5 项未实测**：设备端 4 个工具已注册，但没有语音或 MCP 客户端能从串口下发设置，无法在本轮制造闹钟事件。
- 无 Brownout / BOD / ESP_ERROR / Backtrace / 重启。开机扫描有 1 条 I2C 探测超时，之后无 I2C 读错误，详见下文。

## 烧录证据

- 烧录前核对：`xiaozhi.bin` = `41be3864d7725187368718116dba54517ebf676196b7a771f4e4b028241b4345`，与 `SHA256SUMS.txt` 一致。
- 五区，不全片擦除，未碰 NVS/eFuse：

| 偏移 | 文件 | 校验 |
|---|---|---|
| `0x0` | `bootloader.bin` | `Hash of data verified` |
| `0x8000` | `partition-table.bin` | `Hash of data verified` |
| `0xd000` | `ota_data_initial.bin` | `Hash of data verified` |
| `0x20000` | `xiaozhi.bin` | `Hash of data verified` |
| `0x800000` | `generated_assets.bin` | `Hash of data verified` |

- 烧录子进程 `CHILD_EXIT_CODE=0`，stderr 0 B。日志：`flash-stdout.log`（27,347 B）、`flash-stderr.log`（0 B）。
- 第五区写入统计显示 4,793,656 B，比文件本身多 1 B，是 esptool 压缩统计，校验通过，不影响内容。

## 240 秒冷启动与光照采集

- 日志：`serial-lightcycle-240s.log`（78,197 B），起始 `2026-11-21 23:21:34`，覆盖 240 秒。
- 烧录后断电 ≥15 秒再上电，冷启动 `rst:0x1 (POWERON)`。

### I2C 与 BH1750

```text
I (318) CarRobotBoard: I2C scan: 0x23
I (318) CarRobotBoard: I2C scan: 0x44
E (328) i2c.master: probe device timeout. Please check if xfer_timeout_ms and pull-ups are correctly set up
I (328) CarRobotBoard: I2C scan: 0x5A
I (328) CarRobotBoard: I2C scan: 0x6B
I (328) CarRobotBoard: I2C scan done: 4 device(s)
I (338) CarRobotBoard: BH1750 探测：0x23 命中
```

- 唯一一条 `i2c.master` 错误出现在扫描 `0x44` 之后、`0x5A` 之前的某个地址；原始日志未打印具体地址。扫描继续完成，4 个设备都在，BH1750 后续读取没有报错。判定为扫描探测超时噪声，不影响功能，但按原始记录保留。
- 首次读数与状态：

```text
I (2018) CarRobotBoard: BH1750 首次读数：0.0 lx，当前亮度 1%
I (2018) CarRobotBoard: BH1750 就绪：地址 0x23，连续高分辨率模式（1 lx，约 120ms）
```

- `当前亮度 1%` 是开机亮度渐变尚未结束时读到的瞬时值，不是映射结果；同一轮 1.5 秒前已设置 75%，后续日志按 75% 作为原值。

### 窗口原始行

```text
I (2488) CarRobotBoard: BH1750: 0.0 lx（窗口 2/5）
I (4638) CarRobotBoard: BH1750: 0.0 lx（窗口 3/5）
I (6688) CarRobotBoard: BH1750: 0.0 lx（窗口 4/5）
I (8828) CarRobotBoard: BH1750: 0.0 lx（中位数 0.0）
I (8828) Backlight: Set brightness to 5
I (8828) CarRobotBoard: 自动亮度：0.0 lx → 5%（原 75%）
```

- 首个样本在 `BH1750 首次读数` 已写入窗口（计为 1/5），所以后续显示 `2/5 → 3/5 → 4/5`，第五个样本满窗后直接进入中位数判断。
- 01 镜像未带“窗口数组自检”那一行（该诊断在 02 镜像加入）。因此 01 的日志只能证明窗口从 1 涨到 5；写指针继续循环的直接证据是 02 镜像日志：

```text
I (12898) CarRobotBoard: BH1750 窗口自检：连续 6 次 0.0 lx，write=2 count=5 window=[0.0, 0.0, 0.0, 0.0, 0.0] 中位数=0.0
```

- `write=2 count=5` 证明满窗后写指针仍按 `0 → 1 → 2` 前进，没有冻在 0。两版窗口算法相同，02 只多了这行诊断。

### 亮度跟随

- 117 条 `BH1750:` 读数全部 `0.0 lx`，时间跨度 `2488 → 238238 ms`（约 235.8 秒）。
- 亮度只发生一次变化：`75% → 5%`，发生在 `8828 ms`。
- 由于采样期间没有光照变化，以下三项无法判定：
  - 强光下亮度是否回升（尤其是 >2000 lx 不低于 85 的保护）；
  - 单点尖峰是否被中位数滤掉（本轮没有出现尖峰）；
  - 两次调整之间 ≥2000 ms 的限速（本轮只有一次调整）。
- 屏幕亮度降到 5% 后保持稳定，没有可见频闪。

### 稳定性

- 无 Brownout / BOD / ESP_ERROR / Backtrace / Guru Meditation / 重启。
- 温湿度、六轴、触摸、表情刷新在采集期间持续工作；`FaceView: 眨眼采样` 最大更新间隔 66–76 ms，与本轮改动无关。

### 闹钟模块

```text
I (1488) MCP: Add tool: self.alarm.set
I (1488) MCP: Add tool: self.alarm.list
I (1488) MCP: Add tool: self.alarm.cancel
I (1498) MCP: Add tool: self.alarm.stop
```

- 4 个工具注册完成，无报错。
- Wi-Fi 已连 `CMCC-301`，IP `192.168.1.121`；OTA `Current is the latest version`、MQTT `Connected to endpoint`，TLS 均成功，说明系统时间已同步。
- 没有配置任何闹钟，所以启动日志不会出现 `time synced, recomputed N alarm(s)`（该行只在已有闹钟时打印）。

## 未验证项与原因

| 项目 | 状态 | 原因 |
|---|---|---|
| 强光下亮度回升 | 未验证 | 240 秒内 lux 恒为 0.0，没有有效光照变化 |
| 单点尖峰被中位数滤除 | 未验证 | 本轮没有出现尖峰 |
| 两次调整间隔 ≥2000 ms | 未验证 | 本轮只发生一次亮度调整 |
| 闹钟：2 分钟后 once 响铃 | 未实测 | 需要语音或 MCP 客户端下发，串口无法设置 |
| 闹钟：响铃时 BOOT 只停铃 | 未实测 | 同上，无法制造响铃状态 |
| 闹钟：daily 的 next_fire 跨天 + cancel | 未实测 | 同上 |
| 闹钟：对话中到点补响 / late_ms | 未实测 | 同上 |
| 闹钟：同分钟不同 repeat 合并 | 未实测 | 同上 |

## 下一步

1. 让用户把 BH1750 露出（或开灯/用手电照），重跑 30 秒正常光 → 60 秒遮挡 → 60 秒放开；如果 lux 仍是 0.0，先贴原始行排查接线/遮挡，不改代码猜。
2. 闹钟实测需要语音输入或可用的 MCP 客户端；拿到入口后按 `ALARM.md` 的 5 项顺序跑。
3. 本轮不改代码、不重建；镜像与日志保持归档。


## 第二次 240 秒采集（2026-11-21 23:37:44 起）

- 日志：`serial-lightcycle2-240s.log`（40,178 B），118 条读数，`min=0 max=0`。
- 全程仍为 `0.0 lx（中位数 0.0）`，没有任何 `Backlight: Set brightness` 或 `自动亮度：` 行，亮度没有变化。
- 板子 uptime 从 `971,078 ms` 到 `1,208,588 ms`，采集期间没有重启。
- 无 Brownout / BOD / ESP_ERROR / Backtrace / 重启。
- 结论：本轮仍没有实际光照变化，窗口修复后的“亮度回升”路径依旧无法验证。需要用户真正给光（开灯、手电、移开遮挡），否则 0.0 lx 下中位数必然恒为 0，无法区分新旧窗口实现。
