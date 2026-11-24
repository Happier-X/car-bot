# 车载机器人主控板原生重绘验证

2026-11-23。原生嘉立创工程 `bot.eprj3`，单张 A2「主控板总原理图」。器件全部来自嘉立创原生库，按库符号读回坐标绘制导线与网标。旧嘉立创工程、KiCad 导入和候选工程只作比对。本轮只做原理图，未改 PCB、未下单、未改固件。

## 本轮改动：音频链路整体照 ESP32-S3-BOX-3

- 图面：U9/U10 引线加到 45 单位，网标放在引脚名外侧；改用短网标并附图例；DAC→PA 的 RC 链画成水平单线；PA 5V 去耦移到左下空区。
- 拿掉 PUI DMM-4026-B-I2S-R 双麦、MAX98357A 及其 SD_MODE 网络与配套阻容。
- 改为：两颗 ZTS6216 模拟麦 → ES7210（C365743，QFN-32，4 通道 ADC）→ ESP32；ESP32 → ES8311（C962342，QFN-20-EP，DAC）→ NS4150B（C189961，MSOP-8，D 类 3 W @ 4 Ω）→ 喇叭差分 BTL。
- 单一 I²S 端口复用：TX 走标准模式给 ES8311，RX 走 TDM 4 槽给 ES7210，和固件 `main/audio/codecs/box_audio_codec.cc` 的建链方式一致。
- 引脚：MCLK=GPIO14（模组 22）、BCLK=GPIO5、WS=GPIO4、ES7210→ESP DIN=GPIO6、ESP→ES8311 DOUT=GPIO16、PA 使能 GPIO2。原 7/15 的 AMP_BCLK/AMP_LRCLK 已释放并标 NC。
- I²C 与传感器共用 GPIO38/39。ES8311 CE 接地，地址 0011 00x → 0x18；ES7210 AD0/AD1 接地，地址 1000 00x → 0x40。与 0x23/0x44/0x5A/0x6B 不冲突；上板仍需回读确认。
- AEC 回采：ES8311 的 DAC_OUTP/N 经 R27/R29=10 kΩ 串、R28/R30=1 kΩ 并（约 −20.8 dB）和 1 µF 进 ES7210 的 MIC3P/N（第三路），默认贴装。若固件直接用播放流做参考，可不贴。
- 两颗 ZTS6216：MICBIAS12 经 0 Ω 供电，各 10 µF + 0.1 µF 去耦；OUT 经 0 Ω 和 1 µF 进 MIC1P/MIC2P，麦地经 1 µF 进 MIC1N/MIC2N，与 BOX-3 的 AMIC 接法一致。
- ES8311 输出：0.1 µF 交流耦合 + 150 kΩ 串入 NS4150B 的 IN+/IN-；Bypass 单独成网 PA_BYPASS，C49=1 µF 到地；IN− 只接 C55+R39，保持差分输入；CTRL 10 kΩ 下拉；VCC 5 V，1 µF + 2×22 µF；OUT+/OUT- 直连 J3；330 pF EMI 电容 C57–C59 默认 DNP。
- ES7210 的 MIC4 两脚各用 1 µF 到地（未用通道），MICBIAS34、REF 各脚按手册接 1 µF。两颗芯片的 EP 都接 GND。

## 选型演变与成本

1. TDK ICS-43434：停产参考件，旧网表与旧板用它。
2. PUI Audio DMM-4026-B-I2S-R（C3171792）：手册可用，但嘉立创库为私有/查无货号，且是下限 2.048 MHz 的数字麦，量产风险高。
3. 现方案：ES7210 + ZTS6216 + ES8311 + NS4150B，照 BOX-3 同构。成本对比：MAX98357A 单颗约 ¥7.61；ES8311 ¥3.39 + NS4150B ¥0.91。固件可直接复用 `box_audio_codec`，降低驱动风险。

## 最终回读

