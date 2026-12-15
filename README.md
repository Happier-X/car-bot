# car-bot · 车载桌面机器人

**[当前唯一交付目录](release/README.md)** · [嘉立创双板工程](release/CarBot.epro2)

当前为双 3205B 无刷方案。头板、底板的 Gerber、BOM 和贴装坐标统一从 `release/` 取用。日期目录与 EDA 工作区用于研发追溯。

[嘉立创研发工程](eda-project/bot/bot.eprj3)中，四层头板 R2 对应 `Board1_1 / PCB1_1 / Schematic1_1`，双无刷底板 R4 对应 `Direct3205B / PCB2_1 / Schematic2_1`。旧板可从 Git 历史查阅。

## 研发版整机

[桌面和屏挂模型](cad/README.md)采用双 3205B 直驱。头板、颈部线束与机壳按 [J8 / J9 星坤 2 mm 立贴顶插装配与验证](documents/2026-12-15-WVS/README.md) 和 [候选用料](eda-project/bot/J9-线束候选.csv) 试装，采购未定。首板交付包仍为旧接口，不能与立贴版机壳混装。

## 早期双步进样机硬件

下列旧版清单中的 J9 配件不能与研发版混用。

[整机 BOM](documents/2026-12-12-整机装配/整机BOM.xlsx) · [裸板文件与装配范围](documents/2026-12-12-整机装配/README.md) · [双 CHF 历史模型](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/bot/README.md) · [双板联调](firmware/pcb2-neck/README.md)

| 部件 | 型号或接口 | 说明 |
| --- | --- | --- |
| 头部 PCB1 | ESP32-S3-WROOM-1U-N16R8 | 50 × 36 mm，8 层，外接天线 |
| 显示 | PY206-W38-V2，2.06″ AMOLED | 410 × 502，QSPI，配套触摸屏和 FPC |
| 音频 | ES7210、ES8311、NS4150B | 板载双麦 C50275762，4 Ω 3 W 扬声器 C49247002，GH 2P 尾线转接 |
| 传感 | QMI8658A、BH1750FVI、SHT30、TTP223 | 姿态、光照、温湿度和触摸 |
| 躯干 PCB2 | MSPM0G3507、DRV8834 × 2 | 39 × 44 mm，双层，电机和 HOME 接口留在躯干 |
| 偏航与俯仰 | CHF-GW12T-15BY × 2 | 右侧 42∶1 偏航，左侧 118∶1 双拉索俯仰 |
| 供电与通信 | J7 输入 5 V，J8 至 J9 四芯直连 | 电源、地和 UART，GPIO17 发、GPIO18 收。磁吸背包暂缓 |

## 屏幕这块的关键结论

调试这块 AMOLED 踩了不少坑，结论都写在 `documents/` 里：

- 面板原生是 **410×502 竖向**，横屏 502×410 靠**软件转置**，不用 MADCTL 的硬件换轴位。
- 写入窗口必须 **`set_gap(22, 0)`**，否则右侧/底部会有一条 17～20 列的青绿未写入带。
- RGB565 需要**字节交换**（ESP32 小端，驱动原样发字节）。
- 那块屏的初始化命令表、时钟 10MHz、亮度 0x51=0x33 都在测试工程里。

## 早期面包板接线图

以下为开发板原型记录。双步进样机请按[双 CHF 版装配说明](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/bot/BOM-装配说明.md)接线。

**[整机实物接线图（HTML，自包含单文件）](documents/2026-11-14-实物接线图.html)** ·
[PDF 版](documents/2026-11-14-实物接线图.pdf) ·
[总览图 PNG](documents/2026-11-14-实物接线图-总览.png)

俯视面包板画法，5 页 A3：布局总览 → 屏幕 9 根 → 双麦+功放 → 六轴+光照 → 供电分区与舵机。
每根线两端标开发板上的白色丝印号，配孔位对照表和线色，照着插就行。

> 早期那版 `2026-11-14-整机面包板接线图.html` 是原理图风格，已被这版取代。

GitHub 上点 HTML 看到的是源码，**下载到本地用浏览器打开**才是排好版的图；PDF 可直接在线预览。

## 目录

```
AGENTS.md                    项目规则（每轮任务都会读）
LICENSE                      MIT
README.md                    本文件
documents/                   文档：规格书、接线图、屏幕调试记录、PCB 布局布线
  ├─ 2026-11-09-车载机器人-v1.1规格书.docx
  ├─ 2026-11-14-实物接线图.html / .pdf
  ├─ 2026-11-22-嘉立创工程-主控板v2/
  ├─ 2026-11-25-主控板布局/ ·  2026-11-25-主控板布线/
  └─ materials/                    屏幕供应商资料与评审记录
cad/                         桌面与屏挂整机（SolidCraft 原生工程 + STEP + README）
eda-project/                 嘉立创 EDA 工程（原理图 + PCB）
firmware/                    固件：firmware/xiaozhi-esp32（小智固件，主仓库跟踪源码）
  ├─ pcb2-neck/                    躯干双轴控制固件
  └─ xiaozhi-esp32-history.bundle   并入前的 28 个提交与上游历史（8 MB）
miniprogram/                 微信小程序
迁移记录-20261118.md          目录重组记录
```

3D 结构用 SolidCraft 建模。源文件、STEP 和校验方法见 [CAD 说明](cad/README.md)。

## 固件版本管理

固件源码和 `sdkconfig`、`dependencies.lock` 都由主仓库跟踪，改固件走主仓库的提交。

`firmware/xiaozhi-esp32/managed_components/`（748 MB 乐鑫依赖缓存）、`build/`、`*.bin`
不入库；换机器时首次编译会重新拉取。

并入前的 28 个提交和上游历史存在 `firmware/xiaozhi-esp32-history.bundle`，
需要查旧提交时：`git clone firmware/xiaozhi-esp32-history.bundle /tmp/xz`。
那个仓库的 remote 指向上游 `78/xiaozhi-esp32`，只能拉不能推。

## 状态

- [x] 屏幕点亮、几何校正、横屏转置
- [ ] 屏幕参数并入小智正式固件
- [ ] IMU / 触摸 / 麦克风 / 功放接入
- [ ] 表情层、云台随动
- [x] 双板裸板文件、模型与样机 BOM
- [ ] 板厂 CAM 确认、打板、试装和上电联调

## 说明

硬件选型、接线和调试过程都是边做边记的，`documents/` 里保留了完整的排查证据（含失败方案），方便回看为什么某个参数是现在这个值。
