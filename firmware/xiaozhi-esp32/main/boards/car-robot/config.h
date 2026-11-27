#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

// ============================================================
//  车载机器人 v1 —— ESP32-S3-N16R8 + 2.06" AMOLED
//  音频：INMP441 单声道麦克风 + MAX98357A 功放（两条独立 I2S）
//  屏：  CO5300 QSPI，面板原生 410x502 竖屏，装到头上是横的
// ============================================================

// ---------------- 音频 ----------------
#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000

// 麦克风与功放各占一条 I2S（面包板接法）
#define AUDIO_I2S_METHOD_SIMPLEX

#define AUDIO_I2S_MIC_GPIO_WS   GPIO_NUM_4
#define AUDIO_I2S_MIC_GPIO_SCK  GPIO_NUM_5
#define AUDIO_I2S_MIC_GPIO_DIN  GPIO_NUM_6

// 功放三根线沿用我们规格书 §5 的定义（别照抄面包板版的脚位，
// 那套 DOUT=7/BCLK=15/LRCK=16 和我们的接线图不一致）
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_7
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_15
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_16

// MAX98357A 的 SD/MODE 脚：低电平关断。也是低压保护 SHED 档的执行手段
#define AUDIO_CODEC_PA_PIN      GPIO_NUM_2

// 车板固定输出音量：驱动会把 70 平方成约 49% 振幅；实测 80 在响度与破音间较平衡。
#define CAR_ROBOT_OUTPUT_VOLUME 80

// ---------------- 显示：CO5300 QSPI ----------------
#define EXAMPLE_PIN_NUM_LCD_CS    GPIO_NUM_40
#define EXAMPLE_PIN_NUM_LCD_PCLK  GPIO_NUM_12
#define EXAMPLE_PIN_NUM_LCD_DATA0 GPIO_NUM_11
#define EXAMPLE_PIN_NUM_LCD_DATA1 GPIO_NUM_10
#define EXAMPLE_PIN_NUM_LCD_DATA2 GPIO_NUM_9
#define EXAMPLE_PIN_NUM_LCD_DATA3 GPIO_NUM_8
#define EXAMPLE_PIN_NUM_LCD_RST   GPIO_NUM_41

// 面板原生窗口 410（列）x 502（行）。下面几个数都是实物验证过的，别自行优化：
//  · 不加 gap 时底部有 17–20 列青绿未写入带，gap_x = 22 正好消除；
//  · MADCTL 的换轴位（swap_xy / MV）在这块屏上没验证过，所以一律不碰硬件换轴，
//    横屏靠 flush 里软件转置得到（见 car_robot_board.cc）；
//  · 驱动把 RGB565 的字节原样发出去，ESP32 是小端，所以 flush 里要交换高低字节。
#define DISPLAY_NATIVE_WIDTH  410
#define DISPLAY_NATIVE_HEIGHT 502
#define DISPLAY_GAP_X 22
#define DISPLAY_GAP_Y 0

// 逻辑画布 = LVGL 看到的尺寸（横屏 502x410）
#define DISPLAY_WIDTH  502
#define DISPLAY_HEIGHT 410

// 逻辑画布 ↔ 原生窗口的方向：按当前面包板摆放，将原画面旋转180度。
#define DISPLAY_ORIENT 0
#define DISPLAY_MIRROR_LOGICAL_X 0

// 硬件换轴关掉：转置在软件里做
#define DISPLAY_SWAP_XY false
#define DISPLAY_MIRROR_X false
#define DISPLAY_MIRROR_Y false
#define DISPLAY_OFFSET_X 0
#define DISPLAY_OFFSET_Y 0

// QSPI 时钟：10MHz 是屏幕上实测跑通的值。想更流畅可以往上提，但那是另一件事，
// 要先在这块板上单独验证，别顺手改。
#define DISPLAY_PCLK_HZ (10 * 1000 * 1000)

// 软件转置时一块一块做，每块的行数。和 lcd_display.cc 里 LVGL 画布缓冲的
// width*20 对齐；转置用的目的缓冲也按这个高度分配。
#define DISPLAY_FLUSH_ROWS 20


// 临时调试：置 1 时忽略 LVGL 内容、整块涂红，用来分清屏没收到数据还是画出来就是黑的
#define DEBUG_FORCE_RED 0
// AMOLED 没有背光脚，亮度走 CO5300 的 0x51 命令
#define DISPLAY_BACKLIGHT_PIN GPIO_NUM_NC
#define DISPLAY_BACKLIGHT_OUTPUT_INVERT false

// ---------------- 触摸：商家规格 CST9217，先做坐标验证 ----------------
// 共用传感器 I2C1 (38/39)，100kHz；转接板只接 3V3，RST 与显示 RST41 分开。
// 无触摸或驱动返回失败时停止触摸验证，不中止表情；实物协议/方向仍待验证。
#define CAR_ROBOT_ENABLE_TOUCH 1
#define PIN_NUM_TOUCH_RST GPIO_NUM_47
#define PIN_NUM_TOUCH_INT GPIO_NUM_21
#define SENSOR_I2C_SDA    GPIO_NUM_38
#define SENSOR_I2C_SCL    GPIO_NUM_39
#define TOUCH_I2C_HZ      100000

