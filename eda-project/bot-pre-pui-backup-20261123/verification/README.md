# 车载机器人主控板原生重绘验证

2026-11-23。工程目录由用户在嘉立创 EDA 专业版中创建，工程文件为 `bot.eprj3`。器件从嘉立创原生库按 C 编号创建，按库符号读回的坐标绘制导线、网标和 NC 标记。旧工程、旧网表和候选仅用于比对。当前为空 PCB，原理图阶段交付供评审。

## 最终回读

- 嘉立创 EDA 专业版 4.1.78 CLI 从磁盘绝对路径重开工程，仅有一张 A2「主控板总原理图」，按四个功能区排成 2×2。合页后的原生网表与四页基线逐脚对照，位号、制造商和供应商料号、符号、封装、BOM/转 PCB 标记及引脚连接均一致。四页工程备份位于同级目录 `bot-four-page-backup-20261123`。
- 嘉立创原生 `bot-native.enet` 回读 46 个器件、219 个引脚，其中 190 个已接网络、29 个明确标为 NC，合计 37 个网络。219 个引脚与本轮设计表逐项比对，差异 0。
- 严格原理图 DRC 返回 `true`。详细清单 `schematic-drc.json` 回读为 `[]`，0 错误、0 警告。
- `pin-audit.csv` 同时列出旧嘉立创 v2 网表、旧 KiCad PCB 焊盘网络、新图预期和最终导出。NC 表示未连接；长横线表示该来源没有此器件或引脚。PCB 证据来自文件，并无对现板新增通断测量。

## 逐模块核对

| 图上功能区 | 接线与证据 |
| --- | --- |
| 01 主控与电源 | C3013946 为 ESP32-S3-WROOM-1U-N16R8 外置天线版。模组电源焊盘 2 接 3V3，1/40/41 接地，3 接 EN。USB D−/D+ 为焊盘 13/14，对应 GPIO19/20；USB-C 正反插数据并接，CC1/CC2 各 5.1 kΩ，USBLC6-2SC6 接 VBUS、GND 和两条数据线。外壳焊脚 1–4 接 GND。AP63203WU-7 的 FB 取 3V3，EN 随 VIN，100 nF 自举跨 BST/SW，2.2 µH 电感从 SW 接到输出，输入 10 µF 加 100 nF，输出 22 µF。模组电源另有 10 µF/100 nF。GPIO1 分压沿用旧网表，固件用途待核。 |
| 02 屏、触摸、舵机和启动 | J2 是已验证的 14 针屏转接板接口。焊盘 1–14 对应触摸 RST、INT、SDA、SCL、TE（NC）、LCD RST、CS、D3、D2、D1、D0、CLK、3V3、GND。GPIO 分别为 47、21、38、39、NC、41、40、8、9、10、11、12。对照《整机面包板接线图》第 3 页及冻结固件。两座 GND/5V/信号，信号 GPIO17/18，对应模组焊盘 10/11。BOOT 接 GPIO0（焊盘 27），加 10 kΩ 上拉。RESET 拉低 EN，EN 为 10 kΩ/1 µF。保留 470 µF 舵机储能，电源限制见下。 |
| 03 音频 | MIC_WS/SCK/SD 对应模组焊盘 4/5/6，即 GPIO4/5/6。旧右麦走焊盘 22，即 GPIO14。冻结固件 `3147e1e` 与当前代码用 GPIO6 单数据线、32-bit 双时隙、16 kHz。两颗 ICS-43434 共用 SD，各 100 nF X7R；MK1 LR 接地，MK2 LR 接 VDD，SD 用 100 kΩ 下拉，未驱动时由下拉放电。MAX98357A 接 GPIO7/15/16（BCLK/LRCLK/DIN）及 GPIO2（SD_MODE），保留 GAIN_SLOT 悬空档，5 V 两个 VDD 接 10 µF/100 nF，EP 接地，BTL 输出直连 J3 两脚。 |
| 04 传感器 | SHT30-DIS-B10KS 地址 0x44，ADDR、R、VSS/EP 接地，nRESET 用原生内部上拉。QMI8658A 的 CS 接高、SA0 接低，对应实际固件的 0x6B。BH1750FVI 地址 0x23，DVI 按 ROHM 示例加 1 kΩ/1 µF，独立 VCC 去耦。TTP223-BA6-TD 保留旧板触摸方式，OUT 到模组焊盘 21（GPIO13），两个模式脚接 GND，TP1 表示 PCB 铜电极、BOM 标记为 no。SDA/SCL 各 4.7 kΩ 上拉，转接板并联上拉和总线波形需实测。 |

