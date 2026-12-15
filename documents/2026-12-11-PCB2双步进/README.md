> 历史记录。当前打样文件见[唯一交付目录](../../release/README.md)。复现此处脚本与旧文件请使用 Git 提交 `959b013`。

# PCB2 双步进裸板打样

## 当前接线方案

双 CHF 电机和驱动均留在躯干，整机取消滑环。PCB2 的 J11 驱动右侧偏航电机、J12 驱动左侧俯仰电机。头部 PCB1 由 PCB2 通过四芯柔性线束供电和通信，沿用 PCB2 J8 与 PCB1 J9 的前四个触点。

| PCB2 J8 | PCB1 J9 | 功能 |
| --- | --- | --- |
| 1 | 1 | `5V_MAIN` 到头部 `+5V` |
| 2 | 2 | GND |
| 3 | 3 | `NECK_RX`，PCB2 TX 到 PCB1 RX |
| 4 | 4 | `NECK_TX`，PCB1 TX 到 PCB2 RX |

当前 PCB1 的 J9 为四位，PCB2 的 J8 第 5、6 位留空。J10 保留躯干接口用途。两端插头按各自连接器的 1 脚方向装配。偏航和俯仰的最终限位须覆盖直连线束的弯曲余量、夹持点和组合姿态。

R56/R57 是 UART 串联装配位。先刷入双步进主控固件，确认 GPIO17/18 已切为 UART，再装 R56/R57。R58 是电机电源的断开装配位，首次验证 UART 和 HOME 时保持断开。

## 2026-12-12 裸板下单

