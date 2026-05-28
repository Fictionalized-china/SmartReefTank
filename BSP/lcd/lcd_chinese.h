#ifndef __LCD_CHINESE_H
#define __LCD_CHINESE_H

#include "main.h"

/* 字库常量 */
extern const uint16_t g_ChineseCodes[];       /* Unicode 码点数组 */
extern const uint8_t  g_ChineseBitmap[][32];  /* 16x16 位图，每字符 32 字节 */
extern const uint8_t  g_ChineseCount;         /* 字符总数 */

/**
 * @brief  查找汉字索引
 * @param  ch : Unicode 字符
 * @retval 索引 (0~N-1) 或 0xFF 未找到
 */
uint8_t ChineseFindChar(uint16_t code);

/**
 * @brief  显示 16×16 中文字符
 * @param  x, y   : 左上角坐标
 * @param  code   : Unicode 码点
 * @param  color  : 前景色
 * @param  bg     : 背景色
 */
void LCD_ShowChinese(uint16_t x, uint16_t y,
                     uint16_t code, uint16_t color, uint16_t bg);

/**
 * @brief  显示中文字符串（UTF-8编码）
 * @param  x, y   : 左上角坐标
 * @param  str    : UTF-8 字符串
 * @param  color  : 前景色
 * @param  bg     : 背景色
 */
void LCD_ShowChineseString(uint16_t x, uint16_t y,
                           const char *str, uint16_t color, uint16_t bg);

#endif