## 与旧设计的电气差异

双麦 SD 合到 GPIO6，右麦改为右时隙；旧 GPIO14 标记 NC。加入 SD 下拉、EN 定时电容、BOOT 上拉、功放 100 nF 和 BH1750 的 DVI RC。USB 外壳接地，SHT30 保留脚 R 接地。QMI8658A 的 SA0 接地保留旧 PCB 的正确 0x6B 接法。TP1 保留旧板电极用途。旧 BOM 中 QMI、SHT、BH 的位号/系列说明和个别被动件名称不可靠，最终以原生库制造商料号和 C 编号为准。

## 待验证项与放行阻塞

1. **麦克风替料。** ICS-43434 是停产参考件，两颗同款，当前不锁量产料。TDK 在产 T5848 为底进声 I²S，但增加 WAKE/THSEL 且引脚有变化。其低功耗模式按 48 个时钟/帧，高品质模式要求更高的 BCLK。当前 16 kHz × 64 = 1.024 MHz 的配置没有匹配到其规格模式，暂不代入。替代品须同时满足 3.3 V、1.024 MHz、两颗交替三态，以及可供货。随后做两路堵孔/采样、左右声道和声道泄漏实测。
2. **USB-C 5 V 入口。** 当前电气基线沿用旧板直连 5 V，含 470 µF 舵机储能。现有实物文档使用外部舵机供电，不能证明 USB 端能承受整板。接通浪涌、额定输入来源、两舵机并发堵转加功放峰值、3V3 电压下降均未验证。普通 USB 主机供电不能放行。需明确工作电源与 USB 数据同时使用的要求，再确定限流和软启动架构。
3. **启动与传感器。** 验证 EN 上电/重启和 BOOT；验证 BH1750 DVI 在 VCC 有效后低电平至少 1 µs，覆盖慢上电及快速断电重上电。核对 GPIO1 分压、GPIO13 拍头功能在当前烧录版本的启用情况。原生软件 DRC 不覆盖这些实测。
4. **装机。** 两颗底孔麦以装机正面中线对称，声道物理左右按图中标注。须用实物/壳体核对孔、密封与容差；40 mm 是候选。TP1 电极形状待定。新工程没有开 PCB 布局、布线或下单，也未改动或烧录固件。

## 证据索引

- 旧资料为 `documents/2026-11-22-嘉立创工程-主控板v2/netlist.txt`、`kicad/car-bot-main.kicad_pcb`、`kicad/README.md` 和 `kicad/onboard-mic-feasibility/README.md`。
- 实物证据为 `documents/2026-11-14-实物接线图.pdf`、`documents/2026-11-14-整机面包板接线图.pdf`、`documents/materials/2026-11-13-PY206-W38-V2-supplier/PY206-W38-V2.pdf`。
- 固件证据为 `hardware-tests/alarm-api-20261122-01/config.h`、`car_robot_board.cc` 和当前 `firmware/xiaozhi-esp32/main/boards/car-robot`、`main/audio/codecs/no_audio_codec.cc`。I²C 实测记录见 `hardware-tests/bh1750-auto-brightness-20261121-01/VERIFICATION.md`。
- 料号依据为 Espressif ESP32-S3-WROOM-1/1U 模组手册与 ESP32-S3 硬件设计指南、Diodes AP63203 DS41326、ST USBLC6-2、ADI MAX98357A/B、TDK DS-000069 与 DS-000479 v1.1、Sensirion SHT3x-DIS、QST QMI8658A、ROHM BH1750FVI Rev.D 和嘉立创原生料号库。
