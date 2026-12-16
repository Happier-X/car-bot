#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

// 两路物理麦克风先估计方向，再降混为语音服务需要的单声道。
class StereoMicMixer {
    static constexpr int kHistoryFrames = 4096;
    static constexpr int kMaxLag = 12;
    // 各声道自己的安静电平，用来抵消两只麦的灵敏度差异
    float floor_left_ = 100;
    float floor_right_ = 100;
    bool floors_ready_ = false;
    int warmup_ = 0;
    int32_t prev_left_ = 0;
    int32_t prev_right_ = 0;

public:
    template<int Shift, typename Sample>
    int Mix(const Sample* src, int16_t* dest, int frames, std::atomic<float>& balance) {
        // 定位靠到达时延：声音先到哪只麦就转向哪边，只跟几何位置有关，不受两只麦灵敏度差异影响。
        static int16_t hist_left[kHistoryFrames];
        static int16_t hist_right[kHistoryFrames];
        const bool can_correlate = frames <= kHistoryFrames;
        double chunk_left = 0;
        double chunk_right = 0;
        int chunk_count = 0;
        float peak_left = 0;
        float peak_right = 0;
        constexpr int kChunkFrames = 400;   // 25ms 一段：拍手只有几十毫秒，摊在整块里会被平均掉
        for (int i = 0; i < frames; i++) {
            const int32_t left = src[2 * i] >> Shift;
            const int32_t right = src[2 * i + 1] >> Shift;
            // 用相邻样本差：相当于一级高通，滤掉低频嗡声，语音和拍手这类宽带声几乎不受影响
            const int32_t diff_left = left - prev_left_;
            const int32_t diff_right = right - prev_right_;
            prev_left_ = left;
            prev_right_ = right;
            if (can_correlate) {
                hist_left[i] = static_cast<int16_t>(diff_left >> 1);
                hist_right[i] = static_cast<int16_t>(diff_right >> 1);
            }
            chunk_left += static_cast<double>(diff_left) * diff_left;
            chunk_right += static_cast<double>(diff_right) * diff_right;
            if (++chunk_count == kChunkFrames) {
                peak_left = std::max(peak_left, static_cast<float>(std::sqrt(chunk_left / kChunkFrames)));
                peak_right = std::max(peak_right, static_cast<float>(std::sqrt(chunk_right / kChunkFrames)));
                chunk_left = 0;
                chunk_right = 0;
                chunk_count = 0;
            }
            const int32_t mixed = (left + right) / 2;
            dest[i] = (mixed > INT16_MAX) ? INT16_MAX : (mixed < -INT16_MAX) ? -INT16_MAX : (int16_t)mixed;
        }
        // AFE feeds 160-frame (10ms) blocks, shorter than the 400-frame peak window.
        // Include the remaining samples or voice/wake-word capture always looks silent
        // to the direction estimator, even though offline 3200-frame monitoring works.
        if (chunk_count > 0) {
            peak_left =
                std::max(peak_left, static_cast<float>(std::sqrt(chunk_left / chunk_count)));
            peak_right =
                std::max(peak_right, static_cast<float>(std::sqrt(chunk_right / chunk_count)));
        }
        if (frames > 0) {
            const float rms_left = peak_left;
            const float rms_right = peak_right;
            // 各按自己的安静电平归一，只看"比安静时涨了多少"
            if (!floors_ready_) {
                // 启动头一秒会被上电瞬态污染，等几块稳定下来再锁定安静电平
                if (++warmup_ >= 6) {
                    floor_left_ = rms_left;
                    floor_right_ = rms_right;
                    floors_ready_ = true;
                }
                return frames;
            }
            // 往下跟得快（真安静了立刻降下来），往上爬得慢（持续说话不至于把底噪抬上去）
            if (rms_left < floor_left_) floor_left_ += (rms_left - floor_left_) * 0.3f;
            else floor_left_ += (rms_left - floor_left_) * 0.01f;
            if (rms_right < floor_right_) floor_right_ += (rms_right - floor_right_) * 0.3f;
            else floor_right_ += (rms_right - floor_right_) * 0.01f;
            const float rise_left = rms_left / (floor_left_ + 50.0f);
            const float rise_right = rms_right / (floor_right_ + 50.0f);

            if (can_correlate && std::max(rise_left, rise_right) > 1.5f) {
                // 互相关扫一遍时延，取归一化相关最强的那个偏移
                int64_t energy_left = 0;
                int64_t energy_right = 0;
                for (int i = 0; i < frames; i++) {
                    energy_left += static_cast<int64_t>(hist_left[i]) * hist_left[i];
                    energy_right += static_cast<int64_t>(hist_right[i]) * hist_right[i];
                }
                const double scale = std::sqrt(static_cast<double>(energy_left) * energy_right + 1.0);
                int best_lag = 0;
                int64_t best_weight = 0;
                for (int lag = -kMaxLag; lag <= kMaxLag; lag++) {
                    const int begin = std::max(0, -lag);
                    const int end = std::min(frames, frames - lag);
                    int64_t sum = 0;
                    for (int i = begin; i < end; i++) {
                        sum += static_cast<int64_t>(hist_left[i]) * hist_right[i + lag];
                    }
                    if (std::abs(sum) > best_weight) {
                        best_weight = std::abs(sum);
                        best_lag = lag;
                    }
                }
                const double best_corr = best_weight / scale;
                if (best_corr > 0.3) {
                    // 右声道先到 → best_lag < 0 → 声源在右。实测左右拍手只在 ±2 样本之间，
                    // 除以 3 让两样本就能推到接近满偏，再大就饱和
                    const float direction = std::clamp(-best_lag / 3.0f, -1.0f, 1.0f);
                    balance.store(balance.load() * 0.4f + direction * 0.6f);
                } else {
                    balance.store(balance.load() * 0.9f);
                }
            } else {
                balance.store(balance.load() * 0.9f);
            }
        }
        return frames;
    }
};
