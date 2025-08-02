/**
 * @file spi.h
 * @brief SPI通信驱动头文件
 * @author ESP32项目
 * @date 2025
 */

#ifndef SPI_H
#define SPI_H

#include <stdint.h>
#include "esp_err.h"
#include "driver/spi_master.h"

// SPI配置定义
#define SPI_HOST_ID             SPI3_HOST
#define SPI_CLOCK_SPEED_HZ      (1 * 1000 * 1000)  // 1MHz
#define SPI_QUEUE_SIZE          7

// SPI引脚定义 - 根据实际硬件连接修改
#define SPI_PIN_MISO            GPIO_NUM_19
#define SPI_PIN_MOSI            GPIO_NUM_23
#define SPI_PIN_CLK             GPIO_NUM_18
#define SPI_PIN_CS              GPIO_NUM_5

// SPI设备句柄类型
typedef spi_device_handle_t spi_device_t;

// SPI设备配置结构体
typedef struct {
    int cs_pin;                 // 片选引脚
    int clock_speed_hz;         // 时钟频率
    int mode;                   // SPI模式 (0-3)
    int queue_size;             // 队列大小
    spi_device_t handle;        // 设备句柄
} spi_device_config_t;

// 函数声明
/**
 * @brief 初始化SPI主机
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_master_init(void);

/**
 * @brief 反初始化SPI主机
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_master_deinit(void);

/**
 * @brief 添加SPI设备
 * @param config 设备配置
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_add_device(spi_device_config_t *config);

/**
 * @brief 移除SPI设备
 * @param device 设备句柄
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_remove_device(spi_device_t device);

/**
 * @brief SPI传输数据
 * @param device 设备句柄
 * @param tx_data 发送数据缓冲区
 * @param rx_data 接收数据缓冲区
 * @param len 数据长度
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_transfer(spi_device_t device, const uint8_t *tx_data, uint8_t *rx_data, size_t len);

/**
 * @brief SPI发送数据
 * @param device 设备句柄
 * @param data 发送数据缓冲区
 * @param len 数据长度
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_transmit(spi_device_t device, const uint8_t *data, size_t len);

/**
 * @brief SPI接收数据
 * @param device 设备句柄
 * @param data 接收数据缓冲区
 * @param len 数据长度
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_receive(spi_device_t device, uint8_t *data, size_t len);

/**
 * @brief SPI写入单个字节
 * @param device 设备句柄
 * @param data 要写入的字节
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_write_byte(spi_device_t device, uint8_t data);

/**
 * @brief SPI读取单个字节
 * @param device 设备句柄
 * @param data 读取数据的指针
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_read_byte(spi_device_t device, uint8_t *data);

/**
 * @brief SPI写入16位数据
 * @param device 设备句柄
 * @param data 要写入的16位数据
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_write_word(spi_device_t device, uint16_t data);

/**
 * @brief SPI读取16位数据
 * @param device 设备句柄
 * @param data 读取数据的指针
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_read_word(spi_device_t device, uint16_t *data);

/**
 * @brief 获取默认设备配置
 * @param config 配置结构体指针
 * @param cs_pin 片选引脚
 */
void spi_get_default_config(spi_device_config_t *config, int cs_pin);

#endif // SPI_H

