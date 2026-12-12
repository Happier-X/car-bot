# PCB2 双步进改版准备

## 当前接线方案

双 CHF 电机和驱动均留在躯干，整机取消滑环。PCB2 的 J11 驱动右侧偏航电机、J12 驱动左侧俯仰电机。头部 PCB1 由 PCB2 通过四芯柔性线束供电和通信，沿用 PCB2 J8 与 PCB1 J9 的前四个触点。

| PCB2 J8 | PCB1 J9 | 功能 |
| --- | --- | --- |
| 1 | 1 | `5V_MAIN` 到头部 `+5V` |
| 2 | 2 | GND |
| 3 | 3 | `NECK_RX`，PCB2 TX 到 PCB1 RX |
| 4 | 4 | `NECK_TX`，PCB1 TX 到 PCB2 RX |

J8/J9 的 5、6 留空。J10 保留躯干接口用途。两端插头按各自连接器的 1 脚方向装配。偏航和俯仰的最终限位须覆盖直连线束的弯曲余量、夹持点和组合姿态。

R56/R57 是 UART 串联装配位。先刷入双步进主控固件，确认 GPIO17/18 已切为 UART，再装 R56/R57。R58 是电机电源的断开装配位，首次验证 UART 和 HOME 时保持断开。

### 2026-12-12 双层布线进度

**PCB2 尚未通过 DRC，禁止按此版投板或上电。** 正式工程保留双层、原板框及全部连接器位置。同步 P1 后仍有 86 个器件，调整了 29 个器件的位置、角度或所在面。移除两段 5V_MAIN 并联支路，保留原供电主干。保存重开后回读到 697 段走线、65 个过孔、两面 GND 铺铜。

嘉立创原生严格 DRC 从 190 条未连接和 1 条网表错误降至 92 条未连接，涉及 34 个网络。5V_MAIN、5V_MOTOR、5V_MOTOR_SW、3V3_PCB2、双向 UART 和两路 HOME_RAW 已退出错误清单。HOME 信号至主控、两轴绕组输出及部分地回路仍有断点。记录数按原生检查条目计，同一断点可能涉及多个对象。

EasyEDA Agent 的独立制造检查也未通过，包含 GND 和 VBUS 线宽、丝印压焊盘、盘中孔及间距等告警。该检查与原生 DRC 的间距结果不一致，需按实际孔位和铜形逐项核对。电机支路载流、回流路径、连接器装配空间及板壳配准均待复核。布线完成后按最终 PCB 更新采购表。

<details>
<summary>重开后原生 DRC 未连接对象</summary>

| 网络 | 条目数 | 原生对象 |
| --- | ---: | --- |
| `GND` | 13 | U20_8, C76_2, R74_2, U16_33, C75_2, e94, C89_2, C66_2, R62_2, U12_2, U18_18, C82_2, J7_3 |
| `MOTOR_DVDT` | 2 | e32e6, C77_1 |
| `MOTOR_PWR_EN` | 2 | U16_29, e32e4 |
| `PCB2_NRST` | 4 | U16_3, C75_1, R55_2, J15_4 |
| `PCB2_SWCLK` | 2 | U16_24, J15_3 |
| `PCB2_SWDIO` | 2 | U16_23, J15_2 |
| `P_A1` | 2 | U18_1, J12_1 |
| `P_A2` | 2 | U18_3, J12_2 |
| `P_ADEC` | 2 | R75_1, U18_24 |
| `P_B1` | 2 | U18_6, J12_3 |
| `P_B2` | 2 | U18_4, J12_4 |
| `P_BDEC` | 2 | U18_23, R76_1 |
| `P_DIR` | 2 | U16_13, U18_9 |
| `P_ENABLE` | 2 | U16_17, Q22_1 |
| `P_FAULT` | 2 | R80_2, U16_27 |
| `P_HOME` | 3 | C89_1, R81_2, U16_21 |
| `P_NEN` | 2 | U18_7, R77_2 |
| `P_VCP` | 2 | U18_14, C85_2 |
| `P_VINT` | 5 | U18_17, C88_1, U18_12, R77_1, R80_1 |
| `P_WAKE` | 3 | U16_19, U18_22, R79_1 |
| `Y_A1` | 2 | U17_1, J11_1 |
| `Y_A2` | 2 | U17_3, J11_2 |
| `Y_B1` | 2 | U17_6, J11_3 |
| `Y_B2` | 2 | U17_4, J11_4 |
| `Y_BDEC` | 2 | U17_23, R66_1 |
| `Y_DIR` | 2 | U16_12, U17_9 |
| `Y_ENABLE` | 3 | Q21_1, R68_1, U16_16 |
| `Y_FAULT` | 3 | U16_26, U17_13, R70_2 |
| `Y_HOME` | 2 | U16_20, e98 |
| `Y_ISENA` | 2 | R63_1, U17_2 |
| `Y_NEN` | 2 | R67_2, Q21_3 |
| `Y_STEP` | 2 | U16_11, U17_8 |
| `Y_VINT` | 5 | U17_12, U17_17, C83_1, R70_1, R67_1 |
| `Y_WAKE` | 3 | U16_18, R69_1, U17_22 |

</details>

