# 屏幕自检固件 · 2026-11-13

状态：已编译，尚未烧录、未上板验证。未打开 COM6、未复位硬件。
目标：ESP32-S3 N16R8；PY206-W38-V2，预期 CO5300，原生 410×502 / 横屏 502×410。
型号、面板厂商初始化、偏移、方向及触摸均需实物验证。命令发送成功不能证明屏已接收。

## 先接线

打开随包的手机接线说明或 PDF。先拔 USB，仅接显示和电源共九根线。
屏 14 针从触摸端依次 RST触摸、INT、SDA、SCL、TE、RST显示、CS、SIO3、SIO2、SIO1、SIO0、CLK、3V3、GND。
排针方向确认后才按 e5–e18 的屏针孔位、同编号 a5–a18 的跳线孔位接；RST触摸与 RST显示不同。屏只用 3V3，TE 不接。
发清晰接线照片核对，再接 USB 烧录。无需另买线，公对母线母端接 ESP32、公端插屏针同编号行 a 孔。

屏板身从 e 向右伸出，a–d 留空可接线；同编号 a–e 互通，跨沟 f–j 不通。
屏板身须支撑稳，勿压面板或 FPC。右侧数字就是开发板印的白字；找同名排针，不按针脚位置数。
TE 在 e9，a9 留空。显示和电源先接共 9 根，紫色四根触摸线先不接。

## 接线核对后才手动烧录

解压整个 ZIP；打开 PowerShell，进入解压文件夹。
先做不碰串口的文件检查：

    powershell -NoProfile -ExecutionPolicy Bypass -File .\flash-after-wiring.ps1 -DryRun

接线照片核对后运行（端口若变化改为设备管理器中的实际端口）：

    powershell -NoProfile -ExecutionPolicy Bypass -File .\flash-after-wiring.ps1 -Port COM6 -WiringChecked

-WiringChecked 表示你已核对接线。脚本默认不会直接烧录；真正烧录会打开所选串口、复位并覆盖原应用与分区表/引导程序。
不要运行 erase-flash。请注意原应用会被替换为屏幕测试程序。
烧录速率保守设为 115200；输出 FLASH_RC=0 才表示工具成功，仍需观察屏幕确认。
若串口被监视器占用，先关闭监视器。若失败，保留完整日志，不要把失败误当成功。

查看日志（可选，在已激活的 ESP-IDF PowerShell 中）：

    python C:\esp\v6.1\esp-idf\tools\idf.py -C C:\esp\screen-test -p COM6 monitor

Ctrl+] 退出监视器。打开监视器可能影响板子的串口控制线，接线核对后再用。

## 预期画面

八竖条：红、绿、蓝、白、黑、黄、青、品红 → 红绿蓝白黑纯色 → 白框十字，左上红方块。
QSPI 10MHz；亮度指令 0x33（约20%，不代表实测亮度）。每块最多16行，最后不足16行直接发送。
单缓冲：每次 draw_bitmap 成功后等待传输完成回调，才可改写像素。超时/接口错误停在日志，不继续复用缓冲。
RGB565 软件交换字节；当前驱动按原缓冲发送，线上为高字节先行。
黑屏/花屏/偏色/缺边可来自接线、电源、初始化、颜色或字节顺序、偏移与分辨率，不能单凭症状诊断。
驱动自带默认初始化有其他尺寸窗口，不直接套用；本工程保留自定义候选序列，未获本屏厂家确认。

## 触摸

编译时 ENABLE_TOUCH_SCAN=0，默认不使用触摸针脚和 I2C。紫色四根触摸线可后续补。
启用扫描须断电接齐 RST触摸47、INT21、SDA13、SCL14，改宏为1再编译。
扫描只能报告响应地址，不能确认芯片型号；复位时序与上拉也需实物核实。

## 源码和重编译

source/ 含源码、本地 CO5300 组件、实际 sdkconfig 和默认配置；firmware/ 是已编译镜像。
本机实际工程 C:\esp\screen-test；ESP-IDF C:\esp\v6.1\esp-idf。
build-installed-project.ps1 是本机工程专用构建脚本，不会烧录、不重跑 set-target。
在其他位置重编译可将 source 复制到短路径并在 ESP-IDF v6.1 PowerShell 运行 idf.py build。
CPU160MHz 是当前工程配置选择，不是 PSRAM 的强制限制；本测试 DMA 缓冲用片内 SRAM。

## 验证证据

build.log：ninja 实际链接成功，生成 screen-test.bin，分区容量检查通过；BUILD_RC=0。
ESP-IDF 自带 Kconfig 有 bool 默认值提示（bt/fatfs），未阻止本次构建。
manifest.json 记录每个镜像的大小、SHA256及烧录偏移；烧录脚本先核对这些文件。
本交付仅运行 -DryRun，没有运行实际烧录分支。

## 修订版逐行接线表

右侧数字就是开发板印的白字；找同名排针，不按针脚位置数。
左侧 05–18 是面包板行号。屏针插 e 列，线公端插同编号 a 孔。

|屏信号|屏针|线公端|开发板白字|何时接|
|---|---|---|---|---|
|RST触摸|e5|a5|47|先不接|
|INT|e6|a6|21|先不接|
|SDA|e7|a7|13|先不接|
|SCL|e8|a8|14|先不接|
|TE|e9|a9 留空|不接|不接|
|RST显示|e10|a10|41|先接|
|CS|e11|a11|40|先接|
|SIO3|e12|a12|8|先接|
|SIO2|e13|a13|9|先接|
|SIO1|e14|a14|10|先接|
|SIO0|e15|a15|11|先接|
|CLK|e16|a16|12|先接|
|3V3|e17|a17|3V3|先接|
|GND|e18|a18|GND|先接|
