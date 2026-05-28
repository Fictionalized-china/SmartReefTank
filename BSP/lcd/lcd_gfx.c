#include "lcd_gfx.h"

#include <stdlib.h>

void LCD_DrawFastHLine(uint16_t x,
                       uint16_t y,
                       uint16_t w,
                       uint16_t color)
{
    LCD_FillRect(x,y,w,1,color);
}

void LCD_DrawFastVLine(uint16_t x,
                       uint16_t y,
                       uint16_t h,
                       uint16_t color)
{
    LCD_FillRect(x,y,1,h,color);
}

void LCD_DrawLine(uint16_t x0,
                  uint16_t y0,
                  uint16_t x1,
                  uint16_t y1,
                  uint16_t color)
{
    int16_t dx = abs(x1 - x0);
    int16_t sx = x0 < x1 ? 1 : -1;

    int16_t dy = -abs(y1 - y0);
    int16_t sy = y0 < y1 ? 1 : -1;

    int16_t err = dx + dy;
    int16_t e2;

    while(1)
    {
        LCD_DrawPixel(x0,y0,color);

        if(x0 == x1 && y0 == y1)
            break;

        e2 = 2 * err;

        if(e2 >= dy)
        {
            err += dy;
            x0 += sx;
        }

        if(e2 <= dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}

void LCD_DrawCircle(uint16_t x0,
                    uint16_t y0,
                    uint16_t r,
                    uint16_t color)
{
    int16_t x = 0;
    int16_t y = r;

    int16_t d = 1 - r;

    while(x <= y)
    {
        LCD_DrawPixel(x0 + x, y0 + y, color);
        LCD_DrawPixel(x0 - x, y0 + y, color);
        LCD_DrawPixel(x0 + x, y0 - y, color);
        LCD_DrawPixel(x0 - x, y0 - y, color);

        LCD_DrawPixel(x0 + y, y0 + x, color);
        LCD_DrawPixel(x0 - y, y0 + x, color);
        LCD_DrawPixel(x0 + y, y0 - x, color);
        LCD_DrawPixel(x0 - y, y0 - x, color);

        if(d < 0)
        {
            d += 2 * x + 3;
        }
        else
        {
            d += 2 * (x - y) + 5;
            y--;
        }

        x++;
    }
}

/**
 * @brief  ??????
 * @param  x      : ??X
 * @param  y      : ??Y
 * @param  w      : ??
 * @param  h      : ??
 * @param  color  : ??
 * @retval None
 */
void LCD_DrawRect(uint16_t x,
                  uint16_t y,
                  uint16_t w,
                  uint16_t h,
                  uint16_t color)
{
    /* ?? */
    LCD_DrawFastHLine(x,
                      y,
                      w,
                      color);

    /* ?? */
    LCD_DrawFastHLine(x,
                      y + h - 1,
                      w,
                      color);

    /* ?? */
    LCD_DrawFastVLine(x,
                      y,
                      h,
                      color);

    /* ?? */
    LCD_DrawFastVLine(x + w - 1,
                      y,
                      h,
                      color);
}