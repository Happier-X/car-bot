// 麦克风自检：只读 I2S，不连服务器。
// 每 200ms 打印一次峰值和有效值，说话/拍手时数值应明显跳高，安静时应接近 0。
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2s_std.h"
#include "driver/gpio.h"
#include "esp_log.h"

#define PIN_WS   GPIO_NUM_4     // 声道时钟
#define PIN_SCK  GPIO_NUM_5     // 位时钟
#define PIN_SD   GPIO_NUM_6     // 数据（模块丝印 SD）

#define SAMPLE_RATE 16000
#define FRAMES      1024        // 每次读 1024 帧，16kHz 下约 64ms

static const char *TAG = "mic";
static i2s_chan_handle_t s_rx;

static void i2s_start(void) {
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, NULL, &s_rx));

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,
                                                        I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = PIN_SCK,
            .ws   = PIN_WS,
            .dout = I2S_GPIO_UNUSED,
            .din  = PIN_SD,
            .invert_flags = { false, false, false },
        },
    };
    // INMP441 的 L/R 接地 → 数据在左声道
    std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;

    ESP_ERROR_CHECK(i2s_channel_init_std_mode(s_rx, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(s_rx));
}

void app_main(void) {
    ESP_LOGI(TAG, "麦克风自检启动：WS=%d SCK=%d SD=%d，%d Hz，32bit 左声道",
             PIN_WS, PIN_SCK, PIN_SD, SAMPLE_RATE);
    i2s_start();

    int32_t *buf = calloc(FRAMES, sizeof(int32_t));
    if (buf == nullptr) {
        ESP_LOGE(TAG, "缓冲分配失败");
        return;
    }

    int round = 0;
    while (true) {
        size_t got = 0;
        esp_err_t err = i2s_channel_read(s_rx, buf, FRAMES * sizeof(int32_t), &got, 1000);
        if (err != ESP_OK || got == 0) {
            ESP_LOGW(TAG, "读不到数据：%s", esp_err_to_name(err));
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }

        int n = got / sizeof(int32_t);
        // INMP441 是 24 位数据，配置成 32 位槽时左对齐，右移 8 位还原成 24 位量级
        int64_t sum = 0;
        int32_t peak = 0;
        int32_t minv = INT32_MAX, maxv = INT32_MIN;
        for (int i = 0; i < n; ++i) {
            int32_t v = buf[i] >> 8;
            if (v < minv) minv = v;
            if (v > maxv) maxv = v;
            int32_t a = v < 0 ? -v : v;
            if (a > peak) peak = a;
            sum += (int64_t)v * v;
        }
        int32_t rms = (int32_t)sqrt((double)(sum / (n > 0 ? n : 1)));
        float dbfs = rms > 0 ? 20.0f * log10f((float)rms / 8388608.0f) : -120.0f;

        // 用长度给个直观的条，方便一眼看出有没有声音
        char bar[41];
        int len = (int)(dbfs + 90.0f);
        if (len < 0) len = 0;
        if (len > 40) len = 40;
        memset(bar, '#', len);
        bar[len] = 0;

        const char *verdict = "安静";
        if (dbfs > -20.0f) verdict = "大声";
        else if (dbfs > -45.0f) verdict = "有声音";

        // 前 3 次把原始值也打出来，方便判断是不是死值
        if (round < 3) {
            ESP_LOGI(TAG, "第%d次：帧数=%d 原始最小=%ld 最大=%ld", round + 1, n, (long)minv, (long)maxv);
        }
        ESP_LOGI(TAG, "peak=%8ld rms=%8ld  %6.1f dBFS  %-38s %s",
                 (long)peak, (long)rms, dbfs, bar, verdict);
        ++round;
    }
}
