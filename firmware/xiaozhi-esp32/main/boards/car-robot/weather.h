#pragma once

#include <cstdint>
#include <mutex>
#include <string>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

// 天气与定位：
//   - 定位优先用 IP（ip-api.com），结果写 NVS，30 天内复用；
//   - 手动城市/经纬度覆盖后置 manual=1，不再被 IP 覆盖；
//   - 天气用 Open-Meteo，缓存 30 分钟。
// 网络请求都在独立任务里跑，不阻塞 LVGL / MCP 所在任务。
class WeatherService {
public:
    void Init();
    // 联网后调用：没有有效定位时后台解析一次
    void StartAutoLocate();

    std::string City();
    std::string Region();
    std::string Source();  // "ip" | "manual" | "none"

    // {"ok":true,...} / {"ok":false,"error":...}
    std::string LocateJson();
    std::string SetCity(const std::string& city);
    std::string SetCoords(double lat, double lon);
    std::string ClearOverride();

    // HTTP 用：不阻塞，未就绪时返回 pending
    std::string Snapshot();
    bool GetJson(std::string& json, bool force_refresh);
    bool GetSummary(std::string& text);
    // /api/status 用；没有定位时返回 false
    bool GetCityInfo(std::string& city, std::string& source);

private:
    struct Day {
        std::string date;
        int tmax = 0;
        int tmin = 0;
        int code = -1;
    };

    bool HasLocationLocked() const;
    bool EnsureLocation();
    bool EnsureWeather();
    bool FetchLocation();
    bool FetchWeather();
    void SaveLocked();
    static void LocateTask(void* arg);
    static void WeatherTask(void* arg);
    static std::string Describe(int code);
    static bool LookupCity(const std::string& name, std::string& region, double& lat, double& lon);

    std::mutex mutex_;
    SemaphoreHandle_t locate_done_ = nullptr;
    SemaphoreHandle_t weather_done_ = nullptr;
    bool locating_ = false;
    bool fetching_ = false;

    // 定位
    std::string city_;
    std::string region_;
    double lat_ = 0;
    double lon_ = 0;
    int64_t resolved_at_ = 0;
    bool manual_ = false;
    std::string locate_error_;

    // 天气
    bool weather_valid_ = false;
    int64_t fetched_at_ms_ = 0;
    Day today_;
    Day tomorrow_;
    std::string weather_error_;
};
