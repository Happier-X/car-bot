#include "weather.h"

#include "settings.h"

#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <esp_timer.h>

#include <cJSON.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define TAG "Weather"

namespace {

constexpr int64_t kCacheMs = 30 * 60 * 1000;
constexpr int kTimeoutMs = 5000;

struct CityEntry {
    const char* name;
    double lat;
    double lon;
};

constexpr CityEntry kCities[] = {
    {"济南", 36.65, 117.12}, {"北京", 39.90, 116.41}, {"上海", 31.23, 121.47},
    {"广州", 23.13, 113.26}, {"深圳", 22.54, 114.06}, {"杭州", 30.27, 120.16},
    {"成都", 30.57, 104.07}, {"武汉", 30.59, 114.31}, {"西安", 34.34, 108.94},
    {"南京", 32.06, 118.80}, {"重庆", 29.56, 106.55}, {"天津", 39.08, 117.20},
    {"苏州", 31.30, 120.58}, {"青岛", 36.07, 120.38}, {"郑州", 34.75, 113.63},
    {"长沙", 28.23, 112.94}, {"沈阳", 41.81, 123.43}, {"大连", 38.91, 121.61},
    {"厦门", 24.48, 118.09}, {"福州", 26.07, 119.30},
};

esp_err_t HttpEvent(esp_http_client_event_t* evt) {
    if (evt->event_id != HTTP_EVENT_ON_DATA || evt->user_data == nullptr) {
        return ESP_OK;
    }
    auto* body = static_cast<std::string*>(evt->user_data);
    if (body->size() + evt->data_len > 8192) {
        return ESP_FAIL;
    }
    body->append(static_cast<const char*>(evt->data), evt->data_len);
    return ESP_OK;
}

}  // namespace

void WeatherService::Init() {
    if (done_ == nullptr) {
        done_ = xSemaphoreCreateBinary();
    }
    Settings settings("weather");
    city_ = settings.GetString("city");
    if (!city_.empty()) {
        ESP_LOGI(TAG, "城市：%s（未拉取，等首次查询）", city_.c_str());
    }
}

std::string WeatherService::City() {
    std::lock_guard<std::mutex> lock(mutex_);
    return city_;
}

bool WeatherService::LookupCity(const std::string& name, double& lat, double& lon) {
    for (const auto& entry : kCities) {
        if (name == entry.name) {
            lat = entry.lat;
            lon = entry.lon;
            return true;
        }
    }
    // 也接受 "36.65,117.12"
    const char* text = name.c_str();
    char* end = nullptr;
    const double parsed_lat = std::strtod(text, &end);
    if (end == text || *end != ',') return false;
    const double parsed_lon = std::strtod(end + 1, &end);
    if (end == text || *end != '\0') return false;
    if (parsed_lat < -90 || parsed_lat > 90 || parsed_lon < -180 || parsed_lon > 180) return false;
    lat = parsed_lat;
    lon = parsed_lon;
    return true;
}

std::string WeatherService::SetCity(const std::string& city) {
    double lat = 0;
    double lon = 0;
    if (!LookupCity(city, lat, lon)) {
        return R"({"ok":false,"error":"unknown_city"})";
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        city_ = city;
        valid_ = false;
        fetched_at_ms_ = 0;
    }
    Settings settings("weather", true);
    settings.SetString("city", city);
    ESP_LOGI(TAG, "城市设为 %s (%.2f, %.2f)", city.c_str(), lat, lon);
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), R"({"ok":true,"city":"%s"})", city.c_str());
    return buffer;
}

void WeatherService::FetchTask(void* arg) {
    auto* self = static_cast<WeatherService*>(arg);
    self->Fetch();
    xSemaphoreGive(self->done_);
    vTaskDelete(nullptr);
}

bool WeatherService::Fetch() {
    std::string city;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        city = city_;
    }
    double lat = 0;
    double lon = 0;
    if (!LookupCity(city, lat, lon)) {
        std::lock_guard<std::mutex> lock(mutex_);
        fetch_error_ = "city_not_set";
        return false;
    }

    char url[320];
    std::snprintf(url, sizeof(url),
                  "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f"
                  "&daily=temperature_2m_max,temperature_2m_min,weather_code"
                  "&timezone=Asia%%2FShanghai&forecast_days=2",
                  lat, lon);

    std::string body;
    esp_http_client_config_t config = {};
    config.url = url;
    config.timeout_ms = kTimeoutMs;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.event_handler = HttpEvent;
    config.user_data = &body;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        std::lock_guard<std::mutex> lock(mutex_);
        fetch_error_ = "network";
        return false;
    }
    const esp_err_t err = esp_http_client_perform(client);
    const int status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    if (err != ESP_OK || status != 200) {
        ESP_LOGW(TAG, "请求失败 err=%d status=%d", static_cast<int>(err), status);
        std::lock_guard<std::mutex> lock(mutex_);
        fetch_error_ = "network";
        return false;
    }

    cJSON* root = cJSON_Parse(body.c_str());
    if (root == nullptr) {
        std::lock_guard<std::mutex> lock(mutex_);
        fetch_error_ = "parse";
        return false;
    }
    const cJSON* daily = cJSON_GetObjectItem(root, "daily");
    const cJSON* days = cJSON_IsObject(daily) ? cJSON_GetObjectItem(daily, "time") : nullptr;
    const cJSON* tmax = cJSON_IsObject(daily) ? cJSON_GetObjectItem(daily, "temperature_2m_max") : nullptr;
    const cJSON* tmin = cJSON_IsObject(daily) ? cJSON_GetObjectItem(daily, "temperature_2m_min") : nullptr;
    const cJSON* code = cJSON_IsObject(daily) ? cJSON_GetObjectItem(daily, "weather_code") : nullptr;
    if (!cJSON_IsArray(days) || !cJSON_IsArray(tmax) || !cJSON_IsArray(tmin) || !cJSON_IsArray(code) ||
        cJSON_GetArraySize(days) < 2) {
        cJSON_Delete(root);
        std::lock_guard<std::mutex> lock(mutex_);
        fetch_error_ = "parse";
        return false;
    }

    Day parsed[2];
    for (int i = 0; i < 2; ++i) {
        const cJSON* date = cJSON_GetArrayItem(days, i);
        const cJSON* hi = cJSON_GetArrayItem(tmax, i);
        const cJSON* lo = cJSON_GetArrayItem(tmin, i);
        const cJSON* wc = cJSON_GetArrayItem(code, i);
        if (!cJSON_IsString(date) || !cJSON_IsNumber(hi) || !cJSON_IsNumber(lo) || !cJSON_IsNumber(wc)) {
            cJSON_Delete(root);
            std::lock_guard<std::mutex> lock(mutex_);
            fetch_error_ = "parse";
            return false;
        }
        parsed[i].date = date->valuestring;
        parsed[i].tmax = static_cast<int>(std::lround(hi->valuedouble));
        parsed[i].tmin = static_cast<int>(std::lround(lo->valuedouble));
        parsed[i].code = wc->valueint;
    }
    cJSON_Delete(root);

    {
        std::lock_guard<std::mutex> lock(mutex_);
        today_ = parsed[0];
        tomorrow_ = parsed[1];
        fetched_at_ms_ = esp_timer_get_time() / 1000;
        valid_ = true;
        fetch_error_.clear();
    }
    ESP_LOGI(TAG, "天气更新：%s %d~%d℃，明天 %d~%d℃", today_.date.c_str(), today_.tmin,
             today_.tmax, tomorrow_.tmin, tomorrow_.tmax);
    return true;
}

