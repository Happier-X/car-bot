> 历史记录。当前打样文件见[唯一交付目录](../../release/README.md)。复现此处脚本与旧文件请使用 Git 提交 `959b013`。

# Direct3205B R3 · USB-C 单输入

此页记录历史 R3。现行 [R4](../2026-12-12-双3205B-R4/README.md) 已将两路功率驱动集成到底板，接口和固件有变化。R3 原设计使用本目录的工程快照。

在 [R3 全工程](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-12-双3205B-USB/Direct3205B-USB-R3.epro2) 内选 Direct3205B。当前设计为 [P1](../../eda-project/bot/sch/Schematic2_1/P1.esch2) 和 [PCB2_1](../../eda-project/bot/pcb/PCB2_1.epcb2)。其他历史板保留供对照。

桌面与挂屏共用 J7 USB-C 5 V 输入。移除 J6、U13、R46 至 R49、C51、C52、C67，取消底部电池触点、在位检测和电源切换。输入经 U15 保护后直接进入 5V_MAIN。拔掉 USB-C 后没有电池续供。两轴编码器磁体保留。

|接口|按引脚编号排列|
|---|---|
|J8 到头板 J9|5V_MAIN、GND、底板发送、底板接收，5 和 6 脚空置|
|J10|5V_MOTOR、GND、NECK_RX、NECK_TX、CC1_SENSE、CC2_SENSE|
|J11、J12|偏航、俯仰驱动的 U/V/W 三路 PWM 和 EN，禁止直连绕组|
|J13、J14|偏航、俯仰编码器的 3.3 V、GND、模拟 OUT|
|J15|3.3 V、SWDIO、SWCLK、NRST、GND|

[底板 BOM](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-12-双3205B-USB/底板BOM.csv) 共 53 个位号，按 R3 列首装 45 个。J8、J10 至 J14 直焊线束，J15 用探针，R58 空焊。保留原 [直驱固件及标定要求](../../firmware/pcb2-neck/direct3205/README.md)。驱动台架仍用独立限流电源，共地且 J10.1 不接。U20 标称两轴合计限流约 0.50 A，整机仅靠 USB-C 带载时的板端压降、温升与扭矩未验证。

## 机械文件

- [桌面版 SC](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/UsbDesk.sc) · [桌面 STEP](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/UsbDesk.step)
- [屏挂版 SC](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/UsbHang.sc) · [屏挂 STEP](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/UsbHang.step)

取消转接区、五个触点及对应底盖和防滑垫孔。零位检查桌面 62、挂屏 76 个实体，均无干涉。两块驱动各按 25 × 24 × 4.25 mm 预留，元件和线束仍待实物试装。

## 检查

重开后 190 个焊盘与原理图一致，原生 PCB DRC 零违规，走线及过孔没有废弃网络。原理图仍有 16 条检查提示。辅助工具报告的 643 项孔线间距逐项复算最小 13.3185 mil，高于 6.93 mil。另有 84 条警告、13 条提示，包括 5 处盘中过孔。9 个疑似线端中 6 个与同网铜相接，余下 3 个 GND 端点需结合铺铜核对。详见同目录检查记录。尚未完成板厂 DFM 和样机验收。
