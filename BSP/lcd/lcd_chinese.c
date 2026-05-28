#include "lcd_chinese.h"
#include "st7789.h"
#include "lcd_font.h"

/* ================================================================
 * 线性查找汉字索引（81 字符，性能足够）
 * ================================================================ */
uint8_t ChineseFindChar(uint16_t code)
{
    for (uint8_t i = 0; i < g_ChineseCount; i++)
    {
        if (g_ChineseCodes[i] == code)
            return i;
    }
    return 0xFF;
}

/* ================================================================
 * 显示单个 16×16 汉字
 * ================================================================ */
void LCD_ShowChinese(uint16_t x, uint16_t y,
                     uint16_t code, uint16_t color, uint16_t bg)
{
    uint8_t idx = ChineseFindChar(code);
    if (idx == 0xFF) return;

    const uint8_t *bmp = g_ChineseBitmap[idx];

    for (uint8_t row = 0; row < 16; row++)
    {
        uint8_t byte0 = bmp[row * 2];
        uint8_t byte1 = bmp[row * 2 + 1];

        /* 左半字节 (列 0-7)：连续像素用 FillRect 批量写 */
        for (uint8_t half = 0; half < 2; half++)
        {
            uint8_t byte_val = (half == 0) ? byte0 : byte1;
            uint8_t base = (half == 0) ? 0 : 8;

            for (uint8_t bit = 0; bit < 8; bit++)
            {
                uint8_t mask = 0x80 >> bit;
                if (byte_val & mask)  /* 前景 */
                    LCD_DrawPixel(x + base + bit, y + row, color);
                else                  /* 背景 */
                    LCD_DrawPixel(x + base + bit, y + row, bg);
            }
        }
    }
}

/* ================================================================
 * UTF-8 解码辅助
 * ================================================================ */
static uint16_t UTF8_Decode(const char **pStr)
{
    const uint8_t *p = (const uint8_t *)(*pStr);

    if ((*p & 0x80) == 0)
    {
        /* ASCII */
        (*pStr)++;
        return *p;
    }
    else if ((*p & 0xE0) == 0xC0)
    {
        /* 2-byte (U+0080~U+07FF) */
        uint16_t code = ((uint16_t)(p[0] & 0x1F) << 6) | (p[1] & 0x3F);
        *pStr += 2;
        return code;
    }
    else if ((*p & 0xF0) == 0xE0)
    {
        /* 3-byte (U+0800~U+FFFF) — 中/日/韩 */
        uint16_t code = ((uint16_t)(p[0] & 0x0F) << 12)
                      | ((uint16_t)(p[1] & 0x3F) << 6)
                      | (p[2] & 0x3F);
        *pStr += 3;
        return code;
    }

    /* 不支持的编码，跳过 */
    (*pStr)++;
    return 0;
}

/* ================================================================
 * 显示混合字符串（ASCII 8x8 + 中文 16x16）
 * ================================================================ */
void LCD_ShowChineseString(uint16_t x, uint16_t y,
                           const char *str, uint16_t color, uint16_t bg)
{
    uint16_t cx = x;
    const char *p = str;

    while (*p)
    {
        uint16_t code = UTF8_Decode(&p);

        if (code == 0) continue;

        if (code < 0x80)
        {
            /* ASCII — 用 8x16 字体显示 */
            LCD_ShowChar(cx, y, (char)code, color, bg);
            cx += 8;
        }
        else
        {
            /* 中文 16x16 */
            LCD_ShowChinese(cx, y, code, color, bg);
            cx += 16;
        }
    }
}
