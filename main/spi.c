/**
 * @file spi.c
 * @brief SPI通信驱动实现
 * @author ESP32项目
 * @date 2025
 */

#include "spi.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "SPI";
static bool spi_initialized = false;

/**
 * @brief 初始化SPI主机
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_master_init(void)
{
    if (spi_initialized) {
        ESP_LOGW(TAG, "SPI已经初始化");
        return ESP_OK;
    }

    esp_err_t ret;

    // SPI总线配置
    spi_bus_config_t buscfg = {
        .miso_io_num = SPI_PIN_MISO,
        .mosi_io_num = SPI_PIN_MOSI,
        .sclk_io_num = SPI_PIN_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4096,  // 最大传输大小
    };

    // 初始化SPI总线
    ret = spi_bus_initialize(SPI_HOST_ID, &buscfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI总线初始化失败: %s", esp_err_to_name(ret));
        return ret;
    }

    spi_initialized = true;
    ESP_LOGI(TAG, "SPI主机初始化完成，MISO: GPIO%d, MOSI: GPIO%d, CLK: GPIO%d", 
             SPI_PIN_MISO, SPI_PIN_MOSI, SPI_PIN_CLK);

    return ESP_OK;
}

/**
 * @brief 反初始化SPI主机
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_master_deinit(void)
{
    if (!spi_initialized) {
        ESP_LOGW(TAG, "SPI未初始化");
        return ESP_OK;
    }

    esp_err_t ret = spi_bus_free(SPI_HOST_ID);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI总线释放失败: %s", esp_err_to_name(ret));
        return ret;
    }

    spi_initialized = false;
    ESP_LOGI(TAG, "SPI主机反初始化完成");

    return ESP_OK;
}

/**
 * @brief 添加SPI设备
 * @param config 设备配置
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_add_device(spi_device_config_t *config)
{
    if (!spi_initialized) {
        ESP_LOGW(TAG, "SPI未初始化，自动初始化");
        esp_err_t ret = spi_master_init();
        if (ret != ESP_OK) {
            return ret;
        }
    }

    if (config == NULL) {
        ESP_LOGE(TAG, "配置参数为空");
        return ESP_ERR_INVALID_ARG;
    }

    // SPI设备配置
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = config->clock_speed_hz,
        .mode = config->mode,
        .spics_io_num = config->cs_pin,
        .queue_size = config->queue_size,
    };

    esp_err_t ret = spi_bus_add_device(SPI_HOST_ID, &devcfg, &config->handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI设备添加失败: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "SPI设备添加成功，CS: GPIO%d, 频率: %dHz, 模式: %d", 
             config->cs_pin, config->clock_speed_hz, config->mode);

    return ESP_OK;
}

/**
 * @brief 移除SPI设备
 * @param device 设备句柄
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_remove_device(spi_device_t device)
{
    if (device == NULL) {
        ESP_LOGE(TAG, "设备句柄为空");
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t ret = spi_bus_remove_device(device);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI设备移除失败: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "SPI设备移除成功");
    return ESP_OK;
}

/**
 * @brief SPI传输数据
 * @param device 设备句柄
 * @param tx_data 发送数据缓冲区
 * @param rx_data 接收数据缓冲区
 * @param len 数据长度
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_transfer(spi_device_t device, const uint8_t *tx_data, uint8_t *rx_data, size_t len)
{
    if (device == NULL) {
        ESP_LOGE(TAG, "设备句柄为空");
        return ESP_ERR_INVALID_ARG;
    }

    if (len == 0) {
        ESP_LOGW(TAG, "传输长度为0");
        return ESP_OK;
    }

    spi_transaction_t trans;
    memset(&trans, 0, sizeof(trans));
    
    trans.length = len * 8;  // 位长度
    trans.tx_buffer = tx_data;
    trans.rx_buffer = rx_data;

    esp_err_t ret = spi_device_polling_transmit(device, &trans);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI传输失败: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGD(TAG, "SPI传输成功，长度: %d", len);
    return ESP_OK;
}

/**
 * @brief SPI发送数据
 * @param device 设备句柄
 * @param data 发送数据缓冲区
 * @param len 数据长度
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_transmit(spi_device_t device, const uint8_t *data, size_t len)
{
    return spi_transfer(device, data, NULL, len);
}

/**
 * @brief SPI接收数据
 * @param device 设备句柄
 * @param data 接收数据缓冲区
 * @param len 数据长度
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_receive(spi_device_t device, uint8_t *data, size_t len)
{
    return spi_transfer(device, NULL, data, len);
}

/**
 * @brief SPI写入单个字节
 * @param device 设备句柄
 * @param data 要写入的字节
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_write_byte(spi_device_t device, uint8_t data)
{
    return spi_transmit(device, &data, 1);
}

/**
 * @brief SPI读取单个字节
 * @param device 设备句柄
 * @param data 读取数据的指针
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_read_byte(spi_device_t device, uint8_t *data)
{
    if (data == NULL) {
        ESP_LOGE(TAG, "数据指针为空");
        return ESP_ERR_INVALID_ARG;
    }

    return spi_receive(device, data, 1);
}

/**
 * @brief SPI写入16位数据
 * @param device 设备句柄
 * @param data 要写入的16位数据
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_write_word(spi_device_t device, uint16_t data)
{
    if (device == NULL) {
        ESP_LOGE(TAG, "设备句柄为空");
        return ESP_ERR_INVALID_ARG;
    }

    spi_transaction_t trans;
    memset(&trans, 0, sizeof(trans));
    
    trans.length = 16;  // 16位
    trans.tx_data[0] = (data >> 8) & 0xFF;  // 高字节
    trans.tx_data[1] = data & 0xFF;         // 低字节
    trans.flags = SPI_TRANS_USE_TXDATA;

    esp_err_t ret = spi_device_polling_transmit(device, &trans);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI写入16位数据失败: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGD(TAG, "SPI写入16位数据成功: 0x%04X", data);
    return ESP_OK;
}

/**
 * @brief SPI读取16位数据
 * @param device 设备句柄
 * @param data 读取数据的指针
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t spi_read_word(spi_device_t device, uint16_t *data)
{
    if (device == NULL || data == NULL) {
        ESP_LOGE(TAG, "参数为空");
        return ESP_ERR_INVALID_ARG;
    }

    spi_transaction_t trans;
    memset(&trans, 0, sizeof(trans));
    
    trans.length = 16;  // 16位
    trans.rxlength = 16;
    trans.flags = SPI_TRANS_USE_RXDATA;

    esp_err_t ret = spi_device_polling_transmit(device, &trans);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI读取16位数据失败: %s", esp_err_to_name(ret));
        return ret;
    }

    *data = (trans.rx_data[0] << 8) | trans.rx_data[1];
    ESP_LOGD(TAG, "SPI读取16位数据成功: 0x%04X", *data);
    return ESP_OK;
}

/**
 * @brief 获取默认设备配置
 * @param config 配置结构体指针
 * @param cs_pin 片选引脚
 */
void spi_get_default_config(spi_device_config_t *config, int cs_pin)
{
    if (config == NULL) {
        ESP_LOGE(TAG, "配置指针为空");
        return;
    }

    config->cs_pin = cs_pin;
    config->clock_speed_hz = SPI_CLOCK_SPEED_HZ;
    config->mode = 0;  // SPI模式0
    config->queue_size = SPI_QUEUE_SIZE;
    config->handle = NULL;

    ESP_LOGD(TAG, "获取默认SPI配置: CS=GPIO%d, 频率=%dHz, 模式=%d", 
             cs_pin, SPI_CLOCK_SPEED_HZ, 0);
}

