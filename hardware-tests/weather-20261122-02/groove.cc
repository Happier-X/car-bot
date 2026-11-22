#include "groove.h"

#include <esp_log.h>
#include <esp_timer.h>

#include <algorithm>
#include <cmath>

namespace {
constexpr float kSampleRate = 16000.0f;
constexpr float kLowCutoffHz = 120.0f;
constexpr size_t kFrameSamples = 160;  // 10ms
constexpr int64_t kBeatCooldownUs = 300000;
constexpr int64_t kSwingUs = 500000;
constexpr int kMaxAmpDeg = 15;
constexpr uint32_t kLevelLogEvery = 100;  // 约 1 秒
}  // namespace

GrooveController::GrooveController() {
    lowpass_.Configure(kLowCutoffHz, kSampleRate, 0.707f);
}

void GrooveController::Biquad::Configure(float cutoff_hz, float sample_rate, float q) {
    const float w0 = 2.0f * static_cast<float>(M_PI) * cutoff_hz / sample_rate;
    const float alpha = std::sin(w0) / (2.0f * q);
    const float cos_w0 = std::cos(w0);
    const float a0 = 1.0f + alpha;
    b0 = (1.0f - cos_w0) * 0.5f / a0;
    b1 = (1.0f - cos_w0) / a0;
    b2 = b0;
    a1 = -2.0f * cos_w0 / a0;
    a2 = (1.0f - alpha) / a0;
}

float GrooveController::Biquad::Process(float x) {
    const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1;
    x1 = x;
    y2 = y1;
    y1 = y;
    return y;
}

void GrooveController::Enable(bool on) {
    enabled_.store(on);
    beat_start_us_.store(0);
    last_beat_us_ = 0;
    avg_rms_ = 0;
    avg_low_ = 0;
    warmup_frames_ = 0;
    ESP_LOGI("Groove", "律动%s", on ? "开启" : "关闭");
}

void GrooveController::OnAudio(const int16_t* data, size_t samples, int channels) {
    if (data == nullptr || channels <= 0) return;
    frames_.fetch_add(1);
    if (!first_frame_logged_) {
        first_frame_logged_ = true;
        ESP_LOGI("Groove", "麦克风数据已接入：16000Hz，%d 声道", channels);
    }
    if (!enabled_.load()) return;
    if (gate_ && !gate_()) return;

    const size_t total_frames = samples / static_cast<size_t>(channels);
    size_t offset = 0;
    while (offset + kFrameSamples <= total_frames) {
        double sum = 0;
        double low_sum = 0;
        for (size_t i = 0; i < kFrameSamples; ++i) {
            // 取左声道，避免双麦相位差把低频抵消。
            const float x = static_cast<float>(data[(offset + i) * channels]);
            sum += static_cast<double>(x) * x;
            const float y = lowpass_.Process(x);
            low_sum += static_cast<double>(y) * y;
        }
        const double rms = std::sqrt(sum / kFrameSamples);
        const double low = std::sqrt(low_sum / kFrameSamples);
        ProcessFrame(rms, low);
        offset += kFrameSamples;
    }
}

void GrooveController::ProcessFrame(double rms, double low_rms) {
    const int64_t now = esp_timer_get_time();
    if (warmup_frames_ < 100) {
        ++warmup_frames_;
        avg_rms_ = (avg_rms_ * (warmup_frames_ - 1) + rms) / warmup_frames_;
        avg_low_ = (avg_low_ * (warmup_frames_ - 1) + low_rms) / warmup_frames_;
        return;
    }
    const uint32_t n = frames_.load();
    if (n % kLevelLogEvery == 0) {
        ESP_LOGI("Groove", "level rms=%.0f avg=%.0f low=%.0f lowavg=%.0f", rms, avg_rms_, low_rms,
                 avg_low_);
    }
    if (now - last_beat_us_ < kBeatCooldownUs) {
        avg_rms_ += (rms - avg_rms_) * 0.02;
        avg_low_ += (low_rms - avg_low_) * 0.02;
        return;
    }
    if (rms < 350.0) {
        avg_rms_ += (rms - avg_rms_) * 0.02;
        avg_low_ += (low_rms - avg_low_) * 0.02;
        return;
    }

    const double ratio = rms / std::max(avg_rms_, 1.0);
    const double low_ratio = low_rms / std::max(avg_low_, 1.0);
    const bool strong = low_rms > 200.0 && low_ratio > 1.6;
    const bool weak = ratio > 1.5;
    if (!strong && !weak) {
        avg_rms_ += (rms - avg_rms_) * 0.02;
        avg_low_ += (low_rms - avg_low_) * 0.02;
        return;
    }

    const double peak_ratio = std::max(ratio, low_ratio);
    const int amp = static_cast<int>(std::lround(std::clamp(6.0 + (peak_ratio - 1.4) * 12.0, 6.0, 15.0)));
    const int sign = -beat_sign_.load();
    beat_sign_.store(sign);
    beat_amp_deg_.store(amp);
    beat_start_us_.store(now);
    last_beat_us_ = now;
    ESP_LOGI("Groove", "energy=%.0f avg=%.0f amp=%d low=%.0f lowavg=%.0f", rms, avg_rms_, amp,
             low_rms, avg_low_);

    avg_rms_ += (rms - avg_rms_) * 0.02;
    avg_low_ += (low_rms - avg_low_) * 0.02;
}

int GrooveController::PanAt(int64_t now_us) const {
    if (!enabled_.load()) return 0;
    if (gate_ && !gate_()) return 0;
    const int64_t start = beat_start_us_.load();
    if (start == 0) return 0;
    const int64_t dt = now_us - start;
    if (dt < 0 || dt > kSwingUs) return 0;
    const double t = static_cast<double>(dt) / static_cast<double>(kSwingUs);
    const double envelope = std::sin(M_PI * t) * std::exp(-1.5 * t);
    const int pan = static_cast<int>(std::lround(beat_sign_.load() * beat_amp_deg_.load() * envelope));
    return std::clamp(pan, -kMaxAmpDeg, kMaxAmpDeg);
}
