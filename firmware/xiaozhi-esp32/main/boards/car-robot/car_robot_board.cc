// ============================================================
//  车载机器人 v1 —— 小智 AI 板级定义
//
//  音频：INMP441（单声道）+ MAX98357A，两条独立 I2S
//  屏：  CO5300 QSPI，面板原生 410x502 竖屏；LVGL 按 502x410 横屏画，
//        flush 时软件转置成原生行列顺序（不开硬件换轴）
//  触摸：CST9217（商家规格），与传感器共用 I2C1，实物坐标待验证
//
//  参考：bread-compact-wifi（音频）+ waveshare 2.16 AMOLED（屏）
// ============================================================
#include "wifi_board.h"
#include "display/lcd_display.h"
#include "display/lvgl_display/lvgl_theme.h"
#include "esp_lcd_co5300.h"

#include "codecs/no_audio_codec.h"
#include "application.h"
#include "assets/lang_config.h"
#include "button.h"
#include "config.h"
#include "alarm_manager.h"
#include "lan_api.h"
#include "face_view.h"
#include "groove.h"
#include "weather.h"
#include "holiday_effect.h"
#include "mcp_server.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_lcd_touch_cst9217.h>
#include <esp_timer.h>
#include <esp_lvgl_port.h>
#include <lvgl.h>
#include <sdkconfig.h>
#include <driver/gpio.h>
#include <driver/i2c_master.h>
#ifdef CONFIG_CAR_ROBOT_CHF_STEPPER
#include <driver/uart.h>
#else
#include <driver/ledc.h>
#endif
#include <driver/spi_master.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cmath>
#include <functional>
#include <mutex>

LV_FONT_DECLARE(font_car_robot_20);

#define TAG "CarRobotBoard"

// CO5300 走 QSPI 时，命令要带上这四个字节的 opcode 前缀
#define LCD_OPCODE_WRITE_CMD (0x02ULL)
#ifdef CONFIG_CAR_ROBOT_DISPLAY_DIAGNOSTICS
constexpr uint32_t kLcdOpcodeRead = 0x03;
constexpr uint32_t kPanelReinitDelayMs = 12000;
#endif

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
#ifdef CONFIG_CAR_ROBOT_DISPLAY_DIAGNOSTICS
static const char* StateName(DeviceState state) {
    switch (state) {
        case kDeviceStateUnknown: return "unknown";
        case kDeviceStateStarting: return "starting";
        case kDeviceStateWifiConfiguring: return "wifi_config";
        case kDeviceStateIdle: return "idle";
        case kDeviceStateConnecting: return "connecting";
        case kDeviceStateListening: return "listening";
        case kDeviceStateSpeaking: return "speaking";
        case kDeviceStateNotifying: return "notifying";
        case kDeviceStateUpgrading: return "upgrading";
        case kDeviceStateActivating: return "activating";
        case kDeviceStateAudioTesting: return "audio_testing";
        case kDeviceStateFatalError: return "fatal";
    }
    return "?";
}
#endif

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

#ifdef CONFIG_CAR_ROBOT_DISPLAY_DIAGNOSTICS
        uint8_t pm_before = 0;
        uint8_t madctl_before = 0;
        uint8_t pm_after = 0;
        uint8_t madctl_after = 0;
        auto read_reg = [this](uint8_t reg, uint8_t& out) {
            uint32_t cmd = (static_cast<uint32_t>(reg) << 8) | (kLcdOpcodeRead << 24);
            return esp_lcd_panel_io_rx_param(panel_io_, cmd, &out, 1);
        };
        const esp_err_t e1 = read_reg(0x0A, pm_before);
        const esp_err_t e2 = read_reg(0x0C, madctl_before);
#endif
        const esp_err_t tx = esp_lcd_panel_io_tx_param(panel_io_, lcd_cmd, &data, sizeof(data));
#ifdef CONFIG_CAR_ROBOT_DISPLAY_DIAGNOSTICS
        const esp_err_t e3 = read_reg(0x0A, pm_after);
        const esp_err_t e4 = read_reg(0x0C, madctl_after);
        ESP_LOGW("Disp",
                 "brightness=%d state=%s val=%02X tx=%s | PM %02X->%02X (%s/%s) MADCTL %02X->%02X (%s/%s)",
                 brightness, StateName(Application::GetInstance().GetDeviceState()), data[0],
                 esp_err_to_name(tx), pm_before, pm_after, esp_err_to_name(e1), esp_err_to_name(e3),
                 madctl_before, madctl_after, esp_err_to_name(e2), esp_err_to_name(e4));
#else
        if (tx != ESP_OK) {
            ESP_LOGE(TAG, "设置亮度失败：%s", esp_err_to_name(tx));
        }
