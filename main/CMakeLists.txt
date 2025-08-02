idf_component_register(
    SRCS 
        "esp32_config.c"
        "led.c"
        "relay.c"
        "dht11.c"
        "lcd.c"
        "iic.c"
        "spi.c"
        "xl9555.c"
        "remote.c"
    INCLUDE_DIRS "."
    REQUIRES 
        esp_wifi 
        esp_http_server 
        nvs_flash 
        cjson 
        esp_driver_gpio     # GPIO驱动支持
        esp_driver_i2c      # I2C驱动支持
        esp_driver_spi      # SPI驱动支持
        driver              # 传统驱动组件 (包含RMT等)
        freertos            # FreeRTOS任务支持
        esp_timer           # 定时器支持
        esp_common          # 通用ESP组件
        hal                 # 硬件抽象层 (用于GPIO类型定义)
)