// ---------------- 按键 ----------------
// 只有开发板自带的 BOOT 键。音量按你的要求不做实体键，走语音/屏幕
#define BOOT_BUTTON_GPIO GPIO_NUM_0

// ---------------- 无线 ----------------
#define CAR_ROBOT_ENABLE_WIFI 1

// 诊断开关：默认关闭。只在屏幕黑屏定位时临时打开。
// A：保留 WiFi=1 代码/内存，但不启动网络。
#define CAR_ROBOT_DIAG_SKIP_NETWORK 0
// B：正常联网，但不更新时间/状态栏。
#define CAR_ROBOT_DIAG_SKIP_CLOCK 0
// C：WiFi=1 代码保留，但 idle 强制走 WiFi=0 行为。
#define CAR_ROBOT_DIAG_WIFI0_IDLE 0

// D：在 C 的基础上单独打开唤醒词检测。
#define CAR_ROBOT_DIAG_WAKE_WORD 0
// E1：在 C 的基础上只把状态文字改为“待机”。
#define CAR_ROBOT_DIAG_STANDBY_STATUS 0
// E2：在 C 的基础上只把聊天改为 ClearChatMessages()。
#define CAR_ROBOT_DIAG_CLEAR_CHAT 0
// ---------------- 节日特效 ----------------
// 手动测试用，默认 0 关闭；101=元旦，1001=国庆，1225=圣诞。
// 只覆盖“今天是不是节日”的判定，图案、时序、恢复与真实触发走同一条路径。
#define CAR_ROBOT_HOLIDAY_TEST_DAY 0
// 轮播目视验收：1=待机时按元旦→国庆→圣诞各 8 秒、共 2 轮；默认 0 关闭。
#define CAR_ROBOT_HOLIDAY_TEST_CYCLE 0

// ---------------- BH1750 环境光自动亮度 ----------------
// 无需开关：上电扫描 I2C，找到 0x23/0x5C 即启用。
// 映射、防抖和手动优先规则见 BH1750_AUTO_BRIGHTNESS.md。

// ---------------- 舵机：TIAOE 9g 离合静音，控制参数待实物验证 ----------------
// 默认不产生脉冲；接口仅开放待验证中位附近的小范围。
#define SERVO_YAW_GPIO    GPIO_NUM_17
#define SERVO_PITCH_GPIO  GPIO_NUM_18
#define SERVO_MIN_US      1400
#define SERVO_CENTER_US   1500
#define SERVO_MAX_US      1600

// 软限幅：偏航沿用既有 ±60°；俯仰机械硬限位 ±24.8°（叉架臂竖槽 + 头壳侧壁销），
// 固件取 ±22°，留 2.8° 安全余量。改这里就同时改了板级和局域网接口的限幅。
#define HEAD_SERVO_PAN_LIMIT_DEG    60
#define HEAD_SERVO_PITCH_LIMIT_DEG  22

// 俯仰 µs/度 标定：占位值，与偏航同比例（100µs/60°，即 1.667µs/度），
// 目的是让初次上电的俯仰行程足够小、不会撞限位。
// 实测方法：调 POST /api/look {"pitch":22}，到位日志给出 pitch_us，
// 量出真实角度 θ 后，真实值 = (pitch_us - 1500) / θ × 1000，写回下面这个数。
#define HEAD_PITCH_US_PER_DEG_MILLI 1667

// ---------------- 传感器与预留 ----------------
// QMI8658 + 温湿度走 I2C1：SDA=38 / SCL=39
// 5V 监测：ADC1_CH0 (GPIO1)
//
// 禁区：GPIO 26–37 为 Octal PSRAM 占用；19/20 为 USB；0/3/45/46 为 strapping

#endif // _BOARD_CONFIG_H_

// 黑屏隔离实验开关（0=正常）：
//   1 = 跳过自动亮度写 0x51
//   2 = 跳过自动亮度，并且不进入 idle（保持 activating）
//   3 = 正常，但每 5 秒强制重发 0x11/0x29 初始化命令
#define CAR_ROBOT_DISP_TEST 1
// B4 诊断实验：开机 N 秒后重发 0x11/0x29/0x51，0=关闭。仅实验用，不能进正式固件。
#define CAR_ROBOT_DIAG_REINIT_AT_S 12
// B2 实验：1 = 检测到 idle 就强行切回 activating
#define CAR_ROBOT_TEST_NO_IDLE 0
// B3 实验：1 = 绕过 LVGL，每秒直接全屏刷纯色
#define CAR_ROBOT_TEST_DIRECT_FILL 0