#endif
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

    ~CarRobotDisplay() override {
        DisplayLockGuard lock(this);
        holiday_.reset();
        face_.reset();
    }

    bool SetEmotion(const char* emotion) override {
        DisplayLockGuard lock(this);
        const bool ok = face_->SetEmotion(emotion);
        if (ok && emotion != nullptr) {
            std::lock_guard<std::mutex> emotion_lock(emotion_mutex_);
            last_emotion_ = emotion;
        }
        return ok;
    }

    std::string GetEmotionName() const override {
        std::lock_guard<std::mutex> lock(emotion_mutex_);
        return last_emotion_;
    }

    void SetTheme(Theme* theme) override {
        SpiLcdDisplay::SetTheme(theme);
        auto* lvgl_theme = static_cast<LvglTheme*>(theme);
        if (lvgl_theme != nullptr && lvgl_theme->text_font() != nullptr) {
            lvgl_theme->text_font()->SetFallback(&font_car_robot_20);
        }
    }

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
        lv_display_add_event_cb(display_, [](lv_event_t* event) {
            auto* area = static_cast<lv_area_t*>(lv_event_get_param(event));
            // CO5300窗口以2像素对齐；在LVGL绘制前扩展区域，确保补出的像素也被渲染。
            area->x1 &= ~1;
            area->y1 &= ~1;
            area->x2 |= 1;
            area->y2 |= 1;
        }, LV_EVENT_INVALIDATE_AREA, nullptr);
        ESP_LOGI(TAG, "CO5300局部刷新已启用2像素对齐");
        ESP_LOGI(TAG, "转置 flush 已接管：逻辑 %dx%d → 原生 %dx%d，gap=%d,%d，ORIENT=%d MIRROR=%d",
                 DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_NATIVE_WIDTH, DISPLAY_NATIVE_HEIGHT,
                 DISPLAY_GAP_X, DISPLAY_GAP_Y, DISPLAY_ORIENT, DISPLAY_MIRROR_LOGICAL_X);
    }

    void SetupUI() override {
        SpiLcdDisplay::SetupUI();
        SetTheme(LvglThemeManager::GetInstance().GetTheme("dark"));
        DisplayLockGuard lock(this);

        // 正式界面保留圆角安全区：顶部状态、中间表情、底部文字。
        lv_obj_set_width(top_bar_, DISPLAY_WIDTH - 100);
        lv_obj_align(top_bar_, LV_ALIGN_TOP_MID, 0, 28);
        lv_obj_set_size(status_bar_, DISPLAY_WIDTH - 120, 48);
        lv_obj_align(status_bar_, LV_ALIGN_TOP_MID, 0, 28);
        lv_obj_add_flag(top_bar_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_text_color(status_label_, lv_color_hex(0x707780), 0);
        lv_obj_add_flag(emoji_box_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(bottom_bar_, DISPLAY_WIDTH - 130, 56);
        lv_obj_set_style_pad_all(bottom_bar_, 6, 0);
        lv_obj_remove_flag(bottom_bar_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_align(bottom_bar_, LV_ALIGN_BOTTOM_MID, 0, -32);
        lv_obj_set_width(chat_message_label_, DISPLAY_WIDTH - 150);
        lv_label_set_long_mode(chat_message_label_, LV_LABEL_LONG_WRAP);
        lv_obj_center(chat_message_label_);
        face_ = std::make_unique<FaceView>(lv_screen_active());
        holiday_ = std::make_unique<HolidayEffect>(lv_screen_active(), face_.get());
        lv_obj_move_foreground(status_bar_);
        lv_obj_move_foreground(bottom_bar_);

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
    std::unique_ptr<FaceView> face_;
    std::unique_ptr<HolidayEffect> holiday_;
    mutable std::mutex emotion_mutex_;
    std::string last_emotion_ = "idle";
    uint16_t* transpose_buf_ = nullptr;   // 原生行列顺序的临时缓冲（DMA 可搬）
    size_t transpose_px_ = 0;
#ifdef CONFIG_CAR_ROBOT_DISPLAY_DIAGNOSTICS
    uint32_t flush_count_ = 0;
    std::atomic<uint32_t> diag_flush_{0};
    std::atomic<int64_t> diag_last_flush_us_{0};
    std::atomic<int64_t> diag_last_cost_us_{0};
    std::atomic<uint32_t> diag_last_px_{0};
    std::atomic<int> diag_last_err_{0};
    esp_timer_handle_t diag_timer_ = nullptr;
    uint32_t diag_last_reported_ = 0;

    static void DiagTick(void* arg) {
        auto* self = static_cast<CarRobotDisplay*>(arg);
        const uint32_t count = self->diag_flush_.load();
        const int64_t last = self->diag_last_flush_us_.load();
        const int64_t now = esp_timer_get_time();
        ESP_LOGI("Disp", "[Disp] flush=%u delta=%u last_ms=%lld cost_ms=%.1f px=%u err=%s state=%s",
                 (unsigned)count, (unsigned)(count - self->diag_last_reported_),
                 (long long)(last > 0 ? (now - last) / 1000 : -1),
                 self->diag_last_cost_us_.load() / 1000.0, (unsigned)self->diag_last_px_.load(),
                 esp_err_to_name(static_cast<esp_err_t>(self->diag_last_err_.load())),
                 StateName(Application::GetInstance().GetDeviceState()));
        self->diag_last_reported_ = count;
    }

public:
    void StartDiag() {
        if (diag_timer_ != nullptr) return;
        esp_timer_create_args_t args = {};
        args.callback = &DiagTick;
        args.arg = this;
        args.name = "disp_diag";
        ESP_ERROR_CHECK(esp_timer_create(&args, &diag_timer_));
        ESP_ERROR_CHECK(esp_timer_start_periodic(diag_timer_, 1000000));

        xTaskCreate(
            [](void* arg) {
                auto* self = static_cast<CarRobotDisplay*>(arg);
                vTaskDelay(pdMS_TO_TICKS(kPanelReinitDelayMs));
                ESP_LOGW("Disp", "diag-reinit: 开始（0x11 -> 0x29 -> 0x51）");
                int cmd = 0x11;
                cmd &= 0xff;
                cmd <<= 8;
                cmd |= LCD_OPCODE_WRITE_CMD << 24;
                esp_lcd_panel_io_tx_param(self->panel_io_, cmd, nullptr, 0);
                vTaskDelay(pdMS_TO_TICKS(150));
                cmd = 0x29;
                cmd &= 0xff;
                cmd <<= 8;
                cmd |= LCD_OPCODE_WRITE_CMD << 24;
                esp_lcd_panel_io_tx_param(self->panel_io_, cmd, nullptr, 0);
                vTaskDelay(pdMS_TO_TICKS(50));
                const uint8_t level =
                    (uint8_t)((255 * Board::GetInstance().GetBacklight()->brightness()) / 100);
                cmd = 0x51;
                cmd &= 0xff;
                cmd <<= 8;
                cmd |= LCD_OPCODE_WRITE_CMD << 24;
                esp_lcd_panel_io_tx_param(self->panel_io_, cmd, &level, 1);
                ESP_LOGW("Disp", "diag-reinit: 完成，0x51=%02X", level);
                vTaskDelete(nullptr);
            },
            "diag_reinit", 3072, this, 4, nullptr);
    }
#endif

private:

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

        // 局部刷新会重塑缓冲区，必须使用当前缓冲区的实际行距。
        const int32_t stride_px = lv_display_get_buf_active(disp)->header.stride / sizeof(uint16_t);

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
                // DEBUG_FORCE_RED：忽略 LVGL 内容，整块涂红，用来分清“屏没收到数据”和“LVGL 画出来是黑的”
                dst_row[c] = DEBUG_FORCE_RED ? (uint16_t)0x00F8 : (uint16_t)((v >> 8) | (v << 8));
            }
        }

#ifdef CONFIG_CAR_ROBOT_DISPLAY_DIAGNOSTICS
        if (self->flush_count_ < 12) {
            ESP_LOGD(TAG, "flush #%u：逻辑 (%d,%d)-(%d,%d) %dx%d → 原生 (%d,%d)-(%d,%d) %dx%d，行距 %d px",
                     (unsigned)++self->flush_count_,
                     (int)area->x1, (int)area->y1, (int)area->x2, (int)area->y2, (int)lw, (int)lh,
                     (int)nx0, (int)ny0, (int)nx1, (int)ny1, (int)cols, (int)rows, (int)stride_px);
        } else if (++self->flush_count_ % 200 == 0) {
            ESP_LOGD(TAG, "flush 累计 %u 块，最近一块原生 (%d,%d)-(%d,%d)",
                     (unsigned)self->flush_count_, (int)nx0, (int)ny0, (int)nx1, (int)ny1);
        }

        self->diag_flush_.fetch_add(1);
        self->diag_last_flush_us_.store(esp_timer_get_time());
        self->diag_last_px_.store((uint32_t)(lw * lh));
        const int64_t cost_begin = esp_timer_get_time();
#endif

        // 传输完成由 esp_lvgl_port 注册的 on_color_trans_done 回调放行 flush_ready
        esp_err_t tx = esp_lcd_panel_draw_bitmap(self->panel_, nx0, ny0, nx1 + 1, ny1 + 1, dst);
#ifdef CONFIG_CAR_ROBOT_DISPLAY_DIAGNOSTICS
        self->diag_last_cost_us_.store(esp_timer_get_time() - cost_begin);
        self->diag_last_err_.store(static_cast<int>(tx));
#endif
        if (tx != ESP_OK) {
            ESP_LOGE("Disp", "draw_bitmap 失败：%s", esp_err_to_name(tx));
        }
#ifdef CONFIG_CAR_ROBOT_DISPLAY_DIAGNOSTICS
        if (self->flush_count_ <= 3) {
            ESP_LOGD(TAG, "draw_bitmap 返回 %s", esp_err_to_name(tx));
        }
#endif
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

class CarRobotAudioCodec : public NoAudioCodecSimplex {
public:
    using NoAudioCodecSimplex::NoAudioCodecSimplex;

    void Start() override {
        AudioCodec::Start();
        output_volume_ = CAR_ROBOT_OUTPUT_VOLUME;
        ESP_LOGI(TAG, "Car robot output volume fixed to %d", output_volume_);
    }

    // 局域网音量只在本次运行内生效：不写 NVS，重启后回到固定 80。
    void SetOutputVolume(int volume) override {
        output_volume_ = std::clamp(volume, 0, 100);
        ESP_LOGI(TAG, "Set output volume to %d (temporary, not saved to NVS)", output_volume_);
    }
};

class CarRobotBoard : public WifiBoard {
private:
    i2c_master_bus_handle_t sensor_bus_ = nullptr;
    esp_lcd_touch_handle_t touch_ = nullptr;
    esp_lcd_panel_io_handle_t touch_io_ = nullptr;
    i2c_master_dev_handle_t bh1750_ = nullptr;
    float lux_ = 0;
    bool lux_valid_ = false;
    bool lux_saturated_ = false;
    static constexpr int kLuxWindowSize = 5;
    float lux_window_[kLuxWindowSize] = {0, 0, 0, 0, 0};
    int lux_window_count_ = 0;
    int lux_window_write_ = 0;
    float last_lux_sample_ = -1;
    int same_lux_streak_ = 0;
    bool window_diag_logged_ = false;
    int auto_target_brightness_ = -1;
    int64_t boot_us_ = 0;
    int64_t manual_override_until_us_ = 0;
    int64_t last_brightness_change_us_ = 0;
    bool bh1750_error_logged_ = false;
    std::mutex sensor_mutex_;
    std::string sensor_summary_ = "等待传感器数据";
    float temperature_c_ = 0;
    float humidity_pct_ = 0;
    bool climate_valid_ = false;
    std::mutex motion_mutex_;
    float accel_[3] = {0, 0, 0};
    float gyro_[3] = {0, 0, 0};
    bool motion_valid_ = false;
    esp_lcd_panel_io_handle_t panel_io_ = nullptr;
    esp_lcd_panel_handle_t panel_ = nullptr;
    CarRobotDisplay* display_ = nullptr;
    Backlight* backlight_ = nullptr;
    Button boot_button_;
    AlarmManager alarm_manager_;
    LanApi lan_api_;

    // ---------------- I2C1：传感器与触摸共用；由 IDF 串行化总线传输 ----------------
    void ScanI2cBus() {
        bool found_23 = false;
        bool found_44 = false;
        bool found_5c = false;
        bool found_6b = false;
        int count = 0;
        for (uint16_t address = 0x08; address <= 0x77; ++address) {
            if (i2c_master_probe(sensor_bus_, address, 10) != ESP_OK) {
                continue;
            }
            ESP_LOGI(TAG, "I2C scan: 0x%02X", address);
            ++count;
            found_23 = found_23 || address == 0x23;
            found_44 = found_44 || address == 0x44;
            found_5c = found_5c || address == 0x5C;
            found_6b = found_6b || address == 0x6B;
        }
        ESP_LOGI(TAG, "I2C scan done: %d device(s)", count);
        if (found_23) {
            ESP_LOGI(TAG, "BH1750 探测：0x23 命中");
        } else if (found_5c) {
            ESP_LOGI(TAG, "BH1750 探测：0x5C 命中（ADDR 为高）");
        } else {
            ESP_LOGE(TAG, "BH1750 未找到：0x23 和 0x5C 都没有响应（检查 VCC=3V3、GND、SDA=38、SCL=39、ADDR 电平）；自动亮度不启用");
        }
        if (!found_44) {
            ESP_LOGW(TAG, "SHT30 0x44 未找到");
        }
        if (!found_6b) {
            ESP_LOGW(TAG, "QMI8658 0x6B 未找到");
        }
    }

    static uint8_t LuxToBrightness(float lux, bool saturated) {
        if (saturated) {
            return 100;
        }
        if (lux <= 1.0f) {
            return 5;
        }
        float ratio = log10f(lux) / log10f(10000.0f);
        if (ratio > 1.0f) {
            ratio = 1.0f;
        }
        int value = 5 + static_cast<int>(ratio * 95.0f + 0.5f);
        if (lux > 2000.0f && value < 85) {
            value = 85;
        }
        if (value < 5) {
            value = 5;
        }
        if (value > 100) {
            value = 100;
        }
        return static_cast<uint8_t>(value);
    }

    void InitializeBh1750() {
        const uint16_t candidates[] = {0x23, 0x5C};
        for (uint16_t address : candidates) {
            if (i2c_master_probe(sensor_bus_, address, 10) != ESP_OK) {
                continue;
            }
            i2c_device_config_t cfg = {};
            cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
            cfg.scl_speed_hz = 100000;
            cfg.device_address = address;
            i2c_master_dev_handle_t dev = nullptr;
            esp_err_t err = i2c_master_bus_add_device(sensor_bus_, &cfg, &dev);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "BH1750 0x%02X 添加设备失败：%s", address, esp_err_to_name(err));
                continue;
            }
            const uint8_t power_on = 0x01;
            const uint8_t continuous_high_res = 0x10;
            err = i2c_master_transmit(dev, &power_on, 1, 100);
            if (err == ESP_OK) {
                err = i2c_master_transmit(dev, &continuous_high_res, 1, 100);
            }
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "BH1750 0x%02X 初始化失败：%s", address, esp_err_to_name(err));
                i2c_master_bus_rm_device(dev);
                continue;
            }
            // 首次转换约 120ms；多等一会儿，顺带等开机亮度渐变结束。
            vTaskDelay(pdMS_TO_TICKS(500));
            uint8_t data[2];
            if (i2c_master_receive(dev, data, sizeof(data), 100) == ESP_OK) {
                const uint16_t raw = (data[0] << 8) | data[1];
                const bool saturated = raw == 0xFFFF;
                const float lux = saturated ? 54612.0f : raw / 1.2f;
                {
                    std::lock_guard<std::mutex> lock(sensor_mutex_);
                    lux_ = lux;
                    lux_valid_ = true;
                    lux_saturated_ = saturated;
                }
                lux_window_[lux_window_write_] = lux;
                lux_window_write_ = (lux_window_write_ + 1) % kLuxWindowSize;
                if (lux_window_count_ < kLuxWindowSize) {
                    ++lux_window_count_;
                }
                ESP_LOGI(TAG, "BH1750 首次读数：%.1f lx%s，当前亮度 %d%%",
                         lux, saturated ? "（饱和）" : "", backlight_->brightness());
            } else {
                ESP_LOGW(TAG, "BH1750 首次读数失败，自动亮度等待下一次采样");
            }
            bh1750_ = dev;
            ESP_LOGI(TAG, "BH1750 就绪：地址 0x%02X，连续高分辨率模式（1 lx，约 120ms）", address);
            return;
        }
        ESP_LOGD(TAG, "BH1750 初始化跳过：0x23/0x5C 都无响应");
    }

    void UpdateLuxAndBrightness() {
        if (bh1750_ == nullptr) {
            return;
        }
        uint8_t data[2];
        esp_err_t err = i2c_master_receive(bh1750_, data, sizeof(data), 100);
        if (err != ESP_OK) {
            if (!bh1750_error_logged_) {
                bh1750_error_logged_ = true;
                ESP_LOGE(TAG, "BH1750 读取失败：%s（保持当前亮度 %d%%）",
                         esp_err_to_name(err), backlight_->brightness());
            }
            return;
        }

        const uint16_t raw = (data[0] << 8) | data[1];
        const bool saturated = raw == 0xFFFF;
        const float lux = saturated ? 54612.0f : raw / 1.2f;
        {
            std::lock_guard<std::mutex> lock(sensor_mutex_);
            lux_ = lux;
            lux_valid_ = true;
            lux_saturated_ = saturated;
        }

        if (lux == last_lux_sample_) {
            ++same_lux_streak_;
        } else {
            last_lux_sample_ = lux;
            same_lux_streak_ = 1;
        }
        lux_window_[lux_window_write_] = lux;
        lux_window_write_ = (lux_window_write_ + 1) % kLuxWindowSize;
        if (lux_window_count_ < kLuxWindowSize) {
            ++lux_window_count_;
        }
        if (lux_window_count_ < kLuxWindowSize) {
            ESP_LOGI(TAG, "BH1750: %.1f lx（窗口 %d/%d）", lux, lux_window_count_, kLuxWindowSize);
            return;
        }
        float sorted[kLuxWindowSize];
        for (int i = 0; i < kLuxWindowSize; ++i) {
            sorted[i] = lux_window_[i];
        }
        for (int i = 1; i < kLuxWindowSize; ++i) {
            const float value = sorted[i];
            int j = i - 1;
            while (j >= 0 && sorted[j] > value) {
                sorted[j + 1] = sorted[j];
                --j;
            }
            sorted[j + 1] = value;
        }
        const float median = sorted[kLuxWindowSize / 2];
        ESP_LOGI(TAG, "BH1750: %.1f lx（中位数 %.1f）", lux, median);
        if (!window_diag_logged_ && same_lux_streak_ >= 6) {
            window_diag_logged_ = true;
            ESP_LOGI(TAG,
                     "BH1750 窗口自检：连续 %d 次 %.1f lx，write=%d count=%d window=[%.1f, %.1f, %.1f, %.1f, %.1f] 中位数=%.1f",
                     same_lux_streak_, lux, lux_window_write_, lux_window_count_, lux_window_[0],
                     lux_window_[1], lux_window_[2], lux_window_[3], lux_window_[4], median);
        }

        const int64_t now = esp_timer_get_time();
        const int current = backlight_->brightness();
        if (now - boot_us_ < 5000000) {
            auto_target_brightness_ = current;
            return;
        }
        if (auto_target_brightness_ >= 0 && current != auto_target_brightness_) {
            manual_override_until_us_ = now + 60000000;
            auto_target_brightness_ = current;
            ESP_LOGI(TAG, "检测到手动亮度 %d%%，自动亮度暂停 60 秒", current);
        }
        if (now < manual_override_until_us_) {
            return;
        }
#ifndef CONFIG_CAR_ROBOT_DISPLAY_DIAGNOSTICS
        const uint8_t target = LuxToBrightness(median, median >= 54612.0f);
        const int delta = static_cast<int>(target) - current;
        if (delta <= 8 && delta >= -8) {
            return;
        }
        if (now - last_brightness_change_us_ < 2000000) {
            return;
        }
        backlight_->SetBrightness(target);
        auto_target_brightness_ = target;
        last_brightness_change_us_ = now;
        ESP_LOGI(TAG, "自动亮度：%.1f lx → %d%%（原 %d%%）", median, target, current);
#endif
    }

    void InitializeI2c() {
        i2c_master_bus_config_t sensor_cfg = {};
        sensor_cfg.i2c_port = I2C_NUM_1;
        sensor_cfg.sda_io_num = SENSOR_I2C_SDA;
        sensor_cfg.scl_io_num = SENSOR_I2C_SCL;
        sensor_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
        sensor_cfg.glitch_ignore_cnt = 7;
        sensor_cfg.flags.enable_internal_pullup = 1;
        ESP_ERROR_CHECK(i2c_new_master_bus(&sensor_cfg, &sensor_bus_));
        vTaskDelay(pdMS_TO_TICKS(100));
        ScanI2cBus();
        BaseType_t created = xTaskCreate([](void* arg) {
            auto* self = static_cast<CarRobotBoard*>(arg);
            auto bus = self->sensor_bus_;
            i2c_device_config_t cfg = {};
            cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
            cfg.scl_speed_hz = 100000;
            cfg.device_address = 0x44;
            i2c_master_dev_handle_t sht;
            ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &cfg, &sht));
            cfg.device_address = 0x6b;
            i2c_master_dev_handle_t imu;
            ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &cfg, &imu));

            // QMI8658：加速度 ±8g、角速度 ±512度/秒，开启两类测量。
            const uint8_t settings[][2] = {{0x08, 0x00}, {0x02, 0x60},
                                          {0x03, 0x23}, {0x04, 0x43}, {0x08, 0x03}};
            for (const auto& setting : settings) {
                ESP_ERROR_CHECK(i2c_master_transmit(imu, setting, sizeof(setting), 100));
            }
            vTaskDelay(pdMS_TO_TICKS(100));
            ESP_LOGI(TAG, "传感器读取启动：六轴 50ms 一采，温湿度每 2 秒");
            int rounds = 0;
            while (true) {
                char climate[96] = "温湿度读取失败";
                char motion[192] = "六轴读取失败";
                const bool climate_due = rounds % 40 == 0;
                const bool log_due = rounds % 40 == 0;
                ++rounds;
                esp_err_t result = ESP_OK;
                if (climate_due) {
                    float temperature = 0;
                    float humidity = 0;
                    bool climate_ok = false;
                    const uint8_t command[] = {0x24, 0x00};
                    result = i2c_master_transmit(sht, command, sizeof(command), 100);
                    if (result == ESP_OK) {
                        vTaskDelay(pdMS_TO_TICKS(20));
                        uint8_t data[6];
                        result = i2c_master_receive(sht, data, sizeof(data), 100);
                        if (result == ESP_OK) {
                            bool valid = true;
                            for (int offset : {0, 3}) {
                                uint8_t crc = 0xff;
                                for (int i = offset; i < offset + 2; ++i) {
                                    crc ^= data[i];
                                    for (int bit = 0; bit < 8; ++bit) {
                                        crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : crc << 1;
                                    }
                                }
                                valid = valid && crc == data[offset + 2];
                            }
                            if (valid) {
                                temperature = -45.0f + 175.0f * (((data[0] << 8) | data[1]) / 65535.0f);
                                humidity = 100.0f * (((data[3] << 8) | data[4]) / 65535.0f);
                                climate_ok = true;
                                snprintf(climate, sizeof(climate), "温度 %.1f℃  湿度 %.1f%%",
                                         temperature, humidity);
                                ESP_LOGI(TAG, "温湿度：温度=%.2f℃ 湿度=%.2f%% 校验通过",
                                         temperature, humidity);
                            } else {
                                ESP_LOGE(TAG, "温湿度：CRC校验失败，未采用本次数据");
                            }
                        }
                    }
                    if (result != ESP_OK) {
                        ESP_LOGE(TAG, "温湿度读取失败：%s", esp_err_to_name(result));
                    }
                    {
                        std::lock_guard<std::mutex> lock(self->sensor_mutex_);
                        self->climate_valid_ = climate_ok;
                        if (climate_ok) {
                            self->temperature_c_ = temperature;
                            self->humidity_pct_ = humidity;
                        }
                    }
                    self->UpdateLuxAndBrightness();
                }

                uint8_t reg = 0x2e;
                uint8_t status;
                result = i2c_master_transmit_receive(imu, &reg, 1, &status, 1, 100);
                if (result == ESP_OK && (status & 0x03) == 0x03) {
                    reg = 0x35;
                    uint8_t data[12];
                    result = i2c_master_transmit_receive(imu, &reg, 1, data, sizeof(data), 100);
                    if (result == ESP_OK) {
                        float axes[6];
                        for (int i = 0; i < 6; ++i) {
                            axes[i] = static_cast<int16_t>((data[i * 2 + 1] << 8) | data[i * 2]) /
                                      (i < 3 ? 4096.0f : 64.0f);
                        }
                        snprintf(motion, sizeof(motion),
                                 "加速度 (g)\nX %+.2f  Y %+.2f  Z %+.2f\n角速度 (度/秒)\nX %+.1f  Y %+.1f  Z %+.1f",
                                 axes[0], axes[1], axes[2], axes[3], axes[4], axes[5]);
                        if (log_due) {
                            ESP_LOGI(TAG, "六轴：加速度[g] X=%.3f Y=%.3f Z=%.3f 合量=%.3f；角速度[度/秒] X=%.2f Y=%.2f Z=%.2f",
                                     axes[0], axes[1], axes[2],
                                     std::sqrt(axes[0] * axes[0] + axes[1] * axes[1] + axes[2] * axes[2]),
                                     axes[3], axes[4], axes[5]);
                        }
                        {
                            std::lock_guard<std::mutex> lock(self->motion_mutex_);
                            for (int i = 0; i < 3; ++i) {
                                self->accel_[i] = axes[i];
                                self->gyro_[i] = axes[i + 3];
                            }
                            self->motion_valid_ = true;
                        }
                    }
                } else if (result == ESP_OK && log_due) {
                    ESP_LOGW(TAG, "六轴：数据尚未就绪，状态=0x%02x", status);
                }
                if (result != ESP_OK) {
                    ESP_LOGE(TAG, "六轴读取失败：%s", esp_err_to_name(result));
                }
                if (log_due) {
                    std::lock_guard<std::mutex> lock(self->sensor_mutex_);
                    self->sensor_summary_ = std::string(climate) + "\n" + motion;
                }
                vTaskDelay(pdMS_TO_TICKS(50));
            }
        }, "sensor_read", 4096, this, 3, nullptr);
        ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    }

    // ---------------- SPI：QSPI 屏 ----------------
    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.sclk_io_num = EXAMPLE_PIN_NUM_LCD_PCLK;
        buscfg.data0_io_num = EXAMPLE_PIN_NUM_LCD_DATA0;
        buscfg.data1_io_num = EXAMPLE_PIN_NUM_LCD_DATA1;
        buscfg.data2_io_num = EXAMPLE_PIN_NUM_LCD_DATA2;
        buscfg.data3_io_num = EXAMPLE_PIN_NUM_LCD_DATA3;
        buscfg.data4_io_num = GPIO_NUM_NC;
        buscfg.data5_io_num = GPIO_NUM_NC;
        buscfg.data6_io_num = GPIO_NUM_NC;
        buscfg.data7_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz = DISPLAY_NATIVE_WIDTH * DISPLAY_FLUSH_ROWS * sizeof(uint16_t);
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

