/**
 * @file dht11.c
 * @brief DHT11温湿度传感器驱动实现
 * @author ESP32项目
 * @date 2025
 */

#include "dht11.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "rom/ets_sys.h"

static const char *TAG = "DHT11";

// DHT11引脚定义 - 根据实际硬件连接修改
#define DHT11_GPIO_PIN    GPIO_NUM_21

static bool dht11_initialized = false;

/**
 * @brief 微秒级延时
 * @param us 延时时间(微秒)
 */
static void delay_us(uint32_t us)
{
    ets_delay_us(us);
}

/**
 * @brief 设置GPIO为输入模式
 */
static void dht11_set_input(void)
{
    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = (1ULL << DHT11_GPIO_PIN),
        .pull_down_en = 0,
        .pull_up_en = 1,  // 启用上拉
    };
    gpio_config(&io_conf);
}

/**
 * @brief 设置GPIO为输出模式
 */
static void dht11_set_output(void)
{
    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << DHT11_GPIO_PIN),
        .pull_down_en = 0,
        .pull_up_en = 0,
    };
    gpio_config(&io_conf);
}

/**
 * @brief 初始化DHT11引脚
 */
void dht11_init(void)
{
    if (dht11_initialized) {
        ESP_LOGW(TAG, "DHT11已经初始化");
        return;
    }

    // 初始化为输出模式，输出高电平
    dht11_set_output();
    gpio_set_level(DHT11_GPIO_PIN, 1);
    
    dht11_initialized = true;
    ESP_LOGI(TAG, "DHT11初始化完成，使用GPIO%d", DHT11_GPIO_PIN);
}

/**
 * @brief 发送开始信号
 */
static void dht11_start_signal(void)
{
    dht11_set_output();
    
    // 拉低至少18ms
    gpio_set_level(DHT11_GPIO_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    
    // 拉高20-40us
    gpio_set_level(DHT11_GPIO_PIN, 1);
    delay_us(30);
    
    // 切换为输入模式
    dht11_set_input();
}

/**
 * @brief 等待DHT11响应
 * @return 0: 成功, -1: 超时
 */
static int dht11_wait_response(void)
{
    uint32_t timeout = 0;
    
    // 等待低电平响应信号
    while (gpio_get_level(DHT11_GPIO_PIN) == 1) {
        delay_us(1);
        if (++timeout > 100) {
            ESP_LOGE(TAG, "等待DHT11响应超时");
            return -1;
        }
    }
    
    timeout = 0;
    // 等待高电平
    while (gpio_get_level(DHT11_GPIO_PIN) == 0) {
        delay_us(1);
        if (++timeout > 100) {
            ESP_LOGE(TAG, "等待DHT11高电平超时");
            return -1;
        }
    }
    
    timeout = 0;
    // 等待低电平
    while (gpio_get_level(DHT11_GPIO_PIN) == 1) {
        delay_us(1);
        if (++timeout > 100) {
            ESP_LOGE(TAG, "等待DHT11准备信号超时");
            return -1;
        }
    }
    
    return 0;
}

/**
 * @brief 读取一个字节
 * @return 读取到的字节值
 */
static uint8_t dht11_read_byte(void)
{
    uint8_t byte = 0;
    uint32_t timeout;
    
    for (int i = 0; i < 8; i++) {
        timeout = 0;
        
        // 等待高电平
        while (gpio_get_level(DHT11_GPIO_PIN) == 0) {
            delay_us(1);
            if (++timeout > 100) {
                ESP_LOGE(TAG, "读取位%d时等待高电平超时", i);
                return 0;
            }
        }
        
        // 延时30us后检测电平
        delay_us(30);
        
        byte <<= 1;
        if (gpio_get_level(DHT11_GPIO_PIN) == 1) {
            byte |= 1;
        }
        
        timeout = 0;
        // 等待低电平
        while (gpio_get_level(DHT11_GPIO_PIN) == 1) {
            delay_us(1);
            if (++timeout > 100) {
                ESP_LOGE(TAG, "读取位%d时等待低电平超时", i);
                return byte;
            }
        }
    }
    
    return byte;
}

/**
 * @brief 读取温湿度数据
 * @param temp 温度值指针
 * @param humi 湿度值指针
 * @return 0: 成功, -1: 失败
 */
int dht11_read_data(uint8_t *temp, uint8_t *humi)
{
    if (!dht11_initialized) {
        ESP_LOGW(TAG, "DHT11未初始化，自动初始化");
        dht11_init();
    }

    if (temp == NULL || humi == NULL) {
        ESP_LOGE(TAG, "参数指针为空");
        return -1;
    }

    uint8_t data[5] = {0};
    
    // 禁用中断，确保时序准确
    portDISABLE_INTERRUPTS();
    
    // 发送开始信号
    dht11_start_signal();
    
    // 等待DHT11响应
    if (dht11_wait_response() != 0) {
        portENABLE_INTERRUPTS();
        return -1;
    }
    
    // 读取5个字节数据
    for (int i = 0; i < 5; i++) {
        data[i] = dht11_read_byte();
    }
    
    // 恢复中断
    portENABLE_INTERRUPTS();
    
    // 设置为输出模式，输出高电平
    dht11_set_output();
    gpio_set_level(DHT11_GPIO_PIN, 1);
    
    // 校验数据
    uint8_t checksum = data[0] + data[1] + data[2] + data[3];
    if (checksum != data[4]) {
        ESP_LOGE(TAG, "校验和错误: 计算值=0x%02X, 接收值=0x%02X", checksum, data[4]);
        return -1;
    }
    
    // 提取温湿度值
    *humi = data[0];  // 湿度整数部分
    *temp = data[2];  // 温度整数部分
    
    ESP_LOGD(TAG, "读取成功: 温度=%d℃, 湿度=%d%%", *temp, *humi);
    
    return 0;
}

/**
 * @brief 读取温湿度数据（带重试）
 * @param temp 温度值指针
 * @param humi 湿度值指针
 * @param retry_count 重试次数
 * @return 0: 成功, -1: 失败
 */
int dht11_read_data_retry(uint8_t *temp, uint8_t *humi, uint8_t retry_count)
{
    for (uint8_t i = 0; i < retry_count; i++) {
        if (dht11_read_data(temp, humi) == 0) {
            return 0;
        }
        
        ESP_LOGW(TAG, "第%d次读取失败，%s", i + 1, 
                 (i < retry_count - 1) ? "重试中..." : "放弃");
        
        if (i < retry_count - 1) {
            vTaskDelay(pdMS_TO_TICKS(2000));  // 等待2秒后重试
        }
    }
    
    return -1;
}

