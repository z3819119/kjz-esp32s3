// dht11.h
#ifndef DHT11_H
#define DHT11_H

#include <stdint.h>

// 初始化DHT11引脚
void dht11_init(void);
// 读取温湿度数据（返回0表示成功，非0表示失败）
int dht11_read_data(uint8_t *temp, uint8_t *humi);

#endif