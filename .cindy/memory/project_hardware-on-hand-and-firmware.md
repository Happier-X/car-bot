---
title: 硬件已到货：ESP32-S3 N16R8 + 小智固件已编好
description: >-
  2026-11-12 上真机；板子 N16R8 rev0.2 / COM6(CH343)；小智固件 C:\esp\xiaozhi-esp32 2.47MB
  已通过，屏自检固件 C:\esp\screen-test 249KB 待烧
type: project
updatedAt: '2026-11-12T19:34:48.285Z'
---
2026-11-12 晚硬件到货，开始按六步上真机：0 空板自检 → 1 屏 → 2 功放+喇叭 → 3 麦克风 → 4 舵机 → 5 触摸/IMU/温湿度，每步单独上电验证。

**板子实测**：ESP32-S3 QFN56 rev v0.2，16MB Flash（厂商 1C=兆易），8MB 八线 PSRAM（AP），40MHz 晶振，双核+BLE。板上有两个 USB 口：UART 口经 CH343（VID_1A86 / PID_55D3，SN 5D4E293116）→ **COM6**，烧录和看日志都用它；另一个是原生 USB。

**自检程序读到的真实内存**：CPU 160MHz（八线 PSRAM 跑 80MHz 时芯片硬限制在 160MHz，不是配错），片内 SRAM 430KB，PSRAM 8192KB，一屏 RGB565 = 401KB。→ 表情层、字库、动画帧必须放 PSRAM，片内只放任务栈/DMA/LVGL 运行时。

**固件状态**：
- 小智：`C:\esp\xiaozhi-esp32`，板子组件 `main/boards/car-robot/`，`xiaozhi.bin` 2.47MB，OTA 分区剩 37%，0 error。
- 屏自检：`C:\esp\screen-test`，249KB，等屏 13 根线接好就烧；会画 8 色带、整屏刷色、白框+十字，并扫触摸 I2C 打地址。
- 工具链：EIM 装的 ESP-IDF v6.1（`C:\Espressif`），另有 `C:\esp\v5.5.6`、`C:\esp\v6.1`。

**编译三个坑（都已踩过）**：
1. 项目路径 122 字符会让 ninja 的 CreateProcess 命令行爆掉（`BUILD_RC=1`、`The parameter is incorrect`）。ESP-IDF 项目一律放 `C:\esp\<名字>` 这种浅目录。
2. PowerShell 会把 python 往 stderr 打的一行警告当致命错误，把脚本拦腰截断。用 `Start-Process ... -RedirectStandardOutput/-RedirectStandardError` 绕开。
3. EIM 激活后 `idf.py` 只是 PowerShell 的一个函数，cmd 和子进程都看不到。要调就拼 `[python, tools/idf.py]`。

**判断编译成功只看日志原文**：`Project build complete` / `Successfully created ESP32-S3 image`。不能看管道退出码——`| tail` 的 0 曾经骗过我一次。
