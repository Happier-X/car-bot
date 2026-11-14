idf_component_register(SRCS "esp_lcd_co5300.c" "esp_lcd_co5300_spi.c" "esp_lcd_co5300_mipi.c"
                       INCLUDE_DIRS "include"
                       PRIV_INCLUDE_DIRS "priv_include"
                       REQUIRES "esp_lcd" "driver")

# 原组件用 cmake_utilities 的 cu_pkg_define_version() 自动生成这三个版本宏。
# 我们不用组件管理器，直接手工定义（版本取自 idf_component.yml: 2.2.0）。
target_compile_definitions(${COMPONENT_LIB} PUBLIC
    ESP_LCD_CO5300_VER_MAJOR=2
    ESP_LCD_CO5300_VER_MINOR=2
    ESP_LCD_CO5300_VER_PATCH=0)
