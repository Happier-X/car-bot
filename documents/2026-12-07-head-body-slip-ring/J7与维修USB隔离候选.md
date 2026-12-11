# J7 与维修 USB 供电隔离候选（TBD）

基线为 aec67e4 登记的草稿。本文件是逐网差异，待电气和结构评审。J7 是 5 V Type-C Sink，维修口是独立的自供电 USB 2.0 Device。驱动母线、电流上限和正式实现均 TBD。

## PCB2 J7 与底板权限

| 节点 | 候选改动 |
| --- | --- |
| J7 A5/B5 | USBC_CC1/2 分别直达 TI TUSB320RWBR 的 CC1(1)/CC2(2)。拆掉原两只外置 5.1 kΩ Rd 和 R50/R51 的 100 kΩ 输出路径，J10.5/.6 保留空脚并更新线束表。CC ESD 使用对地低漏电保护，短 VBUS/ESD 后的 CC 前端选型 TBD。 |
| J7 A4B9/B4A9 | 并入 VBUS_RAW，分为检测支路和 U15.3/.4 功率支路。检测支路用 TPS7A2433DBVR 固定 3.3 V LDO，IN/EN 接 VBUS_RAW，OUT 为 CC_3V3，电容按原厂 §8。VBUS_RAW 经 900 kΩ 到 TUSB320 VBUS_DET(4)。TUSB320 VDD(12) 及本地逻辑只由 CC_3V3 供电。其他板电源不拉高该芯片任何脚，板间状态或监测跨域须使用开漏隔离或具 Ioff 的输入。 |
| TUSB320 模式与状态 | PORT(3) 接 GND 固定 UFP，ADDR(5) 悬空为 GPIO。GND(10) 接地；EN_N(11) 内上拉默认禁用，验证 CC_3V3 上升 ≤25 ms，稳定 ≥50 ms 后才拉低。候选以 CC_3V3 域 TPS3808G33DBVR 的 RESET# 上拉产生 PGOOD_CC，CT 选手册 300 ms 模式并确认全温最小时限；独立 2N7002P,215 反相拉低 EN_N。OUT1/2(7/8) 按 §5 接本域上拉，顺序按 Table 7-3 核对。OUT3(6) 附件指示、ID(9) 源角色输出留作测试/诊断。死电池 Rd 由控制器提供。 |
| J7 数据、地和 SBU | A6/B6 为 USB_DP，A7/B7 为 USB_DM，现接 U12 ESD，候选继续在底板终止。B8/A8 保持 NC。A1B12/B1A12 与外壳固定脚 1–4 接板地。 |
| U15.2、.1、.6 | R53/R54 的 EN_DIV 改为 CC_3V3 逻辑主动高，失电时独立下拉。用 CC_3V3 域的 SN74LVC1G14DBVR 反相及 SN74LVC1G08DBVR 组合，U15 EN 加 10 kΩ 下拉。由 CC 前端本地执行 `EN_USB = PGOOD_CC & VBUS_OK & !OUT1 & !FAULT_LATCH`，使用同域器件。dVdt(1) 预留软启动电容，按 I=C·dV/dt 验证。FLT(6) 开漏上拉到本域，故障先禁动力并锁存，清锁需有效重新附着或维修复位。FLT 在禁能/上电/故障时的恢复时序及启动屏蔽、锁存执行器 TBD，需保证短路和热关断优先于软件。 |
| U15.7 | 低档选 1.78 kΩ ±1% 常接地，替换 R52 681 Ω。可选高档预留一只 1.50 kΩ ±1% 串 2N7002P,215 NMOS 至地，与常接电阻并联，名义约 814 Ω。栅极下拉，由 `EN_USB & !OUT2 & HIGH_ARM` 驱动，默认不装并联支路。两档转换和器件偏差验证通过后才允许装配。 |
| U15.5 → U13 IN1 | 候选插入 STPS5L25B-TR 单向阻断，阳极 U15.OUT、阴极 U13.IN1；U13.IN2 仍是 DOCK_5V，OUT 仍是 5V_MAIN。按最坏压降/温升决定是否改低压降理想二极管。以 0.47 V 和 2.5 A 筛查约 1.18 W，4.75 V 扣该压降只余 4.28 V，且还有 eFuse、MUX、线束损耗，可能无法供头部。器件额定值与热漏电均需闭合。 |
| 动力使能 | 5V_MAIN 仅作为逻辑与候选升压输入。驱动 EN 与升压 EN 独立下拉。只有已确认的实际选源、电流预算、供电正常、编码器有效、头部握手及本地无故障同时成立才允许。底座权限独立核定，未证实时维持禁动力。 |

