# 外设自检验证记录 20261121-01

## 结论

本轮只完成**实现与构建**，没有烧录、没有开 COM6、没有做硬件实测。

- 构建：真实通过（`CHILD_EXIT_CODE=0`、`Project build complete`、构建 stderr 0 B）
- 烧录：未做，等待单独授权
- 功能：未实测；构建成功不等于 BH1750 读数或舵机动作通过

## 构建原始证据（宏=1 自检镜像）

```
CHILD_EXIT_CODE=0
BUILD_COMPLETE=True
STDERR_BYTES=0
```

构建 stdout 关键行：

```
[6/13] Building CXX object esp-idf/main/CMakeFiles/__idf_main.dir/boards/car-robot/car_robot_board.cc.obj
xiaozhi.bin binary size 0x2869a0 bytes. Smallest app partition is 0x3f0000 bytes. 0x169660 bytes (36%) free.
Project build complete. To flash, run:
```

构建 stdout 既有警告：

```
Warning: Emoji collection directory not found in png/ or gif/: twemoji_64
```

## 默认关闭回归构建（宏=0）

```
CHILD_EXIT_CODE=0
BUILD_COMPLETE=True
STDERR_BYTES=0
xiaozhi.bin binary size 0x285eb0 bytes. 0x16a150 bytes (36%) free.
Project build complete.
```

默认版 app SHA256：`15fbb21baae51c65124308099e16ece75c6a7ed23581f49162f065a7021ff483`。  
自检版 app SHA256：`7843b62dd97e40557053056083364e666a15b1e171ecd18f4e0eb00e008303c5`。

## 静态核对

- I2C 扫描覆盖 0x08–0x77，单次 probe 超时 10ms；扫描只在初始化时执行一次。
- BH1750 依次探测 0x23、0x5C；都没有响应时打印 `BH1750 未找到` 并提示检查 3V3/GND/SDA=38/SCL=39/ADDR。
- BH1750 初始化发送 `0x01` 上电、`0x10` 连续高分辨率，等待 180ms。
- 读取复用现有传感器任务：50ms 一轮，每 40 轮（约 2 秒）读一次；失败日志首次和每 30 次各一条。
- 自检不写亮度寄存器，不调用任何背光 setter。
- 舵机自检位置来自 `SERVO_MIN_US=1400`、`SERVO_MAX_US=1600`、`SERVO_CENTER_US=1500`，每步 400ms，3 轮，最后保持 1500us PWM。
- 自检代码全部位于 `#if CAR_ROBOT_SELFTEST_PERIPH`，仓库内默认宏为 0。
- 未改 face_view、表情、触摸、音量、WiFi 激活逻辑。

## 未实测项

以下全部等待烧录后验证：

- I2C 扫描是否实际看到 0x23 / 0x44 / 0x6B（或 0x5C 代替 0x23）
- BH1750 lux 数值是否随遮挡/强光变化、是否合理
- yaw 舵机是否按 1400→1600→1500 动作 3 轮、最后是否有中位保持力
- 自检约 3.6 秒的启动延时是否影响屏幕/语音启动
- 串口是否出现 Brownout / ESP_ERROR / Backtrace / 重启
- 屏幕亮度是否确实没有被自检改动

## 下一步

1. 向用户单独申请烧录与 COM6 授权。
2. 烧录前核对 `xiaozhi.bin` SHA256 与 `SHA256SUMS.txt` 一致。
3. 按 5 个偏移烧录，烧完断电 ≥15 秒再上电。
4. 串口重点看：`I2C scan:`、`BH1750 就绪`、`BH1750: xx.x lx`、`舵机自检`、`舵机自检完成`，以及无 Brownout / ESP_ERROR。
5. 用户若把 USB 插充电器导致 CH343 枚举不到：先用电脑 USB 口只跑一次 I2C 扫描拿日志，再换充电器单独目视舵机动作。
