// ============================================================
//  车载机器人 v1 —— 小智 AI 板级定义
//
//  音频：INMP441（单声道）+ MAX98357A，两条独立 I2S
//  屏：  CO5300 QSPI，面板原生 410x502 竖屏；LVGL 按 502x410 横屏画，
//        flush 时软件转置成原生行列顺序（不开硬件换轴）
//  触摸：CST9217（型号待上板确认）
//
//  参考：bread-compact-wifi（音频）+ waveshare 2.16 AMOLED（屏）
// ============================================================
#include "wifi_board.h"
#include "display/lcd_display.h"
#include "esp_lcd_co5300.h"

#include "codecs/no_audio_codec.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "mcp_server.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_lcd_touch_cst9217.h>
#include <esp_lvgl_port.h>
#include <lvgl.h>
#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <driver/spi_master.h>

#include <algorithm>
#include <cstdint>
#include <functional>

#define TAG "CarRobotBoard"

// CO5300 走 QSPI 时，命令要带上这四个字节的 opcode 前缀
#define LCD_OPCODE_WRITE_CMD (0x02ULL)

// 面板上电序列：照抄 screen-test-native-orient-F 里在实物上跑通的那份，别改数值。
// 注意：这里**不写** 0x2A / 0x2B（行列地址窗口）和 0x36（MADCTL），
// 那两个交给 esp_lcd 驱动按原生窗口和 gap 自己算。
static const co5300_lcd_init_cmd_t vendor_specific_init[] = {
    {0x11, NULL, 0, 600},                // Sleep out
    {0xC4, (uint8_t[]){0x80}, 1, 0},
    {0x3A, (uint8_t[]){0x55}, 1, 0},     // 16bit RGB565
    {0x34, NULL, 0, 0},                  // tearing effect off（TE 脚没接）
    {0x53, (uint8_t[]){0x20}, 1, 0},     // write CTRL
    {0x51, (uint8_t[]){0x33}, 1, 0},     // 亮度 ~20%，之后由 Backlight 接管
    {0x29, NULL, 0, 120},                // Display on
};

// ============================================================
//  逻辑画布 ↔ 原生窗口的坐标映射
//
//  屏幕原生 410 列 x 502 行，装到头上要看横的 502x410。硬件换轴在这块屏上没验证过，
//  所以 LVGL 照 502x410 画，flush 的时候在这里把行列换过来。下面两对函数是同一件
//  换轴映射的正反两个方向，数值来自 screen-test-native-orient-F 的
//  logical_from_native()，那组 ORIENT/MIRROR 是在实物上验过画面正立的。
//
//    native_x = NativeXFromLogicalY(逻辑 y)
//    native_y = NativeYFromLogicalX(逻辑 x)
// ============================================================
#if DISPLAY_ORIENT == 0
// 逻辑 +X 沿原生 +Y，逻辑 +Y 沿原生 -X
static inline int32_t NativeXFromLogicalY(int32_t ly) { return (DISPLAY_HEIGHT - 1) - ly; }
static inline int32_t NativeYFromLogicalX(int32_t lx) {
#if DISPLAY_MIRROR_LOGICAL_X
    return (DISPLAY_WIDTH - 1) - lx;
#else
    return lx;
#endif
}
static inline int32_t LogicalYFromNativeX(int32_t nx) { return (DISPLAY_HEIGHT - 1) - nx; }
static inline int32_t LogicalXFromNativeY(int32_t ny) {
#if DISPLAY_MIRROR_LOGICAL_X
    return (DISPLAY_WIDTH - 1) - ny;
#else
    return ny;
#endif
}
#else
// 逻辑 +X 沿原生 -Y，逻辑 +Y 沿原生 +X（当前安装方向用这条）
static inline int32_t NativeXFromLogicalY(int32_t ly) { return ly; }
static inline int32_t NativeYFromLogicalX(int32_t lx) {
#if DISPLAY_MIRROR_LOGICAL_X
    return lx;
#else
    return (DISPLAY_WIDTH - 1) - lx;
#endif
}
static inline int32_t LogicalYFromNativeX(int32_t nx) { return nx; }
static inline int32_t LogicalXFromNativeY(int32_t ny) {
#if DISPLAY_MIRROR_LOGICAL_X
    return ny;
#else
    return (DISPLAY_WIDTH - 1) - ny;
#endif
}
#endif

