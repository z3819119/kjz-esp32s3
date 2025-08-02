/**
 * @file iic.c
 * @brief I2C通信驱动实现
 * @author ESP32项目
 * @date 2025
 */

#include "iic.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "IIC";
static bool iic_initialized = false;

/**
 * @brief 初始化I2C主机
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t iic_master_init(void)
{
    if (iic_initialized) {
        ESP_LOGW(TAG, "I2C已经初始化");
        return ESP_OK;
    }

    esp_err_t ret;

    // I2C配置结构体
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = IIC_MASTER_SDA_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_io_num = IIC_MASTER_SCL_IO,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = IIC_MASTER_FREQ_HZ,
    };

    // 配置I2C参数
    ret = i2c_param_config(IIC_MASTER_PORT, &conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C参数配置失败: %s", esp_err_to_name(ret));
        return ret;
    }

    // 安装I2C驱动
    ret = i2c_driver_install(IIC_MASTER_PORT, conf.mode, 
                            IIC_MASTER_RX_BUF_LEN, 
                            IIC_MASTER_TX_BUF_LEN, 0);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C驱动安装失败: %s", esp_err_to_name(ret));
        return ret;
    }

    iic_initialized = true;
    ESP_LOGI(TAG, "I2C主机初始化完成，SCL: GPIO%d, SDA: GPIO%d, 频率: %dHz", 
             IIC_MASTER_SCL_IO, IIC_MASTER_SDA_IO, IIC_MASTER_FREQ_HZ);

    return ESP_OK;
}

/**
 * @brief 反初始化I2C主机
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t iic_master_deinit(void)
{
    if (!iic_initialized) {
        ESP_LOGW(TAG, "I2C未初始化");
        return ESP_OK;
    }

    esp_err_t ret = i2c_driver_delete(IIC_MASTER_PORT);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C驱动删除失败: %s", esp_err_to_name(ret));
        return ret;
    }

    iic_initialized = false;
    ESP_LOGI(TAG, "I2C主机反初始化完成");

    return ESP_OK;
}

/**
 * @brief 写入数据到I2C设备
 * @param device_addr 设备地址
 * @param reg_addr 寄存器地址
 * @param data 要写入的数据
 * @param len 数据长度
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t iic_master_write(uint8_t device_addr, uint8_t reg_addr, uint8_t *data, size_t len)
{
    if (!iic_initialized) {
        ESP_LOGW(TAG, "I2C未初始化，自动初始化");
        esp_err_t ret = iic_master_init();
        if (ret != ESP_OK) {
            return ret;
        }
    }

    if (data == NULL || len == 0) {
        ESP_LOGE(TAG, "无效的数据参数");
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t ret;
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();

    // 开始信号
    i2c_master_start(cmd);
    
    // 发送设备地址 + 写位
    i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_WRITE, true);
    
    // 发送寄存器地址
    i2c_master_write_byte(cmd, reg_addr, true);
    
    // 发送数据
    i2c_master_write(cmd, data, len, true);
    
    // 停止信号
    i2c_master_stop(cmd);

    // 执行命令
    ret = i2c_master_cmd_begin(IIC_MASTER_PORT, cmd, pdMS_TO_TICKS(IIC_MASTER_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C写入失败: 设备地址=0x%02X, 寄存器=0x%02X, 错误=%s", 
                 device_addr, reg_addr, esp_err_to_name(ret));
    } else {
        ESP_LOGD(TAG, "I2C写入成功: 设备地址=0x%02X, 寄存器=0x%02X, 长度=%d", 
                 device_addr, reg_addr, len);
    }

    return ret;
}

/**
 * @brief 从I2C设备读取数据
 * @param device_addr 设备地址
 * @param reg_addr 寄存器地址
 * @param data 读取数据的缓冲区
 * @param len 要读取的数据长度
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t iic_master_read(uint8_t device_addr, uint8_t reg_addr, uint8_t *data, size_t len)
{
    if (!iic_initialized) {
        ESP_LOGW(TAG, "I2C未初始化，自动初始化");
        esp_err_t ret = iic_master_init();
        if (ret != ESP_OK) {
            return ret;
        }
    }

    if (data == NULL || len == 0) {
        ESP_LOGE(TAG, "无效的数据参数");
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t ret;
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();

    // 写入寄存器地址
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg_addr, true);

    // 重新开始，读取数据
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_READ, true);

    if (len > 1) {
        i2c_master_read(cmd, data, len - 1, I2C_MASTER_ACK);
    }
    i2c_master_read_byte(cmd, data + len - 1, I2C_MASTER_NACK);

    i2c_master_stop(cmd);

    // 执行命令
    ret = i2c_master_cmd_begin(IIC_MASTER_PORT, cmd, pdMS_TO_TICKS(IIC_MASTER_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C读取失败: 设备地址=0x%02X, 寄存器=0x%02X, 错误=%s", 
                 device_addr, reg_addr, esp_err_to_name(ret));
    } else {
        ESP_LOGD(TAG, "I2C读取成功: 设备地址=0x%02X, 寄存器=0x%02X, 长度=%d", 
                 device_addr, reg_addr, len);
    }

    return ret;
}

/**
 * @brief 写入单个字节到I2C设备
 * @param device_addr 设备地址
 * @param reg_addr 寄存器地址
 * @param data 要写入的字节
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t iic_write_byte(uint8_t device_addr, uint8_t reg_addr, uint8_t data)
{
    return iic_master_write(device_addr, reg_addr, &data, 1);
}

/**
 * @brief 从I2C设备读取单个字节
 * @param device_addr 设备地址
 * @param reg_addr 寄存器地址
 * @param data 读取数据的指针
 * @return ESP_OK: 成功, 其他: 失败
 */
