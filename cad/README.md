# CarBot 单轴全面屏试装

[桌面 SC](CarBot-Desk.sc) · [STEP](CarBot-Desk.step)　[屏挂 SC](CarBot-Hang.sc) · [STEP](CarBot-Hang.step)

正视头部为原装玻璃，保留原黑边。固定颈跟随底座 3205B 绕 Z 转动，前方为 −Y。**研发候选，禁止直接投产。** PCB1 按独立[小头板工程](../documents/2026-12-15-Yaw/Head40-WIP/Head40-WIP.eprj3) 的 40 × 31.8 R9.5 板框和 94 个首装件建模。原 bot.eprj3 中带凸舌的旧头板无法装入。历史双轴 WVS 见 Git 84425c4，旧 release 不混用。

[尺寸、装配边界和验证](../documents/2026-12-15-Yaw/README.md) · [线束](../eda-project/bot/J9-线束候选.csv)

在根目录运行 `python tools/verify_carbot_cad.py` 核对五文件，`--full` 核对配套研发记录。装有 SolidCraft CLI 时运行 `python documents/2026-12-15-Yaw/check.py` 复核两款中位 SC 的运动及分步拆装。更新源工程时同步导出中位 STEP 和清单。
