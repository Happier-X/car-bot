# BH1750 自动亮度验证记录 20261121-01

## 结论

本轮只完成**实现与构建**，没有烧录、没有开 COM6、没有做硬件实测。

- 构建：真实通过（`CHILD_EXIT_CODE=0`、`Project build complete`、构建 stderr 0 B）
- 烧录：未做，等待单独授权
- 功能：未实测；构建成功不等于 I2C 扫描、BH1750 读数或自动亮度通过

## 构建原始证据

```
CHILD_EXIT_CODE=0
BUILD_COMPLETE=True
STDERR_BYTES=0
STDERR_LINES=0
```

构建 stdout 关键行：

```
[6/13] Building CXX object esp-idf/main/CMakeFiles/__idf_main.dir/boards/car-robot/car_robot_board.cc.obj
xiaozhi.bin binary size 0x286e80 bytes. Smallest app partition is 0x3f0000 bytes. 0x169180 bytes (36%) free.
Project build complete. To flash, run:
```

构建 stdout 既有警告：

```
Warning: Emoji collection directory not found in png/ or gif/: twemoji_64
```

## 静态核对

- I2C 扫描覆盖 0x08–0x77，单次 probe 超时 10ms；只在初始化时执行一次。
- BH1750 依次探测 0x23、0x5C；都没有响应时打印一次 `BH1750 未找到`，自动亮度不启用。
- 初始化发送 `0x01` 上电、`0x10` 连续高分辨率，等待 500ms 后读首次 lux，并打印当前亮度。
- 读取复用现有传感器任务：50ms 一轮，每 40 轮（约 2 秒）读一次。
- 映射参考点：10 lx → 29，100 lx → 53，1000 lx → 76，2000 lx → 83，2001 lx 起最低 85，5000 lx → 93，10000 lx → 100。
- 滑动平均窗口 4 个样本；目标与当前差 ≤ 8 不改；两次改动间隔 < 2 秒不改。
- 开机前 5 秒只记录当前亮度，不接管。
- 手动优先：当前亮度与上次自动目标不一致即视为手动修改，暂停 60 秒。
- 读失败只记录一次错误，保持当前亮度。
- 自检宏与 `RunServoSelfTest()` 已从本版移除；本版不会驱动舵机。
- 未改 face_view、表情、触摸、音量、WiFi 激活逻辑；自动亮度只调用现有 `Backlight::SetBrightness`（写 0x51）。

## 未实测项

以下全部等待烧录后验证：

- I2C 扫描是否实际看到 0x23 / 0x44 / 0x6B（或 0x5C 代替 0x23）
- 首次 lux 与当前亮度是否同时打印
- 遮住传感器是否变暗、强光是否变亮、来回遮挡是否不闪
- 手动设亮度后 60 秒内是否不被自动亮度改回
- 自动亮度变化是否不引起整屏重绘、语音链路是否不受影响
- 串口是否出现 Brownout / ESP_ERROR / Backtrace / 重启

## 下一步

1. 向用户单独申请烧录与 COM6 授权。
2. 烧录前核对 `xiaozhi.bin` SHA256 与 `SHA256SUMS.txt` 一致。
3. 按 5 个偏移烧录，烧完断电 ≥15 秒再上电。
4. 串口重点看：`I2C scan:`、`BH1750 探测`、`BH1750 首次读数`、`BH1750: ...（均值 ...）`、`自动亮度：`，以及无 Brownout / ESP_ERROR。
5. 如果扫描结果里没有 0x23，先原样贴出扫描输出，不先改代码猜原因；这属于接线问题。
