#include "lan_api.h"

#include "alarm_manager.h"
#include "weather.h"
#include "application.h"
#include "audio/audio_codec.h"
#include "board.h"
#include "config.h"
#include "display.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "wifi_manager.h"

#include <cJSON.h>
#include <lwip/inet.h>
#include <lwip/sockets.h>
#include <sys/time.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstring>
#include <string>

static const char* TAG = "LanApi";
static constexpr int kHttpPort = 9527;
static constexpr int kDiscoveryPort = 9528;
static constexpr const char* kDeviceName = "车机机器人";
static constexpr int kMaxBodyBytes = 768;
static constexpr int kMaxSayBytes = 480;
static constexpr const char* kAllowedEmotions[] = {
    "idle", "happy", "surprised", "thinking", "sad", "angry", "sleepy", "listening",
};

LanApi* LanApi::instance_ = nullptr;

namespace {

void AddCors(httpd_req_t* req) {
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "Content-Type");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "GET, POST, OPTIONS");
}

esp_err_t SendJson(httpd_req_t* req, const char* status, cJSON* root) {
    char* body = cJSON_PrintUnformatted(root);
    if (body == nullptr) {
        httpd_resp_set_status(req, "500 Internal Server Error");
        httpd_resp_set_type(req, "application/json; charset=utf-8");
        AddCors(req);
        return httpd_resp_send(req, R"({"error":"serialize failed"})", HTTPD_RESP_USE_STRLEN);
    }
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json; charset=utf-8");
    AddCors(req);
    esp_err_t err = httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
    cJSON_free(body);
    return err;
}

esp_err_t SendError(httpd_req_t* req, const char* status, const char* error) {
    cJSON* root = cJSON_CreateObject();
    if (root == nullptr) {
        httpd_resp_set_status(req, "500 Internal Server Error");
        AddCors(req);
        return httpd_resp_send(req, R"({"error":"out of memory"})", HTTPD_RESP_USE_STRLEN);
    }
    cJSON_AddStringToObject(root, "error", error);
    esp_err_t err = SendJson(req, status, root);
    cJSON_Delete(root);
    return err;
}

bool EnsureWifi(httpd_req_t* req) {
    if (WifiManager::GetInstance().IsConnected()) {
        return true;
    }
    SendError(req, "503 Service Unavailable", "wifi not connected");
    return false;
}

bool ReadBody(httpd_req_t* req, std::string& body) {
    body.clear();
    if (req->content_len == 0) {
        return true;
    }
    if (req->content_len > kMaxBodyBytes) {
        return false;
    }
    body.resize(req->content_len);
    size_t received = 0;
    while (received < body.size()) {
        int ret = httpd_req_recv(req, &body[received], body.size() - received);
        if (ret <= 0) {
            return false;
        }
        received += static_cast<size_t>(ret);
    }
    return true;
}

cJSON* ParseBody(httpd_req_t* req) {
    std::string body;
    if (!ReadBody(req, body)) {
        return nullptr;
    }
    if (body.empty()) {
        return cJSON_CreateObject();
    }
    cJSON* root = cJSON_Parse(body.c_str());
    if (root == nullptr) {
        root = cJSON_CreateObject();
    }
    return root;
}

int JsonInt(cJSON* root, const char* key, int fallback) {
    cJSON* item = cJSON_GetObjectItem(root, key);
    if (item != nullptr && cJSON_IsNumber(item)) {
        return item->valueint;
    }
    return fallback;
}

// 区分“传了 0”和“没传”：没传的字段一律不动。
bool JsonHasNumber(cJSON* root, const char* key) {
    cJSON* item = cJSON_GetObjectItem(root, key);
    return item != nullptr && cJSON_IsNumber(item);
}

std::string Trim(std::string value) {
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front())) != 0) {
        value.erase(value.begin());
    }
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back())) != 0) {
        value.pop_back();
    }
    return value;
}

