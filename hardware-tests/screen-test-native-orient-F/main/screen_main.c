// PY206-W38-V2 bring-up candidate. Compiled does NOT mean panel-verified.
// Candidate E: D (gap 22,0 verified on the real panel) plus software transpose.
// The panel keeps its native 410x502 window; a 502x410 landscape image is rotated
// in the buffer itself, so no hardware axis swap (MADCTL MV) is involved.
// ORIENT/MIRROR_LOGICAL_X select the mounting direction; the red marker shows which.
#include <stdio.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/i2c_master.h"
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
#define PIN_RST GPIO_NUM_41 // DISPLAY reset, not touch reset
#define PIN_TP_RST GPIO_NUM_47
#define PIN_TP_INT GPIO_NUM_21
#define PIN_TP_SDA GPIO_NUM_13
#define PIN_TP_SCL GPIO_NUM_14
#define ENABLE_TOUCH_SCAN 0 // Connect all 4 touch wires before enabling/rebuilding
#define WIDTH 410   // native panel columns (unchanged, keeps gap alignment)
#define HEIGHT 502  // native panel rows
#define BAND 16
#define LW 502      // logical landscape width
#define LH 410      // logical landscape height
// E on the real panel showed the landscape image rotated 180 deg: the red marker
// (logical top-left) appeared bottom-right, below the cross line, which rules out a
// pure x mirror. Switching ORIENT 0 -> 1 rotates the stored image by 180 deg.
#define ORIENT 1
#define MIRROR_LOGICAL_X 0
#define LCD_CLOCK_HZ (10 * 1000 * 1000)
static const char *TAG = "screen";
static esp_lcd_panel_handle_t s_panel;
static esp_lcd_panel_io_handle_t s_io;
static SemaphoreHandle_t s_done;
static uint16_t *s_band;

// On an API failure stop here, retaining the log; never continue using DMA data.
static void checked(esp_err_t err, const char *where) {
    if (err == ESP_OK) return;
    ESP_LOGE(TAG, "%s failed: %s; STOPPED. Disconnect power before checking wires.", where, esp_err_to_name(err));
    for (;;) vTaskDelay(pdMS_TO_TICKS(1000));
}
#define CHECK(call) checked((call), #call)

// Candidate sequence adapted from existing project, NOT supplier-validated.
// No fixed address window: draw_bitmap sets the window for every band.
static const co5300_lcd_init_cmd_t init_cmds[] = {
    {0x11, NULL, 0, 600},
    {0xC4, (uint8_t[]){0x80}, 1, 0},
    {0x3A, (uint8_t[]){0x55}, 1, 0},
    {0x34, NULL, 0, 0}, // TE off; TE pin is left disconnected
    {0x53, (uint8_t[]){0x20}, 1, 0},
    {0x51, (uint8_t[]){0x33}, 1, 0}, // ~20% command brightness
    {0x29, NULL, 0, 120},
};

static bool color_done(esp_lcd_panel_io_handle_t io,
                       esp_lcd_panel_io_event_data_t *event, void *ctx) {
    (void)io; (void)event;
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR((SemaphoreHandle_t)ctx, &wake);
    return wake == pdTRUE;
}

// ESP32 is little endian; this driver transmits buffer bytes unchanged.
// Store swapped words so RGB565 red 0xF800 goes over the wire as F8 00.
static inline uint16_t wire565(uint16_t value) {
    return (uint16_t)((value >> 8) | (value << 8));
}
static void flush_band(int y, int h) {
    if (y == 0) ESP_LOGI(TAG,"FIRST-BAND submit y=%d..%d bytes=%u",y,y+h-1,(unsigned)(WIDTH*h*sizeof(uint16_t)));
    CHECK(esp_lcd_panel_draw_bitmap(s_panel, 0, y, WIDTH, y + h, s_band));
    if (y == 0) ESP_LOGI(TAG,"FIRST-BAND draw returned; waiting completion");
    // A single shared buffer: EVERY successful submission must complete before
    // callers can write it again. A timeout stops the task without freeing it.
    if (xSemaphoreTake(s_done, pdMS_TO_TICKS(3000)) != pdTRUE) {
        checked(ESP_ERR_TIMEOUT, "DMA completion");
    }
    if (y == 0) ESP_LOGI(TAG,"FIRST-BAND completion received");
}
static const uint16_t colors[] = {0xF800,0x07E0,0x001F,0xFFFF,0x0000,0xFFE0,0x07FF,0xF81F};

