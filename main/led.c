/**
 * @file led.c
 * @brief LED控制驱动实现
 * @author ESP32项目
 * @date 2025
 */

#include "led.h"
#include "esp_log.h"

static const char *TAG = "LED";

// LED引脚定义 - 根据实际硬件连接修改
#define LED_GPIO_PIN    GPIO_NUM_2  // ESP32S3开发板通常使用GPIO2作为LED

static bool led_initialized = false;
static bool led_state = false;

/**
 * @brief 初始化LED引脚
 */
void led_init(void)
{
    if (led_initialized) {
        ESP_LOGW(TAG, "LED已经初始化");
        return;
    }

    // 配置GPIO
    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE,     // 禁用中断
        .mode = GPIO_MODE_OUTPUT,           // 输出模式
        .pin_bit_mask = (1ULL << LED_GPIO_PIN), // 引脚掩码
        .pull_down_en = 0,                  // 禁用下拉
        .pull_up_en = 0,                    // 禁用上拉
    };
    
    esp_err_t ret = gpio_config(&io_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "LED GPIO配置失败: %s", esp_err_to_name(ret));
        return;
    }

    // 初始状态设为关闭
    gpio_set_level(LED_GPIO_PIN, 0);
    led_state = false;
    led_initialized = true;
    
    ESP_LOGI(TAG, "LED初始化完成，使用GPIO%d", LED_GPIO_PIN);
}

/**
 * @brief 翻转LED状态
 */
void led_toggle(void)
{
    if (!led_initialized) {
        ESP_LOGW(TAG, "LED未初始化，自动初始化");
        led_init();
    }

    led_state = !led_state;
    gpio_set_level(LED_GPIO_PIN, led_state ? 1 : 0);
    
    ESP_LOGD(TAG, "LED状态切换为: %s", led_state ? "开启" : "关闭");
}

/**
 * @brief 点亮LED
 */
void led_on(void)
{
    if (!led_initialized) {
        ESP_LOGW(TAG, "LED未初始化，自动初始化");
        led_init();
    }

    led_state = true;
    gpio_set_level(LED_GPIO_PIN, 1);
    
    ESP_LOGD(TAG, "LED已点亮");
}

/**
 * @brief 熄灭LED
 */
void led_off(void)
{
    if (!led_initialized) {
        ESP_LOGW(TAG, "LED未初始化，自动初始化");
        led_init();
    }

    led_state = false;
    gpio_set_level(LED_GPIO_PIN, 0);
    
    ESP_LOGD(TAG, "LED已熄灭");
}

/**
 * @brief 获取LED当前状态
 * @return true: LED开启, false: LED关闭
 */
bool led_get_state(void)
{
    return led_state;
}