std::string CanonicalEmotion(const std::string& name) {
    if (name == "neutral" || name == "confident") return "idle";
    if (name == "laughing" || name == "funny" || name == "loving" || name == "silly" ||
        name == "delicious" || name == "relaxed" || name == "winking" || name == "pet") {
        return "happy";
    }
    if (name == "shocked") return "surprised";
    if (name == "confused") return "thinking";
    if (name == "crying") return "sad";
    if (name == "asleep") return "sleepy";
    if (name == "speaking") return "listening";
    if (name == "idle" || name == "happy" || name == "surprised" || name == "thinking" ||
        name == "sad" || name == "angry" || name == "sleepy" || name == "listening") {
        return name;
    }
    return "idle";
}

std::string FirmwareVersion() {
    const esp_app_desc_t* desc = esp_app_get_description();
    return desc != nullptr ? std::string(desc->version) : std::string("unknown");
}

bool GetVolume(int& value) {
    AudioCodec* codec = Board::GetInstance().GetAudioCodec();
    if (codec == nullptr) {
        return false;
    }
    value = codec->output_volume();
    return true;
}

bool GetBrightness(int& value) {
    Backlight* backlight = Board::GetInstance().GetBacklight();
    if (backlight == nullptr) {
        return false;
    }
    value = backlight->brightness();
    return true;
}

}  // namespace

LanApi::~LanApi() {
    Stop();
}

void LanApi::StartWhenConnected() {
    if (wait_started_.exchange(true)) {
        return;
    }
    xTaskCreate([](void* arg) {
        auto* self = static_cast<LanApi*>(arg);
        for (int i = 0; i < 600; ++i) {
            if (WifiManager::GetInstance().IsConnected()) {
                self->Start();
                vTaskDelete(nullptr);
                return;
            }
            vTaskDelay(pdMS_TO_TICKS(500));
        }
        ESP_LOGW(TAG, "WiFi 5 分钟内未连接，LAN API 未启动");
        vTaskDelete(nullptr);
    }, "lan_wait", 3072, this, 3, nullptr);
}

