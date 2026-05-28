#ifndef __DS3231_H
#define __DS3231_H

#include "main.h"

/* ---- DS3231 I2C 地址 ---- */
#define DS3231_ADDR    0x68    /* 7-bit address: 0xD0 >> 1 */

/* ---- 时间结构体 ---- */
typedef struct
{
    uint8_t sec;      /* 0-59 */
    uint8_t min;      /* 0-59 */
    uint8_t hour;     /* 0-23 */
    uint8_t day;      /* 1-31 */
    uint8_t month;    /* 1-12 */
    uint8_t year;     /* 0-99 (since 2000) */
    uint8_t weekday;  /* 1-7 */
} RTC_Time_t;

/* ---- API ---- */
uint8_t DS3231_Init(void);                /* 返回 1=OK 0=未检测到 */
uint8_t DS3231_ReadTime(RTC_Time_t *t);   /* 返回 1=OK */
uint8_t DS3231_WriteTime(RTC_Time_t *t);  /* 设置时间 */

/* 读取时间到格式化字符串 "HH:MM" */
void DS3231_GetTimeStr(char *buf, uint8_t size);

/* 全局时间字符串，供所有页面状态栏使用 */
extern char g_TimeStr[6];

#endif
