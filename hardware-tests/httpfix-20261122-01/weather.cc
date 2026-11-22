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
#include <strings.h>

#define TAG "Weather"

namespace {

constexpr int64_t kWeatherCacheMs = 30 * 60 * 1000;
constexpr int64_t kLocateTtlSec = 30 * 86400;
constexpr int kTimeoutMs = 3000;

struct CityEntry {
    const char* name;
    const char* region;
    const char* en_name;  // ip-api 返回英文名，用来归一成中文
    double lat;
    double lon;
};

constexpr CityEntry kCities[] = {
    {"济南", "山东", "Jinan", 36.65, 117.12}, {"北京", "北京", "Beijing", 39.90, 116.41},
    {"上海", "上海", "Shanghai", 31.23, 121.47}, {"广州", "广东", "Guangzhou", 23.13, 113.26},
    {"深圳", "广东", "Shenzhen", 22.54, 114.06}, {"杭州", "浙江", "Hangzhou", 30.27, 120.16},
    {"成都", "四川", "Chengdu", 30.57, 104.07}, {"武汉", "湖北", "Wuhan", 30.59, 114.31},
    {"西安", "陕西", "Xi'an", 34.34, 108.94}, {"南京", "江苏", "Nanjing", 32.06, 118.80},
    {"重庆", "重庆", "Chongqing", 29.56, 106.55}, {"天津", "天津", "Tianjin", 39.08, 117.20},
    {"苏州", "江苏", "Suzhou", 31.30, 120.58}, {"青岛", "山东", "Qingdao", 36.07, 120.38},
    {"郑州", "河南", "Zhengzhou", 34.75, 113.63}, {"长沙", "湖南", "Changsha", 28.23, 112.94},
    {"沈阳", "辽宁", "Shenyang", 41.81, 123.43}, {"大连", "辽宁", "Dalian", 38.91, 121.61},
    {"厦门", "福建", "Xiamen", 24.48, 118.09}, {"福州", "福建", "Fuzhou", 26.07, 119.30},
    {"香港", "香港", "Hong Kong", 22.32, 114.17},
};

int64_t NowSecIfValid() {
    const time_t now = time(nullptr);
    return (now > 1735689600 && now < 4102444800) ? static_cast<int64_t>(now) : 0;
}

std::string HttpGet(const std::string& url, int* status_out) {
    std::string body;
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.timeout_ms = kTimeoutMs;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.event_handler = [](esp_http_client_event_t* evt) -> esp_err_t {
        if (evt->event_id != HTTP_EVENT_ON_DATA || evt->user_data == nullptr) {
            return ESP_OK;
        }
        auto* out = static_cast<std::string*>(evt->user_data);
        if (out->size() + evt->data_len > 8192) {
            return ESP_FAIL;
        }
        out->append(static_cast<const char*>(evt->data), evt->data_len);
        return ESP_OK;
    };
    config.user_data = &body;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        if (status_out != nullptr) *status_out = -1;
        return body;
    }
    const esp_err_t err = esp_http_client_perform(client);
    const int status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    if (status_out != nullptr) *status_out = (err == ESP_OK) ? status : -1;
    return body;
}

}  // namespace

void WeatherService::Init() {
    if (locate_done_ == nullptr) locate_done_ = xSemaphoreCreateBinary();
    if (weather_done_ == nullptr) weather_done_ = xSemaphoreCreateBinary();

    std::lock_guard<std::mutex> lock(mutex_);
    Settings settings("weather");
    city_ = settings.GetString("city");
    region_ = settings.GetString("region");
    lat_ = settings.GetInt("lat_x1000", 0) / 1000.0;
    lon_ = settings.GetInt("lon_x1000", 0) / 1000.0;
    resolved_at_ = settings.GetInt("resolved_at", 0);
    manual_ = settings.GetBool("manual", false);
    // 旧版本只存了城市名：按固定城市表补齐坐标，并视为手动配置（不冒充 IP 定位）。
    if (!city_.empty() && (lat_ == 0 && lon_ == 0)) {
        std::string region;
        double lat = 0;
        double lon = 0;
        if (LookupCity(city_, region, lat, lon)) {
            lat_ = lat;
            lon_ = lon;
            region_ = region;
            manual_ = true;
            resolved_at_ = NowSecIfValid();
            SaveLocked();
            ESP_LOGI(TAG, "迁移旧城市配置：%s -> %.3f, %.3f（手动）", city_.c_str(), lat_, lon_);
        }
    }
    ESP_LOGI(TAG, "定位：%s（%s），%.3f,%.3f",
             city_.empty() ? "未解析" : city_.c_str(), manual_ ? "手动" : "IP",
             lat_, lon_);
}