bool LanApi::Start() {
    if (server_ != nullptr) {
        return true;
    }
    WifiManager& wifi = WifiManager::GetInstance();
    if (!wifi.IsConnected()) {
        ESP_LOGW(TAG, "WiFi 未连接，LAN API 不启动");
        return false;
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = kHttpPort;
    config.max_open_sockets = 4;
    config.max_uri_handlers = 20;  // 12 个业务端点 + OPTIONS/404 通配
    config.stack_size = 6144;
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.lru_purge_enable = true;

    instance_ = this;
    if (httpd_start(&server_, &config) != ESP_OK) {
        ESP_LOGE(TAG, "HTTP 服务启动失败（端口 %d）", kHttpPort);
        server_ = nullptr;
        return false;
    }

    auto reg = [this](httpd_uri_t uri) {
        if (httpd_register_uri_handler(server_, &uri) != ESP_OK) {
            ESP_LOGW(TAG, "注册 URI 失败：%s", uri.uri);
        }
    };

    reg({.uri = "/api/ping", .method = HTTP_GET, .handler = PingHandler, .user_ctx = nullptr});
    reg({.uri = "/api/status", .method = HTTP_GET, .handler = StatusHandler, .user_ctx = nullptr});
    reg({.uri = "/api/emotion", .method = HTTP_POST, .handler = EmotionHandler, .user_ctx = nullptr});
    reg({.uri = "/api/volume", .method = HTTP_POST, .handler = VolumeHandler, .user_ctx = nullptr});
    reg({.uri = "/api/brightness", .method = HTTP_POST, .handler = BrightnessHandler, .user_ctx = nullptr});
    reg({.uri = "/api/say", .method = HTTP_POST, .handler = SayHandler, .user_ctx = nullptr});
    reg({.uri = "/api/look", .method = HTTP_POST, .handler = LookHandler, .user_ctx = nullptr});
    reg({.uri = "/api/groove", .method = HTTP_POST, .handler = GrooveHandler, .user_ctx = nullptr});
    reg({.uri = "/api/groove", .method = HTTP_GET, .handler = GrooveGetHandler, .user_ctx = nullptr});
    reg({.uri = "/api/weather", .method = HTTP_GET, .handler = WeatherHandler, .user_ctx = nullptr});
    reg({.uri = "/api/weather/city", .method = HTTP_POST, .handler = WeatherCityHandler, .user_ctx = nullptr});
    reg({.uri = "/api/weather/locate", .method = HTTP_GET, .handler = WeatherLocateHandler, .user_ctx = nullptr});
    reg({.uri = "/api/alarm/set", .method = HTTP_POST, .handler = AlarmSetHandler, .user_ctx = nullptr});
    reg({.uri = "/api/alarm/list", .method = HTTP_GET, .handler = AlarmListHandler, .user_ctx = nullptr});
    reg({.uri = "/api/alarm/cancel", .method = HTTP_POST, .handler = AlarmCancelHandler, .user_ctx = nullptr});
    reg({.uri = "/api/alarm/stop", .method = HTTP_POST, .handler = AlarmStopHandler, .user_ctx = nullptr});
    reg({.uri = "/*", .method = HTTP_OPTIONS, .handler = OptionsHandler, .user_ctx = nullptr});
    reg({.uri = "/*", .method = HTTP_GET, .handler = NotFoundHandler, .user_ctx = nullptr});
    reg({.uri = "/*", .method = HTTP_POST, .handler = NotFoundHandler, .user_ctx = nullptr});

    ESP_LOGI(TAG, "LAN API listening on http://%s:%d", wifi.GetIpAddress().c_str(), kHttpPort);
    ESP_LOGI(TAG, "仅限可信局域网：无鉴权，不要在公网暴露 9527/9528");
    xTaskCreate(UdpTask, "lan_udp", 3072, this, 3, &udp_task_);
    return true;
}

void LanApi::Stop() {
    udp_running_.store(false);
    if (server_ != nullptr) {
        httpd_stop(server_);
        server_ = nullptr;
    }
}

esp_err_t LanApi::PingHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    cJSON* root = cJSON_CreateObject();
    if (root == nullptr) {
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddBoolToObject(root, "ok", true);
    cJSON_AddStringToObject(root, "name", kDeviceName);
    cJSON_AddStringToObject(root, "fw", FirmwareVersion().c_str());
    esp_err_t err = SendJson(req, "200 OK", root);
    cJSON_Delete(root);
    return err;
}

esp_err_t LanApi::StatusHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    cJSON* root = cJSON_CreateObject();
    if (root == nullptr) {
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddStringToObject(root, "name", kDeviceName);
    cJSON_AddStringToObject(root, "fw", FirmwareVersion().c_str());

    WifiManager& wifi = WifiManager::GetInstance();
    if (wifi.IsConnected()) {
        cJSON_AddNumberToObject(root, "wifi_rssi", wifi.GetRssi());
    } else {
        cJSON_AddNullToObject(root, "wifi_rssi");
    }

    float temperature = 0;
    float humidity = 0;
    if (Board::GetInstance().GetClimate(temperature, humidity)) {
        cJSON_AddNumberToObject(root, "temp", std::round(static_cast<double>(temperature) * 10.0) / 10.0);
        cJSON_AddNumberToObject(root, "humi", std::round(static_cast<double>(humidity) * 10.0) / 10.0);
    } else {
        cJSON_AddNullToObject(root, "temp");
        cJSON_AddNullToObject(root, "humi");
    }

    int value = 0;
    if (GetVolume(value)) {
        cJSON_AddNumberToObject(root, "volume", value);
    } else {
        cJSON_AddNullToObject(root, "volume");
    }
    if (GetBrightness(value)) {
        cJSON_AddNumberToObject(root, "brightness", value);
    } else {
        cJSON_AddNullToObject(root, "brightness");
    }

    Display* display = Board::GetInstance().GetDisplay();
    if (display != nullptr) {
        std::string emotion = CanonicalEmotion(display->GetEmotionName());
        cJSON_AddStringToObject(root, "emotion", emotion.c_str());
    } else {
        cJSON_AddNullToObject(root, "emotion");
    }

    cJSON_AddNumberToObject(root, "pan", instance_ != nullptr ? instance_->pan_.load() : 0);
    cJSON_AddNumberToObject(root, "pitch", instance_ != nullptr ? instance_->pitch_.load() : 0);
    // 限速逼近中的实时角度（不等于上面的目标值）。
    cJSON_AddNumberToObject(root, "pan_now", Board::GetInstance().GetHeadPanAngle());
    cJSON_AddNumberToObject(root, "pitch_now", Board::GetInstance().GetHeadPitchAngle());

    WeatherService* weather = Board::GetInstance().GetWeather();
    std::string city;
    std::string city_source;
    if (weather != nullptr && weather->GetCityInfo(city, city_source)) {
        cJSON_AddStringToObject(root, "city", city.c_str());
        cJSON_AddStringToObject(root, "city_source", city_source.c_str());
    } else {
        cJSON_AddNullToObject(root, "city");
        cJSON_AddStringToObject(root, "city_source", "none");
    }
    cJSON_AddNumberToObject(root, "uptime",
                            static_cast<double>(esp_timer_get_time() / 1000000));
    esp_err_t err = SendJson(req, "200 OK", root);
    cJSON_Delete(root);
    return err;
}

esp_err_t LanApi::EmotionHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return SendError(req, "400 Bad Request", "invalid body");
    }
    cJSON* name_item = cJSON_GetObjectItem(root, "name");
    if (name_item == nullptr || !cJSON_IsString(name_item)) {
        cJSON_Delete(root);
        return SendError(req, "400 Bad Request", "unknown emotion");
    }
    std::string name = name_item->valuestring;
    bool allowed = false;
    for (const char* candidate : kAllowedEmotions) {
        if (name == candidate) {
            allowed = true;
            break;
        }
    }
    cJSON_Delete(root);
    if (!allowed) {
        return SendError(req, "400 Bad Request", "unknown emotion");
    }

    ESP_LOGI(TAG, "emotion -> %s", name.c_str());
    Application::GetInstance().Schedule([name]() {
        Display* display = Board::GetInstance().GetDisplay();
        if (display != nullptr) {
            display->SetEmotion(name.c_str());
        }
    });

    cJSON* response = cJSON_CreateObject();
    if (response == nullptr) {
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddBoolToObject(response, "ok", true);
    esp_err_t err = SendJson(req, "200 OK", response);
    cJSON_Delete(response);
    return err;
}