// Map one native panel pixel back to the logical landscape canvas.
// ORIENT 0 puts logical +X along native +Y and logical +Y along native -X,
// which rotates the stored image 90 degrees clockwise on the panel.
static inline void logical_from_native(int nx, int ny, int *lx, int *ly) {
#if ORIENT == 0
    *lx = ny;
    *ly = LH - 1 - nx;
#else
    *lx = LW - 1 - ny;
    *ly = nx;
#endif
#if MIRROR_LOGICAL_X
    *lx = LW - 1 - *lx;
#endif
}

static void draw_pattern(int mode, uint16_t solid) {
    const char *kind = mode == 1 ? "bars" : mode == 2 ? "frame" : "solid";
    ESP_LOGI(TAG,"PATTERN begin kind=%s rgb565=0x%04X logical=%dx%d orient=%d mirror=%d",
             kind,(unsigned)solid,LW,LH,ORIENT,MIRROR_LOGICAL_X);
    for (int y = 0; y < HEIGHT; y += BAND) {
        int h = HEIGHT - y < BAND ? HEIGHT - y : BAND;
        for (int r = 0; r < h; ++r) {
            int ny = y + r;
            for (int nx = 0; nx < WIDTH; ++nx) {
                int lx, ly;
                logical_from_native(nx, ny, &lx, &ly);
                uint16_t c = solid;
                if (mode == 1) c = colors[lx * 8 / LW];
                if (mode == 2) {
                    bool edge = lx < 6 || lx >= LW-6 || ly < 6 || ly >= LH-6;
                    bool cross = (lx >= LW/2-2 && lx < LW/2+2) ||
                                 (ly >= LH/2-2 && ly < LH/2+2);
                    c = edge || cross ? 0xFFFF : 0;
                    // Large yellow right triangle with its right angle at logical (0,0):
                    // one look at which corner it fills decides rotation and mirroring.
                    if (lx < 140 && ly < 140 && (lx + ly) < 140) c = 0xFFE0;
                    // Small red square inside it marks the exact top-left corner region.
                    if (lx >= 12 && lx < 52 && ly >= 12 && ly < 52) c = 0xF800;
                }
                s_band[r * WIDTH + nx] = wire565(c);
            }
        }
        flush_band(y, h);
    }
    ESP_LOGI(TAG,"PATTERN drawn kind=%s rgb565=0x%04X; hold follows",kind,(unsigned)solid);
}
static void init_panel(void) {
    spi_bus_config_t bus = {
        .sclk_io_num=PIN_PCLK, .data0_io_num=PIN_D0, .data1_io_num=PIN_D1,
        .data2_io_num=PIN_D2, .data3_io_num=PIN_D3,
        .data4_io_num=-1, .data5_io_num=-1,
        .data6_io_num=-1, .data7_io_num=-1,
        .max_transfer_sz=WIDTH*BAND*sizeof(uint16_t), .flags=SPICOMMON_BUSFLAG_QUAD,
    };
    CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    esp_lcd_panel_io_spi_config_t io = {
        .cs_gpio_num=PIN_CS, .dc_gpio_num=-1, .spi_mode=0,
        .pclk_hz=LCD_CLOCK_HZ, .trans_queue_depth=1,
        .on_color_trans_done=color_done, .user_ctx=s_done,
        .lcd_cmd_bits=32, .lcd_param_bits=8, .flags.quad_mode=true,
    };
    CHECK(esp_lcd_new_panel_io_spi(SPI2_HOST, &io, &s_io));
    const co5300_vendor_config_t vendor = {
        .init_cmds=init_cmds, .init_cmds_size=sizeof(init_cmds)/sizeof(init_cmds[0]),
        .flags.use_qspi_interface=1,
    };
    esp_lcd_panel_dev_config_t panel = {
        .reset_gpio_num=PIN_RST, .rgb_ele_order=LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel=16, .vendor_config=(void *)&vendor,
    };
    CHECK(esp_lcd_new_panel_co5300(s_io, &panel, &s_panel));
    CHECK(esp_lcd_panel_reset(s_panel));
    CHECK(esp_lcd_panel_init(s_panel));
    CHECK(esp_lcd_panel_invert_color(s_panel, false));
    CHECK(esp_lcd_panel_swap_xy(s_panel, false));
    CHECK(esp_lcd_panel_mirror(s_panel, false, false));
    CHECK(esp_lcd_panel_set_gap(s_panel, 22, 0)); // D: single variable under test
    CHECK(esp_lcd_panel_disp_on_off(s_panel, true));
    ESP_LOGW(TAG, "Commands accepted by host only; panel model/init/geometry remain unverified.");
}
#if ENABLE_TOUCH_SCAN
static void scan_touch(void) {
    // Candidate active-low reset timing; supplier touch timing still unverified.
    gpio_config_t rst = {.pin_bit_mask=1ULL<<PIN_TP_RST, .mode=GPIO_MODE_OUTPUT};
    CHECK(gpio_config(&rst));
    CHECK(gpio_set_level(PIN_TP_RST, 0));
    vTaskDelay(pdMS_TO_TICKS(20));
    CHECK(gpio_set_level(PIN_TP_RST, 1));
    vTaskDelay(pdMS_TO_TICKS(200));
    CHECK(gpio_set_direction(PIN_TP_INT, GPIO_MODE_INPUT));
    i2c_master_bus_config_t cfg = {
        .i2c_port=0, .sda_io_num=PIN_TP_SDA, .scl_io_num=PIN_TP_SCL,
        .clk_source=I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt=7,
        .flags.enable_internal_pullup=true,
    };
    i2c_master_bus_handle_t bus;
    esp_err_t err=i2c_new_master_bus(&cfg, &bus);
    if (err != ESP_OK) { ESP_LOGW(TAG,"Touch scan skipped: %s",esp_err_to_name(err)); return; }
    int found=0;
    for (unsigned a=0x08; a<0x78; ++a) {
        err=i2c_master_probe(bus,a,30);
        if (err==ESP_OK) { ESP_LOGI(TAG,"I2C address 0x%02X (NOT a model ID)",a); ++found; }
        else if (err!=ESP_ERR_NOT_FOUND) { ESP_LOGW(TAG,"I2C probe 0x%02X: %s; stop scan",a,esp_err_to_name(err)); break; }
    }
    ESP_LOGI(TAG,"I2C responses: %d; address alone cannot identify touch IC",found);
    CHECK(i2c_del_master_bus(bus));
}
#endif
void app_main(void) {
    ESP_LOGI(TAG,"ORIENT-F: panel 410x502 gap=22,0 swap=false, software transpose to %dx%d orient=%d mirror=%d; yellow corner triangle marks logical top-left; BAND=16 IO4..7=-1; QSPI 10MHz, brightness ~20%%",LW,LH,ORIENT,MIRROR_LOGICAL_X);
    s_done=xSemaphoreCreateBinary();
    if (!s_done) { checked(ESP_ERR_NO_MEM,"DMA semaphore"); return; }
    s_band=heap_caps_malloc(WIDTH*BAND*sizeof(uint16_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA);
    if (!s_band) { checked(ESP_ERR_NO_MEM,"DMA buffer"); return; }
    init_panel();
#if ENABLE_TOUCH_SCAN
    scan_touch();
#else
    ESP_LOGI(TAG,"Touch scan disabled: start with 9 display wires; TE disconnected.");
#endif
    ESP_LOGI(TAG,"Bars: red green blue white black yellow cyan magenta; then solids; frame + red top-left marker.");
    ESP_LOGW(TAG,"Wrong colors/blank/cropped image may be wiring, power, init, byte/color order or geometry. No single symptom proves one cause.");
    for (uint32_t round=1;;++round) {
        ESP_LOGI(TAG,"Round %" PRIu32 ": bars",round);
        draw_pattern(1,0); vTaskDelay(pdMS_TO_TICKS(4000));
        for (int c=0;c<5;++c) { draw_pattern(0,colors[c]); vTaskDelay(pdMS_TO_TICKS(1200)); }
        draw_pattern(2,0); vTaskDelay(pdMS_TO_TICKS(4000));
    }
}