bool WeatherService::HasLocationLocked() const {
    if (city_.empty() || (lat_ == 0 && lon_ == 0)) {
        return false;
    }
    if (manual_) return true;
    if (resolved_at_ == 0) return true;  // 未校准时记录的定位，不参与过期判断
    const int64_t now = NowSecIfValid();
    if (now == 0) return true;
    return now - resolved_at_ < kLocateTtlSec;
}

std::string WeatherService::City() {
    std::lock_guard<std::mutex> lock(mutex_);
    return city_;
}

std::string WeatherService::Region() {
    std::lock_guard<std::mutex> lock(mutex_);
    return region_;
}

std::string WeatherService::Source() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (city_.empty()) return "none";
    return manual_ ? "manual" : "ip";
}

bool WeatherService::GetCityInfo(std::string& city, std::string& source) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (city_.empty()) return false;
    city = city_;
    source = manual_ ? "manual" : "ip";
    return true;
}

void WeatherService::SaveLocked() {
    Settings settings("weather", true);
    settings.SetString("city", city_);
    settings.SetString("region", region_);
    settings.SetInt("lat_x1000", static_cast<int32_t>(std::lround(lat_ * 1000)));
    settings.SetInt("lon_x1000", static_cast<int32_t>(std::lround(lon_ * 1000)));
    settings.SetInt("resolved_at", static_cast<int32_t>(resolved_at_));
    settings.SetBool("manual", manual_);
}

std::string WeatherService::LocateJson() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (city_.empty()) {
        const std::string error = locate_error_.empty() ? "locate_failed" : locate_error_;
        return std::string(R"({"ok":false,"error":")") + error + R"("})";
    }
    char buffer[384];
    std::snprintf(buffer, sizeof(buffer),
                  R"({"ok":true,"city":"%s","region":"%s","source":"%s","lat":%.3f,"lon":%.3f,"resolved_at":%lld})",
                  city_.c_str(), region_.c_str(), manual_ ? "manual" : "ip", lat_, lon_,
                  static_cast<long long>(resolved_at_));
    return buffer;
}

bool WeatherService::LookupCity(const std::string& name, std::string& region, double& lat,
                                double& lon) {
    for (const auto& entry : kCities) {
        if (name == entry.name) {
            region = entry.region;
            lat = entry.lat;
            lon = entry.lon;
            return true;
        }
    }
    const char* text = name.c_str();
    char* end = nullptr;
    const double parsed_lat = std::strtod(text, &end);
    if (end == text || *end != ',') return false;
    const double parsed_lon = std::strtod(end + 1, &end);
    if (end == text || *end != '\0') return false;
    if (parsed_lat < -90 || parsed_lat > 90 || parsed_lon < -180 || parsed_lon > 180) return false;
    region.clear();
    lat = parsed_lat;
    lon = parsed_lon;
    return true;
}

std::string WeatherService::SetCity(const std::string& city) {
    std::string region;
    double lat = 0;
    double lon = 0;
    if (!LookupCity(city, region, lat, lon)) {
        return R"({"ok":false,"error":"unknown_city"})";
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        city_ = city;
        region_ = region;
        lat_ = lat;
        lon_ = lon;
        manual_ = true;
        resolved_at_ = NowSecIfValid();
        weather_valid_ = false;
        locate_error_.clear();
        SaveLocked();
    }
    ESP_LOGI(TAG, "手动覆盖城市：%s (%.3f, %.3f)", city.c_str(), lat, lon);
    return std::string(R"({"ok":true,"city":")") + city + R"(","source":"manual"})";
}

std::string WeatherService::SetCoords(double lat, double lon) {
    if (lat < -90 || lat > 90 || lon < -180 || lon > 180) {
        return R"({"ok":false,"error":"invalid_coords"})";
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        char text[48];
        std::snprintf(text, sizeof(text), "%.2f,%.2f", lat, lon);
        city_ = text;
        region_.clear();
        lat_ = lat;
        lon_ = lon;
        manual_ = true;
        resolved_at_ = NowSecIfValid();
        weather_valid_ = false;
        locate_error_.clear();
        SaveLocked();
    }
    ESP_LOGI(TAG, "手动坐标：%.3f, %.3f", lat, lon);
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), R"({"ok":true,"city":"%.2f,%.2f","source":"manual"})", lat, lon);
    return buffer;
}