// AMOLED 没有背光脚，亮度走 0x51
class AmoledBacklight : public Backlight {
public:
    explicit AmoledBacklight(esp_lcd_panel_io_handle_t panel_io) : Backlight(), panel_io_(panel_io) {}

protected:
    esp_lcd_panel_io_handle_t panel_io_;

    void SetBrightnessImpl(uint8_t brightness) override {
        auto display = Board::GetInstance().GetDisplay();
        if (display == nullptr) {
            return;
        }
        DisplayLockGuard lock(display);
        uint8_t data[1] = {(uint8_t)((255 * brightness) / 100)};
        int lcd_cmd = 0x51;
        lcd_cmd &= 0xff;
        lcd_cmd <<= 8;
        lcd_cmd |= LCD_OPCODE_WRITE_CMD << 24;
        esp_lcd_panel_io_tx_param(panel_io_, lcd_cmd, &data, sizeof(data));
    }
};

// ============================================================
//  显示：除了画界面，还负责把触摸变成操作
//
//  单击 → 开始/结束对话
//  长按 → 进配网模式（装在头上以后 BOOT 键按不到，只能靠屏幕）
// ============================================================
class CarRobotDisplay : public SpiLcdDisplay {
public:
    using SpiLcdDisplay::SpiLcdDisplay;

    // 由板子在构造时注入，避免在显示层直接依赖 Board 的具体类型
    std::function<void()> on_long_press;

