# ESP32S3 驱动文件包

## 概述
本驱动文件包包含了ESP32S3项目所需的所有缺失驱动文件，解决了编译时的链接错误问题。

## 文件列表

### 基础驱动文件
- **led.c** - LED控制驱动实现
- **relay.c** - 继电器控制驱动实现 (支持30路继电器)
- **dht11.c** - DHT11温湿度传感器驱动实现
- **lcd.c** - LCD显示驱动实现 (基于SPI接口)

### 通信驱动文件
- **iic.h / iic.c** - I2C通信驱动 (主机模式)
- **spi.h / spi.c** - SPI通信驱动 (主机模式)

### IO扩展驱动文件
- **xl9555.h / xl9555.c** - XL9555 IO扩展芯片驱动 (16位I2C接口)

## 安装说明

### 1. 文件放置
将所有驱动文件复制到你的ESP32项目的 `main/` 目录下：
```bash
cp *.c *.h /path/to/your/project/main/
```

### 2. 更新CMakeLists.txt
确保 `main/CMakeLists.txt` 文件包含所有新的源文件：
```cmake
idf_component_register(SRCS "esp32_config.c"
                            "led.c"
                            "relay.c" 
                            "dht11.c"
                            "lcd.c"
                            "iic.c"
                            "spi.c"
                            "xl9555.c"
                            "remote.c"
                       INCLUDE_DIRS ".")
```

### 3. 硬件连接配置
根据你的实际硬件连接，修改各驱动文件中的引脚定义：

#### LED驱动 (led.c)
```c
#define LED_GPIO_PIN    GPIO_NUM_2  // 修改为实际LED引脚
```

#### DHT11驱动 (dht11.c)
```c
#define DHT11_GPIO_PIN    GPIO_NUM_21  // 修改为实际DHT11引脚
```

#### I2C驱动 (iic.h)
```c
#define IIC_MASTER_SCL_IO       GPIO_NUM_22  // SCL引脚
#define IIC_MASTER_SDA_IO       GPIO_NUM_21  // SDA引脚
```

#### SPI驱动 (spi.h)
```c
#define SPI_PIN_MISO            GPIO_NUM_19  // MISO引脚
#define SPI_PIN_MOSI            GPIO_NUM_23  // MOSI引脚
#define SPI_PIN_CLK             GPIO_NUM_18  // CLK引脚
```

#### LCD驱动 (lcd.c)
```c
#define LCD_PIN_MOSI    GPIO_NUM_23  // SPI MOSI
#define LCD_PIN_CLK     GPIO_NUM_18  // SPI CLK
#define LCD_PIN_CS      GPIO_NUM_5   // 片选
#define LCD_PIN_DC      GPIO_NUM_2   // 数据/命令选择
#define LCD_PIN_RST     GPIO_NUM_4   // 复位
#define LCD_PIN_BLK     GPIO_NUM_22  // 背光
```

#### 继电器驱动 (relay.c)
修改 `relay_pins` 数组中的GPIO引脚定义，前8个为直连GPIO，后22个通过XL9555扩展。

## 使用示例

### LED控制
```c
#include "led.h"

void app_main() {
    led_init();
    led_on();        // 点亮LED
    led_off();       // 熄灭LED
    led_toggle();    // 翻转LED状态
}
```

### 继电器控制
```c
#include "relay.h"

void app_main() {
    relay_init();
    relay_control(0, RELAY_ON);     // 开启继电器0
    relay_control(1, RELAY_OFF);    // 关闭继电器1
    relay_all_on();                 // 开启所有继电器
    relay_all_off();                // 关闭所有继电器
}
```

### DHT11温湿度读取
```c
#include "dht11.h"

void app_main() {
    dht11_init();
    
    uint8_t temp, humi;
    if (dht11_read_data(&temp, &humi) == 0) {
        printf("温度: %d℃, 湿度: %d%%\n", temp, humi);
    }
}
```

### I2C通信
```c
#include "iic.h"

void app_main() {
    iic_master_init();
    
    uint8_t data = 0x55;
    iic_write_byte(0x48, 0x00, data);  // 写入数据
    
    uint8_t read_data;
    iic_read_byte(0x48, 0x00, &read_data);  // 读取数据
}
```

### XL9555 IO扩展
```c
#include "xl9555.h"

void app_main() {
    xl9555_default_init();
    
    // 配置引脚0为输出
    xl9555_set_pin_direction(&default_device, 0, XL9555_PIN_OUTPUT);
    
    // 设置引脚0为高电平
    xl9555_write_pin(0, XL9555_PIN_HIGH);
    
    // 读取引脚1状态
    uint8_t state;
    xl9555_read_pin(&default_device, 1, &state);
}
```

## 注意事项

1. **引脚配置**：请根据实际硬件连接修改各驱动文件中的引脚定义
2. **I2C地址**：XL9555的I2C地址默认为0x20，请根据硬件上的A0、A1、A2引脚状态调整
3. **LCD型号**：LCD驱动以ILI9341为例实现，如使用其他LCD请修改初始化序列
4. **电源和时序**：确保硬件电源稳定，DHT11等传感器对时序要求较高
5. **调试日志**：所有驱动都包含ESP_LOG日志输出，可通过menuconfig调整日志级别

## 编译和烧录

1. 配置项目：
```bash
idf.py menuconfig
```

2. 编译项目：
```bash
idf.py build
```

3. 烧录到设备：
```bash
idf.py flash monitor
```

## 故障排除

### 编译错误
- 确保所有文件都在main目录下
- 检查CMakeLists.txt是否包含所有源文件
- 确认头文件路径正确

### 运行时错误
- 检查引脚定义是否与硬件匹配
- 确认I2C设备地址正确
- 检查电源和接线

### 功能异常
- 使用示波器或逻辑分析仪检查信号
- 启用调试日志查看详细信息
- 检查硬件连接和焊接质量

## 技术支持

如有问题，请检查：
1. 硬件连接是否正确
2. 引脚定义是否匹配
3. 设备地址是否正确
4. 电源供应是否稳定

建议在使用前先用简单的LED驱动测试基本功能，然后逐步添加其他驱动。