std::string WeatherService::ClearOverride() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        manual_ = false;
        resolved_at_ = 0;
        city_.clear();
        region_.clear();
        lat_ = 0;
        lon_ = 0;
        weather_valid_ = false;
        locate_error_.clear();
        SaveLocked();
    }
    ESP_LOGI(TAG, "清除手动覆盖，下次按 IP 重新定位");
    const bool ok = EnsureLocation();
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), R"({"ok":%s,"source":"ip"})", ok ? "true" : "false");
    return buffer;
}

void WeatherService::StartAutoLocate() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (HasLocationLocked()) return;
        if (locating_) return;
        locating_ = true;
    }
    if (xTaskCreate(LocateTask, "wx_locate", 6144, this, 2, nullptr) != pdPASS) {
        std::lock_guard<std::mutex> lock(mutex_);
        locating_ = false;
        locate_error_ = "locate_failed";
    }
}

void WeatherService::LocateTask(void* arg) {
    auto* self = static_cast<WeatherService*>(arg);
    self->FetchLocation();
    xSemaphoreGive(self->locate_done_);
    vTaskDelete(nullptr);
}

bool WeatherService::FetchLocation() {
    int status = -1;
    const std::string body = HttpGet(
        "http://ip-api.com/json/?fields=status,country,regionName,city,lat,lon", &status);
    bool ok = false;
    if (status == 200 && !body.empty()) {
        cJSON* root = cJSON_Parse(body.c_str());
        if (root != nullptr) {
            const cJSON* state = cJSON_GetObjectItem(root, "status");
            const cJSON* city = cJSON_GetObjectItem(root, "city");
            const cJSON* region = cJSON_GetObjectItem(root, "regionName");
            const cJSON* lat = cJSON_GetObjectItem(root, "lat");
            const cJSON* lon = cJSON_GetObjectItem(root, "lon");
            if (cJSON_IsString(state) && std::strcmp(state->valuestring, "success") == 0 &&
                cJSON_IsString(city) && cJSON_IsNumber(lat) && cJSON_IsNumber(lon)) {
                std::string city_name = city->valuestring;
                std::string region_name = cJSON_IsString(region) ? region->valuestring : "";
                for (const auto& entry : kCities) {
                    if (strcasecmp(city_name.c_str(), entry.en_name) == 0) {
                        city_name = entry.name;
                        region_name = entry.region;
                        break;
                    }
                }
                std::lock_guard<std::mutex> lock(mutex_);
                city_ = city_name;
                region_ = region_name;
                lat_ = lat->valuedouble;
                lon_ = lon->valuedouble;
                manual_ = false;
                resolved_at_ = NowSecIfValid();
                locating_ = false;
                locate_error_.clear();
                weather_valid_ = false;
                SaveLocked();
                ok = true;
                ESP_LOGI(TAG, "IP 定位：%s %s (%.3f, %.3f)", region_.c_str(), city_.c_str(), lat_, lon_);
            }
            cJSON_Delete(root);
        }
    }
    if (!ok) {
        std::lock_guard<std::mutex> lock(mutex_);
        locating_ = false;
        locate_error_ = "locate_failed";
        ESP_LOGW(TAG, "IP 定位失败 status=%d", status);
    }
    return ok;
}

bool WeatherService::EnsureLocation() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (HasLocationLocked()) return true;
        if (locating_) {
            xSemaphoreTake(locate_done_, pdMS_TO_TICKS(kTimeoutMs + 2000));
            std::lock_guard<std::mutex> again(mutex_);
            return !city_.empty();
        }
        locating_ = true;
    }
    if (xTaskCreate(LocateTask, "wx_locate", 6144, this, 2, nullptr) != pdPASS) {
        std::lock_guard<std::mutex> lock(mutex_);
        locating_ = false;
        locate_error_ = "locate_failed";
        return false;
    }
    xSemaphoreTake(locate_done_, pdMS_TO_TICKS(kTimeoutMs + 2000));
    std::lock_guard<std::mutex> lock(mutex_);
    return !city_.empty();
}

