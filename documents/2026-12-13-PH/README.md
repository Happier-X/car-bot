> 历史记录。当前打样文件见[唯一交付目录](../../release/README.md)。复现此处脚本与旧文件请使用 Git 提交 `959b013`。

# PH 头板修订与减层评估

本版修复了 [此前现场版的断连](../2026-12-13-Fit/PCB1-PH-BLOCKED-drc.json)，替代其禁止投板的断连结论。GH 归档资料只供对照。PH 与 GH 的 J3 封装、尾线、位置不同，不混用制造文件。当前为送审候选，未下单。

## 文件配套

- PCB1 选 [PH Gerber](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-13-PH/PCB1-PH.zip)、[97 位首装 BOM](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-13-PH/PH-BOM.csv)、[97 位贴装坐标](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-13-PH/PH-SMT.csv)。[105 位原始导出](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-13-PH/PCB1-PH.csv)仅用于核对。J3 为 S2B-PH-SM4-TB(LF)(SN)，2 mm，1 接 SPKP，2 接 SPKN。先核实喇叭尾线极性和插合方向。
- 头板原空位 C57、C58、C59、R35、TP1 继续不装。四芯线束无 CC 回传，头板 MCP3422 U16 及 R55、R56 不装，保留焊盘。EDA 全量导出仍包含这三项。R5、R6 监测 +5V。**底板 U16 为主控，R56 为串口跳线，均需装配。**
- 底板沿用 [R4 双层版](../2026-12-12-双3205B-R4/README.md)，只取该包的底板资料。J8 前四脚直连 J9，依次为 5V、GND、底板发、底板收。
- [桌面 SC](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/FitPHDesk.sc) · [STEP](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/FitPHDesk.step) · [屏挂 SC](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/FitPHHang.sc) · [STEP](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/FitPHHang.step)。J3 按 PH 中心更新，预留 7.9 × 8.6 × 5.5 mm。偏航 0° 时两款各检查俯仰 −18° 至 +18° 七个位置，未见实体重叠。只建了五个关键元件占位，未含实物排线、插头和线束。

## 走线检查

修补 AOUTN、AOUTP、DSDIN、INN、INP、P5V、PA_EN、PBYP、SPKN、WS。重铺铜后第一次检查仍有 11 项，保存并重开后[原生检查 0 项](PCB1-drc.json)。独立按重读的焊盘、走线和过孔几何检查，十个网络各形成一个连通组。过孔从 331 增至 340，新增 PBYP、AOUTN 孔分别落在 U10、R29 焊盘内。送审须确认树脂塞孔、电镀盖帽、最小钻径及钢网。

audit.py 以 Python 和 Shapely 复核 ZIP 完整性、105 个元件位置、面别和角度、387 条飞针记录与归档头板引脚分组，重建首装表。飞针表同源，不能替代 CAM 对实际铜层的网络提取。仍需核实功放支路压降、回流、底噪和温升。

## 为什么保留八层

[历史布线报告](../2026-11-25-主控板布线/布线报告.md)记载，旧四层版只连通 61/82 网，六层阶段还有 19 网未完成。现版 50 × 36 mm，105 个器件，八层均有走线，内层还有地、电源分区。旧版接口不同，历史结果不能证明八层是最低要求。

| 层 | L1 | L2 | L3 | L4 | L5 | L6 | L7 | L8 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 线段数 | 827 | 75 | 192 | 75 | 191 | 72 | 167 | 441 |
| 线长 mm | 614 | 176 | 453 | 177 | 307 | 144 | 346 | 486 |

按 tracks.json 固定外层和所有线形，把每个内层整体分配到任一目标层并要求用满目标层。穷举后四层至少 155 对异网中心线相交，六层至少 39 对。统计单位是线段对，未考虑线宽、焊盘、过孔、铺铜和规则，不代表重新布线后的错误数量。

若以降本为主，下一版先尝试四层重新布局。固定屏幕 J2、线束 J9 和麦克风声孔，撤掉未接入的 CC 测量支路，把功放、去耦和 J3 放在同一区域，缩短喇叭输出。优先保留连续地平面，先验证 ESP32 与音频、屏幕接口能否引出，再决定是否升至六层。报价需按同一数量、成品厚度和工艺比较，首板不在当前八层文件上直接删层。