    // 接管 flush：LVGL 画的是 502x410 逻辑画布，这里软件转置成面板原生的
    // 410 列 x 502 行，顺手交换 RGB565 的高低字节。必须在 SpiLcdDisplay 构造完、
    // LVGL 显示已经建好之后调用一次。
    void InstallPanelTranspose() {
        if (display_ == nullptr) {
            ESP_LOGE(TAG, "LVGL 显示没建起来，跳过转置 flush（画面会转 90 度）");
            return;
        }
        // 转置缓冲要装得下 LVGL 一次刷新的最大块：按实际画布缓冲的高度来算，
        // 这样上层改了缓冲高度也不会这里对不上。
        lv_draw_buf_t* canvas = lv_display_get_buf_active(display_);
        uint32_t rows = (canvas != nullptr && canvas->header.h > 0) ? canvas->header.h
                                                                   : DISPLAY_FLUSH_ROWS;
        transpose_px_ = (size_t)DISPLAY_WIDTH * rows;
        transpose_buf_ = (uint16_t*)heap_caps_malloc(transpose_px_ * sizeof(uint16_t),
                                                     MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
        if (transpose_buf_ == nullptr) {
            ESP_LOGE(TAG, "转置缓冲（%u 字节）分配失败，保持原 flush（画面会转 90 度）",
                     (unsigned)(transpose_px_ * sizeof(uint16_t)));
            return;
        }
        DisplayLockGuard lock(this);
        lv_display_set_user_data(display_, this);
        lv_display_set_flush_cb(display_, FlushTransposed);
        ESP_LOGI(TAG, "转置 flush 已接管：逻辑 %dx%d → 原生 %dx%d，gap=%d,%d，ORIENT=%d MIRROR=%d",
                 DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_NATIVE_WIDTH, DISPLAY_NATIVE_HEIGHT,
                 DISPLAY_GAP_X, DISPLAY_GAP_Y, DISPLAY_ORIENT, DISPLAY_MIRROR_LOGICAL_X);
    }

    void SetupUI() override {
        SpiLcdDisplay::SetupUI();
        DisplayLockGuard lock(this);

        // 点击要"落在哪都算数"：LVGL 只把事件给最上层可点击的对象，
        // 表情和聊天区会挡住，所以这三层都挂一遍
        for (lv_obj_t* obj : {lv_screen_active(), container_, content_}) {
            if (obj == nullptr) {
                continue;
            }
            lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(obj, OnTap, LV_EVENT_CLICKED, this);
            lv_obj_add_event_cb(obj, OnLongPress, LV_EVENT_LONG_PRESSED, this);
        }

        // 聊天气泡是后来一个个创建的，每个都会吃掉落在它身上的点击，
        // 让它们把事件冒泡上去
        if (content_ != nullptr) {
            lv_obj_add_event_cb(
                content_,
                [](lv_event_t* e) {
                    lv_obj_t* chat = static_cast<lv_obj_t*>(lv_event_get_user_data(e));
                    uint32_t count = lv_obj_get_child_cnt(chat);
                    if (count > 0) {
                        lv_obj_add_flag(lv_obj_get_child(chat, count - 1),
                                        LV_OBJ_FLAG_EVENT_BUBBLE);
                    }
                },
                LV_EVENT_CHILD_CREATED, content_);
        }
    }

private:
    uint16_t* transpose_buf_ = nullptr;   // 原生行列顺序的临时缓冲（DMA 可搬）
    size_t transpose_px_ = 0;
    bool flush_logged_ = false;

    // LVGL 给的是逻辑画布上的一块（RGB565、小端、行距按画布宽度算）。这里把它转成
    // 原生窗口的行列顺序，并且交换高低字节 —— 驱动原样发字节，屏要的是高字节在前。
    // 一块逻辑矩形转置之后在原生窗口上仍是矩形，所以一次 draw_bitmap 就够。
    static void FlushTransposed(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
        auto* self = static_cast<CarRobotDisplay*>(lv_display_get_user_data(disp));
        if (self == nullptr || self->transpose_buf_ == nullptr) {
            lv_display_flush_ready(disp);
            return;
        }

        const int32_t lw = area->x2 - area->x1 + 1;
        const int32_t lh = area->y2 - area->y1 + 1;
        if (lw <= 0 || lh <= 0 || (size_t)lw * lh > self->transpose_px_) {
            // 缓冲装不下就跳过这一块，但必须放行，否则 LVGL 会一直等 flush_ready
            ESP_LOGE(TAG, "flush 区域 %dx%d 超过转置缓冲，跳过", (int)lw, (int)lh);
            lv_display_flush_ready(disp);
            return;
        }

        // 画布缓冲的行距按整幅宽度算（LVGL 的 draw buffer stride），不是这块的宽度
        lv_color_format_t cf = lv_display_get_color_format(disp);
        const int32_t stride_px =
            (int32_t)(lv_draw_buf_width_to_stride(lv_display_get_horizontal_resolution(disp), cf) /
                      sizeof(uint16_t));

        const int32_t nx0 = std::min(NativeXFromLogicalY(area->y1), NativeXFromLogicalY(area->y2));
        const int32_t nx1 = std::max(NativeXFromLogicalY(area->y1), NativeXFromLogicalY(area->y2));
        const int32_t ny0 = std::min(NativeYFromLogicalX(area->x1), NativeYFromLogicalX(area->x2));
        const int32_t ny1 = std::max(NativeYFromLogicalX(area->x1), NativeYFromLogicalX(area->x2));
        const int32_t rows = ny1 - ny0 + 1;   // == lw：原生行 ← 逻辑列
        const int32_t cols = nx1 - nx0 + 1;   // == lh：原生列 ← 逻辑行

        const uint16_t* src = (const uint16_t*)px_map;
        uint16_t* dst = self->transpose_buf_;
        for (int32_t r = 0; r < rows; ++r) {
            const int32_t lx = LogicalXFromNativeY(ny0 + r);
            const uint16_t* src_col = src + (size_t)(lx - area->x1);
            uint16_t* dst_row = dst + (size_t)r * cols;
            for (int32_t c = 0; c < cols; ++c) {
                const int32_t ly = LogicalYFromNativeX(nx0 + c);
                const uint16_t v = src_col[(size_t)(ly - area->y1) * stride_px];
                dst_row[c] = (uint16_t)((v >> 8) | (v << 8));
            }
        }

        if (!self->flush_logged_) {
            self->flush_logged_ = true;
            ESP_LOGI(TAG, "首块 flush：逻辑 (%d,%d)-(%d,%d) %dx%d → 原生 (%d,%d)-(%d,%d) %dx%d，行距 %d px",
                     (int)area->x1, (int)area->y1, (int)area->x2, (int)area->y2, (int)lw, (int)lh,
                     (int)nx0, (int)ny0, (int)nx1, (int)ny1, (int)cols, (int)rows, (int)stride_px);
        }

        // 传输完成由 esp_lvgl_port 注册的 on_color_trans_done 回调放行 flush_ready
        esp_lcd_panel_draw_bitmap(self->panel_, nx0, ny0, nx1 + 1, ny1 + 1, dst);
    }

    static void OnTap(lv_event_t* e) {
        ESP_LOGI(TAG, "tap: 切换对话状态");
        // ToggleChatState 只是置一个事件位，可以在 LVGL 任务里调
        Application::GetInstance().ToggleChatState();
    }

    static void OnLongPress(lv_event_t* e) {
        auto* self = static_cast<CarRobotDisplay*>(lv_event_get_user_data(e));
        if (self != nullptr && self->on_long_press) {
            ESP_LOGI(TAG, "long press: 进入配网模式");
            self->on_long_press();
        }
    }
};

class CarRobotBoard : public WifiBoard {
private:
    i2c_master_bus_handle_t i2c_bus_ = nullptr;
    esp_lcd_panel_io_handle_t panel_io_ = nullptr;
    esp_lcd_panel_handle_t panel_ = nullptr;
    CarRobotDisplay* display_ = nullptr;
    Backlight* backlight_ = nullptr;
    Button boot_button_;

