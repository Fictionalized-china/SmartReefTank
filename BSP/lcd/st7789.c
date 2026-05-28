#include "st7789.h"
#include "spi.h"

static void LCD_WriteCommand(uint8_t cmd)
{
    LCD_DC_LOW();
    LCD_CS_LOW();

    HAL_SPI_Transmit(&hspi1, &cmd, 1, HAL_MAX_DELAY);

    LCD_CS_HIGH();
}

static void LCD_WriteData(uint8_t *buff, uint16_t size)
{
    LCD_DC_HIGH();
    LCD_CS_LOW();

    HAL_SPI_Transmit(&hspi1, buff, size, HAL_MAX_DELAY);

    LCD_CS_HIGH();
}

static void LCD_Reset(void)
{
    LCD_RST_LOW();
    HAL_Delay(100);

    LCD_RST_HIGH();
    HAL_Delay(100);
}

static void LCD_SetAddress(uint16_t x1,uint16_t y1,
                           uint16_t x2,uint16_t y2)
{
    uint8_t data[4];

    LCD_WriteCommand(0x2A);

    data[0] = y1 >> 8;
    data[1] = y1 & 0xFF;
    data[2] = y2 >> 8;
    data[3] = y2 & 0xFF;

    LCD_WriteData(data,4);

    LCD_WriteCommand(0x2B);

    data[0] = x1 >> 8;
    data[1] = x1 & 0xFF;
    data[2] = x2 >> 8;
    data[3] = x2 & 0xFF;

    LCD_WriteData(data,4);

   
    LCD_DC_LOW();
    LCD_CS_LOW();

    uint8_t cmd = 0x2C;

    HAL_SPI_Transmit(&hspi1,&cmd,1,HAL_MAX_DELAY);

    LCD_DC_HIGH();

    
}

void LCD_Init(void)
{
    LCD_Reset();

    LCD_WriteCommand(0x36);
    uint8_t data1 = 0xE0;
    LCD_WriteData(&data1,1);

    LCD_WriteCommand(0x3A);
    uint8_t data2 = 0x05;
    LCD_WriteData(&data2,1);

    LCD_WriteCommand(0x11);
    HAL_Delay(120);

    LCD_WriteCommand(0x29);
}

void LCD_Fill(uint16_t color)
{
    uint8_t buf[256];
    uint32_t total = LCD_WIDTH * LCD_HEIGHT;

    /* 预填充缓冲区 */
    buf[0] = color >> 8;
    buf[1] = color & 0xFF;
    for (uint16_t i = 2; i < 256; i += 2)
    {
        buf[i] = buf[0];
        buf[i+1] = buf[1];
    }

    LCD_SetAddress(0, 0, LCD_WIDTH-1, LCD_HEIGHT-1);

    LCD_DC_HIGH();
    LCD_CS_LOW();

    uint32_t remaining = total * 2;
    while (remaining > 0)
    {
        uint16_t chunk = (remaining > 256) ? 256 : (uint16_t)remaining;
        HAL_SPI_Transmit(&hspi1, buf, chunk, HAL_MAX_DELAY);
        remaining -= chunk;
    }

    LCD_CS_HIGH();
}

void LCD_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    uint8_t buf[256];
    uint32_t total = w * h;

    buf[0] = color >> 8;
    buf[1] = color & 0xFF;
    for (uint16_t i = 2; i < 256; i += 2)
    {
        buf[i] = buf[0];
        buf[i+1] = buf[1];
    }

    LCD_SetAddress(x, y, x+w-1, y+h-1);

    LCD_DC_HIGH();
    LCD_CS_LOW();

    uint32_t remaining = total * 2;
    while (remaining > 0)
    {
        uint16_t chunk = (remaining > 256) ? 256 : (uint16_t)remaining;
        HAL_SPI_Transmit(&hspi1, buf, chunk, HAL_MAX_DELAY);
        remaining -= chunk;
    }

    LCD_CS_HIGH();
}

void LCD_DrawPixel(uint16_t x,uint16_t y,uint16_t color)
{
    uint8_t data[2];

    if(x >= LCD_WIDTH || y >= LCD_HEIGHT)
        return;

    data[0] = color >> 8;
    data[1] = color & 0xFF;

    LCD_SetAddress(x,y,x,y);

    HAL_SPI_Transmit(&hspi1,data,2,HAL_MAX_DELAY);

    LCD_CS_HIGH();
}

