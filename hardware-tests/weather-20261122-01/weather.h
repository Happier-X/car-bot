#pragma once

#include <cstdint>
#include <mutex>
#include <string>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

// 极简天气服务：Open-Meteo + 固定城市表，缓存 30 分钟。
// 网络请求放在独立任务里，避免阻塞 LVGL / MCP 所在的任务。
class WeatherService {
public:
    void Init();
    std::string City();

    // 成功返回 true 并写入 JSON（含 ok:true）；失败写入 {"ok":false,"error":...}
    bool GetJson(std::string& json, bool force_refresh);
    // 给 MCP 的一句话
    bool GetSummary(std::string& text);
    std::string SetCity(const std::string& city);

private:
    struct Day {
        std::string date;
        int tmax = 0;
        int tmin = 0;
        int code = -1;
    };

    bool EnsureFresh();
    bool Fetch();
    static void FetchTask(void* arg);
    static std::string Describe(int code);
    static bool LookupCity(const std::string& name, double& lat, double& lon);

    std::mutex mutex_;
    SemaphoreHandle_t done_ = nullptr;
    bool fetching_ = false;
    bool valid_ = false;
    int64_t fetched_at_ms_ = 0;
    std::string city_;
    Day today_;
    Day tomorrow_;
    std::string fetch_body_;
    std::string fetch_error_;
};
