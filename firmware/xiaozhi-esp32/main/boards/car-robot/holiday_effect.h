#pragma once

#include <lvgl.h>
#include <cstdint>

class FaceView;

// 节日主题特效：只在系统时间已同步、设备处于空闲时触发。
// 目前只做公历元旦、国庆、圣诞；农历节日以后按日期表扩展，
// 这里不做农历算法。
class HolidayEffect {
public:
    HolidayEffect(lv_obj_t* screen, FaceView* face);
    ~HolidayEffect();

    // 运行期手动入口预留：以后可接 MCP / HTTP 的 /api/holiday。
    // 本轮不实现，避免绕过日期判定和恢复路径。
    // bool TriggerForTest(int holiday_id);

private:
    enum class Holiday { None, NewYear, NationalDay, Christmas };
    enum class ParticleStyle { Confetti, Sparkle, Snow };

    struct Theme {
        Holiday id;
        const char* text;
        uint32_t accent;
        uint32_t secondary;
        ParticleStyle style;
        int group_count;
        int parts_per_group;
    };

    struct Group {
        int first;
        int count;
        float x;
        float y;
        float vx;
        float vy;
        float angle;
        float spin;
        float phase;
        uint32_t color;
        ParticleStyle style;
    };

    void OnTimer();
    void UpdateDate();
    void Activate(const Theme& theme, bool play_intro);
    void Deactivate();
    void ConfigureParticles(const Theme& theme);
    void StepParticles(float dt);
    static const Theme* ThemeAt(int index);
    static const Theme* ThemeForDate(int month, int day);
    void TestTick();

    lv_obj_t* screen_;
    FaceView* face_;
    lv_obj_t* label_ = nullptr;
    lv_obj_t* particles_[24] = {};
    int16_t particle_w_[24] = {};
    int16_t particle_h_[24] = {};
    Group groups_[24] = {};
    int group_count_ = 0;
    int active_ticks_ = 0;
    bool active_ = false;
    Holiday current_ = Holiday::None;
    int last_year_ = -1;
    int last_yday_ = -1;
    int test_step_ = -1;
    int test_round_ = 0;
    int test_ticks_ = 0;
    lv_timer_t* timer_ = nullptr;
};
