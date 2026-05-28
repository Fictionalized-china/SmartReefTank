#ifndef __LCD_UI_H
#define __LCD_UI_H

#include "st7789.h"
#include "lcd_gfx.h"
#include "lcd_font.h"

/* ================================================================
 * UI 颜色定义 (低饱和度 · 柔和护眼 · 暖灰米色调)
 * ================================================================ */
#define UI_BG_DARK       0x18E3   /* 深灰蓝背景 (柔和, 非纯黑) */
#define UI_BAR_BG        0x4228   /* 进度条暗槽 (暖灰色) */
#define UI_TEXT_PRIMARY  0xEF7D   /* 主文字 (暖白) */
#define UI_TEXT_SECONDARY 0x9CD3  /* 次要文字 (柔灰) */
#define UI_TEXT_DIM      0x632C   /* 暗淡文字 */
#define UI_ACCENT        0x5D34   /* 柔和蓝绿选中/高亮 */
#define UI_STATUS_OK     0x5D28   /* 柔和绿色=正常 */
#define UI_STATUS_WARN   0xBD90   /* 柔和黄=警告 */
#define UI_STATUS_ERR    0xD145   /* 柔和红=报警 */
#define UI_BLUE_BAR      0x4B49   /* 柔和灰蓝状态栏 */

/* ================================================================
 * 通用绘图组件
 * ================================================================ */

/**
 * @brief  绘制蓝色状态栏 (240x22)
 * @param  title: 中文标题
 * @param  time: 时间字符串 (如 "12:30")
 */
void UI_DrawStatusBar(char *title, char *time);

/**
 * @brief  绘制信息卡片（保留兼容）
 */
void UI_DrawCard(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                 char *title, char *value, uint16_t color);

/**
 * @brief  绘制横向三色进度条 (小米风格)
 * @param  x, y: 左上角坐标
 * @param  w: 总宽度 (px)
 * @param  h: 高度 (px), 建议 8-12
 * @param  pct: 百分比 0-100
 * @param  color: 填充颜色 (已根据阈值计算好)
 * @note   背景色固定 UI_BAR_BG, 无圆角(STM32性能考虑)
 */
void UI_DrawHBar(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                 uint8_t pct, uint16_t color);

/**
 * @brief  绘制带刻度的横向进度条
 * @param  x, y, w, h: 同上
 * @param  pct: 百分比
 * @param  color: 填充色
 * @param  labels: 刻度标签字符串 (如 "18  24  26  28 32")
 * @param  label_color: 标签颜色
 * @note   在条下方绘制刻度文字
 */
void UI_DrawHBarWithScale(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                           uint8_t pct, uint16_t color,
                           char *labels, uint16_t label_color);

/**
 * @brief  绘制左侧选中指示竖条
 * @param  x, y: 竖条左上角
 * @param  h: 竖条高度
 * @param  selected: 1=绘制青色竖条  0=擦除(涂黑)
 * @param  color: 选中时的颜色, 默认 UI_ACCENT
 */
void UI_DrawLeftBar(uint16_t x, uint16_t y, uint16_t h,
                    uint8_t selected, uint16_t color);

/**
 * @brief  绘制标签+数值对 (小米风格大字)
 * @param  x, y: 标签位置
 * @param  label: 中文标签 (如 "\xE6\xB8\xA9\xE5\xBA\xA6")
 * @param  value: 数值字符串 (如 "26.6")
 * @param  unit: 单位字符串 (如 "C" 或 "")
 * @param  label_color: 标签颜色
 * @param  value_color: 数值颜色 (传递状态)
 */
void UI_DrawLabelValue(uint16_t x, uint16_t y,
                       char *label, char *value, char *unit,
                       uint16_t label_color, uint16_t value_color);

/**
 * @brief  绘制底部操作提示栏
 * @param  hints: 提示文字 (如 "\xE4\xB8\x8A\xE4\xB8\x8B:\xE9\x80\x89\xE6\x8B\xA9  SET:\xE8\xBF\x9B\xE5\x85\xA5")
 */
void UI_DrawHints(char *hints);

/**
 * @brief  绘制管理页统一子菜单框架 (状态栏 + 当前值 + 菜单列表 + 底部提示)
 * @param  title: 页面标题
 * @param  time_str: 当前时间
 * @param  summary_label: 当前值标签 (如 "\xE5\xBD\x93\xE5\x89\x8D\xE6\xB8\xA9\xE5\xBA\xA6")
 * @param  summary_value: 当前值 (如 "26.6")
 * @param  menu: 菜单对象指针
 */
void UI_DrawMgrPage(char *title, char *time_str,
                    char *summary_label, char *summary_value,
                    void *menu);

/**
 * @brief  温度值 → 三色规则
 * @param  temp_x10: 温度 x10
 * @retval RGB565 颜色值
 *         绿色(24-26°C) / 黄色(<24或>26) / 红色(<23或>28)
 */
uint16_t UI_TempColor(int16_t temp_x10);

/**
 * @brief  pH 值 → 三色规则
 * @param  ph_value: pH 浮点值
 * @retval RGB565 颜色值
 *         绿色(8.2-8.3) / 黄色(8.0-8.2或8.3-8.5) / 红色(<8.0或>8.5)
 */
uint16_t UI_PHColor(float ph_value);

/**
 * @brief  温度 → 进度条百分比 (映射到 18~32°C 范围)
 * @param  temp_x10: 温度 x10
 * @retval 0-100 百分比
 */
uint8_t UI_TempPercent(int16_t temp_x10);

/**
 * @brief  pH → 进度条百分比 (映射到 7.0~9.0 范围)
 * @param  ph_value: pH 值
 * @retval 0-100 百分比
 */
uint8_t UI_PHPercent(float ph_value);

#endif