上传 [PCB2-fab.zip](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-11-PCB2双步进/PCB2-fab.zip) 原包。FR-4 双层，39 × 44 mm，板厚 1.6 mm，外层 1 oz，建议沉金。**必须选树脂塞孔并电镀盖帽填平（盘中孔），双层板需加价。** 不能只盖油。保留 J7 四个金属化槽孔和两个非金属定位孔，板框按 GKO。PTH 主钻孔文件已含 117 个过孔，Via 文件为子集，不能重复钻。按[嘉立创工艺说明](https://www.jlc.com/portal/q6i38451.html)核实下单选项。如工厂不能提供该工艺，暂停生产。

[检查结果及文件 SHA-256](PCB2-check.json) · [引脚网表](PCB2-netlist.csv) · [采购表](../../eda-project/bot/PCB2-底板采购BOM.csv) · [贴片坐标](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-11-PCB2双步进/PCB2-pos.csv) · [底板配准](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/bot/README.md)

- 正式工程保存成功。自动重开超时后手动重开并重新读取，原生 PCB DRC 0 违规。952 段走线、117 个过孔、两面 GND 铺铜。板框、器件位置和面别未改。P1 检查 0 错误，U15 有 ATTRMATCHCODE 警告。[C2155775](https://www.lcsc.com/product-detail/C2155775.html) 对应 TPS259530DSGR，贴片前仍须核实物料映射。
- 86 个器件的 317 个引脚网络与 P1 一致。贴片文件为 UTF-16 制表符分隔，含通孔及暂不装器件。核对了位号、中心、角度和面别。Gerber 与坐标的导出版本一致。按铜层图元、钻孔及镀通位置重建连通性，未发现焊盘开路、跨网短接或焊盘中心缺阻焊开窗。该几何检查不能替代工厂 CAM 和飞针测试。
- 独立检查器报告 1183 条间距错误。圆孔派生直径均是原始 hole[1] 的十倍。用原始孔径计算孔心到线段距离并扣除孔半径及半线宽后，最小为 13.32 mil（J14.3 与 NECK_TX），均超过 6.93 mil。另有 106 条警告和 20 条提示。12 处盘中孔或近盘孔中，10 处钻孔与顶层阻焊开窗相交。重复线段、丝印压焊盘及越界均为 0。
- 小于 19.7 mil 的电机供电走线总长由 89.3 降至 24.2 mm，VBUS 由 20.1 降至 7.47 mm。局部 GND 和 VBUS 最窄仍为 6 和 10 mil。线宽过渡、锐角、并行线、去耦距离及回流仍须结合样机压降、温升和噪声验证。无板内贴片基准点，自动贴片前与工厂确认工艺边及基准点。
- **首轮仅作裸板样机。** J6 为磁吸占位，暂不采购。R56、R57、R58 首轮不装。接电机前核对相序及额定电流。J7 内退约 4.1 mm，需试插实际 USB-C 线。四组插接间距提示已用底板简化包络检查，尚未实物试装。未上电，未提交工厂审单。

P1 的 R67/R77 采用 10 kΩ（C25804），从各自的 VINT 上拉 DRV8834 的 nENBL。按 VINT 最低 2.85 V、输入电流上限 33 µA 和电阻上限 10.1 kΩ 保守估算，高电平约 2.52 V，高于 2.0 V 门限。C83/C88 采用 4.7 µF、25 V、X7R（C98195），为 VINT 的 2.2 µF 最低旁路要求留出容差和直流偏压余量。两组器件均沿用现有封装，PCB2 同步时按位号核对。 [DRV8834 数据手册](https://www.ti.com/lit/ds/symlink/drv8834.pdf)

## 历史基线

基线提交 `ddd600b` 记录了当时五份工程文件及复制前后 SHA-256。交接 P1 和 PCB2 快照的哈希分别以 `84923bc5` 和 `442574ff` 开头。当时比对的 25 个带位号器件的共同脚号网络一致。

## 目标和保全

正式工程为 `C:/code/car-bot/eda-project/bot/bot.eprj3`。Board2 `909d4b487204b207` 关联 Schematic2 `ad64ec60ed384663` 的 P1 `85e8a62999c8fc01` 和 PCB2 `bb0bee253e95fed2`。副本沿用原来的文档 UUID。单凭项目名或文档 UUID 无法区分工作树与正式目录，须在宿主实际打开正式路径后核对对应窗口。

保持 J6 的 `DOCK_5V`、GND、`DOCK_DETECT`，J7 的 Type-C、R44/R45 的 CC 下拉、R50/R51 的 CC 采样支路、U15 的 VBUS 输入限流、U13 的选源与 `5V_MAIN`，以及 J8/J10 的原有逐脚连接。电机电流在 PCB2 到电机的局部线束内闭合。PCB1、Schematic1、面板、锁定板框、孔和固定连接器列为写后核对项。

## 器件和网络候选

- **MSPM0G3507SRHBR**，LCSC C20618748，RHB VQFN-32，5 × 5 mm、0.50 mm 间距。采用 3.3 V，4 脚 VDD 就近 10 µF 和 100 nF，5 脚 VSS 接地，32 脚 VCORE 专接 470 nF。3 脚 NRST 预留 47 kΩ 上拉和 10 nF 至地。SWDIO、SWCLK、NRST、GND、3V3 设调试触点。按原厂 RHB 图核对裸焊盘和库的焊盘编号。[TI 数据手册](https://www.ti.com/lit/ds/symlink/mspm0g3507.pdf) · [LCSC 型号](https://www.lcsc.com/product-detail/C20618748.html)
- **DRV8834RGER ×2**，LCSC C400392，RGE VQFN-24，4 × 4 mm、0.50 mm 间距。两颗各驱一台双极步进。适用 VM 2.5–10.8 V。以下为 RGE 脚号，库承担符号和焊盘实际映射的复核。[TI 数据手册](https://www.ti.com/lit/ds/symlink/drv8834.pdf) · [LCSC 型号](https://www.lcsc.com/product-detail/C400392.html)
- 从 U13 输出的 `5V_MAIN` 分出两条新增支路。逻辑候选用 TLV75533PDBVR 产生 `3V3_PCB2`。电机候选用可调限流且反向阻断的 TPS259470LRPWR 生成 `5V_MOTOR`，EN 硬件下拉，限流与斜率可调。用 `MOTOR_PWR_EN` 控制，VM 分支入口留可断开装配位。新增限流按电源实际剩余预算选定，考虑原板负载、Type-C 广告电流及稳压、启动和抱死条件。反向阻断时再生能量留在电机侧，须按实际负载核定局部储能和钳位，暂列装配待定。源端无法确认余量时保持关闭。[TI TLV75533P](https://www.ti.com/product/TLV755P/part-details/TLV75533PDBVR) · [TI TPS259470L](https://www.ti.com/product/TPS25947/part-details/TPS259470LRPWR)
- 右偏航 42∶1、左俯仰 118∶1，均为 5 V CHF-GW12T-15BY。各设四线防反端子，A1/A2/B1/B2 对应驱动输出，线束侧可换相。预留两套三线输出侧传感器座，3V3/GND/HOME，每轴一只开漏数字 Hall 候选 DRV5033，由输出轴或俯仰从动件携带磁体。HOME 各自上拉并预留串阻和滤波。失磁、开线和运动超时需由归零逻辑限行程并报告。磁体、间隙、激活区、俯仰止挡余量和换向回差须结合正式 CAD 和样件确定。[TI DRV5033](https://www.ti.com/product/DRV5033)

下列 MSPM0 复用对应 RHB 引脚。PCB1 的 ESP32-S3-WROOM-1U 模组 U1 第 10 脚（GPIO17/U1TXD）接 `NECK_TX`，第 11 脚（GPIO18/U1RXD）接 `NECK_RX`。PCB2 的 J8、J10 均为第 3 脚 `NECK_RX`、第 4 脚 `NECK_TX`。PCB2 按主控端网名接线，MSPM0 的 PA11 接收 `NECK_TX`，PA10 发送到 `NECK_RX`。UART 引线预留可断开的串联装配位和断电隔离位置。[乐鑫模组数据手册](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf)

双板联调使用主控默认构建 `car-robot-chf-stepper`，GPIO17/18 为 UART。更换历史镜像的样机先刷入双步进版并确认引脚模式，再接通 UART 串联装配位。构建和标定见 [PCB2 双 CHF 头部控制固件](../../firmware/pcb2-neck/README.md)。

| 网络或功能 | MCU 引脚 | 配置 |
| --- | --- | --- |
| `NECK_RX` / `NECK_TX` | PA10 (14) / PA11 (15) | PCB2 UART0 TX / RX，PF2 |
| 右 STEP / 左 STEP | PA7 (11) / PA24 (28) | TIMG8_C0 PF4 / TIMG0_C1 PF5 |
| 右 DIR / 左 DIR | PA8 (12) / PA9 (13) | GPIO |
| 右使能 / 左使能 | PA12 (16) / PA13 (17) | GPIO 经开漏下拉级，驱动 nENBL |
| 右唤醒 / 左唤醒 | PA14 (18) / PA15 (19) | GPIO，nSLEEP 各有硬件下拉 |
| 右 HOME / 左 HOME | PA16 (20) / PA17 (21) | GPIO 输入 |
| 右故障 / 左故障 | PA22 (26) / PA23 (27) | GPIO，独立 nFAULT 读入 |
| MOTOR_PWR_EN | PA25 (29) | GPIO，电机电源硬件默认关 |
| SWDIO / SWCLK | PA19 (23) / PA20 (24) | PF2 |

| DRV8834 RGE | 两路通用接法 |
| --- | --- |
| 1, 3, 6, 4 | 分别接各轴 A1、A2、B1、B2 |
| 2, 5 | 分别经独立采样电阻接地，短路径、靠近芯片、采样回流避开桥输出回流 |
| 7, 8, 9 | nENBL、STEP、DIR。nENBL 用本地 VINT 上拉及开漏下拉，控制输入在复位时应维持禁用 |
| 10, 11, 12 | M0/M1 均接地，选择全步，CONFIG 接本地 VINT 选 STEP/DIR 模式 |
| 13 | nFAULT，各轴独立上拉，核对电机 VM 关闭时的 IO 反灌 |
| 14 | VCP 与同轴 VM 之间接 10 nF、≥16 V X7R |
| 15, 16 | `5V_MOTOR`，每片近端至少 10 µF 有效电容，并在支路留总储能 |
| 17, 18, 裸焊盘 | 17 为 VINT，至少 2.2 µF、≥6.3 V 至地。18 与裸焊盘接 GND |
| 19, 20, 21 | AVREF、BVREF 默认候选接本片 VREFO。VREFO 无旁路电容 |
| 22, 23, 24 | 22 为 nSLEEP。23/24 预留可改衰减电阻，初始可用 TI 步进示例值 51 kΩ 至地 |

驰海型号页列出 5 V、30 Ω/相与 18° 步距角，尚未证实两颗所用速比的线束针序和允许连续相电流。电调电流的关系为 `IFS = VREF / (5 × RSENSE)`。2 V 基准与 3.3 Ω 的候选组合约 0.12 A 满量程，每相独立且可换电阻，实际电流还受步进档和线圈电感/电阻影响。J11、J12 直接连到驱动输出，保持两台电机断开，直到量出线圈对、相序、电阻并确认额定相电流和热边界。按原厂时序，先启 VM，再退出睡眠，至少等待 1 ms 才允许 STEP。轴端定位以输出侧 HOME 为准。[驰海原厂规格](https://www.airsoftmotor.com/stepper-motor/dc-stepping-gear-motor/5v-stepper-motor-worm-gear-brushless-15by.html)
