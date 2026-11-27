# 本地闹钟

目标：不依赖云端，板子用已经同步的系统时间自己判断到点，响铃直到用户停止或 60 秒超时。

## 数据与存储

- NVS namespace：`alarm`
- key：`state`
- 值：version 1 的 JSON，最多 5 个闹钟。
- 每条闹钟：`id`（1–5）、`hour`、`minute`、`repeat`（`once` 或 `daily`）、`label`、`next_fire`（Unix 秒）。
- 只在设置、取消、到点处理时写 NVS；每秒 tick 不写 NVS。
- 不调用 `nvs_erase_all`，不碰 Wi-Fi 凭据和 eFuse。

## 时间与到点

- 只用 `time()` / `localtime_r()`，不使用开机累计时间或编译日期。
- `time_synced` 要求年份在 2025–2100 之间；1970、1970 加偏移量都算未同步。
- 时间未同步时不触发任何闹钟；`self.alarm.set` 仍可保存，但返回 `time_synced:false`、`next_fire:null`。
- 本次开机第一次拿到有效时间时，按当前时间重算全部 `next_fire`；同步前已经过去的点不补响。
- `next_fire` 按“时分”比较，不看秒：
  - 07:29:30 设置 07:30，排到今天 07:30。
  - 07:30:00 或 07:30:30 设置 07:30，排到明天 07:30。
- `daily` 触发后推进到下一个 24 小时边界；`once` 触发后从配置中删除。
- 中国没有夏令时，不做 DST 分支。

## 到点冲突

到点时如果设备不在 `kDeviceStateIdle`：

- 不打断当前对话，记 `pending`，从原定到点时间开始计时。
- 回到 idle 后补响，日志记录 `late_ms`。
- 最多等 180 秒；超过后放弃本次，日志写 `late_dropped`、原定时间、`due_epoch` 和 `waited_ms`。
- 同一时间段内多个闹钟到点只响最早的一个；其余按本次已触发处理：`daily` 推到下一天，`once` 删除。
- 响铃期间用户唤醒对话：暂停新的提示音，不打断对话；回到 idle 且未满 60 秒则继续，满 60 秒停止。

## 响铃与停止

- 复用现有音频输出，播放 `Lang::Sounds::OGG_EXCLAMATION`，不新增音频通道。
- 每 2.5 秒响一次，最长 60 秒。
- 音量仍固定 80，闹钟不改音量。
- `self.alarm.stop`：只停当前响铃，不删除任何配置。
- `self.alarm.cancel`：删除配置；如果删的正是当前响铃的闹钟，会同时停止本次响铃，返回 `ring_stopped:true`。
- 响铃时单击 BOOT：只停闹钟，不启动对话。非响铃时 BOOT 行为完全不变。这条分支在代码里有注释，防止以后被当成 bug 改回去。
- 不调用 `ResetDecoder`，避免切断正在进行的语音。

## 屏幕

- 响铃开始时用现有 `ShowNotification` 显示一行，例如 `闹钟 07:30`，有 label 时追加 label。
- 只在响铃开始时更新一次通知标签，不在每次提示音时重复刷新。
- 响铃期间跳过顶部时钟的分钟刷新，避免把通知标签覆盖掉；停止或超时后恢复时钟。
- 不新建页面、不做动画、不触发整屏重绘。

## MCP 工具

### `self.alarm.set`

参数：

- `time`：必填，`HH:MM`，也接受 `7:30`。
- `repeat`：可选，`once`（默认）或 `daily`。
- `label`：可选，最长 32 字节。

错误码：`invalid_time`、`invalid_repeat`、`label_too_long`、`alarm_limit_reached`、`duplicate_alarm`。

同一 `hour:minute` 且同一 `repeat` 已存在时返回 `duplicate_alarm`，不会新增，也不会覆盖原闹钟。也就是说不能设两个完全一样的闹钟；同一分钟可以不同 `repeat`（例如一个 `once`、一个 `daily`），到点合并为一次响铃。

### `self.alarm.list`

返回 `time_synced`、`count`、`alarms`。每个闹钟含 `id`、`time`、`repeat`、`label`、`next_fire`。时间未同步时 `next_fire` 为 null。

### `self.alarm.cancel`

参数 `id` 或 `time` 至少给一个：

- `id`：取消一个。
- `time`：取消该时间的所有闹钟。

返回 `removed` 和 `ring_stopped`；没有匹配时返回 `alarm_not_found`。

### `self.alarm.stop`

停止当前响铃，不动以后的闹钟。返回 `stopped:true/false`。

## 实测步骤

1. 构建并烧录后，等 Wi-Fi 联网、时间同步、设备进入待机。
2. 对设备说“设一个一分钟后的一次性闹钟”，或让模型调用 `self.alarm.set`，`time` 设为当前时间加一分钟。
3. 串口确认出现 `set id=...`，到点出现 `fire id=...`；听提示音，看顶部一行通知。
4. 说“停止闹钟”，或单击 BOOT；确认提示音停止、通知消失、时钟恢复。
5. 再设一个 `daily` 闹钟，用 `self.alarm.list` 确认 `repeat=daily`；用 `self.alarm.cancel` 按 id 和按 time 各取消一次。
6. 冲突测试：闹钟到点前开始一轮语音对话，保持到点；串口应出现 `pending`，对话结束后出现 `late ring` 和 `late_ms`。如果对话超过 180 秒，应出现 `late_dropped`。
7. 全程检查串口无 `Brownout`、`ESP_ERROR`、`Backtrace`。

## 代码位置

- `main/boards/car-robot/alarm_manager.h`
- `main/boards/car-robot/alarm_manager.cc`
- `main/boards/car-robot/car_robot_board.cc`：BOOT 分支、MCP 工具、1 秒节拍转发
- `main/application.cc`：`MAIN_EVENT_CLOCK_TICK` 调用 `Board::OnClockTick()`
- `main/display/lvgl_display/lvgl_display.cc`：响铃期间跳过时钟分钟刷新
- `main/boards/common/board.h`：`OnClockTick()` 和 `IsAlarmRinging()` 默认实现

## 已知边界

- 设备没有本地 RTC；完全离线且本次开机从未同步过时间时，闹钟不会触发。
- 闹钟不依赖云端，但设置和停止的语音入口仍走现有 MCP，需要设备在线；离线时可以用 BOOT 停止响铃。
- 时间同步后如果系统时间被外部改回无效年份，闹钟停止触发；不会用其他时间源兜底。
