> 历史记录。当前打样文件见[唯一交付目录](../../release/README.md)。复现此处脚本与旧文件请使用 Git 提交 `959b013`。

# 车载机器人四层头板评审

在[嘉立创工程](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-13-Head4L/Head4L.epro2)中选择 **Board1_1 / PCB1_1**。原八层 Board1 / PCB1 仍保留。工程包包含其他板，已核实包内有副本文档，未做另机导入。底板仍用 [Direct3205B / PCB2_1](../2026-12-12-双3205B-R4/README.md)。

## 送审资料

- [四层 Gerber](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-13-Head4L/Head4L.zip) · [原生 DRC](PCB1_1-DRC.json) · [原始坐标](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-13-Head4L/Head4L.csv) · [疑似盘中孔清单](via-pad.csv)
- [97 位首装 BOM](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-13-Head4L/PH-BOM.csv) · [97 位首装坐标](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-13-Head4L/PH-SMT.csv)。J3 为 PH 2.0 mm，J9 接底板四芯。仅头板 C57、C58、C59、R35、TP1、U16、R55、R56 不装。底板 U16 和 R56 必须装配。
- 50 × 36 mm，目标成品厚度 1.6 mm。沿用 [PH 桌面](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/FitPHDesk.sc)和[屏挂](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/FitPHHang.sc)试装模型。保留全部 105 个封装及原理图，未移动屏幕、天线、麦克风或插头。未使用的 CC 测量支路保留空焊位。

## 设计变化

保留外层和前两内层可用扇出，拆掉另外四个内层的 505 条走线及 7 个铺铜区，删除脱离焊盘的残线并重新布线。重新分配电源和地，局部以走线跨接铜区。没有修改八层头板或底板的铜皮。

| 铜层 | 主要铺铜 | 走线段数 |
|---|---|---:|
| L1 顶层 | GND | 896 |
| L2 内层 1 | GND | 172 |
| L3 内层 2 | +3V3 | 269 |
| L4 底层 | +3V3 | 480 |

四层均走信号，内层地被部分走线切分。全板 1817 条线段，367 个过孔，八层版为 340 个过孔。层数减少，但加工成本仍取决于钻孔、塞孔和板厂拼板。

## 已完成检查

1. 全量重铺铜、保存、重开并回读四层。原生 DRC 0 项。独立几何检查中，除使用铺铜的 GND 和 +3V3 外，各有名网络的焊盘、走线及过孔均连成单组。
2. 与八层 PH 版对比，原始坐标文件逐字节相同。Gerber 包内 105 项器件记录和 387 项焊盘记录去掉序号后逐项相同。
3. [铜层检查程序](check_copper.py)针对本次导出的 Gerber 子集，按 80 像素/mm 绘制实际铜层，通过钻孔中心合并四层，检查焊盘之间的连接。110 个网络得到 110 个含焊盘的连通组，未见开路或异网短接。将铜边界向内收缩约 0.0375 mm 后仍通过。程序依赖 Python、NumPy 和 OpenCV，可选参数 `--erode`。这是离散几何检查，不能替代板厂 CAM、电气仿真或实物验证。

## 仍需确认

- 最小钻孔约 0.150 mm，最小焊环单边约 0.074 mm。29 条同网钻孔与焊盘相交记录均沿用原坐标。请板厂核对可制造性、树脂塞孔及电镀盖帽，不能按普通盖油直接下单。
- 重点检查音频时钟回流和双麦底噪。MCLK 总走线约 41.1 mm，含 7 个过孔。USB_DP / USB_DM 铜线总长约 18.8 / 22.7 mm，未做阻抗认证。检查 3.3V 在联网和功放同时工作时的压降。
- 屏幕尾排、天线插头与线束弯折仍需实装确认。电机标定、负载能力、温升与噪音仍待验证。未向板厂传输文件、未下单。
