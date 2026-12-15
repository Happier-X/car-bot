> 历史记录。当前打样文件见[唯一交付目录](../../release/README.md)。复现此处脚本与旧文件请使用 Git 提交 `959b013`。

# 车载机器人首板评审 · GH 头板与 R4 底板

**暂缓投板。** 现场 PCB1 已改用 PH 扬声器座，原生检查 [28 条断连](PCB1-PH-BLOCKED-drc.json)，涉及 AOUTN、AOUTP、DSDIN、INN、INP、P5V、PA_EN、PBYP、SPKN、WS。保留现场修改，勿从该标签页导出生产文件。下表只推荐归档 GH 头板与 R4 底板组合，切勿使用归档整机包中的旧底板。

| 板 | 送审文件 | 首装 | 检查依据 |
|---|---|---|---|
| PCB1，8 层 | [GH Gerber](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-12-整机装配/PCB1-fab.zip) | [100 位 BOM](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-13-Fit/GH-BOM.csv) · [坐标](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-13-Fit/GH-SMT.csv) | [归档原生检查 0 项](../2026-12-12-整机装配/PCB1-check.json)，未对归档工程重跑 |
| PCB2_1，2 层 | [R4 Gerber](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-12-双3205B-R4/R4-Gerber.zip) | [BOM 含空位](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-12-双3205B-R4/底板BOM.csv) · [53 位坐标](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/documents/2026-12-12-双3205B-R4/R4-SMT.csv) | [本轮原生检查 0 项](R4-drc.json) |

归档头板与现场头板的 379 个不同位号及引脚组合具有相同的网络定义，走线及封装不同。运行 verify.py 可重建 GH 首装表，并检查两份 ZIP 的 CRC、元件坐标、面别、角度和飞针网络分组。头板 105 位、387 焊盘、110 组，底板 60 位、232 焊盘、66 组。重复通孔记录按对应焊盘合并。飞针表同源核对不能证明蚀刻铜皮连续。

- J3 使用 SM02B-GHS-TB 和 GHR-02V-S，1 接 SPKP，2 接 SPKN。头板 C57、C58、C59、R35、TP1 不装。
- 底板 J8 前四脚顺序直连 J9 的 1 至 4 脚，依次为 5V、GND、底板发送、底板接收。底板 R56、R57 装 0 Ω。头板 GPIO17 发、GPIO18 收。插头从焊接面和插合面看方向相反，按脚号验通。
- [R4 引脚与上电顺序](../2026-12-12-双3205B-R4/README.md)仍适用。其中旧 Spin 模型已被下方试装件替代。旧标定镜像不会带动电机，不含新重力补偿。

## 装配候选

[桌面 SC](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/FitGHDesk.sc) · [STEP](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/FitGHDesk.step) · [屏挂 SC](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/FitGHHang.sc) · [STEP](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/FitGHHang.step)

相对 Trim 版，屏幕与 PCB1 整体前移 6.5 mm，后盖和扬声器后移 6.2 mm。前后总深增加 12.7 mm。屏板面距仍为 2.9 mm。裸板至电机 7.6 mm。Body1 至 Body5 分别为 U1、J9、J3、L1、C13 的保守占位，高度分别按 4.5、5.9、5.5、3.2、2.8 mm 建模。J3 沿用较大包络并按 GH 坐标定位。顶壳开两个直径 1.8 mm 麦克风预留孔，尚缺导音套。

两款在偏航零位的俯仰 −18° 至 +18° 每 6° 采样均无实体重叠。[沿用 Trim 三组重量假设](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/Trim.md)，占位质量计入主板，不重复累加。估算偏心 0.50、0.59、1.13 mm，对应最大重力矩约 0.17、0.41、1.09 mN·m。偏重情景超过 1 mm 目标。装好器件的 PCB1 重量尤其敏感，若在中间假设基础上增加 3 g，额外力矩约 0.73 mN·m。

## 下单前仍需关闭的风险

1. 取得板厂对 GH 头板八层叠层、成品厚度、0.15011 mm 最小钻孔及树脂塞孔电镀盖帽的确认。R4 单独复核 1.6 mm 双层工艺、阻焊、铜皮及裸焊盘钢网。[头板历史制造记录](../2026-12-12-整机装配/README.md)中的旧底板工艺不可套用。
2. 用实际屏幕尾排长度、接点面、连接器高度和折弯尺寸校验 J2。补全 J9 插头及出线、天线同轴、其余元件、公差和偏航联动，检查扬声器朝向与声孔。裸板间距不等于插头净空。
3. 称量装配后的头板与屏幕，核对电机绕组和定位方向，限流分级验证 5V 压降、角度、堵转保护、噪音和保持温升。未实测前不提高驱动限幅。