器件依据为 [TUSB320 SLLSEN9F pp.4、6–7、13–14](https://www.ti.com/lit/ds/symlink/tusb320.pdf)、[TUSB320RWBR](https://www.ti.com/product/TUSB320/part-details/TUSB320RWBR)、[TPS7A24](https://www.ti.com/lit/ds/symlink/tps7a24.pdf)、[TPS2595 SLVSE57C pp.4、7、12、28](https://www.ti.com/lit/ds/symlink/tps2595.pdf)、[2N7002P](https://www.nexperia.com/product/2N7002P)、[STPS5L25 Rev.8 pp.1–4](https://www.st.com/resource/en/datasheet/stps5l25.pdf)、[TPS212x Rev.F pp.8、15](https://www.ti.com/lit/ds/symlink/tps2121.pdf)。

| OUT1/OUT2 | 处理 |
| --- | --- |
| H/H，未附着 | 入口和动力禁能。双线均有 Rp、状态不可判定、复位、上电或失效时执行同样策略。 |
| H/L，默认 | 仅检测支路运行。J7 没有 USB 配置流程，默认档保持主负载关闭。把检测支路最坏待机、启动浪涌及异常拉扯限制在板级待批准的 50 mA 目标内，并审查适用 Type-C/上游 USB 限额。 |
| L/H，1.5 A | 低档。TI p.7 在数据手册条件下对 1.78 kΩ 给出 1.09/1.17/1.24 A，按 ±1% 电阻的近似额外扩展为 1.08–1.26 A。总入口电流还要计入检测支路以及瞬态，持续预算按低端再扣余量。 |
| L/L，3 A | 初版仍使用低档。装配并批准高档后再允许约 2.42 A 名义值。非表列 RILM 的 5 V 全温上下限缺失。用最坏高限 ≤3 A 减检测支路、瞬态和余量、最低保证值支撑负载作为放行条件。 |

原厂 CC 有效电压范围分别为 0.25–0.61、0.70–1.16、1.31–2.04 V；内部 Rd 工作 4.6–5.6 kΩ、死电池 4.1–6.1 kΩ。Type-C 规则与现场线缆、温度及 TUSB320RWBR 0–70 °C 范围一起评审。VBUS_DET 4 V 为名义，不能单独用作精密欠压门槛。SLLSEN9F p.7 列出默认 CC 消抖 133 ms、VBUS 消抖 2 ms，降档响应需另取波形。独立 VBUS_OK 用下述 TLV3012BIDBVR 同样的 24.3 kΩ/10 kΩ 比较器，由 CC_3V3 供电并检测 VBUS_RAW。两者都有效才可供给 U15。校核某些源在接收 Rd 后缓升 VBUS、短暂掉电、LDO 反向泄漏及 VBUS_DET 900 kΩ 在 VDD=0 时的反灌，送审需提交最坏电容预算和波形。 [USB Type-C 规范](https://www.usb.org/usb-type-cr-cable-and-connector-specification)

升级只在有效附着和输入稳定后先切限流、再释放额外负载；降档时撤销高档和动力许可、硬件回低档，随后撤除无法由低档承载的逻辑负载。失去附着/电压时直接关闭 U15。需验证 Rp 在附着中变化是否更新 GPIO、两位过渡是否产生短暂误判、CC 检测延迟加卸载时间是否满足适用的 Type-C 时限。高档需延时资格与掉档立即撤权；高档 FET 短路、OUT1 卡低、CC 逻辑供电中间态均可造成误授权，未闭合故障检测前仅允许低档配置。U15 短路/过载的峰值和动作时间独立取证，稳态限流不能代替入口瞬态合规。U13 的 R46 仍是公共限流。TI p.8 的 U13 快速反流检测典型 1 A、最大 2 A、响应 10 µs 指定值，需以选源波形核查反向脉冲、热态漏电及反向端口残压。

## PCB1 维修 USB 自供电夹具

| 节点 | 候选连接 |
| --- | --- |
| USB-C 母座 | CC1/CC2 各 5.1 kΩ ±1% 至 TP4 信号地，A6/B6 并为 PC_DP，A7/B7 并为 PC_DM，SBU 空，外壳接法随夹具 EMC 决定。可先用带固定方向的 USB 2.0 线缆。PC_VBUS 只进检测电路，物理上无到 HEAD_5V、5V_MAIN 或 J7 的走线。 |
| VBUS 比较 | TLV3012BIDBVR 的 V+(6) 由 PC_VBUS 供，100 nF 去耦，GND(2) 接 TP4，REF(5) 接 IN−(4)，PC_VBUS 经 26.8 kΩ 串 10 kΩ 到地中点进 IN+(3)，OUT(1) 经 1.20 MΩ 回 IN+ 提供迟滞，三阻值均取 ±0.1%。PC_VBUS 加 10 kΩ 放电。OUT 高表示有效，驱动 2N7002P,215 开漏隔离管栅，栅串 1 kΩ、100 kΩ 下拉。PC_VBUS 的 5.5 V 工作上限需由端口及保护保证，浪涌钳位额定 TBD。 |
| 数据开关 | TS3USB31RSER .3/.5 接 PC_DP/DM，.2/.6 接 TP2/TP3，.4 接 TP4，.7 接地，.8 由头部 U1 同域 HEAD_3V3 供并作 100 nF 去耦。OE(.1) 10 kΩ 上拉到该电源，开关默认断开。PC_VBUS_OK 和头部良好分别驱动两个串联下拉 MOSFET，只有两者为高才把 OE 拉低。 |
| 头部良好与软件感知 | 头部用 TPS3808G33DBVR，VDD/SENSE 接 HEAD_3V3，MR 拉高，CT 按约 20 ms 默认配置复核，RESET# 上拉到同域并控第二只栅；静态阈值标称约 3.07 V，按该料号的表限与头稳压公差验收。另用 PC_VBUS_OK 驱动独立同型开漏管，其漏极以 10 kΩ 上拉到 HEAD_3V3，再经同域 SN74LVC1G14DBVR 转为高有效 PC_VBUS_PRESENT，接空闲非启动绑带 GPIO（位号 TBD），TinyUSB 设置 self_powered 和 vbus_monitor_io。夹具需要 HEAD_3V3/地和感知回线，PCB1 仅 TP2–4 无法实现完整方案。 |
| D+/D− ESD 与物理实现 | TP2→GPIO20，TP3→GPIO19。差分短走、目标 90 Ω，连接测试点形成的支节按实际长度验证；ESD 优先对地，避免把 PC 数据钳到失电头轨。两个电源域共信号地，整个夹具无跨域电源导通。 |

PC 检测令 α=R上/R下、β=R上/R反馈。以 OUT 低近 GND、高近 PC_VBUS，名义上升阈值 1.242×(1+α+β)≈4.60 V，下降约 4.50 V，另加内部迟滞。保守合并参考 1.223–1.260 V、失调 ±9 mV、迟滞项 ±8 mV、电阻 ±0.1% 和输出离轨 0.2 V，纸面上升约 4.45–4.74 V、下降约 4.36–4.64 V。目标是到 4.75 V 已确认接入、低于 4.35 V 已断开，门槛低端余量约 10 mV，需计温漂、焊后比值、共模误差、PCB 污染及慢沿并通过边界验证。Espressif 要求拔除后 sense 在 3 ms 内为低，10 kΩ 放电及总电容按此核验。自供电模式下应用与隔离硬件均以确认的 VBUS 判定为准。TLV3012B 有 POR、内置迟滞和 fail-safe 输入，PC 失电时栅极下拉。开关 OE 高时 IOZ 规格 ±1 µA，VCC=0 时 Ioff ±2 µA（按 p.5 规定条件），须测两向、两个数据端与半电压窗口。头部核验须证明 OE 保持高直到芯片和 MCU 都进入有效供电，头域坍塌过程中断开早于 GPIO 失去保证。PC 检测不得从头侧上拉反供 PC_VBUS。 [TLV301x Rev.C pp.3、8–9、21、24–25](https://www.ti.com/lit/ds/symlink/tlv3012.pdf) · [TS3USB31 Rev.E pp.3–5、12](https://www.ti.com/lit/ds/symlink/ts3usb31.pdf) · [TPS3808](https://www.ti.com/lit/ds/symlink/tps3808.pdf) · [SN74LVC1G14](https://www.ti.com/product/SN74LVC1G14/part-details/SN74LVC1G14DBVR) · [SN74LVC1G08](https://www.ti.com/product/SN74LVC1G08)

## 待验证的验收矩阵

- J7 分别注入 0、默认、1.5 A、3 A，两个方向，C–C/A–C，保持附着中双向跳档；记录 CC、OUT1/2、VBUS_RAW、U15 EN/FLT、入口 I、5V_MAIN、驱动 EN 与卸载延迟。默认和未判定保持入口关断。低档按 1.5 A 总入口限额及最小可供电流验收，高档同理。用假载复现插拔、过载、栅卡、限流电阻开短路、比较器复位、动态压降。测上游端浮空/钳地两种回灌电流，电源窗口和温升合格后再定压降器件。
- J7/底座分别上电、同时上电、交叉拔除和慢升跌落，分别量选源时序、反向流及稳态失电端残压。驱动再生留在独立母线内，禁止回到头部、底座或 J7。动力验证另走待批准的驱动供电方案。
- 维修四组合依次为头关 PC 关、头关 PC 开、头开 PC 关、头开 PC 开。前三种数据断开，最后一种只有两路有效才连。先用假源/假载验证关断漏电、半上电、慢拔、数据钳位、回灌、断电前后 D+ 上拉时序；登记每个断电轨电压与泄漏，验证 UART 及 ST-LINK/外供并用的其他电源旁路。之后分别验证 TinyUSB VBUS 感知及拔除、Serial/JTAG、ROM 下载，固定零位且禁动力。 [Espressif 自供电 USB](https://docs.espressif.com/projects/esp-iot-solution/en/latest/usb/usb_overview/usb_device_self_power.html) · [USB Serial/JTAG](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/usb-serial-jtag-console.html)