esp_err_t LanApi::VolumeHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    AudioCodec* codec = Board::GetInstance().GetAudioCodec();
    if (codec == nullptr) {
        return SendError(req, "503 Service Unavailable", "audio not ready");
    }
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return SendError(req, "400 Bad Request", "invalid body");
    }
    int value = std::clamp(JsonInt(root, "value", codec->output_volume()), 0, 100);
    cJSON_Delete(root);
    codec->SetOutputVolume(value);
    ESP_LOGI(TAG, "volume -> %d（临时，不写 NVS）", value);

    cJSON* response = cJSON_CreateObject();
    if (response == nullptr) {
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddNumberToObject(response, "volume", value);
    esp_err_t err = SendJson(req, "200 OK", response);
    cJSON_Delete(response);
    return err;
}

esp_err_t LanApi::BrightnessHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    Backlight* backlight = Board::GetInstance().GetBacklight();
    if (backlight == nullptr) {
        return SendError(req, "503 Service Unavailable", "backlight not ready");
    }
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return SendError(req, "400 Bad Request", "invalid body");
    }
    int value = std::clamp(JsonInt(root, "value", backlight->brightness()), 5, 100);
    cJSON_Delete(root);
    backlight->SetBrightness(static_cast<uint8_t>(value));
    ESP_LOGI(TAG, "brightness -> %d（手动入口，自动亮度让位 60 秒）", value);

    cJSON* response = cJSON_CreateObject();
    if (response == nullptr) {
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddNumberToObject(response, "brightness", value);
    esp_err_t err = SendJson(req, "200 OK", response);
    cJSON_Delete(response);
    return err;
}

