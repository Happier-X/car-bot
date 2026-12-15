# CarBot 首板交付

只需导入 [CarBot.epro2](CarBot.epro2)，里面包含两块板及对应原理图。生产文件按板分开，每块板只用同一行的三份文件。后续更新沿用这些文件名，历史版本在 Git 中查看。

| 板卡 | 裸板 | 首装物料 | 首装坐标 |
|---|---|---|---|
| 01 头板 · 四层 R2 | [Gerber](01-Head/Head-Gerber.zip) | [BOM · 97 位](01-Head/Head-BOM.csv) | [SMT](01-Head/Head-SMT.csv) |
| 02 底板 · 双层 R4 | [Gerber](02-Base/Base-Gerber.zip) | [BOM · 53 位](02-Base/Base-BOM.csv) | [SMT](02-Base/Base-SMT.csv) |

- 头板不装 C57、C58、C59、R35、TP1、U16、R55、R56。按[头板装配说明](../documents/2026-12-13-Head4L-R2/README.md)先扣排线，再固定屏幕。
- 底板 J8、J10、J13、J14、J16、J17 留作线束直焊，J15 使用探针，均不装排针。BOM 和坐标已排除这些位置。
- 本包按 `50a7bf3` 的 [SilkPH 桌面](https://github.com/Happier-X/car-bot/blob/50a7bf35f0f0b3e5c26e513749e23a47f0991cf7/cad/peek/direct3205/SilkPHDesk.sc) 或 [SilkPH 屏挂](https://github.com/Happier-X/car-bot/blob/50a7bf35f0f0b3e5c26e513749e23a47f0991cf7/cad/peek/direct3205/SilkPHHang.sc) 试装。
- 另有[研发版结构说明](../cad/README.md)、[CarBot 桌面](../cad/CarBot-Desk.sc)和[CarBot 屏挂](../cad/CarBot-Hang.sc)。两款均配 J8/J9 立贴顶插研发双板，不能与本包混装。
- 打样前仍需板厂复核头板阻焊开窗与钻孔间距、底板 U15 方向及钢网。当前没有实物验证结论。

## 底板贴装

U15 保持 [TPS259530DSGR / C2155775](https://www.lcsc.com/product-image/C2155775.html)，采用标准库 WSON-8_L2.0-W2.0-P0.50-TL-EP。保留现有原理图符号与空脚，按脚号映射新焊盘。PCB 旋转角从 0° 调为 90°，中心 (14.732, 9.271) mm，1 脚仍位于 (13.982, 8.321) mm。外围焊盘长度由约 0.500 改为 0.521 mm。按板厂贴装预览复核 1 脚与散热焊盘。

### U15 标准化复验

在独立工程重铺底板铜区并保存。使用嘉立创专业版 4.1.128 严格校验交付包内的记录，再离线导入本地 EPRJ3，重新打开并核实文档 UUID。原生严格 DRC 结果如下。

| 检查 | 错误 | 警告 |
|---|---:|---:|
| 工程格式与引用 | 0 | 0 |
| 头板原理图 | 0 | 0 |
| 底板原理图 | 0 | 0 |
| 头板 PCB | 0 | 0 |
| 底板 PCB | 0 | 0 |

双板 611 条有效焊盘网络映射与上版一致。重导出底板飞针数据并与旧 R4 比对，232 个焊盘网络一致，U15 九个焊盘中心位移均小于 0.00031 mm，其余焊盘记录一致。检查覆盖设计数据，板厂 DFM、贴装方向确认与实物试装仍待完成。

交付包 SHA256 为 `9141a50401ba3250a6afa68f9cd29e49975d2e9ccb2494b07d16408c1343adad`。

校验文件见 [SHA256SUMS.txt](SHA256SUMS.txt)。在仓库根目录运行 `python tools/verify_carbot_release.py` 可检查文件摘要、板数、首装位号、封装与飞针坐标。
