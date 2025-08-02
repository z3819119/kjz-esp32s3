/**
 * @file lcd.c
 * @brief LCD显示驱动实现
 * @author ESP32项目
 * @date 2025
 */

#include "lcd.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "hal/gpio_types.h"  // 添加GPIO类型定义
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "LCD";

// LCD引脚定义 - 修改为ESP32S3支持的引脚
#define LCD_SPI_HOST    SPI2_HOST
#define LCD_PIN_MOSI    GPIO_NUM_11   // 修改为GPIO11
#define LCD_PIN_CLK     GPIO_NUM_12   // 修改为GPIO12
#define LCD_PIN_CS      GPIO_NUM_10   // 修改为GPIO10
#define LCD_PIN_DC      GPIO_NUM_9    // 修改为GPIO9 (数据/命令选择)
#define LCD_PIN_RST     GPIO_NUM_8    // 修改为GPIO8 (复位)
#define LCD_PIN_BLK     GPIO_NUM_13   // 修改为GPIO13 (背光)

// LCD规格定义 - 根据实际LCD修改
#define LCD_WIDTH       320
#define LCD_HEIGHT      240
#define LCD_PIXEL_COUNT (LCD_WIDTH * LCD_HEIGHT)

// SPI传输速度
#define LCD_SPI_CLOCK_SPEED_HZ  (40 * 1000 * 1000)  // 40MHz

static spi_device_handle_t spi_device = NULL;
static bool lcd_initialized = false;

// 移除未使用的字体数据以避免警告
// 如果需要字体功能，可以在使用时再添加

/**
 * @brief 发送命令到LCD
 * @param cmd 命令字节
 */
static void lcd_send_cmd(uint8_t cmd)
{
    esp_err_t ret;
    spi_transaction_t t;
    memset(&t, 0, sizeof(t));
    
    t.length = 8;                     // 8位数据
    t.tx_buffer = &cmd;               // 发送数据
    t.user = (void*)0;                // DC = 0 (命令)
    
    ret = spi_device_polling_transmit(spi_device, &t);
    assert(ret == ESP_OK);
}

/**
 * @brief 发送数据到LCD
 * @param data 数据字节
 */
static void lcd_send_data(uint8_t data)
{
    esp_err_t ret;
    spi_transaction_t t;
    memset(&t, 0, sizeof(t));
    
    t.length = 8;                     // 8位数据
    t.tx_buffer = &data;              // 发送数据
    t.user = (void*)1;                // DC = 1 (数据)
    
    ret = spi_device_polling_transmit(spi_device, &t);
    assert(ret == ESP_OK);
}

/**
 * @brief 发送16位数据到LCD
 * @param data 16位数据
 */
static void lcd_send_data16(uint16_t data)
{
    esp_err_t ret;
    spi_transaction_t t;
    memset(&t, 0, sizeof(t));
    
    t.length = 16;                    // 16位数据
    t.tx_buffer = &data;              // 发送数据
    t.user = (void*)1;                // DC = 1 (数据)
    
    ret = spi_device_polling_transmit(spi_device, &t);
    assert(ret == ESP_OK);
}

/**
 * @brief SPI预传输回调函数
 */
static void lcd_spi_pre_transfer_callback(spi_transaction_t *t)
{
    int dc = (int)t->user;
    gpio_set_level(LCD_PIN_DC, dc);
}

/**
 * @brief 设置LCD显示区域
 * @param x1 起始X坐标
 * @param y1 起始Y坐标
 * @param x2 结束X坐标
 * @param y2 结束Y坐标
 */
static void lcd_set_addr_window(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    // 设置列地址
    lcd_send_cmd(0x2A);
    lcd_send_data(x1 >> 8);
    lcd_send_data(x1 & 0xFF);
    lcd_send_data(x2 >> 8);
    lcd_send_data(x2 & 0xFF);
    
    // 设置行地址
    lcd_send_cmd(0x2B);
    lcd_send_data(y1 >> 8);
    lcd_send_data(y1 & 0xFF);
    lcd_send_data(y2 >> 8);
    lcd_send_data(y2 & 0xFF);
    
    // 开始写入显存
    lcd_send_cmd(0x2C);
}

/**
 * @brief 初始化LCD
 */