void WeatherService::WeatherTask(void* arg) {
    auto* self = static_cast<WeatherService*>(arg);
    // 先让 pending 回复有机会写出去，再开始耗 CPU 的 TLS 抓取。
    vTaskDelay(pdMS_TO_TICKS(200));
    self->FetchWeather();
    xSemaphoreGive(self->weather_done_);
    vTaskDelete(nullptr);
}

bool WeatherService::FetchWeather() {
    std::string city;
    double lat = 0;
    double lon = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        city = city_;
        lat = lat_;
        lon = lon_;
    }
    if (city.empty()) {
        std::lock_guard<std::mutex> lock(mutex_);
        weather_error_ = "city_not_set";
        fetching_ = false;
        return false;
    }

    // 日期按北京时间当天/次日给出，不依赖设备 epoch 的日期部分。
    const time_t now = time(nullptr);
    struct tm local_now = {};
    localtime_r(&now, &local_now);
    char start_date[16];
    char end_date[16];
    strftime(start_date, sizeof(start_date), "%Y-%m-%d", &local_now);
    const time_t next = now + 86400;
    struct tm local_next = {};
    localtime_r(&next, &local_next);
    strftime(end_date, sizeof(end_date), "%Y-%m-%d", &local_next);

    char url[384];
    std::snprintf(url, sizeof(url),
                  "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f"
                  "&daily=temperature_2m_max,temperature_2m_min,weather_code"
                  "&timezone=Asia%%2FShanghai&start_date=%s&end_date=%s",
                  lat, lon, start_date, end_date);
    ESP_LOGI(TAG, "weather url: %s", url);
    int status = -1;
    const std::string body = HttpGet(url, &status);
    cJSON* root = (status == 200) ? cJSON_Parse(body.c_str()) : nullptr;
    bool ok = false;
    Day parsed[2];
    if (root != nullptr) {
        const cJSON* daily = cJSON_GetObjectItem(root, "daily");
        const cJSON* days = cJSON_IsObject(daily) ? cJSON_GetObjectItem(daily, "time") : nullptr;
        const cJSON* tmax = cJSON_IsObject(daily) ? cJSON_GetObjectItem(daily, "temperature_2m_max") : nullptr;
        const cJSON* tmin = cJSON_IsObject(daily) ? cJSON_GetObjectItem(daily, "temperature_2m_min") : nullptr;
        const cJSON* code = cJSON_IsObject(daily) ? cJSON_GetObjectItem(daily, "weather_code") : nullptr;
        if (cJSON_IsArray(days) && cJSON_IsArray(tmax) && cJSON_IsArray(tmin) && cJSON_IsArray(code) &&
            cJSON_GetArraySize(days) >= 2) {
            ok = true;
            for (int i = 0; i < 2; ++i) {
                const cJSON* date = cJSON_GetArrayItem(days, i);
                const cJSON* hi = cJSON_GetArrayItem(tmax, i);
                const cJSON* lo = cJSON_GetArrayItem(tmin, i);
                const cJSON* wc = cJSON_GetArrayItem(code, i);
                if (!cJSON_IsString(date) || !cJSON_IsNumber(hi) || !cJSON_IsNumber(lo) ||
                    !cJSON_IsNumber(wc)) {
                    ok = false;
                    break;
                }
                parsed[i].date = date->valuestring;
                parsed[i].tmax = static_cast<int>(std::lround(hi->valuedouble));
                parsed[i].tmin = static_cast<int>(std::lround(lo->valuedouble));
                parsed[i].code = wc->valueint;
            }
        }
        cJSON_Delete(root);
    }

    std::lock_guard<std::mutex> lock(mutex_);
    fetching_ = false;
    if (!ok) {
        weather_error_ = (status == 200) ? "parse" : "network";
        ESP_LOGW(TAG, "天气请求失败 status=%d", status);
        return false;
    }
    today_ = parsed[0];
    tomorrow_ = parsed[1];
    fetched_at_ms_ = esp_timer_get_time() / 1000;
    weather_valid_ = true;
    weather_error_.clear();
    ESP_LOGI(TAG, "天气：%s %d~%d℃，明天 %d~%d℃", today_.date.c_str(), today_.tmin, today_.tmax,
             tomorrow_.tmin, tomorrow_.tmax);
    return true;
}

