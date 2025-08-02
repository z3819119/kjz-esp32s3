// led.h
#ifndef LED_H
#define LED_H

#include "driver/gpio.h"

// 初始化LED引脚
void led_init(void);
// 翻转LED状态
void led_toggle(void);
// 点亮LED
void led_on(void);
// 熄灭LED
void led_off(void);

#endif