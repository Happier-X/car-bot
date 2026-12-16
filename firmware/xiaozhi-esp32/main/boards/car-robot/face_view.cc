#include "face_view.h"
#include "application.h"
#include "audio_codec.h"
#include "board.h"

#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
constexpr uint32_t kFaceColor = 0xf2f6ff;

lv_obj_t* Shape(lv_obj_t* parent, int width, int height, uint32_t color, int radius) {
    auto* object = lv_obj_create(parent);
    lv_obj_remove_style_all(object);
    lv_obj_set_size(object, width, height);
    lv_obj_set_style_bg_color(object, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(object, radius, 0);
    lv_obj_remove_flag(object, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    return object;
}
}

FaceView::FaceView(lv_obj_t* screen) {
    root_ = Shape(screen, 502, 410, 0, 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, 0);
    for (auto& eye : eyes_) {
        eye.body = Shape(root_, 128, 150, kFaceColor, 64);
        lv_obj_set_style_clip_corner(eye.body, true, 0);
        eye.pupil = Shape(eye.body, 56, 56, 0x07090d, LV_RADIUS_CIRCLE);
        eye.glint = Shape(eye.pupil, 9, 9, kFaceColor, LV_RADIUS_CIRCLE);
        lv_obj_set_pos(eye.glint, 10, 9);
        eye.glint_small = Shape(eye.pupil, 4, 4, kFaceColor, LV_RADIUS_CIRCLE);
        lv_obj_set_pos(eye.glint_small, 34, 34);
        lv_obj_set_style_bg_opa(eye.glint_small, LV_OPA_40, 0);
        eye.lid = Shape(eye.body, 160, 150, 0, LV_RADIUS_CIRCLE);
    }
    mouth_ = Shape(root_, 88, 12, kFaceColor, LV_RADIUS_CIRCLE);
    lv_obj_set_pos(mouth_, 207, 294);
    mouth_arc_ = lv_arc_create(root_);
    lv_obj_remove_style_all(mouth_arc_);
    lv_obj_set_size(mouth_arc_, 88, 58);
    lv_obj_set_pos(mouth_arc_, 207, 267);
    lv_obj_set_style_arc_color(mouth_arc_, lv_color_hex(kFaceColor), LV_PART_MAIN);
    lv_obj_set_style_arc_width(mouth_arc_, 10, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(mouth_arc_, true, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(mouth_arc_, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(mouth_arc_, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_remove_flag(mouth_arc_, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    lv_obj_add_flag(mouth_arc_, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < 3; ++i) {
        dots_[i] = Shape(root_, 7, 7, 0x57e6d0, LV_RADIUS_CIRCLE);
        lv_obj_set_pos(dots_[i], 231 + 17 * i, 338);
        lv_obj_add_flag(dots_[i], LV_OBJ_FLAG_HIDDEN);
    }
    last_tick_ = esp_timer_get_time() / 1000;
    idle_since_ = last_tick_;
    next_blink_ = last_tick_ + 2600;
    next_gaze_ = last_tick_ + 1100;
    timer_ = lv_timer_create([](lv_timer_t* timer) {
        static_cast<FaceView*>(lv_timer_get_user_data(timer))->Tick();
    }, 80, this);
    Tick();
    ESP_LOGI("FaceView", "矢量表情已启动：双眼、瞳孔、眨眼与注视，局部刷新");
}

FaceView::~FaceView() {
    lv_timer_delete(timer_);
    lv_obj_delete(root_);
}

void FaceView::SetAccentColor(lv_color_t color, bool enabled) {
    const lv_color_t tint = enabled ? color : lv_color_hex(kFaceColor);
    for (auto& eye : eyes_) {
        lv_obj_set_style_bg_color(eye.glint, tint, 0);
        lv_obj_set_style_bg_color(eye.glint_small, tint, 0);
        lv_obj_set_style_border_width(eye.body, enabled ? 2 : 0, 0);
        lv_obj_set_style_border_color(eye.body, tint, 0);
        lv_obj_set_style_border_opa(eye.body, LV_OPA_COVER, 0);
    }
    lv_obj_set_style_bg_color(mouth_, tint, 0);
    lv_obj_set_style_arc_color(mouth_arc_, tint, LV_PART_MAIN);
}

bool FaceView::SetEmotion(std::string_view name) {
    struct Entry { std::string_view name; Mood mood; int duration; int priority; };
    static constexpr Entry entries[] = {
        {"neutral", Mood::Idle, 0, 0}, {"idle", Mood::Idle, 0, 0},
        {"listening", Mood::Listening, 0, 0}, {"thinking", Mood::Thinking, 15000, 4},
        {"confused", Mood::Thinking, 15000, 4}, {"speaking", Mood::Speaking, 0, 0},
        {"happy", Mood::Happy, 1700, 8}, {"laughing", Mood::Happy, 1700, 8},
        {"funny", Mood::Happy, 1700, 8}, {"loving", Mood::Happy, 1700, 8},
        {"silly", Mood::Happy, 1700, 8}, {"delicious", Mood::Happy, 1700, 8},
        {"relaxed", Mood::Happy, 1700, 8}, {"confident", Mood::Idle, 0, 0},
        {"winking", Mood::Happy, 1700, 8}, {"pet", Mood::Happy, 1500, 9},
        {"surprised", Mood::Surprised, 950, 8}, {"shocked", Mood::Surprised, 950, 8},
        {"sad", Mood::Sad, 2200, 8}, {"crying", Mood::Sad, 2200, 8},
        {"angry", Mood::Angry, 1800, 8}, {"sleepy", Mood::Sleepy, 0, 0},
        {"asleep", Mood::Asleep, 0, 0}, {"error", Mood::Error, 2400, 10},
        {"warning", Mood::Error, 2400, 10}, {"cancel", Mood::Error, 2400, 10}
    };
    const auto now = static_cast<uint64_t>(esp_timer_get_time() / 1000);
    for (const auto& entry : entries) {
        if (entry.name != name) continue;
        if (entry.duration == 0) {
            base_ = entry.mood;
        } else {
            if (now < overlay_until_ && (entry.priority < overlay_priority_ ||
                now - last_request_ < (entry.mood == overlay_ ? 400 : 220))) return true;
            overlay_ = entry.mood;
            overlay_priority_ = entry.priority;
            overlay_until_ = now + entry.duration;
            last_request_ = now;
        }
        idle_since_ = now;
        if (name == "winking") next_blink_ = now;
        ESP_LOGI("FaceView", "表情请求：%.*s", static_cast<int>(name.size()), name.data());
        return true;
    }
    return false;
}

void FaceView::Tick() {
    const auto now = static_cast<uint64_t>(esp_timer_get_time() / 1000);
    const auto tick_gap = now - last_tick_;
    const float dt = std::min(tick_gap / 1000.0f, 0.2f);
    last_tick_ = now;
    auto activity = Application::GetInstance().GetDeviceState();
    auto mood = base_;
    if (activity == kDeviceStateListening) mood = Mood::Listening;
    else if (activity == kDeviceStateConnecting) mood = Mood::Thinking;
    else if (activity == kDeviceStateSpeaking) mood = Mood::Speaking;
    // 静置不自动入睡：没有可靠的唤醒路径前，长时间无交互只会让脸停在半闭状态。

    // 驾驶反馈：当前安装方向绕 Y 轴左右转，X/Z 相对静止重力基准映射横向/上下。
    auto& board = Board::GetInstance();
    auto* codec = board.GetAudioCodec();
    float accel[3];
    float gyro[3];
    int64_t sample_us = 0;
    if (board.GetMotion(accel, gyro, &sample_us)) {
        const bool fresh = sample_us != motion_sample_us_;
        motion_sample_us_ = sample_us;
        if (!motion_ready_) {
            std::memcpy(prev_accel_, accel, sizeof(prev_accel_));
            motion_ready_ = true;
        }
        const float dx = accel[0] - prev_accel_[0];
        const float dy = accel[1] - prev_accel_[1];
        const float dz = accel[2] - prev_accel_[2];
        std::memcpy(prev_accel_, accel, sizeof(prev_accel_));
        // 上电保持静止：前 8 次有效读取取均值，扣除安装角度和陀螺静态偏置。
        if (motion_baseline_samples_ < 8) {
            if (fresh) {
                const float weight = 1.0f / ++motion_baseline_samples_;
                for (int axis = 0; axis < 3; ++axis) {
                    accel_baseline_[axis] += (accel[axis] - accel_baseline_[axis]) * weight;
                }
                turn_baseline_ += (gyro[1] - turn_baseline_) * weight;
            }
        } else {
            const float jolt = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (jolt > 0.55f) {
                jolt_until_ = now + 700;
                ESP_LOGI("FaceView", "驾驶反馈：冲击 %.2fg → 惊讶", jolt);
            }
            const float smooth = std::min(dt * 8, 1.0f);
            lean_ += (std::clamp((accel[0] - accel_baseline_[0]) * 1.8f, -0.8f, 0.8f) - lean_) * smooth;
            turn_ += (std::clamp((gyro[1] - turn_baseline_) / 65.0f, -1.25f, 1.25f) - turn_) * smooth;
            // Z 随前后倾斜变化；正负方向尚需按实际屏幕摆放验证。
            pitch_ += (std::clamp((accel[2] - accel_baseline_[2]) * 2.6f, -1.0f, 1.0f) - pitch_) * smooth;
        }
    } else {
        motion_ready_ = false;  // 恢复后的第一个样本只作为差分起点。
        const float decay = 1 - std::min(dt * 6, 1.0f);
        lean_ *= decay;
        turn_ *= decay;
        pitch_ *= decay;
    }
    const bool driving_mood = mood == Mood::Idle || mood == Mood::Listening || mood == Mood::Speaking;
    if (driving_mood && now < jolt_until_ && now >= overlay_until_) {
        overlay_ = Mood::Surprised;
        overlay_priority_ = 7;
        overlay_until_ = jolt_until_;
    }
    // 先更新冲击 overlay，再选本帧情绪；已有特殊表情保持优先，不被冲击抢占。
    if (now < overlay_until_) mood = overlay_;

    // 声源定位：哪边响就往哪边看，响完再保持一段时间，别刚看上就飘走
    const float balance = codec != nullptr ? codec->mic_balance() : 0;
    if (std::abs(balance) > 0.25f) {
        sound_gaze_ = std::clamp(balance * 1.3f, -1.0f, 1.0f);
        sound_until_ = now + 1200;
        if (balance * sound_side_ <= 0) {
            ESP_LOGI("FaceView", "声源换向：能量差 %.2f → 看向%s", balance, balance > 0 ? "右" : "左");
        }
        sound_side_ = balance;
    }

    if (now >= next_gaze_) {
        gaze_target_x_ = (static_cast<int>(esp_random() % 161) - 80) / 100.0f;
        gaze_target_y_ = (static_cast<int>(esp_random() % 81) - 40) / 100.0f;
        next_gaze_ = now + 1100 + esp_random() % 2400;
    }
    Pose target;
    target.gaze_x = gaze_target_x_ * 0.45f;
    target.gaze_y = gaze_target_y_;
    if (mood == Mood::Listening) { target.open = 1.03f; target.pupil = 1.05f; }
    if (mood == Mood::Thinking) { target.open = 0.9f; target.gaze_x = -0.55f; target.gaze_y = -0.45f; }
    if (mood == Mood::Speaking) target.open = 0.94f;
    if (mood == Mood::Happy) { target.crescent = 1; target.gaze_y = -0.15f; }
    if (mood == Mood::Surprised) { target.open = 1.16f; target.pupil = 0.72f; }
    if (mood == Mood::Sad) { target.open = 0.65f; target.gaze_y = 0.55f; }
    if (mood == Mood::Angry) { target.open = 0.6f; target.pupil = 0.88f; }
    if (mood == Mood::Sleepy) { target.open = 0.5f; target.gaze_y = 0.4f; }
    if (mood == Mood::Asleep) { target.open = 0.04f; target.gaze_x = 0; target.gaze_y = 0; }
    if (mood == Mood::Error) { target.open = 0.55f; target.gaze_x = 0; target.gaze_y = 0; }
    // 普通交互/驾驶惊讶才接受外界注视；其余特殊表情保留自己的姿态。
    const bool reactive_gaze = mood == Mood::Idle || mood == Mood::Listening || mood == Mood::Speaking ||
        (mood == Mood::Surprised && overlay_priority_ == 7);
    if (reactive_gaze) {
        const bool sound_active = now < sound_until_;
        const float base_x = sound_active ? sound_gaze_ : target.gaze_x;
        const float base_y = sound_active ? 0 : target.gaze_y;
        target.gaze_x = std::clamp(base_x + std::clamp(lean_ + turn_, -1.25f, 1.25f), -1.35f, 1.35f);
        target.gaze_y = std::clamp(base_y + pitch_, -1.0f, 1.0f);
    }
    pose_.open += (target.open - pose_.open) * std::min(dt * 16, 1.0f);
    pose_.crescent += (target.crescent - pose_.crescent) * std::min(dt * 14, 1.0f);
    pose_.pupil += (target.pupil - pose_.pupil) * std::min(dt * 12, 1.0f);
    pose_.gaze_x += (target.gaze_x - pose_.gaze_x) * std::min(dt * 9, 1.0f);
    pose_.gaze_y += (target.gaze_y - pose_.gaze_y) * std::min(dt * 9, 1.0f);

    if (mood != Mood::Asleep && blink_start_ == 0 && now >= next_blink_) {
        blink_start_ = now;
        blink_frames_ = 0;
        blink_max_gap_ = 0;
    }
    float blink = 0;
    if (blink_start_ != 0) {
        const auto elapsed = now - blink_start_;
        ++blink_frames_;
        if (elapsed > 0) blink_max_gap_ = std::max(blink_max_gap_, tick_gap);
        if (elapsed < 70) blink = elapsed / 70.0f;
        else if (elapsed < 120) blink = 1;
        else if (elapsed < 265) blink = 1 - (elapsed - 120) / 145.0f;
        else {
            ESP_LOGI("FaceView", "眨眼采样：%u次更新，历时%llums，最大更新间隔%llums",
                     blink_frames_, static_cast<unsigned long long>(elapsed),
                     static_cast<unsigned long long>(blink_max_gap_));
            blink_start_ = 0;
            next_blink_ = now + (esp_random() % 100 < 12 ? 180 : 2300 + esp_random() % 3200);
            if (mood == Mood::Sleepy) next_blink_ += 1800;
        }
    }
    lv_timer_set_period(timer_, blink_start_ != 0 ? 30 : 80);
    const float breath = 1 + 0.012f * std::sin(now * 0.0013823f);
    const int height = std::max(4, static_cast<int>(150 * pose_.open * (1 - blink * 0.97f) * breath));
    for (int i = 0; i < 2; ++i) {
        auto& eye = eyes_[i];
        const bool closed = mood == Mood::Asleep;
        const int width = closed ? 128 : 128 - static_cast<int>(std::abs(pose_.gaze_x) * ((i == 0) == (pose_.gaze_x > 0) ? 6 : 0));
        const int cx = (i == 0 ? 151 : 351) + (closed ? 0 : static_cast<int>(pose_.gaze_x * 10));
        const int cy = 176 + static_cast<int>((150 - height) * 0.35f + (closed ? 0 : pose_.gaze_y * 7));
        const int offset_y = mood == Mood::Thinking ? (i == 0 ? -7 : 5) : 0;
        lv_obj_set_size(eye.body, width, height);
        lv_obj_set_pos(eye.body, cx - width / 2, cy - height / 2 + offset_y);
        if (eye.radius != std::min(width, height) / 2) {
            eye.radius = std::min(width, height) / 2;
            lv_obj_set_style_radius(eye.body, eye.radius, 0);
        }
        const int pupil = static_cast<int>(56 * pose_.pupil);
        lv_obj_set_size(eye.pupil, pupil, pupil);
        // 眼睛压到接近闭合时藏起瞳孔和高光，否则瞳孔会把闭眼线切成两段。
        const bool pupil_visible = height > pupil + 8 && pose_.crescent < 0.55f;
        lv_obj_set_flag(eye.pupil, LV_OBJ_FLAG_HIDDEN, !pupil_visible);
        lv_obj_set_pos(eye.pupil, (width - pupil) / 2 - 2 + static_cast<int>(pose_.gaze_x * 13),
                       (height - pupil) / 2 - 3 + static_cast<int>(pose_.gaze_y * 10));
        lv_obj_set_size(eye.lid, width + 32, height);
        lv_obj_set_pos(eye.lid, -16, static_cast<int>(height * (1 - 0.8f * pose_.crescent)));
    }

    // 口型归音频：有播放时嘴随真实峰值开合，嘴部表情让位
    mouth_level_ = codec != nullptr ? codec->playback_level() : 0;
    const bool talking = mouth_level_ > 0.03f;
    const bool smile = !talking && mood == Mood::Happy && activity != kDeviceStateSpeaking;
    const bool frown = !talking && (mood == Mood::Sad || mood == Mood::Angry || mood == Mood::Error) && activity != kDeviceStateSpeaking;
    lv_obj_set_flag(mouth_arc_, LV_OBJ_FLAG_HIDDEN, !smile && !frown);
    lv_obj_set_flag(mouth_, LV_OBJ_FLAG_HIDDEN, smile || frown);
    lv_arc_set_bg_angles(mouth_arc_, smile ? 25 : 205, smile ? 155 : 335);
    if (talking) {
        const float level = std::min(mouth_level_, 1.0f);
        const int open_h = 14 + static_cast<int>(40 * level);
        const int open_w = 88 - static_cast<int>(6 * level);
        lv_obj_set_size(mouth_, open_w, open_h);
        lv_obj_set_pos(mouth_, 251 - open_w / 2, 294 - (open_h - 12) / 2);
    } else {
        const bool round_mouth = mood == Mood::Surprised && activity != kDeviceStateSpeaking;
        lv_obj_set_size(mouth_, round_mouth ? 24 : 88, round_mouth ? 24 : 12);
        lv_obj_set_pos(mouth_, round_mouth ? 239 : 207, round_mouth ? 288 : 294);
    }
    if (talking) {
        lv_timer_set_period(timer_, 40);   // 说话时嘴要跟得上，缩短到 25fps
    }
    for (int i = 0; i < 3; ++i) {
        const bool visible = mood == Mood::Listening || mood == Mood::Thinking || (mood == Mood::Error && i == 1);
        lv_obj_set_flag(dots_[i], LV_OBJ_FLAG_HIDDEN, !visible);
        if (visible) {
            lv_obj_set_style_bg_color(dots_[i], lv_color_hex(mood == Mood::Error ? 0xff6b6b : 0x57e6d0), 0);
            lv_obj_set_style_bg_opa(dots_[i], static_cast<lv_opa_t>(100 + 150 * (0.5f + 0.5f * std::sin(now * 0.0022f - i * 1.3f))), 0);
        }
    }
}