bool WeatherService::EnsureWeather() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (weather_valid_ && esp_timer_get_time() / 1000 - fetched_at_ms_ < kWeatherCacheMs) {
            return true;
        }
        if (fetching_) {
            xSemaphoreTake(weather_done_, pdMS_TO_TICKS(kTimeoutMs + 3000));
            std::lock_guard<std::mutex> again(mutex_);
            return weather_valid_;
        }
        fetching_ = true;
    }
    if (xTaskCreate(WeatherTask, "wx_fetch", 8192, this, 1, nullptr) != pdPASS) {
        std::lock_guard<std::mutex> lock(mutex_);
        fetching_ = false;
        weather_error_ = "network";
        return false;
    }
    xSemaphoreTake(weather_done_, pdMS_TO_TICKS(kTimeoutMs + 3000));
    std::lock_guard<std::mutex> lock(mutex_);
    return weather_valid_;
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

std::string WeatherService::Snapshot() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (city_.empty()) {
            locate_error_ = locate_error_.empty() ? "locate_failed" : locate_error_;
            if (!locating_) {
                locating_ = true;
                if (xTaskCreate(LocateTask, "wx_locate", 6144, this, 2, nullptr) != pdPASS) {
                    locating_ = false;
                }
            }
            const std::string error = locate_error_.empty() ? "locate_failed" : locate_error_;
            return std::string(R"({"ok":false,"error":")") + error + R"("})";
        }
        const bool fresh =
            weather_valid_ && esp_timer_get_time() / 1000 - fetched_at_ms_ < kWeatherCacheMs;
        if (fresh) {
            char buffer[640];
            std::snprintf(
                buffer, sizeof(buffer),
                R"({"ok":true,"city":"%s","region":"%s","source":"%s","today":{"date":"%s","tmax":%d,"tmin":%d,"weather":"%s"},"tomorrow":{"date":"%s","tmax":%d,"tmin":%d,"weather":"%s"},"cached":%s})",
                city_.c_str(), region_.c_str(), manual_ ? "manual" : "ip", today_.date.c_str(),
                today_.tmax, today_.tmin, Describe(today_.code).c_str(), tomorrow_.date.c_str(),
                tomorrow_.tmax, tomorrow_.tmin, Describe(tomorrow_.code).c_str(), "true");
            return buffer;
        }
        if (!fetching_) {
            fetching_ = true;
            if (xTaskCreate(WeatherTask, "wx_fetch", 8192, this, 1, nullptr) != pdPASS) {
                fetching_ = false;
                weather_error_ = "network";
                return R"({"ok":false,"error":"network"})";
            }
        }
        char buffer[256];
        std::snprintf(buffer, sizeof(buffer),
                      R"({"ok":true,"pending":true,"city":"%s","region":"%s","source":"%s"})",
                      city_.c_str(), region_.c_str(), manual_ ? "manual" : "ip");
        return buffer;
    }
}

bool WeatherService::GetJson(std::string& json, bool force_refresh) {
    if (!EnsureLocation()) {
        json = LocateJson();
        return false;
    }
    if (force_refresh) {
        std::lock_guard<std::mutex> lock(mutex_);
        weather_valid_ = false;
        fetched_at_ms_ = 0;
    }
    const bool ok = EnsureWeather();
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ok) {
        const std::string error = weather_error_.empty() ? "network" : weather_error_;
        json = std::string(R"({"ok":false,"error":")") + error + R"("})";
        return false;
    }
    char buffer[640];
    std::snprintf(
        buffer, sizeof(buffer),
        R"({"ok":true,"city":"%s","region":"%s","source":"%s","today":{"date":"%s","tmax":%d,"tmin":%d,"weather":"%s"},)"
        R"("tomorrow":{"date":"%s","tmax":%d,"tmin":%d,"weather":"%s"},"cached":%s})",
        city_.c_str(), region_.c_str(), manual_ ? "manual" : "ip", today_.date.c_str(), today_.tmax,
        today_.tmin, Describe(today_.code).c_str(), tomorrow_.date.c_str(), tomorrow_.tmax,
        tomorrow_.tmin, Describe(tomorrow_.code).c_str(),
        (esp_timer_get_time() / 1000 - fetched_at_ms_ > 1000) ? "true" : "false");
    json = buffer;
    return true;
}

bool WeatherService::GetSummary(std::string& text) {
    std::string json;
    bool ready = GetJson(json, false);
    if (!ready) {
        // 语音链路最多等 2.5 秒，避免把主任务卡满 5 秒。
        if (fetching_ && weather_done_ != nullptr) {
            xSemaphoreTake(weather_done_, pdMS_TO_TICKS(2500));
            ready = GetJson(json, false);
        }
    }
    if (!ready) {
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
