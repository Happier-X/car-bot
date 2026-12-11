# Car Robot (车载机器人 v1)

挂在车机悬浮屏上沿、只露出 50mm 头的两轴桌面机器人。

- **主控**：ESP32-S3-N16R8（16MB Flash / 8MB Octal PSRAM）
- **屏**：2.06" AMOLED PY206-W38-V2，CO5300，QSPI，面板原生 410×502，装成横屏 502×410
- **触摸**：CST9217（I²C）
- **麦克风**：INMP441 单声道（I²S0）
- **功放**：MAX98357A（I²S1，SD 脚 GPIO2）

音频部分与官方的 `bread-compact-wifi` 是同一套接线思路，屏和触摸参考
`waveshare/esp32-s3-touch-amoled-2.16`。

## 引脚

| 功能 | 信号 | GPIO |
|---|---|---|
| 麦克风 | WS / SCK / DIN | 4 / 5 / 6 |
| 功放 | BCLK / LRCK / DOUT | 7 / 15 / 16 |
| 功放使能 | SD/MODE | 2 |
| 屏 QSPI | CS / PCLK / D0 / D1 / D2 / D3 / RST | 40 / 12 / 11 / 10 / 9 / 8 / 41 |
| 触摸 I²C（与传感器共用 I2C1） | SDA / SCL / RST / INT | 38 / 39 / 47 / 21 |
| BOOT 键 | — | 0 |

> ⚠ **和面包板版的差异**：面包板版是 DOUT=7 / BCLK=15 / LRCK=16，我们是
> BCLK=7 / LRCK=15 / DOUT=16。接线请照本表，不要照抄面包板教程。

## 施工注意

- **GPIO 26–37 不要动**：Octal PSRAM 占用。
- **19/20 是 USB**，0/3/45/46 是 strapping。
- 板子用 `partitions/v2/16m.csv`，带 8MB assets 分区（字体和表情图很占地方）。

## 编译

```powershell
. "C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1"
Remove-Item Env:\MSYSTEM -ErrorAction SilentlyContinue   # 关键，否则 idf.py 直接退出
cd xiaozhi-esp32
python scripts/build.py car-robot --name car-robot --language zh-CN
```

也可以手动：

```
idf.py set-target esp32s3
idf.py menuconfig      # Xiaozhi Assistant → Board Type → Car Robot
idf.py build
```

## 双步进版

双 CHF-GW12T-15BY 硬件使用独立的构建配置。主控通过 GPIO17/18 上的 UART
控制 PCB2，双板联调和 PCB2 构建见 [PCB2 头部控制固件](../../../../pcb2-neck/README.md)。

```powershell
python scripts/build.py car-robot --config config.stepper.json --name car-robot-chf-stepper --language zh-CN
```

## 显示诊断

正式构建默认关闭 `CONFIG_CAR_ROBOT_DISPLAY_DIAGNOSTICS`。面板按原上电序列初始化，
LVGL 使用原生 410×502 窗口和 X 偏移 22，逻辑画布为横屏 502×410，RGB565 高字节先发。
开机恢复和手动调光经 CO5300 的 `0x51` 命令生效。接入 BH1750 后，自动调光也走
同一亮度接口，手动修改后暂停自动调光 60 秒。

需要复现黑屏隔离实验时，在同一 ESP-IDF 环境中显式构建诊断镜像：

```powershell
python scripts/build.py car-robot --config config.display-diag.json --name car-robot-display-diag --language zh-CN
```

诊断版每秒记录 flush 状态，亮度写入前后读回 PM/MADCTL，并在启动诊断任务约 12 秒后
重发一次 `0x11 → 0x29 → 0x51`。BH1750 继续采样并更新照度查询，自动调光写入暂停，
手动调光仍可用。重新运行上面的正式构建命令即可恢复正式配置。

## 正式镜像上板验收

1. 记录镜像 SHA256。同一镜像分别做断电冷启和复位，确认正常出画面，并检查串口有无
   `[Disp] flush=`、`diag-reinit`、异常复位和回溯。
2. 检查横屏左右和上下方向、RGB 色序及四边裁切或绿边。可用同一正式镜像中已有的界面
   元素检查方向和边缘，方向色条另用同一面板的基准测试图对照，记录测试图来源。
