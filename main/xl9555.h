/**
 * @file xl9555.h
 * @brief XL9555 IO扩展芯片驱动头文件
 * @author ESP32项目
 * @date 2025
 */

#ifndef XL9555_H
#define XL9555_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

// XL9555设备地址 - 根据硬件连接的A0、A1、A2引脚状态确定
#define XL9555_ADDR_BASE        0x20  // 基础地址 (A2=A1=A0=0)
#define XL9555_ADDR_DEFAULT     XL9555_ADDR_BASE

// XL9555寄存器地址
#define XL9555_REG_INPUT_PORT0      0x00  // 输入端口0寄存器
#define XL9555_REG_INPUT_PORT1      0x01  // 输入端口1寄存器
#define XL9555_REG_OUTPUT_PORT0     0x02  // 输出端口0寄存器
#define XL9555_REG_OUTPUT_PORT1     0x03  // 输出端口1寄存器
#define XL9555_REG_INVERT_PORT0     0x04  // 极性反转端口0寄存器
#define XL9555_REG_INVERT_PORT1     0x05  // 极性反转端口1寄存器
#define XL9555_REG_CONFIG_PORT0     0x06  // 配置端口0寄存器 (1=输入, 0=输出)
#define XL9555_REG_CONFIG_PORT1     0x07  // 配置端口1寄存器 (1=输入, 0=输出)

// 引脚定义
#define XL9555_PIN_COUNT            16    // 总引脚数
#define XL9555_PORT0_PIN_COUNT      8     // 端口0引脚数
#define XL9555_PORT1_PIN_COUNT      8     // 端口1引脚数

// 引脚状态
#define XL9555_PIN_LOW              0
#define XL9555_PIN_HIGH             1

// 引脚方向
#define XL9555_PIN_OUTPUT           0
#define XL9555_PIN_INPUT            1

// 端口定义
typedef enum {
    XL9555_PORT0 = 0,
    XL9555_PORT1 = 1
} xl9555_port_t;

// 设备配置结构体
typedef struct {
    uint8_t device_addr;        // I2C设备地址
    bool initialized;           // 初始化状态
    uint8_t output_cache[2];    // 输出状态缓存
    uint8_t config_cache[2];    // 配置状态缓存
} xl9555_device_t;

// 函数声明
/**
 * @brief 初始化XL9555设备
 * @param device 设备结构体指针
 * @param addr I2C设备地址
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_init(xl9555_device_t *device, uint8_t addr);

/**
 * @brief 反初始化XL9555设备
 * @param device 设备结构体指针
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_deinit(xl9555_device_t *device);

/**
 * @brief 配置引脚方向
 * @param device 设备结构体指针
 * @param pin 引脚号 (0-15)
 * @param direction 方向 (XL9555_PIN_INPUT/XL9555_PIN_OUTPUT)
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_set_pin_direction(xl9555_device_t *device, uint8_t pin, uint8_t direction);

/**
 * @brief 配置端口方向
 * @param device 设备结构体指针
 * @param port 端口号 (XL9555_PORT0/XL9555_PORT1)
 * @param direction_mask 方向掩码 (1=输入, 0=输出)
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_set_port_direction(xl9555_device_t *device, xl9555_port_t port, uint8_t direction_mask);

/**
 * @brief 写入引脚状态
 * @param device 设备结构体指针
 * @param pin 引脚号 (0-15)
 * @param state 引脚状态 (XL9555_PIN_HIGH/XL9555_PIN_LOW)
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_write_pin(xl9555_device_t *device, uint8_t pin, uint8_t state);

/**
 * @brief 读取引脚状态
 * @param device 设备结构体指针
 * @param pin 引脚号 (0-15)
 * @param state 引脚状态指针
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_read_pin(xl9555_device_t *device, uint8_t pin, uint8_t *state);

/**
 * @brief 写入端口状态
 * @param device 设备结构体指针
 * @param port 端口号 (XL9555_PORT0/XL9555_PORT1)
 * @param value 端口值
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_write_port(xl9555_device_t *device, xl9555_port_t port, uint8_t value);

/**
 * @brief 读取端口状态
 * @param device 设备结构体指针
 * @param port 端口号 (XL9555_PORT0/XL9555_PORT1)
 * @param value 端口值指针
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_read_port(xl9555_device_t *device, xl9555_port_t port, uint8_t *value);

/**
 * @brief 翻转引脚状态
 * @param device 设备结构体指针
 * @param pin 引脚号 (0-15)
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_toggle_pin(xl9555_device_t *device, uint8_t pin);

/**
 * @brief 设置引脚极性反转
 * @param device 设备结构体指针
 * @param pin 引脚号 (0-15)
 * @param invert 是否反转 (true=反转, false=不反转)
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_set_pin_invert(xl9555_device_t *device, uint8_t pin, bool invert);

/**
 * @brief 批量写入所有引脚状态
 * @param device 设备结构体指针
 * @param value 16位值 (低8位对应端口0，高8位对应端口1)
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_write_all_pins(xl9555_device_t *device, uint16_t value);

/**
 * @brief 批量读取所有引脚状态
 * @param device 设备结构体指针
 * @param value 16位值指针 (低8位对应端口0，高8位对应端口1)
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_read_all_pins(xl9555_device_t *device, uint16_t *value);

// 简化接口 - 使用默认设备
/**
 * @brief 使用默认设备初始化XL9555
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t xl9555_default_init(void);

/**
 * @brief 使用默认设备写入引脚 (简化接口)
 * @param pin 引脚号 (0-15)
 * @param state 引脚状态
 */
void xl9555_write_pin(uint8_t pin, uint8_t state);

/**
 * @brief 使用默认设备读取引脚 (简化接口)
 * @param pin 引脚号 (0-15)
 * @return 引脚状态
 */
uint8_t xl9555_read_pin(uint8_t pin);

#endif // XL9555_H

