#include <stdbool.h>

#include "esp_err.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "nvs_flash.h"

static const char *TAG = "WifiSupplyDiag";

static bool stage_ok(const char *stage, esp_err_t result)
{
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "%s FAIL: %s (0x%x)", stage, esp_err_to_name(result), (unsigned)result);
        return false;
    }
    ESP_LOGI(TAG, "%s OK", stage);
    return true;
}

static void scan_done(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    const wifi_event_sta_scan_done_t *event = data;
    xQueueOverwrite((QueueHandle_t)arg, &event->status);
}

static bool run_scan(QueueHandle_t result_queue, wifi_scan_type_t type, const char *phase)
{
    wifi_scan_config_t config = {
        .scan_type = type,
        .scan_time = { .active = { .min = 30, .max = 120 }, .passive = 120 },
    };
    ESP_LOGI(TAG, "%s BEGIN", phase);
    if (!stage_ok("scan request", esp_wifi_scan_start(&config, false))) {
        return false;
    }

    uint32_t status;
    if (xQueueReceive(result_queue, &status, pdMS_TO_TICKS(15000)) != pdTRUE) {
        ESP_LOGE(TAG, "%s TIMEOUT after 15 s", phase);
        esp_wifi_scan_stop();
        return false;
    }
    if (status != 0) {
        ESP_LOGE(TAG, "%s FAIL: scan status=%lu", phase, (unsigned long)status);
        esp_wifi_clear_ap_list();
        return false;
    }

    uint16_t count = 0;
    const esp_err_t count_result = esp_wifi_scan_get_ap_num(&count);
    const esp_err_t clear_result = esp_wifi_clear_ap_list();
    if (!stage_ok("scan result count", count_result) || !stage_ok("scan result cleanup", clear_result)) {
        return false;
    }
    ESP_LOGI(TAG, "%s OK: AP count=%u", phase, (unsigned)count);
    return true;
}

void app_main(void)
{
    const esp_reset_reason_t reason = esp_reset_reason();
    ESP_LOGI(TAG, "CAR_WIFI_DIAG_01 boot reset_reason=%d%s", (int)reason,
             reason == ESP_RST_BROWNOUT ? " (BROWNOUT)" : "");
    ESP_LOGI(TAG, "NVS init BEGIN (PHY calibration storage, no erase fallback)");
    if (!stage_ok("NVS init", nvs_flash_init()) ||
        !stage_ok("netif init", esp_netif_init()) ||
        !stage_ok("event loop init", esp_event_loop_create_default())) {
        return;
    }

    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    config.nvs_enable = false;
    ESP_LOGI(TAG, "Wi-Fi driver init BEGIN");
    if (!stage_ok("Wi-Fi driver init", esp_wifi_init(&config)) ||
        !stage_ok("station mode", esp_wifi_set_mode(WIFI_MODE_STA))) {
        return;
    }

    static StaticQueue_t queue_buffer;
    static uint8_t queue_storage[sizeof(uint32_t)];
    QueueHandle_t queue = xQueueCreateStatic(1, sizeof(uint32_t), queue_storage, &queue_buffer);
    esp_event_handler_instance_t handler;
    if (!stage_ok("scan event handler", esp_event_handler_instance_register(
            WIFI_EVENT, WIFI_EVENT_SCAN_DONE, scan_done, queue, &handler))) {
        return;
    }

    ESP_LOGI(TAG, "Wi-Fi radio start BEGIN");
    const bool started = stage_ok("Wi-Fi radio start", esp_wifi_start());
    bool passed = false;
    if (started) {
        passed = run_scan(queue, WIFI_SCAN_TYPE_PASSIVE, "PASSIVE SCAN") &&
                 run_scan(queue, WIFI_SCAN_TYPE_ACTIVE, "ACTIVE SCAN");
        const bool stopped = stage_ok("Wi-Fi radio stop", esp_wifi_stop());
        passed = passed && stopped;
    }
    const bool unregister_ok = stage_ok("scan handler cleanup", esp_event_handler_instance_unregister(
        WIFI_EVENT, WIFI_EVENT_SCAN_DONE, handler));
    if (passed && unregister_ok) {
        ESP_LOGI(TAG, "CAR_WIFI_DIAG_01 COMPLETE");
    } else {
        ESP_LOGE(TAG, "CAR_WIFI_DIAG_01 FAILED; see preceding stage");
    }
}
