#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>

// 音乐律动：从麦克风原始 PCM 取能量，起音时生成逐渐减小的摆动角度。
// 只在待机、无人说话时工作；开关默认关闭。
class GrooveController {
public:
    GrooveController();

    void SetGate(std::function<bool()> gate) { gate_ = std::move(gate); }
    void Enable(bool on);
    bool enabled() const { return enabled_.load(); }
    uint32_t frames() const { return frames_.load(); }

    // 音频输入任务调用；data 可能是单声道或双声道交织。
    void OnAudio(const int16_t* data, size_t samples, int channels);

    // 头部控制定时器调用，返回当前目标偏航角度。
    int PanAt(int64_t now_us) const;

private:
    struct Biquad {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        void Configure(float cutoff_hz, float sample_rate, float q);
        float Process(float x);
    };

    void ProcessFrame(double rms, double low_rms);

    std::function<bool()> gate_;
    std::atomic<bool> enabled_{false};
    std::atomic<uint32_t> frames_{0};
    std::atomic<int64_t> beat_start_us_{0};
    std::atomic<int> beat_amp_deg_{0};
    std::atomic<int> beat_sign_{1};

    bool first_frame_logged_ = false;
    uint32_t warmup_frames_ = 0;
    double avg_rms_ = 0;
    double avg_low_ = 0;
    int64_t last_beat_us_ = 0;
    Biquad lowpass_;
};
