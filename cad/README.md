# CarBot 双 3205B 整机

两款模型均为 `f1586c7` 的 SilkPH 立贴顶插版，仅更名。用 SolidCraft 编辑 SC，中位装配交换用 STEP。更新结构时同步导出对应 STEP，预览、备份和中间文件放在本目录外。

| 形态 | 源工程 | 中位导出 | 原名 |
|---|---|---|---|
| 桌面 | [CarBot-Desk.sc](CarBot-Desk.sc) | [CarBot-Desk.step](CarBot-Desk.step) | SilkPHDesk |
| 屏挂 | [CarBot-Hang.sc](CarBot-Hang.sc) | [CarBot-Hang.step](CarBot-Hang.step) | SilkPHHang |

## 配套与试装

使用[研发双板](../eda-project/bot/)的 PCB1_1 头板和 PCB2_1 底板。J9、J8 均为星坤 X2011WVS-04A-9TSN 立贴顶插。[首板交付包](../release/README.md)仍用旧接口，不能混装。**暂缓投板、批量采购和满载上电。**

- 按[装配与验证记录](../documents/2026-12-15-WVS/README.md)和[线束候选表](../eda-project/bot/J9-线束候选.csv)核对脚序。断电离壳，先穿四芯散线再压端装壳。颈道 5 × 3 mm，从 −X 到 +X 排 4、3、2、1。偏航留活动环，俯仰另留至少 9 mm 滑移量。插合高度为估计值，线材未建成实体。
- 整机单位为 mm，向前为 −Y。头板内表面 Y = −24.9，底板顶面 Z = 6.6。俯仰绕经过 (0, −1, 85) 的 X 轴。原记录覆盖每款 21 个离散姿态，偏航 0°、±60°，俯仰 −18° 至 +18° 每 6° 一档。后盖支脚处估算净空仅 0.058 mm，须实测公差、线束连续收放和屏挂承重。
- 头部平衡需按装好器件的实物复测。称重并测绕轴偏心，检查静止保持电流、温升和断电下垂。[Trim 估算](https://github.com/Happier-X/car-bot/blob/959b0137c52f13cca9733c8609c34d943ebe9828/cad/peek/direct3205/Trim.md)仅供参考，标定见[直驱固件说明](../firmware/pcb2-neck/direct3205/README.md)。

### 俯仰补偿

先完成电机与传感器标定。在实际安装姿态下测量多个机械角 θ 的静止保持指令 q，按 `q = hold_cos × cosθ + hold_sin × sinθ` 拟合，单位为 PWM 计数。[控制程序](../firmware/pcb2-neck/direct3205/main.c)默认两项为零。偏航必须保持为零，俯仰两项的绝对值之和不得超过 `amplitude`。勿沿用旧模型的偏心估算代替实测标定。

## 校验和追溯

在仓库根目录运行 `python tools/verify_carbot_cad.py`，核对目录及[研发版 SHA-256 清单](../documents/2026-12-15-WVS/SHA256.txt)。文本按 Git 的 LF 换行计算，SC 按二进制计算。几何复核须从中位 SC 开始，按装配记录运行运动、插拔和线束检查。

旧模型从 [清理前的 CAD 目录](https://github.com/Happier-X/car-bot/tree/f1586c726e442ebe8b460c78019882ff45155b21/cad) 追溯。双 CHF 的 [BOM、装配顺序与尺寸](../documents/2026-12-12-整机装配/README.md) 只适用于旧双步进样机。旧报告的模型、脚本和摘要须从同一提交取用。