void lcd_init(void)
{
    if (lcd_initialized) {
        ESP_LOGW(TAG, "LCD已经初始化");
        return;
    }

    esp_err_t ret;

    // 初始化GPIO
    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << LCD_PIN_DC) | (1ULL << LCD_PIN_RST) | (1ULL << LCD_PIN_BLK),
        .pull_down_en = 0,
        .pull_up_en = 0,
    };
    gpio_config(&io_conf);

    // 初始化SPI总线
    spi_bus_config_t buscfg = {
        .miso_io_num = -1,
        .mosi_io_num = LCD_PIN_MOSI,
        .sclk_io_num = LCD_PIN_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_PIXEL_COUNT * 2,
    };
    
    ret = spi_bus_initialize(LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI总线初始化失败: %s", esp_err_to_name(ret));
        return;
    }

    // 添加LCD设备到SPI总线
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = LCD_SPI_CLOCK_SPEED_HZ,
        .mode = 0,                                // SPI模式0
        .spics_io_num = LCD_PIN_CS,
        .queue_size = 7,
        .pre_cb = lcd_spi_pre_transfer_callback,
    };
    
    ret = spi_bus_add_device(LCD_SPI_HOST, &devcfg, &spi_device);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI设备添加失败: %s", esp_err_to_name(ret));
        return;
    }

    // 硬件复位
    gpio_set_level(LCD_PIN_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(LCD_PIN_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(100));

    // LCD初始化序列 - 以ILI9341为例，根据实际LCD修改
    lcd_send_cmd(0x01);  // 软件复位
    vTaskDelay(pdMS_TO_TICKS(5));
    
    lcd_send_cmd(0x11);  // 退出睡眠模式
    vTaskDelay(pdMS_TO_TICKS(120));
    
    lcd_send_cmd(0x3A);  // 像素格式设置
    lcd_send_data(0x55); // 16位色彩
    
    lcd_send_cmd(0x29);  // 显示开启
    
    // 开启背光
    gpio_set_level(LCD_PIN_BLK, 1);
    
    lcd_initialized = true;
    ESP_LOGI(TAG, "LCD初始化完成，分辨率: %dx%d", LCD_WIDTH, LCD_HEIGHT);
    ESP_LOGI(TAG, "使用引脚 - MOSI:%d, CLK:%d, CS:%d, DC:%d, RST:%d, BLK:%d", 
             LCD_PIN_MOSI, LCD_PIN_CLK, LCD_PIN_CS, LCD_PIN_DC, LCD_PIN_RST, LCD_PIN_BLK);
}

/**
 * @brief 清屏
 * @param color 填充颜色
 */
void lcd_clear(uint32_t color)
{
    if (!lcd_initialized) {
        ESP_LOGW(TAG, "LCD未初始化，自动初始化");
        lcd_init();
    }

    uint16_t color16 = ((color >> 8) & 0xF800) | ((color >> 5) & 0x07E0) | ((color >> 3) & 0x001F);
    
    lcd_set_addr_window(0, 0, LCD_WIDTH - 1, LCD_HEIGHT - 1);
    
    for (int i = 0; i < LCD_PIXEL_COUNT; i++) {
        lcd_send_data16(color16);
    }
    
    ESP_LOGD(TAG, "清屏完成，颜色: 0x%06lX", color);
}

/**
 * @brief 区域填充
 * @param x1 起始X坐标
 * @param y1 起始Y坐标
 * @param x2 结束X坐标
 * @param y2 结束Y坐标
 * @param color 填充颜色
 */
void lcd_fill(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint32_t color)
{
    if (!lcd_initialized) {
        ESP_LOGW(TAG, "LCD未初始化，自动初始化");
        lcd_init();
    }

    if (x1 >= LCD_WIDTH || y1 >= LCD_HEIGHT || x2 >= LCD_WIDTH || y2 >= LCD_HEIGHT) {
        ESP_LOGE(TAG, "填充区域超出屏幕范围");
        return;
    }

    uint16_t color16 = ((color >> 8) & 0xF800) | ((color >> 5) & 0x07E0) | ((color >> 3) & 0x001F);
    uint32_t pixel_count = (x2 - x1 + 1) * (y2 - y1 + 1);
    
    lcd_set_addr_window(x1, y1, x2, y2);
    
    for (uint32_t i = 0; i < pixel_count; i++) {
        lcd_send_data16(color16);
    }
    
    ESP_LOGD(TAG, "区域填充完成: (%d,%d)-(%d,%d), 颜色: 0x%06lX", x1, y1, x2, y2, color);
}

/**
 * @brief 显示字符串
 * @param x X坐标
 * @param y Y坐标
 * @param width 显示区域宽度
 * @param height 显示区域高度
 * @param size 字体大小 (暂未使用)
 * @param str 字符串
 * @param color 字体颜色
 */
void lcd_show_string(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint8_t size, const char *str, uint32_t color)
{
    if (!lcd_initialized) {
        ESP_LOGW(TAG, "LCD未初始化，自动初始化");
        lcd_init();
    }

    if (str == NULL) {
        ESP_LOGE(TAG, "字符串指针为空");
        return;
    }

    // 简单实现：在指定区域显示背景色，实际字符显示需要字体数据
    lcd_fill(x, y, x + width - 1, y + height - 1, 0x000000);  // 黑色背景
    
    // 这里应该实现具体的字符绘制逻辑
    // 由于字体数据较大，这里只做框架实现
    ESP_LOGD(TAG, "显示字符串: \"%s\" 在 (%d,%d), 区域: %dx%d, 字体大小: %d", str, x, y, width, height, size);
}

/**
 * @brief 画点
 * @param x X坐标
 * @param y Y坐标
 * @param color 颜色
 */
void lcd_draw_point(uint16_t x, uint16_t y, uint32_t color)
{
    if (!lcd_initialized) {
        ESP_LOGW(TAG, "LCD未初始化，自动初始化");
        lcd_init();
    }

    if (x >= LCD_WIDTH || y >= LCD_HEIGHT) {
        return;
    }

    uint16_t color16 = ((color >> 8) & 0xF800) | ((color >> 5) & 0x07E0) | ((color >> 3) & 0x001F);
    
    lcd_set_addr_window(x, y, x, y);
    lcd_send_data16(color16);
}

/**
 * @brief 获取LCD宽度
 * @return LCD宽度
 */
uint16_t lcd_get_width(void)
{
    return LCD_WIDTH;
}

/**
 * @brief 获取LCD高度
 * @return LCD高度
 */
uint16_t lcd_get_height(void)
{
    return LCD_HEIGHT;
}