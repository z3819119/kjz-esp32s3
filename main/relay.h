#ifndef RELAY_H
#define RELAY_H

#include <stdint.h>

#define RELAY_ON  1
#define RELAY_OFF 0

// 初始化继电器
void relay_init(void);

// 控制单个继电器
void relay_control(uint8_t index, uint8_t state);

// 批量控制继电器
void relay_control_batch(uint32_t mask);

// 获取继电器状态
uint32_t relay_get_status(void);

#endif