esp_err_t LanApi::SayHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return SendError(req, "400 Bad Request", "invalid body");
    }
    cJSON* text_item = cJSON_GetObjectItem(root, "text");
    if (text_item == nullptr || !cJSON_IsString(text_item)) {
        cJSON_Delete(root);
        return SendError(req, "400 Bad Request", "empty text");
    }
    std::string text = Trim(text_item->valuestring);
    cJSON_Delete(root);
    if (text.empty()) {
        return SendError(req, "400 Bad Request", "empty text");
    }
    if (text.size() > kMaxSayBytes) {
        return SendError(req, "400 Bad Request", "text too long");
    }

    Application::GetInstance().Schedule([text]() {
        Display* display = Board::GetInstance().GetDisplay();
        if (display != nullptr) {
            display->SetChatMessage("system", text.c_str());
        }
    });
    ESP_LOGI(TAG, "say -> %u bytes（仅上屏，无本地 TTS）", static_cast<unsigned>(text.size()));

    cJSON* response = cJSON_CreateObject();
    if (response == nullptr) {
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddBoolToObject(response, "spoken", false);
    cJSON_AddStringToObject(response, "reason", "no_local_tts");
    esp_err_t err = SendJson(req, "200 OK", response);
    cJSON_Delete(response);
    return err;
}

esp_err_t LanApi::LookHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return SendError(req, "400 Bad Request", "invalid body");
    }
    // Explicit opt-in for the CHF bench bridge. Existing look requests keep legacy behavior.
    const bool pitch_only = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "pitch_only"));
    if (pitch_only && (!JsonHasNumber(root, "pitch") || cJSON_GetObjectItemCaseSensitive(root, "pan"))) {
        cJSON_Delete(root);
        return SendError(req, "400 Bad Request", "pitch_only requires pitch and forbids pan");
    }
    int pan = std::clamp(JsonInt(root, "pan", 0), -HEAD_SERVO_PAN_LIMIT_DEG, HEAD_SERVO_PAN_LIMIT_DEG);
    // 带 pitch 才驱动俯仰；不带时行为与旧固件完全一致（俯仰保持原位）。
    const bool has_pitch = JsonHasNumber(root, "pitch");
    const int pitch =
        std::clamp(JsonInt(root, "pitch", 0), -HEAD_SERVO_PITCH_LIMIT_DEG, HEAD_SERVO_PITCH_LIMIT_DEG);
    cJSON_Delete(root);

    Board& board = Board::GetInstance();
    if (!pitch_only) {
        board.SetGrooveEnabled(false);
        board.SetHeadPanTarget(pan);
    }
    if (has_pitch) {
        board.SetHeadPitchTarget(pitch);
    }
    if (instance_ != nullptr) {
        if (!pitch_only) instance_->pan_.store(pan);
        if (has_pitch) {
            instance_->pitch_.store(pitch);
        }
    }
    if (pitch_only) {
        ESP_LOGI(TAG, "look -> pitch=%d", pitch);
    } else if (has_pitch) {
        ESP_LOGI(TAG, "look -> pan=%d pitch=%d（限速逼近）", pan, pitch);
    } else {
        ESP_LOGI(TAG, "look -> pan=%d（限速逼近）", pan);
    }

    cJSON* response = cJSON_CreateObject();
    if (response == nullptr) {
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddBoolToObject(response, "ok", true);
    if (!pitch_only) cJSON_AddNumberToObject(response, "pan", pan);
    if (pitch_only) cJSON_AddBoolToObject(response, "pitch_only", true);
    cJSON_AddNumberToObject(response, "pitch",
                            instance_ != nullptr ? instance_->pitch_.load() : pitch);
    esp_err_t err = SendJson(req, "200 OK", response);
    cJSON_Delete(response);
    return err;
}