- 以交付的 `bot.eprj3` 从磁盘重开（嘉立创 EDA 专业版 4.1.78 CLI，无其它进程持有工程）：一张 A2「主控板总原理图」，四区 2×2。
- 原生网表：111 个器件、390 个引脚，其中 358 个已接网络、32 个明确 NC，合计 82 个网络。
- 严格原理图 DRC 在最终文件上重跑（2026-11-23 19:14），返回空清单，0 错误、0 警告（`schematic-drc.json` 为 `[]`）。
- `pin-audit.csv` 共 376 行，逐脚列出最终网络与 DNP 标记；短网标的含义见下方图例。DNP 器件在末列标出。
- 设计意图逐脚核对 208 个关键引脚（三颗音频 IC、两颗麦、J3、U1 音频脚、全部音频阻容），差异 0。
- 原理图 PDF：单页 A2，596.1 × 422.3 mm；程序检查全部文字落在内框 (10.4, 11.7)–(1679.4, 1186.8) 内，无越框；旧 PUI/MAX98357A 注释已清除。

## 手册与封装核对

- ES7210：脚 1 AD0、2 AD1、3 CDATA、4 CCLK、5 MCLK、6 VDDP、7 VDDD、8 GNDD、9 SCLK、10 LRCK、11 SDOUT1/TDMOUT、12 SDOUT2/TDMIN、13 INT、14 DMIC_CLK、15 MIC1N、16 MIC1P、17 REFP12、18 REFQ12、19 MIC2P、20 MIC2N、21 GNDA、22 VDDA、23 VDDM、24 MICBIAS12、25 REFQM、26 MICBIAS34、27 MIC4N、28 MIC4P、29 REFP34、30 REFQ34、31 MIC3P、32 MIC3N。与原生符号一致。
- ES8311：脚 1 CCLK、2 MCLK、3 PVDD、4 DVDD、5 DGND、6 SCLK、7 ASDOUT、8 LRCK、9 DSDIN、10 AGND、11 AVDD、12 OUTP、13 OUTN、14 DACVREF、15 ADCVREF、16 VMID、17 MIC1N、18 MIC1P、19 CDATA、20 CE。DAC-only 用法下 7/17/18 脚留空。
- NS4150B：1 CTRL、2 Bypass、3 IN+、4 IN-、5 OUT-、6 VCC、7 GND、8 OUT+。
- ZTS6216：1 OUT、2 GND、3 GND、4 VDD，VDD 1.5–3.6 V，顶进声（Top Port），SNR 65 dB，灵敏度 -38 dB。封装 MIC-SMD_4P-L2.8-W1.9-P1.84-TL 与此一致。
- BOX-3 原图：ADC 页（ES7210）、Codec 页（ES8311）、AEC 页、PA 页（NS4150B）、Speaker 页，阻容取值按图。

## 舵机供电（本轮新增）

- VBUS（+5V 节点）做成星形三路：U2 降压、R37→PA_5V、U11→SERVO_5V。C13 470 µF 保留在 VBUS。
- U11 为 TPS2553DBVR（立创 C55266，SOT-23-6，恒流限流、软启动、短路保护、85 mΩ）。EN 接地常开，/FAULT 悬空。
- 限流电阻 R43 = 20 kΩ（C25765，1%），ILIM 到 GND。手册给出 I_OS(A) ≈ 25.9 / R_ILIM(kΩ)；20 kΩ 对应典型 1.295 A，规格范围 1.20–1.375 A（−40…125 °C），即目标 1.2 A 下限。
- SERVO_5V 就近去耦：C61 100 µF（C2835518，1210 X5R 16 V）+ C62 10 µF；U11 输入侧 C60 0.1 µF。注意 1210 X5R 在 5 V 下有直流偏压降额。
- 只给 J4.2 / J5.2 供电；J4/J5 仍是 2.54 mm 3P 直插，连接器不换，防脱靠机械。
- 网表变化仅 J4.2/J5.2（+5V→SERVO_5V）与新增 U11/R43/C60/C61/C62；其余引脚 0 差异。

## 布局要求（PCB 阶段）

1. 舵机 5V 单独宽铜，与音频 5V（PA_5V）分开走，避免脉冲电流串到功放。
2. 舵机排针靠近板边，线束沿板边走；排针旁预留两个扎带固定过孔。
3. SERVO_5V 的 100 µF/10 µF 靠近 U11 与排针，回流路径短。