3. 触发状态栏、表情和聊天文字的局部更新，确认无错位、残影或停刷。
4. 通过 `self.screen.set_brightness` 手动设定两个亮度并验证变化。接 BH1750 后遮光和
   补光，检查 `self.sensor.get_light`、自动调光及手动修改后 60 秒内的优先权。
5. 联网后连续交互超过 190 秒，覆盖待机、唤醒、对话及回待机。同步记录屏幕和串口，
   确认期间无黑屏、异常复位或停刷。

## 头部两轴控制

下文是现行 PWM 舵机板的接口。CHF 偏航台架通过[本机 HTTP 适配器与躯干 Pico](../../../../chf-yaw-bench/README.md)控制步进驱动。头部仅在明确提供 pitch_only 时跳过偏航与律动目标，其他舵机请求沿用原有语义。

偏航（pan）与俯仰（pitch）都是“只设目标角度”，由板级同一个 20ms `esp_timer`
按 2°/tick 逼近，HTTP/语音只写目标、不直接写 PWM。限速是为了避免连续大角度动作
拉低 5V 触发 BOD。

| 轴 | GPIO | 限幅 | 脉宽 |
|---|---|---|---|
| 偏航 | 17 | ±60° | 1400–1600µs |
| 俯仰 | 18 | ±22°（机械硬限位 ±24.8°） | 1400–1600µs |

俯仰的 µs/度 由 `config.h` 的 `HEAD_PITCH_US_PER_DEG_MILLI` 换算，默认与偏航同比例
（1667 即 1.667µs/度），**尚未在实物上标定**。标定：调 `pitch=22`，从到位日志读
`pitch_us`，量出真实角度 θ 后写回 `(pitch_us-1500)/θ×1000`。

局域网接口：

```
POST /api/look  {"pan":30}            # 只动偏航，俯仰保持原位（与旧固件一致）
POST /api/look  {"pan":30,"pitch":-10} # 两轴一起
POST /api/look  {"pitch":15}          # 只抬头，偏航不动
GET  /api/status                      # pan/pitch 是目标值，pan_now/pitch_now 是逼近中的实时角度
```

MCP 工具 `self.head.look(pan, pitch)`：两个参数各自可选，没给的轴不动；
用户说抬头/低头/点头时语音链路应调它。

## 节日特效手动测试

默认只在公历元旦（1/1）、国庆（10/1）、圣诞（12/25）当天、系统时间已同步且设备进入待机时触发。
离线或时间未同步时不会触发，也不会用开机时长或编译日期凑日期。

手动测试开关在 `config.h`：

```c
#define CAR_ROBOT_HOLIDAY_TEST_DAY 0   // 0=关闭；101=元旦；1001=国庆；1225=圣诞
```

用法：

1. 把宏改成 `101`、`1001` 或 `1225`，重新编译烧录。
2. 冷启动后等 Wi-Fi 联网、时间同步，设备进入待机。
3. 屏幕顶部状态栏下方出现一行祝福，眼睛/嘴和两侧粒子变主题色，并播放一次 Happy 表情。
4. 串口不应出现 Brownout、ESP_ERROR 或 Backtrace；粒子对象固定 24 个，不随触发次数增长。
5. 测完把宏改回 `0`，再构建正式固件。

该宏只替换“今天算不算节日”的判定，图案、时序、进入/退出路径与真实节日完全相同。
## BH1750 自动亮度

BH1750 环境光自动亮度的接线、映射、防抖和验收见 [BH1750_AUTO_BRIGHTNESS.md](BH1750_AUTO_BRIGHTNESS.md)。

## 本地闹钟

本地闹钟的存储、到点判定、冲突处理和实测步骤见 [ALARM.md](ALARM.md)。

## 目前的状态（M1）

- [x] 音频：INMP441 + MAX98357A，16k 进 / 24k 出
- [x] 屏：CO5300 QSPI，原生 410×502 寻址 + gap 22，横屏 502×410 由 flush 里软件转置
- [x] 触摸点击位置实测通过（2026-11-17）：CST9217实读型号0x9217、410×502，38/39共用总线、100kHz；用户确认青色点跟手，中心/四角与松手日志通过。当前02诊断版采样上限10分钟。
- [ ] 表情层换成我们自己的白脸（M2）
- [ ] 舵机 / IMU / 驾驶反馈（M3）
- [ ] 低压保护与对话共存（M4）