namespace {

esp_err_t SendJsonText(httpd_req_t* req, const char* status, const std::string& text) {
    cJSON* root = cJSON_Parse(text.c_str());
    if (root == nullptr) {
        return SendError(req, "500 Internal Server Error", "serialize failed");
    }
    esp_err_t err = SendJson(req, status, root);
    cJSON_Delete(root);
    return err;
}

const char* MapAlarmError(const char* code) {
    if (code == nullptr) return "alarm_error";
    if (std::strcmp(code, "alarm_limit_reached") == 0) return "limit_reached";
    return code;
}

esp_err_t SendAlarmError(httpd_req_t* req, const char* code) {
    cJSON* root = cJSON_CreateObject();
    if (root == nullptr) {
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddBoolToObject(root, "ok", false);
    cJSON_AddStringToObject(root, "error", MapAlarmError(code));
    esp_err_t err = SendJson(req, "400 Bad Request", root);
    cJSON_Delete(root);
    return err;
}

bool AlarmTimeSynced(AlarmManager* manager) {
    const std::string text = manager->List();
    cJSON* root = cJSON_Parse(text.c_str());
    if (root == nullptr) return false;
    const bool synced = cJSON_IsTrue(cJSON_GetObjectItem(root, "time_synced"));
    cJSON_Delete(root);
    return synced;
}

}  // namespace

esp_err_t LanApi::AlarmSetHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    AlarmManager* manager = Board::GetInstance().GetAlarmManager();
    if (manager == nullptr) {
        return SendError(req, "501 Not Implemented", "alarm unsupported");
    }
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return SendError(req, "400 Bad Request", "invalid body");
    }
    cJSON* time_item = cJSON_GetObjectItem(root, "time");
    int hour = 0;
    int minute = 0;
    const bool time_ok =
        cJSON_IsString(time_item) && AlarmManager::ParseTime(time_item->valuestring, hour, minute);
    cJSON* repeat_item = cJSON_GetObjectItem(root, "repeat");
    const std::string repeat = cJSON_IsString(repeat_item) ? repeat_item->valuestring : "once";
    cJSON* label_item = cJSON_GetObjectItem(root, "label");
    const std::string label = cJSON_IsString(label_item) ? label_item->valuestring : "";
    cJSON_Delete(root);
    if (!time_ok) {
        return SendAlarmError(req, "invalid_time");
    }

    if (!AlarmTimeSynced(manager)) {
        return SendAlarmError(req, "time_not_synced");
    }

    const std::string result = manager->Set(hour, minute, repeat, label);
    cJSON* parsed = cJSON_Parse(result.c_str());
    if (parsed == nullptr) {
        return SendError(req, "500 Internal Server Error", "alarm error");
    }
    const bool ok = cJSON_IsTrue(cJSON_GetObjectItem(parsed, "ok"));
    if (!ok) {
        const cJSON* error = cJSON_GetObjectItem(parsed, "error");
        const std::string code = cJSON_IsString(error) ? error->valuestring : "alarm_error";
        cJSON_Delete(parsed);
        return SendAlarmError(req, code.c_str());
    }
    cJSON* response = cJSON_CreateObject();
    if (response == nullptr) {
        cJSON_Delete(parsed);
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddItemReferenceToObject(response, "id", cJSON_GetObjectItem(parsed, "id"));
    cJSON_AddItemReferenceToObject(response, "next_fire", cJSON_GetObjectItem(parsed, "next_fire"));
    cJSON_AddBoolToObject(response, "time_synced", true);
    esp_err_t err = SendJson(req, "200 OK", response);
    cJSON_Delete(response);
    cJSON_Delete(parsed);
    return err;
}

esp_err_t LanApi::AlarmListHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    AlarmManager* manager = Board::GetInstance().GetAlarmManager();
    if (manager == nullptr) {
        return SendError(req, "501 Not Implemented", "alarm unsupported");
    }
    const std::string text = manager->List();
    cJSON* parsed = cJSON_Parse(text.c_str());
    if (parsed == nullptr) {
        return SendError(req, "500 Internal Server Error", "alarm error");
    }
    cJSON* response = cJSON_CreateObject();
    if (response == nullptr) {
        cJSON_Delete(parsed);
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddBoolToObject(response, "ok", true);
    for (const char* key : {"time_synced", "count", "alarms"}) {
        cJSON* item = cJSON_DetachItemFromObject(parsed, key);
        if (item != nullptr) {
            cJSON_AddItemToObject(response, key, item);
        }
    }
    esp_err_t err = SendJson(req, "200 OK", response);
    cJSON_Delete(response);
    cJSON_Delete(parsed);
    return err;
}

