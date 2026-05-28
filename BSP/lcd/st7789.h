#ifndef __LCD_H
#define __LCD_H

#ifndef WHITE
#define WHITE       0xFFFF

#define WHITE   0xFFFF
#define BLACK   0x0000

#define BLUE    0x001F
#define RED     0xF800
#define GREEN   0x07E0

#define YELLOW  0xFFE0
#define CYAN    0x07FF
#define MAGENTA 0xF81F

#define GRAY    0x8430
#define ORANGE  0xFD20

#endif

#include "main.h"

/* LCD 分辨率 */
#define LCD_WIDTH   240
#define LCD_HEIGHT  320

/* 颜色定义 RGB565 */
#define WHITE       0xFFFF
#define BLACK       0x0000
#define RED         0xF800
#define GREEN       0x07E0
#define BLUE        0x001F
#define YELLOW      0xFFE0

/* 控制引脚 */
#define LCD_CS_LOW()      HAL_GPIO_WritePin(LCD_CS_GPIO_Port, LCD_CS_Pin, GPIO_PIN_RESET)
#define LCD_CS_HIGH()     HAL_GPIO_WritePin(LCD_CS_GPIO_Port, LCD_CS_Pin, GPIO_PIN_SET)

#define LCD_DC_LOW()      HAL_GPIO_WritePin(LCD_DC_GPIO_Port, LCD_DC_Pin, GPIO_PIN_RESET)
#define LCD_DC_HIGH()     HAL_GPIO_WritePin(LCD_DC_GPIO_Port, LCD_DC_Pin, GPIO_PIN_SET)

#define LCD_RST_LOW()     HAL_GPIO_WritePin(LCD_RST_GPIO_Port, LCD_RST_Pin, GPIO_PIN_RESET)
#define LCD_RST_HIGH()    HAL_GPIO_WritePin(LCD_RST_GPIO_Port, LCD_RST_Pin, GPIO_PIN_SET)

/* 函数声明 */
void LCD_Init(void);
void LCD_Fill(uint16_t color);
void LCD_DrawPixel(uint16_t x,uint16_t y,uint16_t color);
void LCD_WR_DATA(uint8_t data);
void LCD_WriteData16(uint16_t data);
void LCD_FillRect(uint16_t x,
									uint16_t y,uint16_t w,uint16_t h,uint16_t color);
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
                  
                  
                  

#endif