#if DEBUG_FORCE_RED
        // 开机自检：不经过 LVGL，直接用原生 410x502 窗口整屏涂红，并打印每次 draw 的返回值。
        // 屏能红 → 面板与传输没问题；仍是黑 → 问题在面板/传输，不在 LVGL。
        {
            uint16_t* probe = (uint16_t*)heap_caps_malloc(
                DISPLAY_NATIVE_WIDTH * 16 * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
            if (probe != nullptr) {
                for (int i = 0; i < DISPLAY_NATIVE_WIDTH * 16; ++i) probe[i] = 0x00F8;  // 红色，已按屏的要求换过字节序
                esp_err_t last = ESP_OK;
                for (int y = 0; y < DISPLAY_NATIVE_HEIGHT; y += 16) {
                    int y2 = (y + 16 < DISPLAY_NATIVE_HEIGHT) ? y + 16 : DISPLAY_NATIVE_HEIGHT;
                    last = esp_lcd_panel_draw_bitmap(panel_, 0, y, DISPLAY_NATIVE_WIDTH, y2, probe);
                }
                ESP_LOGW(TAG, "面板自检整屏涂红完成，最后一次 draw_bitmap=%s", esp_err_to_name(last));
                heap_caps_free(probe);
            } else {
                ESP_LOGE(TAG, "面板自检缓冲分配失败");
            }
        }
#endif

        // LVGL 拿到的是 502x410 逻辑画布（DISPLAY_WIDTH x DISPLAY_HEIGHT）
        display_ = new CarRobotDisplay(panel_io_, panel_, DISPLAY_WIDTH, DISPLAY_HEIGHT,
                                       DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y,
                                       DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
        display_->InstallPanelTranspose();
        backlight_ = new AmoledBacklight(panel_io_);

        // 长按屏幕进配网：装上头以后 BOOT 键按不到
        display_->on_long_press = [this]() {
#if CAR_ROBOT_ENABLE_WIFI
            EnterWifiConfigMode();
#else
            display_->ShowNotification("无线未启用", 3000);
#endif
        };
    }

    static constexpr int kServoTickMs = 20;

    std::atomic<bool> head_servos_enabled_{false};
    std::atomic<int> head_pan_target_{0};
    std::atomic<int> head_pan_current_{0};
    std::atomic<int> head_pitch_target_{0};
    std::atomic<int> head_pitch_current_{0};
    esp_timer_handle_t head_pan_timer_ = nullptr;
    GrooveController groove_;
    WeatherService weather_;
#ifdef CONFIG_CAR_ROBOT_CHF_STEPPER
    static constexpr uart_port_t kNeckUart = UART_NUM_1;
    NeckParser neck_parser_{};
    uint8_t neck_status_ = 0;
#else
    static constexpr int kServoStepDeg = 2;
    std::atomic<bool> head_pan_enable_pending_{false};
    int64_t last_groove_move_log_us_ = 0;
#endif

    static void HeadPanTick(void* arg) {
        static_cast<CarRobotBoard*>(arg)->StepHeadPan();
    }

    void EnsureHeadPanTimer() {
        if (head_pan_timer_ != nullptr) return;
        esp_timer_create_args_t args = {};
        args.callback = &HeadPanTick;
        args.arg = this;
        args.name = "head_pan";
        ESP_ERROR_CHECK(esp_timer_create(&args, &head_pan_timer_));
    }

#ifdef CONFIG_CAR_ROBOT_CHF_STEPPER
    void InitializeHeadDrive() {
        uart_config_t config = {};
        config.baud_rate = NECK_BAUD;
        config.data_bits = UART_DATA_8_BITS;
        config.parity = UART_PARITY_DISABLE;
        config.stop_bits = UART_STOP_BITS_1;
        config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
        config.source_clk = UART_SCLK_DEFAULT;
        esp_err_t err = uart_param_config(kNeckUart, &config);
        if (err == ESP_OK) {
            err = uart_set_pin(kNeckUart, PCB2_NECK_TX_GPIO, PCB2_NECK_RX_GPIO,
                               UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
        }
        if (err == ESP_OK) {
            err = uart_driver_install(kNeckUart, 256, 0, 0, nullptr, 0);
        }
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "PCB2 UART 初始化失败：%s", esp_err_to_name(err));
            return;
        }
        EnsureHeadPanTimer();
        ESP_ERROR_CHECK(esp_timer_start_periodic(head_pan_timer_, kServoTickMs * 1000));
    }

    void StepHeadPan() {
        uint8_t rx[64];
        const int count = uart_read_bytes(kNeckUart, rx, sizeof(rx), 0);
        for (int i = 0; i < count; ++i) {
            if (!neck_receive(&neck_parser_, rx[i], NECK_STATUS)) continue;
            const uint8_t status = neck_parser_.bytes[5];
            if (status & NECK_ENABLED) {
                head_pan_current_.store(static_cast<int>(neck_parser_.bytes[3]) - 128);
                head_pitch_current_.store(static_cast<int>(neck_parser_.bytes[4]) - 128);
            }
            if (status != neck_status_) {
                neck_status_ = status;
                ESP_LOGI(TAG, "PCB2 头部控制状态：0x%02x", static_cast<unsigned>(status));
            }
        }

        const int pan = groove_.enabled()
            ? std::clamp(groove_.PanAt(esp_timer_get_time()), -15, 15)
            : head_pan_target_.load();
        uint8_t frame[NECK_FRAME_SIZE];
        const uint8_t flags = head_servos_enabled_.load() ? NECK_ENABLED : 0;
        neck_encode(frame, NECK_COMMAND, pan, head_pitch_target_.load(), flags);
        uart_tx_chars(kNeckUart, reinterpret_cast<const char*>(frame), sizeof(frame));
    }
