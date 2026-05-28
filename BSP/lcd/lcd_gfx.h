#ifndef __LCD_GFX_H
#define __LCD_GFX_H

#include "st7789.h"

void LCD_DrawFastHLine(uint16_t x,
                       uint16_t y,
                       uint16_t w,
                       uint16_t color);

void LCD_DrawFastVLine(uint16_t x,
                       uint16_t y,
                       uint16_t h,
                       uint16_t color);

void LCD_DrawLine(uint16_t x0,
                  uint16_t y0,
                  uint16_t x1,
                  uint16_t y1,
                  uint16_t color);

void LCD_DrawCircle(uint16_t x0,
                    uint16_t y0,
                    uint16_t r,
                    uint16_t color);

void LCD_DrawRect(uint16_t x,
                  uint16_t y,
                  uint16_t w,
                  uint16_t h,
                  uint16_t color);

#endif
