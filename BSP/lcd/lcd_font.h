#ifndef __LCD_FONT_H
#define __LCD_FONT_H

#include "main.h"

extern const uint8_t ascii_8x16[95][16];

void LCD_ShowString(uint16_t x,
                    uint16_t y,
                    char *str,
                    uint16_t color,
                    uint16_t bg_color);

void LCD_ShowChar(uint16_t x,
                  uint16_t y,
                  char ch,
                  uint16_t color,
                  uint16_t bg_color);

#endif