#else
    // 俯仰角度 -> 脉宽。标定常数在 config.h（HEAD_PITCH_US_PER_DEG_MILLI）。
    static int PitchPulseFromDeg(int deg) {
        return SERVO_CENTER_US + (deg * HEAD_PITCH_US_PER_DEG_MILLI) / 1000;
    }

    // 只在 esp_timer 任务里写 PWM；HTTP/MCP 只改 target。
    // 偏航与俯仰共用这一个 20ms tick，两轴各自按 2°/tick 逼近。
    void StepHeadPan() {
        if (groove_.enabled()) {
            head_pan_target_.store(std::clamp(groove_.PanAt(esp_timer_get_time()), -15, 15));
        }
        if (head_pan_enable_pending_.exchange(false)) {
            EnableHeadServos(true);
        }
        int pan = head_pan_current_.load();
        int pitch = head_pitch_current_.load();
        const int pan_target = head_pan_target_.load();
        const int pitch_target = head_pitch_target_.load();
        if (pan == pan_target && pitch == pitch_target) return;

        const bool pan_moved = pan != pan_target;
        const bool pitch_moved = pitch != pitch_target;
        if (pan_moved) {
            pan += std::clamp(pan_target - pan, -kServoStepDeg, kServoStepDeg);
            head_pan_current_.store(pan);
        }
        if (pitch_moved) {
            pitch += std::clamp(pitch_target - pitch, -kServoStepDeg, kServoStepDeg);
            head_pitch_current_.store(pitch);
        }

        const int yaw_us = SERVO_CENTER_US + (pan * 100) / 60;
        const int pitch_us = PitchPulseFromDeg(pitch);
        SetHeadServoPulse(yaw_us, pitch_us);
        if (groove_.enabled()) {
            const int64_t now = esp_timer_get_time();
            if (now - last_groove_move_log_us_ > 500000) {
                last_groove_move_log_us_ = now;
                ESP_LOGI(TAG, "律动摆动：pan=%d yaw=%dus", pan, yaw_us);
            }
        }
        if (pan_moved && pan == pan_target) {
            ESP_LOGI(TAG, "头部偏航到位：pan=%d yaw=%dus", pan, yaw_us);
        }
        if (pitch_moved && pitch == pitch_target) {
            ESP_LOGI(TAG, "头部俯仰到位：pitch=%d pitch_us=%dus", pitch, pitch_us);
        }
    }

    static uint32_t ServoDuty(int us) {
        return (us * 16384 + 10000) / 20000;
    }

    void InitializeHeadDrive() {
        ledc_timer_config_t timer = {};
        timer.speed_mode = LEDC_LOW_SPEED_MODE;
        timer.duty_resolution = LEDC_TIMER_14_BIT;
        timer.timer_num = LEDC_TIMER_2;
        timer.freq_hz = 50;
        timer.clk_cfg = LEDC_AUTO_CLK;
        ESP_ERROR_CHECK(ledc_timer_config(&timer));

        const gpio_num_t pins[] = {SERVO_YAW_GPIO, SERVO_PITCH_GPIO};
        for (int i = 0; i < 2; ++i) {
            ledc_channel_config_t channel = {};
            channel.gpio_num = pins[i];
            channel.speed_mode = LEDC_LOW_SPEED_MODE;
            channel.channel = static_cast<ledc_channel_t>(LEDC_CHANNEL_4 + i);
            channel.timer_sel = LEDC_TIMER_2;
            channel.duty = 0;
            channel.hpoint = 0;
            ESP_ERROR_CHECK(ledc_channel_config(&channel));
        }
        ESP_LOGI(TAG, "舵机控制就绪：偏航=%d 俯仰=%d，50Hz，默认无脉冲",
                 SERVO_YAW_GPIO, SERVO_PITCH_GPIO);
    }
