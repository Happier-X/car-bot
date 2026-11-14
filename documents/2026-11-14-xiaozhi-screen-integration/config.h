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

// 逻辑画布 ↔ 原生窗口的方向。ORIENT=1 + MIRROR=0 是当前面板摆放方向下画面正立的那组，
// 实物验证过；换朝向只动这两个数（ORIENT=0 那条分支也在）。
#define DISPLAY_ORIENT 1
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

// AMOLED 没有背光脚，亮度走 CO5300 的 0x51 命令
#define DISPLAY_BACKLIGHT_PIN GPIO_NUM_NC
#define DISPLAY_BACKLIGHT_OUTPUT_INVERT false

// ---------------- 触摸：CST9217 ----------------
// ⚠ 芯片型号要等上板后用 I2C 扫描确认，转接板也可能换成别的触摸 IC
#define PIN_NUM_TOUCH_RST GPIO_NUM_47
#define PIN_NUM_TOUCH_INT GPIO_NUM_21
#define TOUCH_I2C_SDA     GPIO_NUM_13
#define TOUCH_I2C_SCL     GPIO_NUM_14

// ---------------- 按键 ----------------
// 只有开发板自带的 BOOT 键。音量按你的要求不做实体键，走语音/屏幕
#define BOOT_BUTTON_GPIO GPIO_NUM_0

// ---------------- 遗留（M3 再接）----------------
// IMU + 温湿度走 I2C0：SDA=38 / SCL=39
// 舵机：偏航 17 / 俯仰 18
// 5V 监测：ADC1_CH0 (GPIO1)
//
// 禁区：GPIO 26–37 为 Octal PSRAM 占用；19/20 为 USB；0/3/45/46 为 strapping

#endif // _BOARD_CONFIG_H_
