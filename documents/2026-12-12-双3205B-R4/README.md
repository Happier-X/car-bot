> 历史记录。当前打样文件见[唯一交付目录](../../release/README.md)。复现此处脚本与旧文件请使用 Git 提交 `959b013`。

# Direct3205B R4 板载双轴驱动

用于首轮工程样板评审。USB-C 单输入，39 × 44 mm 双层底板。保留横屏头板、四芯通信、AS5600 双轴反馈、桌面及屏挂结构。取消两块外接功率板和托架，不使用磁吸电池。尚未完成板厂 DFM、实板上电和带载验证。

## 文件与装配

- 在 [嘉立创 EDA 工程](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-12-双3205B-R4/Direct3205B-R4.epro2) 内选 **Direct3205B / PCB2_1**。仓库内的 [P1](../../eda-project/bot/sch/Schematic2_1/P1.esch2) 和 [PCB](../../eda-project/bot/pcb/PCB2_1.epcb2) 同步更新，旧双步进板仍在 Board2。不要用旧版 J11、J12 接线图。
- 裸板用 [Gerber ZIP](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-12-双3205B-R4/R4-Gerber.zip)。首轮建议 5 块裸板，先装 1 块验证。双层，按 1.6 mm 板厚、1 oz 外层铜设计。下单前确认工厂孔径、环宽、线距、阻焊桥及 QFN 钢网。未下单。
- [底板 BOM](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-12-双3205B-R4/底板BOM.csv) 中 60 个位号，装 53 个。J8、J10、J13、J14、J16、J17 不装排针，按需直焊线束，J15 接探针。R56、R57 装 0 Ω 以连通头板 UART。原生 [全量坐标](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-12-双3205B-R4/R4-Placement.csv) 含 60 个位号，[首装坐标](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-12-双3205B-R4/R4-SMT.csv) 仅含装配件。坐标沿用 EDA 原点，板框左边 X 约 −7 mm，移位时所有层同步。复核 U21、U22 的 1 脚方向、裸焊盘接地和 J7 固定脚焊接。
- [桌面 SC](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/SpinDesk.sc) · [桌面 STEP](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/SpinDesk.step) · [挂屏 SC](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/SpinHang.sc) · [挂屏 STEP](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/SpinHang.step)。零位分别检查 60、74 个实体，无干涉。芯片按 3 × 3 × 1 mm 包络，电机焊点按 2 mm 高度检查，完整元件、线束弯折、插头、连续转动及挂架承重仍需试装。

## 接线

|接口|从 1 脚开始|用途|
|---|---|---|
|J7|USB-C 5 V|底板输入，先使用可限流电源|
|J8|5V_MAIN、GND、NECK_RX、NECK_TX、空、空|前四芯接 PCB1 J9。3 脚底板发送，4 脚底板接收|
|J10|5V_MOTOR、GND、NECK_RX、NECK_TX、CC1_SENSE、CC2_SENSE|测试点，1 脚受 U20 控制，禁止外部反灌|
|J16 / J17|U、V、W|偏航 / 俯仰电机三相，直接焊线|
|J13 / J14|3V3_PCB2、GND、OUT|偏航 / 俯仰 AS5600 全量程模拟输出|
|J15|3V3_PCB2、SWDIO、SWCLK、NRST、GND|MSPM0G3507 调试|

## 电气取舍

[STSPIN233](https://www.st.com/resource/en/datasheet/stspin233.pdf) 支持 1.8–10 V 供电。两轴各用一颗，三路 IN 由硬件 PWM 输出，三个 EN 和 STBY 共用该轴使能，默认下拉。EN/FAULT 通过 18 kΩ 接使能，10 nF 对地，分别接 PA23、PA24。每轴增加 2.2 µF 就近去耦。SENSE 和裸焊盘接地，使用电压模式，无相电流采样。芯片过流保护和公共电源限流均不能代替绕组电流控制。

U15 保护 USB-C 输入，U20 独立控制电机电源。删去旧 R58 隔离跳线。R84 为 3.32 kΩ，按 [TPS25947 数据手册公式 7](https://www.ti.com/lit/ds/symlink/tps25947.pdf) 标称限流约 3334 / 3320 = 1.00 A，两轴共用。较低的驱动工作电压为线损留出空间，电源仍需同时承担头板和两轴负载。需测电机相阻、实际保持力、双轴同时加速时的压降和温升，再确定最终限流和最大驱动幅度。

## 检查记录

已重铺铜，保存重开后原生 DRC 为 0 项。原理图、PCB 及 Gerber 包内飞针表的 232 个焊盘连接分组一致。飞针表对 MOTOR_PWR_EN 和 MOTOR_ITIMER 使用 NET_6、NET_1，未连接脚分别独立编号。53 个首装位号和 7 个空焊位号覆盖全部 60 个器件。

辅助检查仍显示失败。679 条孔线间距告警按孔中心到有限线段距离扣除孔半径和半线宽复算，最小 13.3185 mil，高于 6.93 mil。另有 90 条警告、16 条提示，盘中过孔、丝印压焊盘和丝印出界均为零。9 个疑似悬空端点里 6 个接同网铜，另 3 个已核对 Gerber 铺铜。底层 (950,786) 至 (890,836) mil 之间的折线连接两片地铜，不能随意清理。仍需评估地回路窄线、并行耦合、锐角和 J7 插拔空间。原理图有 16 条提示，主要为标记重叠与图签，未检出悬空脚或网络冲突。

## 首板上电

1. 不接电机，先检查 5 V、3.3 V 与地之间有无短路。限流上电，确认 PA25、PA14、PA15 保持低电平，J10.1 关断。
2. 使用 [未标定 BIN](firmware/R4-calibration-only.bin) 或 [ELF](firmware/R4-calibration-only.elf) 检查 UART、SWD 和两路原始角度。该镜像不会驱动电机。实测完成后按 [固件说明](../../firmware/pcb2-neck/direct3205/README.md) 填入参数并重新构建。
3. 空载验证六路 PWM、TIMG0/TIMG8 相位偏差、故障锁存和失联关断，再分轴接电机。先小角度、低幅度，最后验证横屏头部载荷、静音、发热和 USB 输入稳定性。

本次编译使用 TI MSPM0 SDK 的 G3507 设备头、GCC 启动文件、链接脚本和 DriverLib 静态库。Clang 19 生成 Cortex-M0+ LLVM IR，LLVM 22 生成对象，LLD 链接，使用随源码的 freestanding.c 提供最小运行库。无未解析符号，初始栈顶 0x20208000，复位入口 0xCD，BIN 为 2800 字节。未烧录或运行，未占用 COM6。校准后的完整运动固件需使用带标准运行库的目标工具链重新编译。