#endif

    void ReleaseTouch() {
        if (touch_ != nullptr) {
            esp_lcd_touch_del(touch_);
            touch_ = nullptr;
        }
        if (touch_io_ != nullptr) {
            esp_lcd_panel_io_del(touch_io_);
            touch_io_ = nullptr;
        }
    }

    void InitializeTouch() {
        esp_lcd_touch_config_t cfg = {};
        cfg.x_max = DISPLAY_NATIVE_WIDTH - 1;
        cfg.y_max = DISPLAY_NATIVE_HEIGHT - 1;
        cfg.rst_gpio_num = PIN_NUM_TOUCH_RST;
        cfg.int_gpio_num = PIN_NUM_TOUCH_INT;
        cfg.levels.reset = 0;
        cfg.levels.interrupt = 0;
        // 保留原始坐标，由显示转置的逆映射统一换算；不叠加显示 GRAM 的 gap。
        esp_lcd_panel_io_i2c_config_t io_cfg = ESP_LCD_TOUCH_IO_I2C_CST9217_CONFIG();
        io_cfg.scl_speed_hz = TOUCH_I2C_HZ;
        esp_err_t ret = esp_lcd_new_panel_io_i2c(sensor_bus_, &io_cfg, &touch_io_);
        if (ret == ESP_OK) {
            ret = esp_lcd_touch_new_i2c_cst9217(touch_io_, &cfg, &touch_);
        }
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "触摸初始化返回 %s；停止触摸验证，保留表情", esp_err_to_name(ret));
            ReleaseTouch();
            return;
        }
        BaseType_t created = xTaskCreate(
            [](void* arg) {
                auto* self = static_cast<CarRobotBoard*>(arg);
                self->RunTouchValidation();
                self->ReleaseTouch();
                vTaskDelete(nullptr);
            },
            "touch_check", 4096, this, 2, nullptr);
        if (created != pdPASS) {
            ESP_LOGE(TAG, "触摸采样任务创建失败；保留表情");
            ReleaseTouch();
            return;
        }
        ESP_LOGI(TAG, "触摸坐标验证：SDA=%d SCL=%d RST=%d INT=%d 地址=0x%02x %dHz；不触发对话",
                 SENSOR_I2C_SDA, SENSOR_I2C_SCL, PIN_NUM_TOUCH_RST, PIN_NUM_TOUCH_INT,
                 ESP_LCD_TOUCH_IO_I2C_CST9217_ADDRESS, TOUCH_I2C_HZ);
    }

    void RunTouchValidation() {
        lv_obj_t* dot = nullptr;
        lv_obj_t* label = nullptr;
        unsigned failures = 0;
        bool pressed = false;
        TickType_t last_log = 0;
        TickType_t last_frame_log = 0;
        const TickType_t started = xTaskGetTickCount();
        // 实测无触摸时旧驱动也可能拒绝帧，保留10分钟观察窗口，不使用无效坐标。
        while (failures < 5 && xTaskGetTickCount() - started < pdMS_TO_TICKS(600000)) {
            vTaskDelay(pdMS_TO_TICKS(40));
            esp_err_t ret = esp_lcd_touch_read_data(touch_);
            esp_lcd_touch_point_data_t point = {};
            uint8_t count = 0;
            if (ret == ESP_OK || ret == ESP_ERR_INVALID_RESPONSE) {
                // CST92xx 消费报告后须向 D000 写 AB；现有 waveshare 驱动缺少此应答。
                // SensorLib TouchDrvCST92xx::getTouchPoints() 使用同一应答，不关闭帧校验。
                if (ret == ESP_ERR_INVALID_RESPONSE &&
                    (last_frame_log == 0 ||
                     xTaskGetTickCount() - last_frame_log >= pdMS_TO_TICKS(1000))) {
                    uint8_t low = 0x00;
                    uint8_t frame[10] = {};
                    esp_err_t raw = esp_lcd_panel_io_tx_param(touch_io_, 0xd0, &low, 1);
                    if (raw == ESP_OK) {
                        vTaskDelay(pdMS_TO_TICKS(2));
                        raw = esp_lcd_panel_io_rx_param(touch_io_, -1, frame, sizeof(frame));
                    }
                    ESP_LOGI(TAG, "touch frame rejected=%s INT=%d", esp_err_to_name(raw),
                             gpio_get_level(PIN_NUM_TOUCH_INT));
                    if (raw == ESP_OK)
                        ESP_LOG_BUFFER_HEX_LEVEL(TAG, frame, sizeof(frame), ESP_LOG_INFO);
                    last_frame_log = xTaskGetTickCount();
                }
                const uint8_t ack[] = {0x00, 0xab};
                esp_err_t ack_ret = esp_lcd_panel_io_tx_param(touch_io_, 0xd0, ack, sizeof(ack));
                if (ack_ret != ESP_OK) {
                    ret = ack_ret;
                } else if (ret == ESP_ERR_INVALID_RESPONSE) {
                    // 记录原始帧但不解码、不绘点；有有效帧时仍由原驱动校验后取坐标。
                    failures = 0;
                    pressed = false;
                    continue;
                } else {
                    ret = esp_lcd_touch_get_data(touch_, &point, &count, 1);
                }
            }
            if (ret != ESP_OK) {
                ++failures;
                pressed = false;
                ESP_LOGW(TAG, "触摸采样返回 %s（连续 %u/5）；不使用旧坐标", esp_err_to_name(ret),
                         failures);
                continue;
            }
            failures = 0;
            if (count == 0) {
                if (pressed)
                    ESP_LOGI(TAG, "touch release");
                pressed = false;
                continue;
            }
            if (point.x >= DISPLAY_NATIVE_WIDTH || point.y >= DISPLAY_NATIVE_HEIGHT) {
                if (!pressed)
                    ESP_LOGW(TAG, "触摸原始坐标越界 (%u,%u)，预期 410x502；不裁剪或猜测缩放",
                             point.x, point.y);
                pressed = true;
                continue;
            }
            const int32_t x = LogicalXFromNativeY(point.y);
            const int32_t y = LogicalYFromNativeX(point.x);
            TickType_t now = xTaskGetTickCount();
            if (!pressed || now - last_log >= pdMS_TO_TICKS(200)) {
                ESP_LOGI(TAG, "touch raw=(%u,%u) landscape=(%ld,%ld)", point.x, point.y, (long)x,
                         (long)y);
                last_log = now;
            }
            pressed = true;
            DisplayLockGuard lock(display_);
            if (dot == nullptr) {
                dot = lv_obj_create(lv_screen_active());
                lv_obj_set_size(dot, 12, 12);
                lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
                lv_obj_set_style_bg_color(dot, lv_color_hex(0x00ffff), 0);
                lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_remove_flag(dot, LV_OBJ_FLAG_SCROLLABLE);
                label = lv_label_create(lv_screen_active());
                lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, -10);
            }
            lv_obj_set_pos(dot, x - 6, y - 6);
            lv_label_set_text_fmt(label, "Touch: %ld, %ld", (long)x, (long)y);
            lv_obj_move_foreground(dot);
            lv_obj_move_foreground(label);
        }
        ESP_LOGW(TAG, "触摸验证结束（连续总线失败=%u，最长10分钟）；表情继续运行", failures);
        DisplayLockGuard lock(display_);
        if (dot != nullptr)
            lv_obj_delete(dot);
        if (label != nullptr)
            lv_obj_delete(label);
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            if (alarm_manager_.StopRinging()) {
                // 响铃时 BOOT 单击只停闹钟，不启动对话；这是刻意行为，不是 bug，不要改回 ToggleChatState()。
                ESP_LOGI(TAG, "BOOT stopped ringing alarm; chat not started");
                return;
            }