esp_err_t LanApi::AlarmCancelHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    AlarmManager* manager = Board::GetInstance().GetAlarmManager();
    if (manager == nullptr) {
        return SendError(req, "501 Not Implemented", "alarm unsupported");
    }
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return SendError(req, "400 Bad Request", "invalid body");
    }
    const int id = JsonInt(root, "id", 0);
    cJSON* time_item = cJSON_GetObjectItem(root, "time");
    const std::string time = cJSON_IsString(time_item) ? time_item->valuestring : "";
    cJSON_Delete(root);

    const std::string result = manager->Cancel(id, time);
    cJSON* parsed = cJSON_Parse(result.c_str());
    if (parsed == nullptr) {
        return SendError(req, "500 Internal Server Error", "alarm error");
    }
    if (!cJSON_IsTrue(cJSON_GetObjectItem(parsed, "ok"))) {
        const cJSON* error = cJSON_GetObjectItem(parsed, "error");
        const std::string code = cJSON_IsString(error) ? error->valuestring : "alarm_error";
        cJSON_Delete(parsed);
        return SendAlarmError(req, code.c_str());
    }
    cJSON* removed = cJSON_GetObjectItem(parsed, "removed");
    cJSON* response = cJSON_CreateObject();
    if (response == nullptr) {
        cJSON_Delete(parsed);
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddNumberToObject(response, "cancelled", cJSON_IsNumber(removed) ? removed->valueint : 0);
    esp_err_t err = SendJson(req, "200 OK", response);
    cJSON_Delete(response);
    cJSON_Delete(parsed);
    return err;
}

esp_err_t LanApi::AlarmStopHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    AlarmManager* manager = Board::GetInstance().GetAlarmManager();
    if (manager == nullptr) {
        return SendError(req, "501 Not Implemented", "alarm unsupported");
    }
    cJSON* response = cJSON_CreateObject();
    if (response == nullptr) {
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    manager->Stop();
    cJSON_AddBoolToObject(response, "ok", true);
    esp_err_t err = SendJson(req, "200 OK", response);
    cJSON_Delete(response);
    return err;
}

esp_err_t LanApi::GrooveGetHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    cJSON* response = cJSON_CreateObject();
    if (response == nullptr) {
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddBoolToObject(response, "on", Board::GetInstance().IsGrooveEnabled());
    esp_err_t err = SendJson(req, "200 OK", response);
    cJSON_Delete(response);
    return err;
}

esp_err_t LanApi::WeatherHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    WeatherService* weather = Board::GetInstance().GetWeather();
    if (weather == nullptr) {
        return SendError(req, "501 Not Implemented", "weather unsupported");
    }
    // 不阻塞：未就绪先回 pending，后台任务拉完再给数据。
    const int64_t begin = esp_timer_get_time();
    const std::string body = weather->Snapshot();
    const int64_t elapsed_us = esp_timer_get_time() - begin;
    ESP_LOGI(TAG, "weather handler %.1f ms pending=%d", elapsed_us / 1000.0,
             body.find("\"pending\"") != std::string::npos ? 1 : 0);
    return SendJsonText(req, "200 OK", body);
}

esp_err_t LanApi::WeatherLocateHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    WeatherService* weather = Board::GetInstance().GetWeather();
    if (weather == nullptr) {
        return SendError(req, "501 Not Implemented", "weather unsupported");
    }
    return SendJsonText(req, "200 OK", weather->LocateJson());
}

esp_err_t LanApi::WeatherCityHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    WeatherService* weather = Board::GetInstance().GetWeather();
    if (weather == nullptr) {
        return SendError(req, "501 Not Implemented", "weather unsupported");
    }
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return SendError(req, "400 Bad Request", "invalid body");
    }
    cJSON* auto_item = cJSON_GetObjectItem(root, "auto");
    cJSON* city_item = cJSON_GetObjectItem(root, "city");
    cJSON* lat_item = cJSON_GetObjectItem(root, "lat");
    cJSON* lon_item = cJSON_GetObjectItem(root, "lon");
    std::string result;
    if (cJSON_IsTrue(auto_item)) {
        result = weather->ClearOverride();
    } else if (cJSON_IsNumber(lat_item) && cJSON_IsNumber(lon_item)) {
        result = weather->SetCoords(lat_item->valuedouble, lon_item->valuedouble);
    } else if (cJSON_IsString(city_item) && city_item->valuestring[0] != '\0') {
        result = weather->SetCity(city_item->valuestring);
    } else {
        cJSON_Delete(root);
        return SendError(req, "400 Bad Request", "missing city or coords");
    }
    cJSON_Delete(root);
    cJSON* parsed = cJSON_Parse(result.c_str());
    if (parsed == nullptr) {
        return SendError(req, "500 Internal Server Error", "weather error");
    }
    const bool ok = cJSON_IsTrue(cJSON_GetObjectItem(parsed, "ok"));
    esp_err_t err = SendJson(req, ok ? "200 OK" : "400 Bad Request", parsed);
    cJSON_Delete(parsed);
    return err;
}

