// lcd.h
#ifndef LCD_H
#define LCD_H

#include <stdint.h>

// 颜色定义（示例）
#define WHITE 0xFFFFFF
#define RED   0xFF0000
#define GREEN 0x00FF00
#define BLUE  0x0000FF

// 初始化LCD
void lcd_init(void);
// 清屏
void lcd_clear(uint32_t color);
// 显示字符串
void lcd_show_string(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint8_t size, const char *str, uint32_t color);
// 区域填充
void lcd_fill(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint32_t color);

#endif