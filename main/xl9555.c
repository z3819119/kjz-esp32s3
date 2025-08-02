/**
 * @file xl9555.c
 * @brief XL9555 IO扩展芯片驱动实现
 * @author ESP32项目
 * @date 2025
 */

#include "xl9555.h"
#include "iic.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "XL9555";

// 默认设备实例
static xl9555_device_t default_device = {0};

/**
 * @brief 写入寄存器
 * @param device 设备结构体指针
 * @param reg 寄存器地址
 * @param value 写入值
 * @return ESP_OK: 成功, 其他: 失败
 */
static esp_err_t xl9555_write_register(xl9555_device_t *device, uint8_t reg, uint8_t value)
{
    return iic_write_byte(device->device_addr, reg, value);
}

/**
 * @brief 读取寄存器
 * @param device 设备结构体指针
 * @param reg 寄存器地址
 * @param value 读取值指针
 * @return ESP_OK: 成功, 其他: 失败
 */
static esp_err_t xl9555_read_register(xl9555_device_t *device, uint8_t reg, uint8_t *value)
{
    return iic_read_byte(device->device_addr, reg, value);
}

/**
 * @brief 初始化XL9555设备
 * @param device 设备结构体指针
 * @param addr I2C设备地址
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_init(xl9555_device_t *device, uint8_t addr)
{
    if (device == NULL) {
        ESP_LOGE(TAG, "设备指针为空");
        return ESP_ERR_INVALID_ARG;
    }

    if (device->initialized) {
        ESP_LOGW(TAG, "XL9555设备已经初始化");
        return ESP_OK;
    }

    // 初始化I2C (如果未初始化)
    esp_err_t ret = iic_master_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C初始化失败");
        return ret;
    }

    // 设置设备地址
    device->device_addr = addr;

    // 检查设备是否存在
    if (!iic_device_exists(addr)) {
        ESP_LOGE(TAG, "XL9555设备不存在，地址: 0x%02X", addr);
        return ESP_ERR_NOT_FOUND;
    }

    // 读取当前配置
    ret = xl9555_read_register(device, XL9555_REG_CONFIG_PORT0, &device->config_cache[0]);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "读取端口0配置失败");
        return ret;
    }

    ret = xl9555_read_register(device, XL9555_REG_CONFIG_PORT1, &device->config_cache[1]);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "读取端口1配置失败");
        return ret;
    }

    // 读取当前输出状态
    ret = xl9555_read_register(device, XL9555_REG_OUTPUT_PORT0, &device->output_cache[0]);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "读取端口0输出状态失败");
        return ret;
    }

    ret = xl9555_read_register(device, XL9555_REG_OUTPUT_PORT1, &device->output_cache[1]);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "读取端口1输出状态失败");
        return ret;
    }

    device->initialized = true;
    ESP_LOGI(TAG, "XL9555设备初始化成功，地址: 0x%02X", addr);

    return ESP_OK;
}

/**
 * @brief 反初始化XL9555设备
 * @param device 设备结构体指针
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_deinit(xl9555_device_t *device)
{
    if (device == NULL) {
        ESP_LOGE(TAG, "设备指针为空");
        return ESP_ERR_INVALID_ARG;
    }

    if (!device->initialized) {
        ESP_LOGW(TAG, "XL9555设备未初始化");
        return ESP_OK;
    }

    // 清除状态
    memset(device, 0, sizeof(xl9555_device_t));
    
    ESP_LOGI(TAG, "XL9555设备反初始化完成");
    return ESP_OK;
}

/**
 * @brief 配置引脚方向
 * @param device 设备结构体指针
 * @param pin 引脚号 (0-15)
 * @param direction 方向 (XL9555_PIN_INPUT/XL9555_PIN_OUTPUT)
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_set_pin_direction(xl9555_device_t *device, uint8_t pin, uint8_t direction)
{
    if (device == NULL || !device->initialized) {
        ESP_LOGE(TAG, "设备未初始化");
        return ESP_ERR_INVALID_STATE;
    }

    if (pin >= XL9555_PIN_COUNT) {
        ESP_LOGE(TAG, "引脚号超出范围: %d", pin);
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t port = (pin >= 8) ? 1 : 0;
    uint8_t bit = pin % 8;
    uint8_t reg = (port == 0) ? XL9555_REG_CONFIG_PORT0 : XL9555_REG_CONFIG_PORT1;

    // 更新缓存
    if (direction == XL9555_PIN_INPUT) {
        device->config_cache[port] |= (1 << bit);
    } else {
        device->config_cache[port] &= ~(1 << bit);
    }

    // 写入寄存器
    esp_err_t ret = xl9555_write_register(device, reg, device->config_cache[port]);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "配置引脚%d方向失败", pin);
        return ret;
    }

    ESP_LOGD(TAG, "引脚%d配置为%s", pin, (direction == XL9555_PIN_INPUT) ? "输入" : "输出");
    return ESP_OK;
}

/**
 * @brief 配置端口方向
 * @param device 设备结构体指针
 * @param port 端口号 (XL9555_PORT0/XL9555_PORT1)
 * @param direction_mask 方向掩码 (1=输入, 0=输出)
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_set_port_direction(xl9555_device_t *device, xl9555_port_t port, uint8_t direction_mask)
{
    if (device == NULL || !device->initialized) {
        ESP_LOGE(TAG, "设备未初始化");
        return ESP_ERR_INVALID_STATE;
    }

    if (port > XL9555_PORT1) {
        ESP_LOGE(TAG, "端口号无效: %d", port);
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t reg = (port == XL9555_PORT0) ? XL9555_REG_CONFIG_PORT0 : XL9555_REG_CONFIG_PORT1;

    // 更新缓存
    device->config_cache[port] = direction_mask;

    // 写入寄存器
    esp_err_t ret = xl9555_write_register(device, reg, direction_mask);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "配置端口%d方向失败", port);
        return ret;
    }

    ESP_LOGD(TAG, "端口%d方向配置: 0x%02X", port, direction_mask);
    return ESP_OK;
}

/**
 * @brief 写入引脚状态
 * @param device 设备结构体指针
 * @param pin 引脚号 (0-15)
 * @param state 引脚状态 (XL9555_PIN_HIGH/XL9555_PIN_LOW)
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_write_pin(xl9555_device_t *device, uint8_t pin, uint8_t state)
{
    if (device == NULL || !device->initialized) {
        ESP_LOGE(TAG, "设备未初始化");
        return ESP_ERR_INVALID_STATE;
    }

    if (pin >= XL9555_PIN_COUNT) {
        ESP_LOGE(TAG, "引脚号超出范围: %d", pin);
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t port = (pin >= 8) ? 1 : 0;
    uint8_t bit = pin % 8;
    uint8_t reg = (port == 0) ? XL9555_REG_OUTPUT_PORT0 : XL9555_REG_OUTPUT_PORT1;

    // 更新缓存
    if (state == XL9555_PIN_HIGH) {
        device->output_cache[port] |= (1 << bit);
    } else {
        device->output_cache[port] &= ~(1 << bit);
    }

    // 写入寄存器
    esp_err_t ret = xl9555_write_register(device, reg, device->output_cache[port]);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "写入引脚%d状态失败", pin);
        return ret;
    }

    ESP_LOGD(TAG, "引脚%d设置为%s", pin, (state == XL9555_PIN_HIGH) ? "高电平" : "低电平");
    return ESP_OK;
}

/**
 * @brief 读取引脚状态
 * @param device 设备结构体指针
 * @param pin 引脚号 (0-15)
 * @param state 引脚状态指针
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_read_pin(xl9555_device_t *device, uint8_t pin, uint8_t *state)
{
    if (device == NULL || !device->initialized) {
        ESP_LOGE(TAG, "设备未初始化");
        return ESP_ERR_INVALID_STATE;
    }

    if (pin >= XL9555_PIN_COUNT || state == NULL) {
        ESP_LOGE(TAG, "参数无效");
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t port = (pin >= 8) ? 1 : 0;
    uint8_t bit = pin % 8;
    uint8_t reg = (port == 0) ? XL9555_REG_INPUT_PORT0 : XL9555_REG_INPUT_PORT1;
    uint8_t port_value;

    // 读取端口值
    esp_err_t ret = xl9555_read_register(device, reg, &port_value);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "读取引脚%d状态失败", pin);
        return ret;
    }

    *state = (port_value >> bit) & 1;
    ESP_LOGD(TAG, "引脚%d状态: %s", pin, (*state == XL9555_PIN_HIGH) ? "高电平" : "低电平");
    return ESP_OK;
}

/**
 * @brief 写入端口状态
 * @param device 设备结构体指针
 * @param port 端口号 (XL9555_PORT0/XL9555_PORT1)
 * @param value 端口值
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_write_port(xl9555_device_t *device, xl9555_port_t port, uint8_t value)
{
    if (device == NULL || !device->initialized) {
        ESP_LOGE(TAG, "设备未初始化");
        return ESP_ERR_INVALID_STATE;
    }

    if (port > XL9555_PORT1) {
        ESP_LOGE(TAG, "端口号无效: %d", port);
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t reg = (port == XL9555_PORT0) ? XL9555_REG_OUTPUT_PORT0 : XL9555_REG_OUTPUT_PORT1;

    // 更新缓存
    device->output_cache[port] = value;

    // 写入寄存器
    esp_err_t ret = xl9555_write_register(device, reg, value);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "写入端口%d状态失败", port);
        return ret;
    }

    ESP_LOGD(TAG, "端口%d设置为: 0x%02X", port, value);
    return ESP_OK;
}

/**
 * @brief 读取端口状态
 * @param device 设备结构体指针
 * @param port 端口号 (XL9555_PORT0/XL9555_PORT1)
 * @param value 端口值指针
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_read_port(xl9555_device_t *device, xl9555_port_t port, uint8_t *value)
{
    if (device == NULL || !device->initialized) {
        ESP_LOGE(TAG, "设备未初始化");
        return ESP_ERR_INVALID_STATE;
    }

    if (port > XL9555_PORT1 || value == NULL) {
        ESP_LOGE(TAG, "参数无效");
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t reg = (port == XL9555_PORT0) ? XL9555_REG_INPUT_PORT0 : XL9555_REG_INPUT_PORT1;

    // 读取端口值
    esp_err_t ret = xl9555_read_register(device, reg, value);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "读取端口%d状态失败", port);
        return ret;
    }

    ESP_LOGD(TAG, "端口%d状态: 0x%02X", port, *value);
    return ESP_OK;
}

/**
 * @brief 批量写入所有引脚状态
 * @param device 设备结构体指针
 * @param value 16位值 (低8位对应端口0，高8位对应端口1)
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_write_all_pins(xl9555_device_t *device, uint16_t value)
{
    esp_err_t ret;

    ret = xl9555_write_port(device, XL9555_PORT0, value & 0xFF);
    if (ret != ESP_OK) {
        return ret;
    }

    ret = xl9555_write_port(device, XL9555_PORT1, (value >> 8) & 0xFF);
    if (ret != ESP_OK) {
        return ret;
    }

    ESP_LOGD(TAG, "所有引脚设置为: 0x%04X", value);
    return ESP_OK;
}

/**
 * @brief 批量读取所有引脚状态
 * @param device 设备结构体指针
 * @param value 16位值指针 (低8位对应端口0，高8位对应端口1)
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_read_all_pins(xl9555_device_t *device, uint16_t *value)
{
    if (value == NULL) {
        ESP_LOGE(TAG, "值指针为空");
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t port0_value, port1_value;
    esp_err_t ret;

    ret = xl9555_read_port(device, XL9555_PORT0, &port0_value);
    if (ret != ESP_OK) {
        return ret;
    }

    ret = xl9555_read_port(device, XL9555_PORT1, &port1_value);
    if (ret != ESP_OK) {
        return ret;
    }

    *value = port0_value | (port1_value << 8);
    ESP_LOGD(TAG, "所有引脚状态: 0x%04X", *value);
    return ESP_OK;
}

// 简化接口实现
/**
 * @brief 使用默认设备初始化XL9555
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_default_init(void)
{
    return xl9555_init(&default_device, XL9555_ADDR_DEFAULT);
}

/**
 * @brief 使用默认设备写入引脚 (简化接口)
 * @param pin 引脚号 (0-15)
 * @param state 引脚状态
 */
void xl9555_write_pin(uint8_t pin, uint8_t state)
{
    xl9555_write_pin(&default_device, pin, state);
}

/**
 * @brief 使用默认设备读取引脚 (简化接口)
 * @param pin 引脚号 (0-15)
 * @return 引脚状态
 */
uint8_t xl9555_read_pin(uint8_t pin)
{
    uint8_t state = 0;
    xl9555_read_pin(&default_device, pin, &state);
    return state;
}