bool WeatherService::EnsureFresh() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (valid_ && esp_timer_get_time() / 1000 - fetched_at_ms_ < kCacheMs) {
            return true;
        }
    }
    if (done_ == nullptr) {
        Init();
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (fetching_) {
            // 已有请求在跑，等它结束再看缓存
            xSemaphoreTake(done_, pdMS_TO_TICKS(kTimeoutMs + 2000));
            return valid_;
        }
        fetching_ = true;
    }
    BaseType_t created = xTaskCreate(FetchTask, "weather", 8192, this, 3, nullptr);
    if (created != pdPASS) {
        std::lock_guard<std::mutex> lock(mutex_);
        fetching_ = false;
        fetch_error_ = "network";
        return false;
    }
    xSemaphoreTake(done_, pdMS_TO_TICKS(kTimeoutMs + 2000));
    std::lock_guard<std::mutex> lock(mutex_);
    fetching_ = false;
    return valid_;
}

std::string WeatherService::Describe(int code) {
    if (code == 0) return "晴";
    if (code == 1) return "晴间多云";
    if (code == 2) return "多云";
    if (code == 3) return "阴";
    if (code == 45 || code == 48) return "雾";
    if (code == 51 || code == 53 || code == 55) return "毛毛雨";
    if (code == 56 || code == 57 || code == 66 || code == 67) return "冻雨";
    if (code == 61) return "小雨";
    if (code == 63) return "中雨";
    if (code == 65) return "大雨";
    if (code == 71) return "小雪";
    if (code == 73) return "中雪";
    if (code == 75) return "大雪";
    if (code == 77) return "雪粒";
    if (code == 80) return "阵雨";
    if (code == 81) return "强阵雨";
    if (code == 82) return "暴雨";
    if (code == 85 || code == 86) return "阵雪";
    if (code == 95) return "雷阵雨";
    if (code == 96 || code == 99) return "雷阵雨伴冰雹";
    return "未知";
}

bool WeatherService::GetJson(std::string& json, bool force_refresh) {
    std::string city;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        city = city_;
    }
    if (city.empty()) {
        json = R"({"ok":false,"error":"city_not_set"})";
        return false;
    }
    if (force_refresh) {
        std::lock_guard<std::mutex> lock(mutex_);
        valid_ = false;
        fetched_at_ms_ = 0;
    }
    const bool ok = EnsureFresh();
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ok) {
        const std::string error = fetch_error_.empty() ? "network" : fetch_error_;
        json = std::string(R"({"ok":false,"error":")") + error + R"("})";
        return false;
    }
    const bool cached = esp_timer_get_time() / 1000 - fetched_at_ms_ > 0;
    char buffer[512];
    std::snprintf(buffer, sizeof(buffer),
                  R"({"ok":true,"city":"%s","today":{"date":"%s","tmax":%d,"tmin":%d,"weather":"%s"},)"
                  R"("tomorrow":{"date":"%s","tmax":%d,"tmin":%d,"weather":"%s"},"cached":%s})",
                  city.c_str(), today_.date.c_str(), today_.tmax, today_.tmin,
                  Describe(today_.code).c_str(), tomorrow_.date.c_str(), tomorrow_.tmax,
                  tomorrow_.tmin, Describe(tomorrow_.code).c_str(), cached ? "true" : "false");
    json = buffer;
    return true;
}

bool WeatherService::GetSummary(std::string& text) {
    std::string json;
    if (!GetJson(json, false)) {
        text = "天气暂时查不到（" + json + "）";
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    char buffer[256];
    std::snprintf(buffer, sizeof(buffer), "%s今天%s，%d~%d℃；明天%s，%d~%d℃", city_.c_str(),
                  Describe(today_.code).c_str(), today_.tmin, today_.tmax,
                  Describe(tomorrow_.code).c_str(), tomorrow_.tmin, tomorrow_.tmax);
    text = buffer;
    return true;
}
