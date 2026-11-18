// 最小探针：只做最基本的面板初始化 + 一小块纯色，用来判断屏还响不响应。
// 不看几何、不做转置、不碰触摸。时钟降到 1MHz，亮度拉满。
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "driver/spi_master.h"
#include "driver/i2c_master.h"
#include "driver/gpio.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_co5300.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

#define PIN_CS GPIO_NUM_40
#define PIN_PCLK GPIO_NUM_12
#define PIN_D0 GPIO_NUM_11
#define PIN_D1 GPIO_NUM_10
#define PIN_D2 GPIO_NUM_9
#define PIN_D3 GPIO_NUM_8
#define PIN_RST GPIO_NUM_41

#define BLOCK 120          // 只画 120x120 一小块
#define CLOCK_HZ (1 * 1000 * 1000)

static const char *TAG = "probe";
static esp_lcd_panel_handle_t s_panel;
static esp_lcd_panel_io_handle_t s_io;
static SemaphoreHandle_t s_done;
static uint16_t *s_buf;

static void checked(esp_err_t err, const char *where) {
    if (err == ESP_OK) return;
    ESP_LOGE(TAG, "%s 失败: %s，停止", where, esp_err_to_name(err));
    for (;;) vTaskDelay(pdMS_TO_TICKS(1000));
}
#define CHECK(c) checked((c), #c)

static const co5300_lcd_init_cmd_t init_cmds[] = {
    {0x11, NULL, 0, 600},
    {0xC4, (uint8_t[]){0x80}, 1, 0},
    {0x3A, (uint8_t[]){0x55}, 1, 0},
    {0x34, NULL, 0, 0},
    {0x53, (uint8_t[]){0x20}, 1, 0},
    {0x51, (uint8_t[]){0xFF}, 1, 0},   // 亮度直接拉满
    {0x29, NULL, 0, 120},
};

static bool color_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *e, void *ctx) {
    (void)io; (void)e;
    BaseType_t w = pdFALSE;
    xSemaphoreGiveFromISR((SemaphoreHandle_t)ctx, &w);
    return w == pdTRUE;
}

static inline uint16_t wire565(uint16_t v) { return (uint16_t)((v >> 8) | (v << 8)); }

static void draw_block(int x, int y, uint16_t color) {
    for (int i = 0; i < BLOCK * BLOCK; ++i) s_buf[i] = wire565(color);
    esp_err_t err = esp_lcd_panel_draw_bitmap(s_panel, x, y, x + BLOCK, y + BLOCK, s_buf);
    ESP_LOGI(TAG, "画块 (%d,%d) 颜色 0x%04X → draw_bitmap=%s", x, y, color, esp_err_to_name(err));
    if (xSemaphoreTake(s_done, pdMS_TO_TICKS(3000)) != pdTRUE) {
        ESP_LOGW(TAG, "等 DMA 完成超时（不停止，继续下一块）");
    }
}

// 触摸芯片与显示共用同一路 3V3：触摸还能在 I2C 上回话，就说明屏有电。
static void scan_touch(void) {
    gpio_config_t rst = {.pin_bit_mask = 1ULL << 47, .mode = GPIO_MODE_OUTPUT};
    if (gpio_config(&rst) != ESP_OK) return;
    gpio_set_level(47, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(47, 1);
    vTaskDelay(pdMS_TO_TICKS(200));

    i2c_master_bus_config_t cfg = {
        .i2c_port = 0, .sda_io_num = GPIO_NUM_13, .scl_io_num = GPIO_NUM_14,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    if (i2c_new_master_bus(&cfg, &bus) != ESP_OK) {
        ESP_LOGE(TAG, "I2C 总线初始化失败");
        return;
    }
    int found = 0;
    for (uint8_t a = 0x08; a < 0x78; ++a) {
        if (i2c_master_probe(bus, a, 30) == ESP_OK) {
            ESP_LOGW(TAG, "I2C 上发现设备 0x%02X", a);
            ++found;
        }
    }
    if (found == 0) {
        ESP_LOGE(TAG, "I2C 上一个设备都没找到：屏很可能没电（3V3/GND）或排线没通");
    } else {
        ESP_LOGW(TAG, "I2C 设备数 %d：屏有电，问题在显示数据通路", found);
    }
    i2c_del_master_bus(bus);
    gpio_reset_pin(47);
}

void app_main(void) {
    ESP_LOGI(TAG, "最小探针启动：QSPI %d MHz，亮度最大，只画 %dx%d 小块", CLOCK_HZ / 1000000, BLOCK, BLOCK);
    s_done = xSemaphoreCreateBinary();
    CHECK(s_done ? ESP_OK : ESP_ERR_NO_MEM);
    s_buf = heap_caps_malloc(BLOCK * BLOCK * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    CHECK(s_buf ? ESP_OK : ESP_ERR_NO_MEM);

    spi_bus_config_t bus = {
        .sclk_io_num = PIN_PCLK, .data0_io_num = PIN_D0, .data1_io_num = PIN_D1,
        .data2_io_num = PIN_D2, .data3_io_num = PIN_D3,
        .max_transfer_sz = BLOCK * BLOCK * sizeof(uint16_t), .flags = SPICOMMON_BUSFLAG_QUAD,
    };
    CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_spi_config_t io = {
        .cs_gpio_num = PIN_CS, .dc_gpio_num = -1, .spi_mode = 0,
        .pclk_hz = CLOCK_HZ, .trans_queue_depth = 1,
        .on_color_trans_done = color_done, .user_ctx = s_done,
        .lcd_cmd_bits = 32, .lcd_param_bits = 8, .flags.quad_mode = true,
    };
    CHECK(esp_lcd_new_panel_io_spi(SPI2_HOST, &io, &s_io));

    const co5300_vendor_config_t vendor = {
        .init_cmds = init_cmds, .init_cmds_size = sizeof(init_cmds) / sizeof(init_cmds[0]),
        .flags.use_qspi_interface = 1,
    };
    esp_lcd_panel_dev_config_t panel = {
        .reset_gpio_num = PIN_RST, .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16, .vendor_config = (void *)&vendor,
    };
    CHECK(esp_lcd_new_panel_co5300(s_io, &panel, &s_panel));
    CHECK(esp_lcd_panel_reset(s_panel));
    CHECK(esp_lcd_panel_init(s_panel));
    CHECK(esp_lcd_panel_invert_color(s_panel, false));
    CHECK(esp_lcd_panel_swap_xy(s_panel, false));
    CHECK(esp_lcd_panel_mirror(s_panel, false, false));
    CHECK(esp_lcd_panel_set_gap(s_panel, 22, 0));   // 已验证能消除底部绿边的值
    CHECK(esp_lcd_panel_disp_on_off(s_panel, true));
    ESP_LOGI(TAG, "初始化完成，先扫一遍触摸 I2C 判断屏有没有电");
    scan_touch();
    ESP_LOGI(TAG, "开始画块");

    const uint16_t colors[] = {0xF800, 0x07E0, 0x001F, 0xFFFF};  // 红 绿 蓝 白
    for (int round = 1;; ++round) {
        ESP_LOGI(TAG, "第 %d 轮：左上角", round);
        draw_block(0, 0, colors[round & 3]);
        vTaskDelay(pdMS_TO_TICKS(2500));
        ESP_LOGI(TAG, "第 %d 轮：屏幕中间", round);
        draw_block(150, 190, colors[(round + 1) & 3]);
        vTaskDelay(pdMS_TO_TICKS(2500));
    }
}
