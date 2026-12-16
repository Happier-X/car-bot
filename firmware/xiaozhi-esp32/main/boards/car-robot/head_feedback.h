#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace car_robot {

// 单个采样任务负责滤波，手动操作和自动输出由屏幕驱动串行化。
class AmbientLight {
    float window_[3]{};
    unsigned count_ = 0;
    unsigned next_ = 0;
    int64_t last_sample_ = 0;
    int64_t last_change_ = 0;
    int64_t manual_until_ = 0;

public:
    static constexpr int64_t kPeriodUs = 250000;

    constexpr void Manual(int64_t now) { manual_until_ = now + 60000000; }
    constexpr void ResetSamples() { count_ = next_ = 0; }

    static constexpr int Map(float lux) {
        if (lux <= 1) return 5;
        if (lux >= 10000) return 100;
        const int value = 5 + static_cast<int>(23.75f * std::log10(lux) + .5f);
        return lux > 2000 ? std::max(85, value) : value;
    }

    // 时间均为开机后的微秒数。返回 -1 表示保持既有目标，包括正在执行的渐变。
    constexpr int Sample(float lux, int64_t now, int target, bool moving) {
        if (now - last_sample_ > 3 * kPeriodUs) ResetSamples();
        last_sample_ = now;
        window_[next_] = lux;
        next_ = (next_ + 1) % 3;
        if (count_ < 3) ++count_;
        if (count_ < 3 || now < 5000000 || now < manual_until_) return -1;

        float sorted[] = {window_[0], window_[1], window_[2]};
        std::sort(sorted, sorted + 3);
        const int wanted = Map(sorted[1]);
        const int delta = std::abs(wanted - target);
        if (delta <= 8) return -1;
        const bool large = delta >= 25;
        if ((!large && moving) || now - last_change_ < (large ? 500000 : 2000000)) return -1;
        last_change_ = now;
        return wanted;
    }
};

// 只由偏航定时器写入。实际角度累计变化两度才续期，避免一度量化噪声持续屏蔽传感器。
class PanActivity {
    int reported_ = 0;
    int commanded_ = 0;
public:
    constexpr bool Report(int degrees) {
        if (std::abs(degrees - reported_) < 2) return false;
        reported_ = degrees;
        return true;
    }
    constexpr bool Command(int degrees) {
        if (std::abs(degrees - commanded_) < 2) return false;
        commanded_ = degrees;
        return true;
    }
};

} // namespace car_robot
