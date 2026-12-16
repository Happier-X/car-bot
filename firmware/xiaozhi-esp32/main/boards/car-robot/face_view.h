#pragma once

#include <lvgl.h>
#include <cstdint>
#include <string_view>

class FaceView {
public:
    explicit FaceView(lv_obj_t* screen);
    ~FaceView();
    bool SetEmotion(std::string_view name);
    void SetAccentColor(lv_color_t color, bool enabled);

private:
    enum class Mood { Idle, Listening, Thinking, Speaking, Happy, Surprised, Sad, Angry, Sleepy, Asleep, Error };
    struct Eye {
        lv_obj_t* body;
        lv_obj_t* pupil;
        lv_obj_t* glint;
        lv_obj_t* glint_small;
        lv_obj_t* lid;
        int radius = -1;
    };
    struct Pose {
        float open = 1;
        float crescent = 0;
        float pupil = 1;
        float gaze_x = 0;
        float gaze_y = 0;
    };

    lv_obj_t* root_;
    Eye eyes_[2];
    lv_obj_t* mouth_;
    lv_obj_t* mouth_arc_;
    lv_obj_t* dots_[3];
    lv_timer_t* timer_;
    Pose pose_;
    Mood base_ = Mood::Idle;
    Mood overlay_ = Mood::Idle;
    int overlay_priority_ = 0;
    uint64_t overlay_until_ = 0;
    uint64_t last_request_ = 0;
    uint64_t last_tick_ = 0;
    uint64_t idle_since_ = 0;
    uint64_t next_gaze_ = 0;
    uint64_t next_blink_ = 0;
    uint64_t blink_start_ = 0;
    unsigned blink_frames_ = 0;
    uint64_t blink_max_gap_ = 0;
    float gaze_target_x_ = 0;
    float gaze_target_y_ = 0;
    float prev_accel_[3] = {0, 0, 0};
    bool motion_ready_ = false;
    int64_t motion_sample_us_ = 0;
    unsigned motion_baseline_samples_ = 0;
    float accel_baseline_[3] = {0, 0, 0};
    float turn_baseline_ = 0;
    uint64_t jolt_until_ = 0;
    float lean_ = 0;
    float turn_ = 0;
    float pitch_ = 0;
    float sound_gaze_ = 0;
    float sound_side_ = 0;
    uint64_t sound_until_ = 0;
    float mouth_level_ = 0;

    void Tick();
};