#if CAR_ROBOT_ENABLE_WIFI
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
#else
            // 离线验证用：按 BOOT 播一段提示音，同时看口型跟随
            display_->SetEmotion("happy");
            Application::GetInstance().PlaySound(Lang::Sounds::OGG_SUCCESS);
#endif
        });
    }

    // MCP 参数缺省哨兵：PropertyList 总会把未传的参数填成默认值，
    // 用 999（超出 ±60/±22 的合法范围）表示“这次没指定这个轴”。
    static constexpr int kHeadAngleUnset = 999;

    void InitializeTools() {
        McpServer::GetInstance().AddTool(
            "self.sensor.get_climate",
            "读取车载机器人板载 SHT30 的当前温度和湿度。用户询问现在多少度、湿度多少、"
            "车内温湿度时调用。返回 JSON：valid、temperature_c（摄氏度）、"
            "humidity_percent（百分比）。数据每 2 秒更新；valid=false 表示传感器尚未就绪。",
            PropertyList(),
            [this](const PropertyList&) -> ReturnValue {
                std::lock_guard<std::mutex> lock(sensor_mutex_);
                if (!climate_valid_) {
                    return std::string("{\"valid\":false}");
                }
                char json[128];
                snprintf(json, sizeof(json),
                         "{\"valid\":true,\"temperature_c\":%.1f,\"humidity_percent\":%.1f}",
                         temperature_c_, humidity_pct_);
                return std::string(json);
            });

        McpServer::GetInstance().AddTool(
            "self.sensor.get_light",
            "读取 BH1750 环境光传感器的当前照度和屏幕亮度。用户询问现在多亮、"
            "光线如何、屏幕亮度多少时调用。返回 JSON：valid、lux（勒克斯）、"
            "brightness（当前屏幕亮度百分比）、saturated（是否达到量程上限）。",
            PropertyList(),
            [this](const PropertyList&) -> ReturnValue {
                std::lock_guard<std::mutex> lock(sensor_mutex_);
                char json[128];
                snprintf(json, sizeof(json),
                         "{\"valid\":%s,\"lux\":%.1f,\"brightness\":%d,\"saturated\":%s}",
                         lux_valid_ ? "true" : "false", lux_,
                         backlight_ ? backlight_->brightness() : 0,
                         lux_saturated_ ? "true" : "false");
                return std::string(json);
            });

        Property alarm_label("label", kPropertyTypeString, std::string(""));
        alarm_label.SetMaxLength(32);

        McpServer::GetInstance().AddTool(
            "self.alarm.set",
            "设置本地闹钟。time 使用 24 小时制 HH:MM，例如 07:30；repeat 为 once（默认，只响一次）"
            "或 daily（每天同一时间）；label 可选，最长 32 字节。最多 5 个闹钟，超过会返回 "
            "alarm_limit_reached；同一时间同一重复方式已存在时返回 duplicate_alarm。"
            "时间未同步时仍可保存，但不会触发，返回 time_synced=false、next_fire=null。",
            PropertyList({Property("time", kPropertyTypeString),
                          Property("repeat", kPropertyTypeString, std::string("once")),
                          alarm_label}),
            [this](const PropertyList& properties) -> ReturnValue {
                int hour = 0;
                int minute = 0;
                if (!AlarmManager::ParseTime(properties["time"].value<std::string>(), hour, minute)) {
                    return std::string("{\"ok\":false,\"error\":\"invalid_time\"}");
                }
                return alarm_manager_.Set(hour, minute,
                                          properties["repeat"].value<std::string>(),
                                          properties["label"].value<std::string>());
            });

        McpServer::GetInstance().AddTool(
            "self.alarm.list",
            "列出当前本地闹钟。返回 time_synced、count 和 alarms 数组；每个闹钟包含 id、time、"
            "repeat、label、next_fire。time_synced=false 表示系统时间尚未同步，所有闹钟都不会触发。",
            PropertyList(),
            [this](const PropertyList&) -> ReturnValue { return alarm_manager_.List(); });

        McpServer::GetInstance().AddTool(
            "self.alarm.cancel",
            "取消本地闹钟：给 id 取消一个，或给 time（HH:MM）取消该时间的所有闹钟；至少给一个。"
            "只删除配置；如果取消的正是当前响铃的闹钟，会同时停止本次响铃。",
            PropertyList({Property("id", kPropertyTypeInteger, 0, 0, 5),
                          Property("time", kPropertyTypeString, std::string(""))}),
            [this](const PropertyList& properties) -> ReturnValue {
                return alarm_manager_.Cancel(properties["id"].value<int>(),
                                             properties["time"].value<std::string>());
            });

        McpServer::GetInstance().AddTool(
            "self.weather.today",
            "查询今天和明天的天气（最高最低温、晴雨）。城市在局域网接口里配置。",
            PropertyList(),
            [this](const PropertyList&) -> ReturnValue {
                std::string text;
                weather_.GetSummary(text);
                return text;
            });

        McpServer::GetInstance().AddTool(
            "self.alarm.stop",
            "停止当前正在响的闹钟。只停本次响铃，不删除闹钟配置；离线时也可以让用户单击 BOOT 停止。",
            PropertyList(),
            [this](const PropertyList&) -> ReturnValue { return alarm_manager_.Stop(); });

        // 头部转向。pan / pitch 各自独立：只给一个时另一个保持不动。
        // MCP 的 PropertyList 总会填上默认值，所以用 kHeadAngleUnset 当"未指定"哨兵。
        McpServer::GetInstance().AddTool(
            "self.head.look",
            "转动头部指向某个方向。pan 是水平偏航角度（度，负=左，正=右，范围 -60..60）；"
            "pitch 是俯仰角度（度，负=低头，正=抬头，范围 -22..22）。用户说抬头、低头、"
            "点头、往上看、往下看或看向某个方向时调用。可以只给 pan 或只给 pitch，"
            "只给的轴会动，没给的轴保持原位。返回 JSON：ok、pan、pitch（均为限幅后的目标值）。",
            PropertyList({Property("pan", kPropertyTypeInteger, kHeadAngleUnset),
                          Property("pitch", kPropertyTypeInteger, kHeadAngleUnset)}),
            [this](const PropertyList& properties) -> ReturnValue {
                const int pan_in = properties["pan"].value<int>();
                const int pitch_in = properties["pitch"].value<int>();
                const bool want_pan = pan_in != kHeadAngleUnset;
                const bool want_pitch = pitch_in != kHeadAngleUnset;
                if (!want_pan && !want_pitch) {
                    return std::string("{\"ok\":false,\"error\":\"no_angle\"}");
                }
                SetGrooveEnabled(false);  // 手动转头优先，律动让位
                if (want_pan) {
                    SetHeadPanTarget(
                        std::clamp(pan_in, -HEAD_SERVO_PAN_LIMIT_DEG, HEAD_SERVO_PAN_LIMIT_DEG));
                }
                if (want_pitch) {
                    SetHeadPitchTarget(std::clamp(pitch_in, -HEAD_SERVO_PITCH_LIMIT_DEG,
                                                  HEAD_SERVO_PITCH_LIMIT_DEG));
                }
                char json[96];
                snprintf(json, sizeof(json), "{\"ok\":true,\"pan\":%d,\"pitch\":%d}",
                         head_pan_target_.load(), head_pitch_target_.load());
                return std::string(json);
            });
    }

