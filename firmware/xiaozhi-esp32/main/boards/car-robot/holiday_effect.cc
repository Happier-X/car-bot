#include "holiday_effect.h"
#include "application.h"
#include "config.h"
#include "face_view.h"

#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>

#include <algorithm>
#include <cmath>
#include <ctime>

namespace {
constexpr uint32_t kFaceColor = 0xf2f6ff;
constexpr int kParticleMax = 24;


}  // namespace

HolidayEffect::HolidayEffect(lv_obj_t* screen, FaceView* face)
    : screen_(screen), face_(face) {
    for (int i = 0; i < kParticleMax; ++i) {
        auto* object = lv_obj_create(screen_);
        lv_obj_remove_style_all(object);
        lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(object, LV_RADIUS_CIRCLE, 0);
        lv_obj_remove_flag(object, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE |
                                                               LV_OBJ_FLAG_SCROLLABLE));
        lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
        particles_[i] = object;
    }

    label_ = lv_label_create(screen_);
    lv_obj_remove_flag(label_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(label_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_width(label_, lv_obj_get_width(screen_) - 60);
    lv_obj_set_height(label_, 24);
    lv_label_set_long_mode(label_, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_all(label_, 0, 0);
    lv_obj_align(label_, LV_ALIGN_TOP_MID, 0, 77);

    timer_ = lv_timer_create([](lv_timer_t* timer) {
        static_cast<HolidayEffect*>(lv_timer_get_user_data(timer))->OnTimer();
#if CAR_ROBOT_HOLIDAY_TEST_CYCLE
    }, 100, this);
#else
    }, 1000, this);
#endif
}

HolidayEffect::~HolidayEffect() {
    if (timer_ != nullptr) {
        lv_timer_delete(timer_);
    }
    if (label_ != nullptr) {
        lv_obj_delete(label_);
    }
    for (auto* object : particles_) {
        if (object != nullptr) {
            lv_obj_delete(object);
        }
    }
}

void HolidayEffect::OnTimer() {
#if CAR_ROBOT_HOLIDAY_TEST_CYCLE
    TestTick();
    return;
#endif
    if (!active_) {
        UpdateDate();
        return;
    }
    StepParticles(0.1f);
    if (++active_ticks_ < 10) {
        return;
    }
    active_ticks_ = 0;
    UpdateDate();
}

void HolidayEffect::UpdateDate() {
    time_t now = time(nullptr);
    struct tm tm_now;
    if (localtime_r(&now, &tm_now) == nullptr || tm_now.tm_year < 2025 - 1900) {
        if (active_) {
            Deactivate();
        }
        return;
    }

    const Theme* theme = ThemeForDate(tm_now.tm_mon + 1, tm_now.tm_mday);
    if (theme == nullptr) {
        if (active_) {
            Deactivate();
        }
        return;
    }

    if (active_ && current_ == theme->id) {
        return;
    }

    if (Application::GetInstance().GetDeviceState() != kDeviceStateIdle) {
        return;
    }

    const bool first_today =
        last_year_ != tm_now.tm_year || last_yday_ != tm_now.tm_yday;
    last_year_ = tm_now.tm_year;
    last_yday_ = tm_now.tm_yday;
    Activate(*theme, first_today);
}

void HolidayEffect::Activate(const Theme& theme, bool play_intro) {
    current_ = theme.id;
    active_ = true;
    active_ticks_ = 0;

    lv_label_set_text(label_, theme.text);
    lv_obj_set_style_text_color(label_, lv_color_hex(theme.accent), 0);
    lv_obj_remove_flag(label_, LV_OBJ_FLAG_HIDDEN);

    ConfigureParticles(theme);
    ESP_LOGI("HolidayEffect", "节日特效：%s（粒子 %d）", theme.text, group_count_);
    if (face_ != nullptr) {
        face_->SetAccentColor(lv_color_hex(theme.accent), true);
        if (play_intro) {
            face_->SetEmotion("happy");
        }
    }
    lv_timer_set_period(timer_, 100);
}

