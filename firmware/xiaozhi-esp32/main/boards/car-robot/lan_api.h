#pragma once

#include <esp_http_server.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>

class LanApi {
public:
    LanApi() = default;
    ~LanApi();

    void StartWhenConnected();
    bool Start();
    void Stop();

    int pan() const { return pan_.load(); }
    int pitch() const { return pitch_.load(); }

private:
    static LanApi* instance_;

    httpd_handle_t server_ = nullptr;
    TaskHandle_t udp_task_ = nullptr;
    std::atomic<bool> wait_started_{false};
    std::atomic<bool> udp_running_{true};
    std::atomic<int> pan_{0};
    std::atomic<int> pitch_{0};

    static esp_err_t PingHandler(httpd_req_t* req);
    static esp_err_t StatusHandler(httpd_req_t* req);
    static esp_err_t EmotionHandler(httpd_req_t* req);
    static esp_err_t VolumeHandler(httpd_req_t* req);
    static esp_err_t BrightnessHandler(httpd_req_t* req);
    static esp_err_t SayHandler(httpd_req_t* req);
    static esp_err_t LookHandler(httpd_req_t* req);
    static esp_err_t GrooveHandler(httpd_req_t* req);
    static esp_err_t GrooveGetHandler(httpd_req_t* req);
    static esp_err_t WeatherHandler(httpd_req_t* req);
    static esp_err_t WeatherCityHandler(httpd_req_t* req);
    static esp_err_t WeatherLocateHandler(httpd_req_t* req);
    static esp_err_t AlarmSetHandler(httpd_req_t* req);
    static esp_err_t AlarmListHandler(httpd_req_t* req);
    static esp_err_t AlarmCancelHandler(httpd_req_t* req);
    static esp_err_t AlarmStopHandler(httpd_req_t* req);
    static esp_err_t OptionsHandler(httpd_req_t* req);
    static esp_err_t NotFoundHandler(httpd_req_t* req);
    static void UdpTask(void* arg);
};