public:
    CarRobotBoard() : boot_button_(BOOT_BUTTON_GPIO) {
        boot_us_ = esp_timer_get_time();
        // 功放使能：MAX98357A 的 SD 脚，拉高才出声
        gpio_config_t pa = {};
        pa.pin_bit_mask = 1ULL << AUDIO_CODEC_PA_PIN;
        pa.mode = GPIO_MODE_OUTPUT;
        gpio_config(&pa);
        gpio_set_level(AUDIO_CODEC_PA_PIN, 1);

        InitializeI2c();
        InitializeSpi();
        InitializeDisplay();
        alarm_manager_.Load();
#if CAR_ROBOT_ENABLE_TOUCH
        InitializeTouch();
#else
        ESP_LOGI(TAG, "触摸未接线，跳过初始化");
#endif
        InitializeButtons();
        InitializeTools();
        InitializeHeadDrive();
#ifdef CONFIG_CAR_ROBOT_DISPLAY_DIAGNOSTICS
        display_->StartDiag();
#endif
        Application::GetInstance().GetAudioService().SetInputMonitor(
            [this](const int16_t* data, size_t samples, int channels) {
                groove_.OnAudio(data, samples, channels);
            });
        groove_.SetGate([]() {
            auto& app = Application::GetInstance();
            return app.GetDeviceState() == kDeviceStateIdle && !app.IsVoiceDetected();
        });
        GetBacklight()->RestoreBrightness();
        InitializeBh1750();
        weather_.Init();
    }

    void StartNetwork() override {
        WifiBoard::StartNetwork();
        lan_api_.StartWhenConnected();
        weather_.StartAutoLocate();
    }

    AlarmManager* GetAlarmManager() override { return &alarm_manager_; }

    WeatherService* GetWeather() override { return &weather_; }

    bool IsGrooveEnabled() override { return groove_.enabled(); }

    void SetGrooveEnabled(bool enable) override {
        groove_.Enable(enable);
        if (enable) {
#ifdef CONFIG_CAR_ROBOT_CHF_STEPPER
            EnableHeadServos(true);
#else
            if (!head_servos_enabled_.load()) head_pan_enable_pending_.store(true);
            EnsureHeadPanTimer();
            if (!esp_timer_is_active(head_pan_timer_)) {
                ESP_ERROR_CHECK(esp_timer_start_periodic(head_pan_timer_, kServoTickMs * 1000));
            }
#endif
        } else {
            head_pan_target_.store(0);
        }
    }

    int GetHeadPanAngle() override { return head_pan_current_.load(); }

    int GetHeadPitchAngle() override { return head_pitch_current_.load(); }

    void SetHeadPitchTarget(int pitch_deg) override {
        const int pitch = std::clamp(pitch_deg, -HEAD_SERVO_PITCH_LIMIT_DEG, HEAD_SERVO_PITCH_LIMIT_DEG);
#ifdef CONFIG_CAR_ROBOT_CHF_STEPPER
        head_pitch_target_.store(pitch);
        EnableHeadServos(true);
#else
        if (pitch == head_pitch_target_.load()) {
            return;  // 相同目标不重复驱动
        }
        head_pitch_target_.store(pitch);
        if (!head_servos_enabled_.load()) {
            head_pan_enable_pending_.store(true);
        }
        EnsureHeadPanTimer();
        if (!esp_timer_is_active(head_pan_timer_)) {
            ESP_ERROR_CHECK(esp_timer_start_periodic(head_pan_timer_, kServoTickMs * 1000));
        }
        ESP_LOGI(TAG, "头部俯仰目标：pitch=%d", pitch);
#endif
    }

    void SetHeadPanTarget(int pan_deg) override {
        const int pan = std::clamp(pan_deg, -HEAD_SERVO_PAN_LIMIT_DEG, HEAD_SERVO_PAN_LIMIT_DEG);
#ifdef CONFIG_CAR_ROBOT_CHF_STEPPER
        head_pan_target_.store(pan);
        EnableHeadServos(true);
#else
        if (pan == head_pan_target_.load()) {
            return;  // 相同目标不重复驱动
        }
        head_pan_target_.store(pan);
        if (!head_servos_enabled_.load()) {
            head_pan_enable_pending_.store(true);
        }
        EnsureHeadPanTimer();
        if (!esp_timer_is_active(head_pan_timer_)) {
            ESP_ERROR_CHECK(esp_timer_start_periodic(head_pan_timer_, kServoTickMs * 1000));
        }
        ESP_LOGI(TAG, "头部偏航目标：pan=%d", pan);
#endif
    }

    // 局域网控制要求随时收得到 UDP 广播发现包，并且 HTTP 查询要低延迟。
    // WIFI_PS_MAX_MODEM 会漏掉广播帧、单播也要等下一次唤醒，因此车载板固定不省电。
    void SetPowerSaveLevel(PowerSaveLevel level) override {
        (void)level;
        WifiBoard::SetPowerSaveLevel(PowerSaveLevel::PERFORMANCE);
    }

    void EnableHeadServos(bool enable) override {
        head_servos_enabled_.store(enable);
#ifndef CONFIG_CAR_ROBOT_CHF_STEPPER
        if (enable) {
            // 上电即回中：物理位置与记录同步归零，后续从中心开始逼近。
            SetHeadServoPulse(SERVO_CENTER_US, SERVO_CENTER_US);
            head_pan_current_.store(0);
            head_pitch_current_.store(0);
        } else {
            ESP_ERROR_CHECK(ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_4, 0));
            ESP_ERROR_CHECK(ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_5, 0));
        }
