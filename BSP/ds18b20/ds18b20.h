#ifndef __DS18B20_H
#define __DS18B20_H

#include "main.h"

/* ---- 引脚配置 ---- */
/* 正点原子核心板：PG11 为板载单总线接口，DS18B20 插此处 */
#define DS18B20_PIN        GPIO_PIN_11
#define DS18B20_PORT       GPIOG

/* 开漏模拟宏 */
#define DS18B20_OUT_LOW()  do { \
    GPIO_InitTypeDef g = {0}; \
    g.Pin = DS18B20_PIN; \
    g.Mode = GPIO_MODE_OUTPUT_PP; \
    g.Pull = GPIO_NOPULL; \
    g.Speed = GPIO_SPEED_FREQ_HIGH; \
    HAL_GPIO_Init(DS18B20_PORT, &g); \
    HAL_GPIO_WritePin(DS18B20_PORT, DS18B20_PIN, GPIO_PIN_RESET); \
} while(0)

#define DS18B20_IN_PULLUP() do { \
    GPIO_InitTypeDef g = {0}; \
    g.Pin = DS18B20_PIN; \
    g.Mode = GPIO_MODE_INPUT; \
    g.Pull = GPIO_PULLUP; \
    HAL_GPIO_Init(DS18B20_PORT, &g); \
} while(0)

#define DS18B20_READ()     HAL_GPIO_ReadPin(DS18B20_PORT, DS18B20_PIN)

/* 读取失败返回值 */
#define DS18B20_NODATA     (-999)

/* ---- API ---- */
void    DS18B20_Init(void);
uint8_t DS18B20_StartConvert(void);
int16_t DS18B20_ReadTemp(void);    /* 返回温度 x10，返回 DS18B20_NODATA 表示读取失败 */

#endif