esp_err_t iic_read_byte(uint8_t device_addr, uint8_t reg_addr, uint8_t *data)
{
    return iic_master_read(device_addr, reg_addr, data, 1);
}

/**
 * @brief 扫描I2C总线上的设备
 * @param found_devices 找到的设备地址数组
 * @param max_devices 最大设备数量
 * @return 找到的设备数量
 */
int iic_scan_devices(uint8_t *found_devices, int max_devices)
{
    if (!iic_initialized) {
        ESP_LOGW(TAG, "I2C未初始化，自动初始化");
        if (iic_master_init() != ESP_OK) {
            return 0;
        }
    }

    int found_count = 0;
    ESP_LOGI(TAG, "开始扫描I2C设备...");

    for (uint8_t addr = 1; addr < 127 && found_count < max_devices; addr++) {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_WRITE, true);
        i2c_master_stop(cmd);

        esp_err_t ret = i2c_master_cmd_begin(IIC_MASTER_PORT, cmd, pdMS_TO_TICKS(50));
        i2c_cmd_link_delete(cmd);

        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "找到I2C设备: 0x%02X", addr);
            if (found_devices != NULL) {
                found_devices[found_count] = addr;
            }
            found_count++;
        }
    }

    ESP_LOGI(TAG, "I2C扫描完成，找到 %d 个设备", found_count);
    return found_count;
}

/**
 * @brief 检查I2C设备是否存在
 * @param device_addr 设备地址
 * @return true: 设备存在, false: 设备不存在
 */
bool iic_device_exists(uint8_t device_addr)
{
    if (!iic_initialized) {
        ESP_LOGW(TAG, "I2C未初始化，自动初始化");
        if (iic_master_init() != ESP_OK) {
            return false;
        }
    }

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_stop(cmd);

    esp_err_t ret = i2c_master_cmd_begin(IIC_MASTER_PORT, cmd, pdMS_TO_TICKS(50));
    i2c_cmd_link_delete(cmd);

    return (ret == ESP_OK);
}