## 上板时第一批要调的东西

1. **屏幕镜像或偏移**：改 `config.h` 里的 `DISPLAY_ORIENT`、`DISPLAY_MIRROR_LOGICAL_X`（方向），`DISPLAY_GAP_X/Y`（那条青绿未写入带）。
2. **刷新率上不去**：`DISPLAY_PCLK_HZ` 现在是屏上实测的 10MHz；往上提要先单独验证。
3. **触摸验证**：见下方接线与验收步骤；初始化失败、连续5次总线错误或启动采样满10分钟后停止验证，保留表情。报告被拒绝时记录原始帧，不用旧坐标，继续等待有效点。
4. **没声音**：量 GPIO2 是否为高电平（功放 SD 脚）。

## 触摸接线与点击位置验证

先拔掉唯一的 Type-C 电源。转接板只接现有 **3V3 / GND**，不要接5V。
保留全部已验证的显示接线，只补以下4根信号线；认丝印，不沿用旧图孔号：

| 转接板触摸丝印 | 接到 | 含义 |
|---|---|---|
| SDA | 传感器已有的 GPIO38 数据节点 | 数据线，与温湿度/六轴并接 |
| SCL | 传感器已有的 GPIO39 时钟节点 | 时钟线，与温湿度/六轴并接 |
| RST（靠 INT/SDA/SCL） | GPIO47 | 触摸复位，低有效 |
| INT | GPIO21 | 触摸事件信号；当前以40ms轮询读取 |

靠 CS 的另一个 RST 仍接 GPIO41（显示复位），TE 继续不接。
GPIO14 是否引出尚缺本开发板排针资料，不能断言不支持；本接法不依赖它。
商家 PY206-W38-V2 规格书明确触摸 IC 为 CST9217；现有驱动默认7位地址0x5A，
与现有温湿度0x44、QMI8658的0x6B不冲突。地址、上拉和模块实际协议仍待实测。
IDF 总线传输有内部互斥；触摸采样独立任务，不在 LVGL 回调里做 I2C。

`CAR_ROBOT_ENABLE_TOUCH=1` 开启坐标验证。此阶段不注册 LVGL 输入设备，
不会触发已有点击对话/长按配网回调。有效点显示青色标记和底部 `Touch: x, y`，
松手保留最后位置；报告被拒绝时不使用缓存坐标，记录原始帧并等待下一次有效点。
读取报告后向D000写AB应答，补充现用waveshare驱动缺少的协议步骤，保留原帧校验。
连续5次总线错误或采样满10分钟后移除标记并停止验证；此版本仅用于点击位置验证。
初始化/任务创建失败会释放触摸资源，不用 ESP_ERROR_CHECK 中止整机。

使用现有 CST9217 驱动的原始坐标（不启用驱动 swap/mirror），再通过显示转置的
逆映射换算。当前 ORIENT=0、MIRROR=0 时为 `x=raw_y, y=409-raw_x`；
原始坐标超出410x502时只报告错误，不裁剪/缩放；显示GRAM偏移22不加到触摸坐标。
这仍依赖触摸实际坐标范围/轴向与面板原生方向一致，须实物验证。

经单独授权烧录/上电后，先分别点击中心、左上/右上/左下/右下的内缩位置
（圆角处不要取最外缘），核对标记是否在手指下，及横屏坐标是否分别接近
(251,205)、(50,50)、(451,50)、(50,359)、(451,359)。
日志应同时包含 `touch raw=... landscape=...` 和松手事件。
若返回 ESP_ERR_INVALID_RESPONSE，现驱动的帧标记检查失败，不绕过0xAB校验；
需取得原始帧与商家协议后进一步核对。扫描到0x5A本身不证明协议正确。

2026-11-17已获授权烧录与串口实测：02版在0x20000写入并通过Hash verified，
用户完成中心/四角按压且确认青点跟手；日志中的有效点均在范围内、横屏逆映射一致，有松手记录。
SHT温湿度CRC与QMI六轴同总线连续采样正常，无线关闭。
验收范围仅点击位置与总线共存，不含长期稳定性、多点、滑动手势或菜单功能。
独立产物和证据在C:/esp/touch-check-20261117-02。
协议参考：https://lewisxhe.github.io/SensorLib/TouchDrvCST92xx_8cpp_source.html 。