    // ---------------- I2C：触摸 ----------------
    void InitializeI2c() {
        i2c_master_bus_config_t bus_cfg = {};
        bus_cfg.i2c_port = (i2c_port_t)0;
        bus_cfg.sda_io_num = TOUCH_I2C_SDA;
        bus_cfg.scl_io_num = TOUCH_I2C_SCL;
        bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
        bus_cfg.glitch_ignore_cnt = 7;
        bus_cfg.intr_priority = 0;
        bus_cfg.trans_queue_depth = 0;
        bus_cfg.flags.enable_internal_pullup = 1;
        ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &i2c_bus_));
    }

    // ---------------- SPI：QSPI 屏 ----------------
    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.sclk_io_num = EXAMPLE_PIN_NUM_LCD_PCLK;
        buscfg.data0_io_num = EXAMPLE_PIN_NUM_LCD_DATA0;
        buscfg.data1_io_num = EXAMPLE_PIN_NUM_LCD_DATA1;
        buscfg.data2_io_num = EXAMPLE_PIN_NUM_LCD_DATA2;
        buscfg.data3_io_num = EXAMPLE_PIN_NUM_LCD_DATA3;
        buscfg.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        buscfg.flags = SPICOMMON_BUSFLAG_QUAD;
        ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    void InitializeDisplay() {
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = EXAMPLE_PIN_NUM_LCD_CS;
        io_config.dc_gpio_num = GPIO_NUM_NC;
        io_config.spi_mode = 0;
        io_config.pclk_hz = DISPLAY_PCLK_HZ;    // 10MHz：屏上实测跑通的值
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 32;
        io_config.lcd_param_bits = 8;
        io_config.flags.quad_mode = true;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI2_HOST, &io_config, &panel_io_));

        const co5300_vendor_config_t vendor_config = {
            .init_cmds = &vendor_specific_init[0],
            .init_cmds_size = sizeof(vendor_specific_init) / sizeof(co5300_lcd_init_cmd_t),
            .flags = {
                .use_qspi_interface = 1,
            }};

        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = EXAMPLE_PIN_NUM_LCD_RST;
        panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
        panel_config.bits_per_pixel = 16;
        panel_config.vendor_config = (void*)&vendor_config;
        ESP_ERROR_CHECK(esp_lcd_new_panel_co5300(panel_io_, &panel_config, &panel_));

        esp_lcd_panel_reset(panel_);
        esp_lcd_panel_init(panel_);
        esp_lcd_panel_invert_color(panel_, false);

        // 面板保持原生竖屏 410x502 寻址：不开硬件换轴，横屏靠 flush 里软件转置。
        // gap_x=22 是实测消除底部那条未写入青绿带的值。
        esp_lcd_panel_swap_xy(panel_, DISPLAY_SWAP_XY);
        esp_lcd_panel_mirror(panel_, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y);
        esp_lcd_panel_set_gap(panel_, DISPLAY_GAP_X, DISPLAY_GAP_Y);
        esp_lcd_panel_disp_on_off(panel_, true);

        // LVGL 拿到的是 502x410 逻辑画布（DISPLAY_WIDTH x DISPLAY_HEIGHT）
        display_ = new CarRobotDisplay(panel_io_, panel_, DISPLAY_WIDTH, DISPLAY_HEIGHT,
                                       DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y,
                                       DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
        display_->InstallPanelTranspose();
        backlight_ = new AmoledBacklight(panel_io_);

        // 长按屏幕进配网：装上头以后 BOOT 键按不到
        display_->on_long_press = [this]() {
            EnterWifiConfigMode();
        };
    }

    void InitializeTouch() {
        esp_lcd_touch_handle_t tp = nullptr;
        esp_lcd_touch_config_t tp_cfg = {};
        tp_cfg.x_max = DISPLAY_WIDTH - 1;
        tp_cfg.y_max = DISPLAY_HEIGHT - 1;
        tp_cfg.rst_gpio_num = PIN_NUM_TOUCH_RST;
        tp_cfg.int_gpio_num = PIN_NUM_TOUCH_INT;
        tp_cfg.levels.reset = 0;
        tp_cfg.levels.interrupt = 0;
        tp_cfg.flags.swap_xy = 0;
        tp_cfg.flags.mirror_x = 0;
        tp_cfg.flags.mirror_y = 0;

        esp_lcd_panel_io_handle_t tp_io = nullptr;
        esp_lcd_panel_io_i2c_config_t tp_io_cfg = ESP_LCD_TOUCH_IO_I2C_CST9217_CONFIG();
        tp_io_cfg.scl_speed_hz = 400 * 1000;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(i2c_bus_, &tp_io_cfg, &tp_io));

        esp_err_t ret = esp_lcd_touch_new_i2c_cst9217(tp_io, &tp_cfg, &tp);
        if (ret != ESP_OK) {
            // 触摸芯片型号没对上不要卡住开机：屏和语音还能用
            ESP_LOGE(TAG, "触摸初始化失败(0x%x)：芯片可能不是 CST9217，先用串口扫 I2C 确认", ret);
            return;
        }

        const lvgl_port_touch_cfg_t touch_cfg = {
            .disp = lv_display_get_default(),
            .handle = tp,
        };
        lvgl_port_add_touch(&touch_cfg);
        ESP_LOGI(TAG, "触摸就绪");
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
        });
    }

public:
    CarRobotBoard() : boot_button_(BOOT_BUTTON_GPIO) {
        // 功放使能：MAX98357A 的 SD 脚，拉高才出声
        gpio_config_t pa = {};
        pa.pin_bit_mask = 1ULL << AUDIO_CODEC_PA_PIN;
        pa.mode = GPIO_MODE_OUTPUT;
        gpio_config(&pa);
        gpio_set_level(AUDIO_CODEC_PA_PIN, 1);

        InitializeI2c();
        InitializeSpi();
        InitializeDisplay();
        InitializeTouch();
        InitializeButtons();
        GetBacklight()->RestoreBrightness();
    }

    AudioCodec* GetAudioCodec() override {
        static NoAudioCodecSimplex audio_codec(
            AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT,
            AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
        return &audio_codec;
    }

    Display* GetDisplay() override { return display_; }

    Backlight* GetBacklight() override { return backlight_; }
};

DECLARE_BOARD(CarRobotBoard);
