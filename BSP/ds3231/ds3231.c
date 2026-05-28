#include "ds3231.h"
#include "i2c.h"
#include <stdio.h>

extern I2C_HandleTypeDef hi2c2;  /* I2C2: PB10=SCL, PB11=SDA */

static uint8_t g_TimeOK = 0;      /* DS3231 是否可用 */
char g_TimeStr[6] = "404";        /* 全局时间字符串，初始为404表示未连接 */

/* ================================================================
 * BCD <-> Decimal 转换
 * ================================================================ */
static uint8_t Bcd2Dec(uint8_t bcd)
{
    return ((bcd >> 4) * 10) + (bcd & 0x0F);
}

static uint8_t Dec2Bcd(uint8_t dec)
{
    return ((dec / 10) << 4) | (dec % 10);
}

/* ================================================================
 * 硬件通信
 * ================================================================ */
uint8_t DS3231_Init(void)
{
    /* 简单探测：尝试写控制寄存器 0x0E = 0 */
    uint8_t data[2] = { 0x0E, 0x00 };
    if (HAL_I2C_Master_Transmit(&hi2c2, DS3231_ADDR << 1,
                                 data, 2, 100) == HAL_OK)
    {
        g_TimeOK = 1;
        return 1;
    }
    g_TimeOK = 0;
    return 0;
}

uint8_t DS3231_ReadTime(RTC_Time_t *t)
{
    uint8_t reg = 0x00;
    uint8_t buf[7];

    if (!g_TimeOK) return 0;

    /* 从寄存器 0x00 开始连续读 7 字节 */
    if (HAL_I2C_Master_Transmit(&hi2c2, DS3231_ADDR << 1,
                                 &reg, 1, 100) != HAL_OK)
        return 0;

    if (HAL_I2C_Master_Receive(&hi2c2, DS3231_ADDR << 1,
                                buf, 7, 100) != HAL_OK)
        return 0;

    t->sec     = Bcd2Dec(buf[0] & 0x7F);
    t->min     = Bcd2Dec(buf[1] & 0x7F);
    t->hour    = Bcd2Dec(buf[2] & 0x3F);   /* 24h mode */
    t->weekday = buf[3] & 0x07;
    t->day     = Bcd2Dec(buf[4] & 0x3F);
    t->month   = Bcd2Dec(buf[5] & 0x1F);
    t->year    = Bcd2Dec(buf[6]);

    return 1;
}

uint8_t DS3231_WriteTime(RTC_Time_t *t)
{
    uint8_t data[8];

    if (!g_TimeOK) return 0;

    data[0] = 0x00;                     /* 起始寄存器地址 */
    data[1] = Dec2Bcd(t->sec);
    data[2] = Dec2Bcd(t->min);
    data[3] = Dec2Bcd(t->hour);         /* 24h mode */
    data[4] = t->weekday;
    data[5] = Dec2Bcd(t->day);
    data[6] = Dec2Bcd(t->month);
    data[7] = Dec2Bcd(t->year);

    if (HAL_I2C_Master_Transmit(&hi2c2, DS3231_ADDR << 1,
                                 data, 8, 100) == HAL_OK)
        return 1;
    return 0;
}

void DS3231_GetTimeStr(char *buf, uint8_t size)
{
    RTC_Time_t t;

    if (DS3231_ReadTime(&t))
    {
        snprintf(g_TimeStr, sizeof(g_TimeStr), "%02d:%02d", t.hour, t.min);
    }
    else
    {
        snprintf(g_TimeStr, sizeof(g_TimeStr), "404");
    }

    if (buf && size > 0)
    {
        snprintf(buf, size, "%s", g_TimeStr);
    }
}
