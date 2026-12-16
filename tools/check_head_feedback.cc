// 用 ESP32-S3 的 g++ -std=gnu++23 -fsyntax-only 检查，不需要连接开发板。
#include "../firmware/xiaozhi-esp32/main/boards/car-robot/head_feedback.h"

using car_robot::AmbientLight;

constexpr bool CheckLight() {
    AmbientLight light;
    int64_t now = 4250000;
    auto feed = [&](float lux, int target, bool moving = false) {
        const int result = light.Sample(lux, now, target, moving);
        now += AmbientLight::kPeriodUs;
        return result;
    };
    for (int i = 0; i < 3; ++i) {
        if (feed(0, 100) != -1) return false;  // 开机保护
    }
    if (feed(0, 100) != 5) return false;
    if (feed(10000, 5) != -1 || feed(0, 5) != -1 || feed(0, 5) != -1) return false;
    if (feed(10000, 5, true) != -1 || feed(10000, 5, true) != 100) return false;
    light.Manual(now);
    for (int i = 0; i < 240; ++i) {
        if (feed(0, 70) != -1) return false;
    }
    if (feed(0, 70) != 5) return false;
    now += 3000000;  // 长时间断采后要重新填满窗口
    if (feed(0, 20) != -1 || feed(0, 20) != -1 || feed(0, 20, true) != -1) return false;
    if (feed(0, 20) != 5 || feed(0, 13) != -1) return false;
    light.ResetSamples();
    return feed(10000, 5) == -1 && feed(10000, 5) == -1 && feed(10000, 5) == 100;
}

constexpr bool CheckPan() {
    car_robot::PanActivity pan;
    return !pan.Report(1) && !pan.Report(0) && pan.Report(2) && !pan.Report(2) &&
           pan.Command(-3) && !pan.Command(-3) && pan.Report(-3) && pan.Command(0);
}

static_assert(CheckLight());
static_assert(CheckPan());
