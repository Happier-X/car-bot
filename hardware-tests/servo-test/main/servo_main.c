// 舵机测试：一次只动一个，先扫 GPIO17，再扫 GPIO18。
// 50Hz、500–2500us 脉宽（9g 舵机常见范围），动作放慢，便于观察是否卡顿、抖、打滑。
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "driver/gpio.h"
#include "esp_log.h"

#define SERVO_A GPIO_NUM_17
#define SERVO_B GPIO_NUM_18
#define PWM_FREQ_HZ 50
#define PWM_RES LEDC_TIMER_14_BIT
#define PWM_MAX_DUTY 16383

static const char *TAG = "servo";

static void servo_set(ledc_channel_t ch, int pulse_us) {
    if (pulse_us < 500) pulse_us = 500;
    if (pulse_us > 2500) pulse_us = 2500;
    uint32_t duty = (uint32_t)((uint64_t)pulse_us * PWM_MAX_DUTY / 20000);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, ch);
}

static void servo_sweep(ledc_channel_t ch, const char *name) {
    ESP_LOGI(TAG, "=== 开始扫 %s ===", name);
    // 从中间位起步
    servo_set(ch, 1500);
    vTaskDelay(pdMS_TO_TICKS(1000));

    const int steps[] = {1500, 1200, 900, 700, 500, 700, 900, 1200, 1500, 1800, 2100, 2400, 2500, 2400, 2100, 1800, 1500};
    for (int i = 0; i < (int)(sizeof(steps) / sizeof(steps[0])); ++i) {
        servo_set(ch, steps[i]);
        ESP_LOGI(TAG, "%s 脉宽 %d us", name, steps[i]);
        vTaskDelay(pdMS_TO_TICKS(600));
    }
    ESP_LOGI(TAG, "=== %s 扫完 ===", name);
    vTaskDelay(pdMS_TO_TICKS(500));
}

void app_main(void) {
    ESP_LOGI(TAG, "舵机测试启动：GPIO17 / GPIO18，50Hz，500–2500us");

    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = PWM_RES,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = PWM_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));

    ledc_channel_config_t ch0 = {
        .gpio_num = SERVO_A, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_0,
        .intr_type = LEDC_INTR_DISABLE, .timer_sel = LEDC_TIMER_0, .duty = 0, .hpoint = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch0));

    ledc_channel_config_t ch1 = {
        .gpio_num = SERVO_B, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_1,
        .intr_type = LEDC_INTR_DISABLE, .timer_sel = LEDC_TIMER_0, .duty = 0, .hpoint = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch1));

    // 上电先都停在中间，避免一上电就往一边打
    servo_set(LEDC_CHANNEL_0, 1500);
    servo_set(LEDC_CHANNEL_1, 1500);
    ESP_LOGI(TAG, "两个舵机已到中间位，2 秒后开始");
    vTaskDelay(pdMS_TO_TICKS(2000));

    // 只接了一个舵机：只扫 GPIO17，连续来回，动作明显
    for (int round = 1;; ++round) {
        ESP_LOGI(TAG, "第 %d 轮：17 扫到最左", round);
        servo_set(LEDC_CHANNEL_0, 1000);
        vTaskDelay(pdMS_TO_TICKS(1500));
        ESP_LOGI(TAG, "第 %d 轮：17 扫到最右", round);
        servo_set(LEDC_CHANNEL_0, 2000);
        vTaskDelay(pdMS_TO_TICKS(1500));
    }
}