esp_err_t LanApi::GrooveHandler(httpd_req_t* req) {
    if (!EnsureWifi(req)) {
        return ESP_OK;
    }
    cJSON* root = ParseBody(req);
    if (root == nullptr) {
        return SendError(req, "400 Bad Request", "invalid body");
    }
    cJSON* on_item = cJSON_GetObjectItem(root, "on");
    if (on_item == nullptr || !cJSON_IsBool(on_item)) {
        cJSON_Delete(root);
        return SendError(req, "400 Bad Request", "invalid on");
    }
    const bool on = cJSON_IsTrue(on_item);
    cJSON_Delete(root);
    Board::GetInstance().SetGrooveEnabled(on);
    ESP_LOGI(TAG, "groove -> %s", on ? "on" : "off");

    cJSON* response = cJSON_CreateObject();
    if (response == nullptr) {
        return SendError(req, "500 Internal Server Error", "out of memory");
    }
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddBoolToObject(response, "on", on);
    esp_err_t err = SendJson(req, "200 OK", response);
    cJSON_Delete(response);
    return err;
}

esp_err_t LanApi::OptionsHandler(httpd_req_t* req) {
    httpd_resp_set_status(req, "204 No Content");
    httpd_resp_set_type(req, "application/json; charset=utf-8");
    AddCors(req);
    return httpd_resp_send(req, "", 0);
}

esp_err_t LanApi::NotFoundHandler(httpd_req_t* req) {
    return SendError(req, "404 Not Found", "not found");
}

void LanApi::UdpTask(void* arg) {
    auto* self = static_cast<LanApi*>(arg);
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "UDP socket 创建失败");
        vTaskDelete(nullptr);
        return;
    }
    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    struct timeval timeout = {};
    timeout.tv_sec = 1;
    timeout.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

    struct sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(kDiscoveryPort);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(sock, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        ESP_LOGE(TAG, "UDP 绑定 %d 失败", kDiscoveryPort);
        close(sock);
        vTaskDelete(nullptr);
        return;
    }
    ESP_LOGI(TAG, "UDP discovery listening on %d", kDiscoveryPort);

    char buffer[128];
    while (self->udp_running_.load()) {
        struct sockaddr_in from = {};
        socklen_t from_len = sizeof(from);
        int len = recvfrom(sock, buffer, sizeof(buffer) - 1, 0,
                           reinterpret_cast<struct sockaddr*>(&from), &from_len);
        if (len <= 0) {
            continue;
        }
        buffer[len] = '\0';
        std::string message(buffer, static_cast<size_t>(len));
        while (!message.empty() &&
               (message.back() == '\r' || message.back() == '\n' || message.back() == ' ')) {
            message.pop_back();
        }
        if (message != "CARBOT_DISCOVER") {
            continue;
        }
        std::string ip = WifiManager::GetInstance().GetIpAddress();
        if (ip.empty()) {
            continue;
        }
        cJSON* root = cJSON_CreateObject();
        if (root == nullptr) {
            continue;
        }
        cJSON_AddStringToObject(root, "ip", ip.c_str());
        cJSON_AddNumberToObject(root, "port", kHttpPort);
        cJSON_AddStringToObject(root, "name", kDeviceName);
        char* json = cJSON_PrintUnformatted(root);
        cJSON_Delete(root);
        if (json != nullptr) {
            sendto(sock, json, strlen(json), 0,
                   reinterpret_cast<struct sockaddr*>(&from), from_len);
            ESP_LOGI(TAG, "UDP discovery reply -> %s", inet_ntoa(from.sin_addr));
            cJSON_free(json);
        }
    }
    close(sock);
    vTaskDelete(nullptr);
}