void HolidayEffect::Deactivate() {
    if (!active_) {
        return;
    }
    ESP_LOGI("HolidayEffect", "节日特效结束");
    active_ = false;
    current_ = Holiday::None;
    group_count_ = 0;
    active_ticks_ = 0;

    lv_obj_add_flag(label_, LV_OBJ_FLAG_HIDDEN);
    for (auto* object : particles_) {
        lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
    }
    if (face_ != nullptr) {
        face_->SetAccentColor(lv_color_hex(kFaceColor), false);
    }
#if !CAR_ROBOT_HOLIDAY_TEST_CYCLE
    lv_timer_set_period(timer_, 1000);
#endif
}

void HolidayEffect::ConfigureParticles(const Theme& theme) {
    for (auto* object : particles_) {
        lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
    }

    group_count_ = std::min(theme.group_count, kParticleMax);
    int cursor = 0;
    for (int i = 0; i < group_count_; ++i) {
        Group& group = groups_[i];
        group.first = cursor;
        group.count = theme.parts_per_group;
        group.style = theme.style;
        group.y = 112 + static_cast<float>(esp_random() % 270);
        const bool left = (i % 2) == 0;
        group.x = left ? 12.0f + static_cast<float>(esp_random() % 46)
                       : 444.0f + static_cast<float>(esp_random() % 46);
        const float direction = left ? 1.0f : -1.0f;
        group.phase = (esp_random() % 1000) / 1000.0f * 6.2831853f;
        group.angle = static_cast<float>(esp_random() % 3600);
        group.spin = 0;
        group.color = (esp_random() % 3 == 0) ? theme.secondary : theme.accent;

        if (theme.style == ParticleStyle::Confetti) {
            group.vx = direction * (2.0f + static_cast<float>(esp_random() % 5));
            group.vy = 8.0f + static_cast<float>(esp_random() % 10);
            group.spin = static_cast<float>((esp_random() % 401) + 200);
            if (esp_random() % 4 == 0) {
                group.color = 0xFF8A65;
            }
        } else if (theme.style == ParticleStyle::Sparkle) {
            group.vx = direction * (1.0f + static_cast<float>(esp_random() % 3));
            group.vy = 6.0f + static_cast<float>(esp_random() % 7);
            group.color = theme.secondary;
        } else {
            group.vx = direction * (1.0f + static_cast<float>(esp_random() % 3));
            group.vy = 4.0f + static_cast<float>(esp_random() % 6);
            group.color = (esp_random() % 4 == 0) ? theme.secondary : theme.accent;
        }

        for (int part = 0; part < group.count && cursor < kParticleMax; ++part, ++cursor) {
            auto* object = particles_[cursor];
            int width = 6;
            int height = 6;
            int radius = 1;
            int angle = 0;
            if (theme.style == ParticleStyle::Confetti) {
                if (i % 5 == 0) {
                    width = 4;
                    height = 4;
                    radius = LV_RADIUS_CIRCLE;
                } else {
                    width = 3 + static_cast<int>(esp_random() % 6);
                    height = 4 + static_cast<int>(esp_random() % 8);
                }
            } else if (theme.style == ParticleStyle::Sparkle) {
                if (part == 0) {
                    width = 16;
                    height = 2;
                } else if (part == 1) {
                    width = 2;
                    height = 16;
                } else {
                    width = 4;
                    height = 4;
                    radius = LV_RADIUS_CIRCLE;
                }
            } else {
                width = 18;
                height = 2;
                angle = part * 600;
            }
            particle_w_[cursor] = static_cast<int16_t>(width);
            particle_h_[cursor] = static_cast<int16_t>(height);
            lv_obj_set_size(object, width, height);
            lv_obj_set_style_radius(object, radius, 0);
            lv_obj_set_style_bg_color(object, lv_color_hex(group.color), 0);
            lv_obj_set_style_bg_opa(object, 200, 0);
            lv_obj_set_style_transform_rotation(object, angle, 0);
            lv_obj_set_pos(object, static_cast<int>(group.x) - width / 2,
                           static_cast<int>(group.y) - height / 2);
            lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void HolidayEffect::StepParticles(float dt) {
    if (!active_ ||
        Application::GetInstance().GetDeviceState() != kDeviceStateIdle) {
        return;
    }

    const uint64_t now_ms = static_cast<uint64_t>(esp_timer_get_time() / 1000);
    for (int i = 0; i < group_count_; ++i) {
        Group& group = groups_[i];
        group.x += group.vx * dt;
        group.y += group.vy * dt;
        if (group.y > 405) {
            group.y = 105;
            group.x = (esp_random() % 2) == 0
                          ? 12.0f + static_cast<float>(esp_random() % 46)
                          : 444.0f + static_cast<float>(esp_random() % 46);
        }
        if (group.x < 6.0f) {
            group.x = 6.0f;
            group.vx = std::fabs(group.vx);
        } else if (group.x > 496.0f) {
            group.x = 496.0f;
            group.vx = -std::fabs(group.vx);
        }

        if (group.style == ParticleStyle::Confetti) {
            group.angle += group.spin * dt;
        }
        const float twinkle = 0.5f + 0.5f * std::sin(now_ms * 0.0021f + group.phase);
        for (int part = 0; part < group.count; ++part) {
            const int index = group.first + part;
            auto* object = particles_[index];
            lv_obj_set_pos(object, static_cast<int>(group.x) - particle_w_[index] / 2,
                           static_cast<int>(group.y) - particle_h_[index] / 2);
            if (group.style == ParticleStyle::Confetti) {
                lv_obj_set_style_transform_rotation(object, static_cast<int>(group.angle), 0);
            } else {
                lv_obj_set_style_bg_opa(object,
                                        static_cast<lv_opa_t>(115 + 140 * twinkle), 0);
            }
        }
    }
}

void HolidayEffect::TestTick() {
#if CAR_ROBOT_HOLIDAY_TEST_CYCLE
    if (Application::GetInstance().GetDeviceState() != kDeviceStateIdle) {
        if (active_) {
            Deactivate();
        }
        return;
    }

    if (test_step_ < 0) {
        test_step_ = 0;
        test_ticks_ = 0;
    }

    if (test_step_ < 3) {
        if (!active_) {
            const Theme* theme = ThemeAt(test_step_);
            if (theme != nullptr) {
                Activate(*theme, true);
            }
        } else {
            StepParticles(0.1f);
        }
        if (++test_ticks_ >= 80) {
            test_step_++;
            test_ticks_ = 0;
            if (active_) {
                Deactivate();
            }
        }
        return;
    }

    if (test_step_ == 3) {
        if (active_) {
            Deactivate();
        }
        if (++test_ticks_ >= 20) {
            test_ticks_ = 0;
            if (++test_round_ >= 2) {
                test_step_ = 4;
                lv_timer_set_period(timer_, 1000);
            } else {
                test_step_ = 0;
            }
        }
        return;
    }

    if (active_) {
        Deactivate();
    }
#endif
}
const HolidayEffect::Theme* HolidayEffect::ThemeAt(int index) {
    static constexpr Theme themes[] = {
        {Holiday::NewYear, "新年快乐·万事顺意", 0xE5484D, 0xFFD166, ParticleStyle::Confetti, 20, 1},
        {Holiday::NationalDay, "国庆快乐·山河锦绣", 0xD7263D, 0xFFC857, ParticleStyle::Sparkle, 8, 3},
        {Holiday::Christmas, "圣诞快乐·平安喜乐", 0xBFEDE5, 0xF2C14E, ParticleStyle::Snow, 8, 3},
    };
    if (index < 0 || index >= 3) {
        return nullptr;
    }
    return &themes[index];
}

const HolidayEffect::Theme* HolidayEffect::ThemeForDate(int month, int day) {
#if CAR_ROBOT_HOLIDAY_TEST_DAY == 101
    (void)month;
    (void)day;
    return ThemeAt(0);
#elif CAR_ROBOT_HOLIDAY_TEST_DAY == 1001
    (void)month;
    (void)day;
    return ThemeAt(1);
#elif CAR_ROBOT_HOLIDAY_TEST_DAY == 1225
    (void)month;
    (void)day;
    return ThemeAt(2);
#elif CAR_ROBOT_HOLIDAY_TEST_DAY != 0
#error "CAR_ROBOT_HOLIDAY_TEST_DAY must be 0, 101, 1001 or 1225"
#else
    if (month == 1 && day == 1) return ThemeAt(0);
    if (month == 10 && day == 1) return ThemeAt(1);
    if (month == 12 && day == 25) return ThemeAt(2);
    return nullptr;
#endif
}