P1 的 R67/R77 采用 10 kΩ（C25804），从各自的 VINT 上拉 DRV8834 的 nENBL。按 VINT 最低 2.85 V、输入电流上限 33 µA 和电阻上限 10.1 kΩ 保守估算，高电平约 2.52 V，高于 2.0 V 门限。C83/C88 采用 4.7 µF、25 V、X7R（C98195），为 VINT 的 2.2 µF 最低旁路要求留出容差和直流偏压余量。两组器件均沿用现有封装，PCB2 同步时按位号核对。 [DRV8834 数据手册](https://www.ti.com/lit/ds/symlink/drv8834.pdf)

## 历史基线

基线提交 `ddd600b` 记录了当时五份工程文件及复制前后 SHA-256。交接 P1 和 PCB2 快照的哈希分别以 `84923bc5` 和 `442574ff` 开头。当时比对的 25 个带位号器件的共同脚号网络一致。

## 目标和保全

工作树工程为 `C:/code/car-bot-worktrees/kettu-pcb2-fe74cafb/eda-project/bot/bot.eprj3`。Board2 `909d4b487204b207` 关联 Schematic2 `ad64ec60ed384663` 的 P1 `85e8a62999c8fc01` 和 PCB2 `bb0bee253e95fed2`。副本沿用原来的文档 UUID。单凭项目名或文档 UUID 无法区分工作树与正式目录，须在宿主实际打开工作树路径后核对对应窗口。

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
| 10, 11, 12 | M0/M1 预留 GND/VINT 装配选项，首版全步均接低，CONFIG 接本地 VINT 选 STEP/DIR 模式 |
| 13 | nFAULT，各轴独立上拉，核对电机 VM 关闭时的 IO 反灌 |
| 14 | VCP 与同轴 VM 之间接 10 nF、≥16 V X7R |
| 15, 16 | `5V_MOTOR`，每片近端至少 10 µF 有效电容，并在支路留总储能 |
| 17, 18, 裸焊盘 | 17 为 VINT，至少 2.2 µF、≥6.3 V 至地。18 与裸焊盘接 GND |
| 19, 20, 21 | AVREF、BVREF 默认候选接本片 VREFO。VREFO 无旁路电容 |
| 22, 23, 24 | 22 为 nSLEEP。23/24 预留可改衰减电阻，初始可用 TI 步进示例值 51 kΩ 至地 |

驰海型号页列出 5 V、30 Ω/相与 18° 步距角，尚未证实两颗所用速比的线束针序和允许连续相电流。电调电流的关系为 `IFS = VREF / (5 × RSENSE)`。2 V 基准与 3.3 Ω 的候选组合约 0.12 A 满量程，每相独立且可换电阻，实际电流还受步进档和线圈电感/电阻影响。每轴四个输出装配位保持 DNP，直到量出线圈对、相序、电阻并确认额定相电流和热边界。按原厂时序，先启 VM，再退出睡眠，至少等待 1 ms 才允许 STEP。轴端定位以输出侧 HOME 为准。[驰海原厂规格](https://www.airsoftmotor.com/stepper-motor/dc-stepping-gear-motor/5v-stepper-motor-worm-gear-brushless-15by.html)

## 接续与检查

1. 打开精确工作树路径和 P1，启用 EasyEDA Agent 外部交互。用 `health` 和 `doc ready` 定位当前窗口，宿主路径确认后再执行预检。当前 CLI 的 `project open` 仅接受已识别 UUID，无本地 `.eprj3` 路径入口。
2. 用 `lib by-lcsc --lcsc C20618748,C400392` 在目标宿主解析实际 Device/库 UUID，读取对应符号与封装并逐脚检查。离线块库检索 stepper、load-switch、hall 均无匹配，可直接复用基线已有的电源及接口网络。用新鲜全脚网表、bbox、导线和 PCB 铜快照确定各批次源数据，避免占用旧位号。两份 JSON 预检已分别以 `easyeda apply <文件> --dry-run --json` 检查，各返回 `ok:true` 和三步。它们只包含读取动作，未产生可写入的布局队列。
3. P1 按逻辑供电与 MCU、两个独立驱动块、传感与端子分批增量接线，先检查每批 typed 队列再写，保存并重载回读。检查 ERC、实连、NC、线段碰撞及全部既有引脚。按每脚比较 PCB2 同步结果。如果 `import-changes` 未能完成落地，使用 P1 回读的唯一 ID 和焊盘网络执行 typed `pcb add-component`。
4. PCB2 中心线约 32 × 22 mm，现有两层、408 条线、35 个过孔、两块铺铜。J7 在下缘、J8 靠上缘、J10 靠右，J6 在右下。先在新鲜铜快照评估背面可用空间和插拔禁区。驱动紧靠各自电机端子，按 VM/VCP、采样与裸焊盘、接地及双桥输出顺序安排铜。逻辑和 Hall 远离桥输出与 Type-C CC 采样。保持固定板框、孔、连接器坐标及关键铜，先做布局两轮复核，再按优先网络闭合布线。当前缺足以承诺具体位置和布线闭合的封装及机械数据。
5. 最终要求显式保存返回 `saved:true`、重载后新鲜回读、ERC 和原生 PCB DRC、零未连接，并比较 PCB1、Schematic1、面板及其他用户文件的哈希或语义。交付保存后的工程、网表、BOM、DRC 结果和 STEP。本轮未进行现场设计写入和这些验收。