#endif
    }

#ifndef CONFIG_CAR_ROBOT_CHF_STEPPER
    void SetHeadServoPulse(int yaw_us, int pitch_us) override {
        if (!head_servos_enabled_.load()) {
            return;
        }
        ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_4,
                                     ServoDuty(std::clamp(yaw_us, SERVO_MIN_US, SERVO_MAX_US))));
        ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_4));
        ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_5,
                                     ServoDuty(std::clamp(pitch_us, SERVO_MIN_US, SERVO_MAX_US))));
        ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_5));
    }
#endif

    AudioCodec* GetAudioCodec() override {
        static CarRobotAudioCodec audio_codec(
            AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT,
            I2S_STD_SLOT_LEFT,
            AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN,
            I2S_STD_SLOT_BOTH);   // 双麦左右分列，用来做声源定位
        return &audio_codec;
    }

    bool GetMotion(float accel[3], float gyro[3]) override {
        std::lock_guard<std::mutex> lock(motion_mutex_);
        if (!motion_valid_) {
            return false;
        }
        for (int i = 0; i < 3; ++i) {
            accel[i] = accel_[i];
            gyro[i] = gyro_[i];
        }
        return true;
    }

    bool GetClimate(float& temperature, float& humidity) override {
        std::lock_guard<std::mutex> lock(sensor_mutex_);
        if (!climate_valid_) {
            return false;
        }
        temperature = temperature_c_;
        humidity = humidity_pct_;
        return true;
    }

    std::string GetSensorSummary() override {
        std::lock_guard<std::mutex> lock(sensor_mutex_);
        return sensor_summary_;
    }

    void OnClockTick() override { alarm_manager_.OnClockTick(); }

    bool IsAlarmRinging() override { return alarm_manager_.IsRinging(); }

    Display* GetDisplay() override { return display_; }

    Backlight* GetBacklight() override { return backlight_; }
};

DECLARE_BOARD(CarRobotBoard);
