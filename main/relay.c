/**
 * @file relay.c
 * @brief 继电器控制驱动实现
 * @author ESP32项目
 * @date 2025
 */

#include "relay.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "RELAY";

// 继电器引脚定义 - 根据实际硬件连接修改
// 这里假设使用30个继电器，通过IO扩展芯片控制
// 如果直接使用GPIO，需要修改为实际的GPIO引脚
static const gpio_num_t relay_pins[30] = {
    // 前8个使用直连GPIO (示例)
    GPIO_NUM_4, GPIO_NUM_5, GPIO_NUM_6, GPIO_NUM_7,
    GPIO_NUM_15, GPIO_NUM_16, GPIO_NUM_17, GPIO_NUM_18,
    // 其余通过IO扩展芯片控制，这里用占位符
    GPIO_NUM_NC, GPIO_NUM_NC, GPIO_NUM_NC, GPIO_NUM_NC,
    GPIO_NUM_NC, GPIO_NUM_NC, GPIO_NUM_NC, GPIO_NUM_NC,
    GPIO_NUM_NC, GPIO_NUM_NC, GPIO_NUM_NC, GPIO_NUM_NC,
    GPIO_NUM_NC, GPIO_NUM_NC, GPIO_NUM_NC, GPIO_NUM_NC,
    GPIO_NUM_NC, GPIO_NUM_NC, GPIO_NUM_NC, GPIO_NUM_NC,
    GPIO_NUM_NC, GPIO_NUM_NC
};

static bool relay_initialized = false;
static uint32_t relay_status = 0;  // 继电器状态位图

// 外部函数声明 - 用于IO扩展芯片控制
extern void xl9555_write_pin(uint8_t pin, uint8_t state);
extern uint8_t xl9555_read_pin(uint8_t pin);

/**
 * @brief 初始化继电器
 */
void relay_init(void)
{
    if (relay_initialized) {
        ESP_LOGW(TAG, "继电器已经初始化");
        return;
    }

    // 初始化直连GPIO继电器 (前8个)
    for (int i = 0; i < 8; i++) {
        if (relay_pins[i] != GPIO_NUM_NC) {
            gpio_config_t io_conf = {
                .intr_type = GPIO_INTR_DISABLE,
                .mode = GPIO_MODE_OUTPUT,
                .pin_bit_mask = (1ULL << relay_pins[i]),
                .pull_down_en = 0,
                .pull_up_en = 0,
            };
            
            esp_err_t ret = gpio_config(&io_conf);
            if (ret != ESP_OK) {
                ESP_LOGE(TAG, "继电器%d GPIO配置失败: %s", i, esp_err_to_name(ret));
                continue;
            }
            
            // 初始状态设为关闭
            gpio_set_level(relay_pins[i], RELAY_OFF);
        }
    }

    // 初始化IO扩展芯片继电器 (后22个)
    // 假设通过xl9555控制，引脚8-29对应xl9555的pin0-21
    for (int i = 8; i < 30; i++) {
        xl9555_write_pin(i - 8, RELAY_OFF);
    }

    relay_status = 0;
    relay_initialized = true;
    
    ESP_LOGI(TAG, "继电器初始化完成，支持30路继电器控制");
}

/**
 * @brief 控制单个继电器
 * @param index 继电器编号 (0-29)
 * @param state 继电器状态 (RELAY_ON/RELAY_OFF)
 */
void relay_control(uint8_t index, uint8_t state)
{
    if (!relay_initialized) {
        ESP_LOGW(TAG, "继电器未初始化，自动初始化");
        relay_init();
    }

    if (index >= 30) {
        ESP_LOGE(TAG, "继电器编号超出范围: %d", index);
        return;
    }

    // 更新状态位图
    if (state == RELAY_ON) {
        relay_status |= (1UL << index);
    } else {
        relay_status &= ~(1UL << index);
    }

    // 控制硬件
    if (index < 8) {
        // 直连GPIO控制
        if (relay_pins[index] != GPIO_NUM_NC) {
            gpio_set_level(relay_pins[index], state);
        }
    } else {
        // IO扩展芯片控制
        xl9555_write_pin(index - 8, state);
    }

    ESP_LOGD(TAG, "继电器%d已%s", index, state ? "开启" : "关闭");
}

/**
 * @brief 批量控制继电器
 * @param mask 继电器状态掩码，每一位对应一个继电器
 */
void relay_control_batch(uint32_t mask)
{
    if (!relay_initialized) {
        ESP_LOGW(TAG, "继电器未初始化，自动初始化");
        relay_init();
    }

    relay_status = mask & 0x3FFFFFFF;  // 只保留低30位

    // 控制前8个直连GPIO继电器
    for (int i = 0; i < 8; i++) {
        uint8_t state = (relay_status >> i) & 1;
        if (relay_pins[i] != GPIO_NUM_NC) {
            gpio_set_level(relay_pins[i], state);
        }
    }

    // 控制后22个IO扩展芯片继电器
    for (int i = 8; i < 30; i++) {
        uint8_t state = (relay_status >> i) & 1;
        xl9555_write_pin(i - 8, state);
    }

    ESP_LOGI(TAG, "批量控制继电器，状态掩码: 0x%08lX", relay_status);
}

/**
 * @brief 获取继电器状态
 * @return 继电器状态位图
 */
uint32_t relay_get_status(void)
{
    if (!relay_initialized) {
        ESP_LOGW(TAG, "继电器未初始化");
        return 0;
    }

    return relay_status;
}

/**
 * @brief 获取单个继电器状态
 * @param index 继电器编号 (0-29)
 * @return 继电器状态 (RELAY_ON/RELAY_OFF)
 */
uint8_t relay_get_single_status(uint8_t index)
{
    if (index >= 30) {
        ESP_LOGE(TAG, "继电器编号超出范围: %d", index);
        return RELAY_OFF;
    }

    return (relay_status >> index) & 1;
}

/**
 * @brief 关闭所有继电器
 */
void relay_all_off(void)
{
    relay_control_batch(0);
    ESP_LOGI(TAG, "所有继电器已关闭");
}

/**
 * @brief 开启所有继电器
 */
void relay_all_on(void)
{
    relay_control_batch(0x3FFFFFFF);  // 30位全1
    ESP_LOGI(TAG, "所有继电器已开启");
}

