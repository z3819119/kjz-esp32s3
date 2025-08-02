/**
 * @file iic.h
 * @brief I2C通信驱动头文件
 * @author ESP32项目
 * @date 2025
 */

#ifndef IIC_H
#define IIC_H

#include <stdint.h>
#include "esp_err.h"

// I2C端口定义
#define IIC_MASTER_PORT         I2C_NUM_0
#define IIC_MASTER_FREQ_HZ      100000    // 100kHz
#define IIC_MASTER_TX_BUF_LEN   0         // 主机模式不需要缓冲区
#define IIC_MASTER_RX_BUF_LEN   0         // 主机模式不需要缓冲区
#define IIC_MASTER_TIMEOUT_MS   1000      // 超时时间

// I2C引脚定义 - 根据实际硬件连接修改
#define IIC_MASTER_SCL_IO       GPIO_NUM_22
#define IIC_MASTER_SDA_IO       GPIO_NUM_21

// 函数声明
/**
 * @brief 初始化I2C主机
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t iic_master_init(void);

/**
 * @brief 反初始化I2C主机
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t iic_master_deinit(void);

/**
 * @brief 写入数据到I2C设备
 * @param device_addr 设备地址
 * @param reg_addr 寄存器地址
 * @param data 要写入的数据
 * @param len 数据长度
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t iic_master_write(uint8_t device_addr, uint8_t reg_addr, uint8_t *data, size_t len);

/**
 * @brief 从I2C设备读取数据
 * @param device_addr 设备地址
 * @param reg_addr 寄存器地址
 * @param data 读取数据的缓冲区
 * @param len 要读取的数据长度
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t iic_master_read(uint8_t device_addr, uint8_t reg_addr, uint8_t *data, size_t len);

/**
 * @brief 写入单个字节到I2C设备
 * @param device_addr 设备地址
 * @param reg_addr 寄存器地址
 * @param data 要写入的字节
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t iic_write_byte(uint8_t device_addr, uint8_t reg_addr, uint8_t data);

/**
 * @brief 从I2C设备读取单个字节
 * @param device_addr 设备地址
 * @param reg_addr 寄存器地址
 * @param data 读取数据的指针
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t iic_read_byte(uint8_t device_addr, uint8_t reg_addr, uint8_t *data);

/**
 * @brief 扫描I2C总线上的设备
 * @param found_devices 找到的设备地址数组
 * @param max_devices 最大设备数量
 * @return 找到的设备数量
 */
int iic_scan_devices(uint8_t *found_devices, int max_devices);

/**
 * @brief 检查I2C设备是否存在
 * @param device_addr 设备地址
 * @return true: 设备存在, false: 设备不存在
 */
bool iic_device_exists(uint8_t device_addr);

#endif // IIC_H