## 待验证项与放行阻塞

1. **固件与引脚。** 本轮按用户要求未改固件。`box_audio_codec` 的建链方式可复用，但 BOX-3 的板级引脚（MCLK=GPIO2 等）与本板不同，需另做板级配置；未编译、未烧录。
2. **I²C 地址与总线。** 0x18/0x40 由手册地址脚推出，需上板回读；与 SHT30/QMI8658/BH1750/TTP223 共用总线，4.7 kΩ 上拉和波形要实测。
3. **AEC 电平。** 已改为 10 kΩ/1 kΩ 实分压（约 −20.8 dB），默认贴装。上板仍需确认参考电平与增益；若固件用播放流做参考，可不贴 R27–R30/C39/C40。
4. **MCLK 分叉。** MCLK 同时到 ES7210 和 ES8311，PCB 阶段要分叉并控制等长/串扰。
5. **声学与装机。** ZTS6216 是顶进声，开孔必须在麦的上方（与旧底孔方案相反），需按壳体核对孔径、密封、左右对称和孔距；40 mm 仍是候选，不锁机械尺寸。
6. **USB-C 5 V 入口。** 沿用旧板直连 5 V + 470 µF，接通浪涌、双舵机堵转叠加功放峰值、3V3 跌落均未实测；普通 USB 主机供电不能放行。
7. **固件舵机缓动。** 舵机 PWM 加缓动/限速，避免两个舵机同时猛打造成峰值叠加（本轮不改代码）。
8. **启动与传感器。** EN/BOOT、BH1750 DVI 冷启动与快速断电重上电仍需上板验证。

## 短网标图例

| 短标 | 含义 | 短标 | 含义 |
| --- | --- | --- | --- |
| PA_EN | PA_CTRL | PBYP | NS4150B Bypass |
| INP / INN | PA IN+ / IN− | SPKP / SPKN | SPK_P / SPK_N |
| AOUTP / AOUTN | DAC_OUTP / DAC_OUTN | PINAC / NINAC | PA 输入交流节点 |
| DSCL / DSDA | ES8311 I2C SCL / SDA | DSDIN | ES8311 DAC 数据 |
| DCE | ES8311 CE | DVREF / AVREF | DAC / ADC 基准 |
| ASDA / ASCL / ASDO | ES7210 I2C / SDOUT | ADIN | ES7210 → ESP 数据 |
| DDOUT | ESP → ES8311 数据 | I2SM / I2SB / I2SW | I2S 时钟 |
| RFP12 / RFQ12 / RFP34 / RFQ34 / RFQM | ADC 基准脚 | MBIAS / MB34 | MICBIAS12 / MICBIAS34 |
| M1P–M4P / M1N–M4N | MIC1–MIC4 输入 | M1OUT / M2OUT | 麦输出 |
| M1PR / M2PR | 麦耦合节点 | M1VDD / M2VDD | 麦偏置 |
| P5V | PA_5V | AEC_P / AEC_N | 保持不变 |


## 修正记录（本轮两处电气错误）

1. NS4150B 的 Bypass（脚 2）原与 IN−（脚 4）同网并挂 1 µF 到地，等于把反相输入交流短路。现拆为 PA_BYPASS：脚 2 只接 C49=1 µF 到地，IN− 只接 C55+R39，差分输入恢复。
2. AEC 原为 0 Ω 串 + 10 kΩ 空贴，分压比 1，DAC 输出直灌 MIC3。现改 R27/R29=10 kΩ、R28/R30=1 kΩ，默认贴装，约 −20.8 dB。

## 证据索引

- BOX-3 原理图：`hardware/SCH_ESP32-S3-BOX-3_V1.0/SCH_ESP32-S3-BOX-3-MB_V1.1_20230808.pdf`（ADC/Codec/AEC/PA/Speaker 页）与 AMIC 页。
- 器件手册：ES7210、ES8311、NS4150B、ZTS6216（立创资料页 PDF）。
- 固件：`firmware/xiaozhi-esp32/main/audio/codecs/box_audio_codec.cc`。
- 库与成本：嘉立创原生库 C365743/C962342/C189961/C481302，MAX98357A C910544。
