# 小智正式固件并入屏幕参数 —— 构建结果

日期：2026-11-14
工程：`C:\esp\xiaozhi-esp32`（板级 `main/boards/car-robot/`，`CONFIG_BOARD_TYPE_CAR_ROBOT=y`）
工具链：ESP-IDF v6.1（`C:\esp\v6.1\esp-idf`），目标 esp32s3

## 一、构建事实（都是子进程真实退出码，不是 PowerShell 的判断）

| 项 | 值 |
|---|---|
| 构建子进程退出码 | **0** |
| ninja 结果 | `Project build complete.` |
| 本次重编的显示相关文件 | `boards/car-robot/car_robot_board.cc.obj`（[4/10] 行），无 warning |
| 镜像 | `build/xiaozhi.bin`，**2,586,912 字节**（0x277920） |
| 构建时间 | 2026-11-14 10:30:39 |
| 分区余量 | 最小 app 分区 0x3f0000，剩余 0x1786e0（**37%**） |
| xiaozhi.bin SHA256 | `0b6e268565a071f9e3f8cf7133c55c22b6359fbb9d8a1538cde13cde77346378` |
| bootloader.bin SHA256 | `ec01a461e7c915f0fd6878468cfca451dd613cccc4c1c5c0f20ac2d69ed82ba4` |
| partition-table.bin SHA256 | `4811619cacae08ef2e0e71b7220c6033a346ca5da7ca179082408c963ef530b5` |

对比合入前的镜像（2026-11-12 21:01，2,585,712 字节）增大 1,200 字节，与新增的转置代码量吻合。

交付目录内的 `xiaozhi.bin` 与 `build/xiaozhi.bin` 是同一个文件（SHA256 一致）。

构建脚本 `build_screen.ps1` 的两个坑都处理了：
- `MSYSTEM` 在起子进程前清掉 —— 不清的话 idf.py 连 `main()` 都不进，**静默退出 0**；
- 构建用 `Start-Process -PassThru` 拿子进程退出码，不用 PowerShell 的 `$LASTEXITCODE`（它会把 python 的 stderr 当异常）。

## 二、改了什么（只动显示，音频/触摸/舵机没碰）

`main/boards/car-robot/config.h`
- 新增原生几何常量：`DISPLAY_NATIVE_WIDTH 410` / `DISPLAY_NATIVE_HEIGHT 502`，`DISPLAY_GAP_X 22` / `DISPLAY_GAP_Y 0`；
- `DISPLAY_SWAP_XY` 由 `true` 改为 **false**（不再硬件换轴），`DISPLAY_WIDTH/HEIGHT` 仍是逻辑 502×410；
- 新增方向开关 `DISPLAY_ORIENT 1`、`DISPLAY_MIRROR_LOGICAL_X 0`（即已实物验证的那组）；
- 新增 `DISPLAY_PCLK_HZ = 10MHz`、`DISPLAY_FLUSH_ROWS 20`。

`main/boards/car-robot/car_robot_board.cc`
- 初始化命令表整表换成 screen-test-native-orient-F 那份：`0x11 / 0xC4=0x80 / 0x3A=0x55 / 0x34（TE off）/ 0x53=0x20 / 0x51=0x33 / 0x29`；
- `pclk_hz` 40MHz → **10MHz**；
- 面板初始化：`swap_xy(false)` + `mirror(false,false)` + **`set_gap(22, 0)`**，面板保持原生 410×502 寻址；
- LVGL 仍按 502×410 逻辑画布创建；
- 新增 `CarRobotDisplay::InstallPanelTranspose()` 与 `FlushTransposed()`：原来的 `esp_lvgl_port` flush 不支持转置，所以构造完显示后把 flush 回调接管过来 —— 每块逻辑矩形在原生窗口上仍是矩形，一次 `esp_lcd_panel_draw_bitmap` 就能发出去；同一处顺手做 RGB565 高低字节交换；
- 方向映射 `NativeXFromLogicalY / NativeYFromLogicalX` 及其反函数，数值与 `logical_from_native()` 一一对应，ORIENT/MIRROR 两个开关照搬；
- `flush_ready` 仍由 esp_lvgl_port 注册在 panel_io 上的 `on_color_trans_done` 回调放行，没有自成一套。

`main/boards/car-robot/README.md`：屏那一行和「上板要调的几项」按新常量更新。

## 三、这次能证明什么、不能证明什么

已验证（可复现）：
- 固件能编、能链、生成镜像，退出码 0；
- 转置数学与实物验证过的参考实现完全一致：`transpose-mapping-test.py` 用 205,820 个原生像素逐个比对参考的 `logical_from_native()`，并覆盖 6 块局部区域（502×20 整条、角落、单像素、非整数块），ORIENT 0/1 × MIRROR 0/1 四种组合全部通过，字节序 0xF800 → `F8 00` 也对上；
- LVGL 画布缓冲行距按整幅宽度（502 px）计算，与 LVGL 9.5 的 `lv_display_set_buffers` 行为一致（partial 模式 stride = width_to_stride(hres)）。

**没验证、必须上电才知道的**（按你的要求没开串口、没复位、没烧录）：
- 画面朝向与正立：数学对得上参考实现，但参考实现那份是在 **410 宽整条带**上验的；如果实际朝向不对，只改 `config.h` 里 `DISPLAY_ORIENT` / `DISPLAY_MIRROR_LOGICAL_X` 两个数即可，不用动别的。
- 局部刷新的奇数列宽：现在一块逻辑区域的**高度**会变成原生窗口的**宽度**。LVGL 刷小块时这个宽度可能是奇数（比如 1、17），参考实现只跑过 410 宽的偶数列。RGB565 + QSPI 理论上不要求偶对齐，但没实测；若首帧正常、局部更新出现 1 像素错位，就是这一条。
- 10MHz 的帧率代价：整屏 411KB / 5MB·s⁻¹ ≈ **82ms 一帧（约 12fps 上限）**，表情和文字刷新会明显发钝。这是「照搬 10MHz」的必然结果，我没有改。要提频只动 `DISPLAY_PCLK_HZ` 一处，但那是另一次单独验证。
- 转置缓冲占 20KB 内部 DMA RAM（再加 LVGL 自己的 20KB），N16R8 应该够；万一分配失败，串口会打「转置缓冲分配失败」，此时画面会转 90° 而不是黑屏。

## 四、留给烧录会话的两件事

1. 触摸坐标还没跟着软件转置做映射。触摸芯片型号本身还没确认（原代码里就挂着这条），所以这次按「不动触摸」处理。芯片确认后，若点击位置横竖颠倒，就在 `InitializeTouch()` 里给 `esp_lcd_touch_config_t.flags` 打开 `swap_xy` 并按需要补 `mirror_x/y`，或者套同一组 `NativeXFromLogicalY` 映射。
2. `SpiLcdDisplay` 构造时会先用逻辑宽 502 铺一屏白底，这一下打在原生窗口上是超范围的（会写到 410 列以外）。无害：LVGL 首帧整屏重绘会覆盖掉，但开机瞬间可能闪一下。要彻底消掉得改共享的 `display/lcd_display.cc`，这次没动。

## 五、交付文件

- `xiaozhi.bin` —— 待烧录镜像（SHA256 见上）
- `build.log` / `build-stderr.log` —— 构建子进程的原始 stdout / stderr
- `build_screen.ps1` —— 本次使用的构建脚本
- `car_robot_board.cc` / `config.h` —— 改完的两个源文件快照
- `transpose-mapping-test.py` / `mapping-test.log` —— 转置映射比对测试与输出
