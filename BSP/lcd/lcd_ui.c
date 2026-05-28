#include "lcd_ui.h"
#include "lcd_chinese.h"
#include "menu.h"

/* ================================================================
 * 状态栏
 * ================================================================ */
void UI_DrawStatusBar(char *title, char *time)
{
    LCD_FillRect(0, 0, 240, 22, UI_BLUE_BAR);
    LCD_ShowChineseString(2, 3, title, WHITE, UI_BLUE_BAR);
    LCD_ShowString(188, 3, time, WHITE, UI_BLUE_BAR);
}

/* ================================================================
 * 信息卡片 (保留兼容)
 * ================================================================ */
void UI_DrawCard(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                 char *title, char *value, uint16_t color)
{
    LCD_FillRect(x, y, w, h, UI_BG_DARK);
    LCD_DrawRect(x, y, w, h, color);
    LCD_ShowChineseString(x + 8, y + 4, title, color, UI_BG_DARK);
    LCD_ShowString(x + 8, y + 30, value, WHITE, UI_BG_DARK);
}

/* ================================================================
 * 横向进度条 (小米风格)
 * ================================================================ */
void UI_DrawHBar(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                 uint8_t pct, uint16_t color)
{
    uint16_t fill_w;
    if (pct > 100) pct = 100;
    fill_w = (uint16_t)pct * w / 100;

    /* 背景槽 */
    LCD_FillRect(x, y, w, h, UI_BAR_BG);

    /* 填充 */
    if (fill_w > 0)
        LCD_FillRect(x, y, fill_w, h, color);
}

/* ================================================================
 * 带刻度的横向进度条
 * ================================================================ */
void UI_DrawHBarWithScale(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                           uint8_t pct, uint16_t color,
                           char *labels, uint16_t label_color)
{
    /* 先画进度条 */
    UI_DrawHBar(x, y, w, h, pct, color);

    /* 刻度标签在条下方 */
    if (labels != 0)
        LCD_ShowString(x, y + h + 2, labels, label_color, UI_BG_DARK);
}

/* ================================================================
 * 左侧选中指示竖条
 * ================================================================ */
void UI_DrawLeftBar(uint16_t x, uint16_t y, uint16_t h,
                    uint8_t selected, uint16_t color)
{
    if (selected)
        LCD_FillRect(x, y, 3, h, color);   /* 3px 青色竖线 */
    else
        LCD_FillRect(x, y, 3, h, UI_BG_DARK);     /* 擦除 */
}

/* ================================================================
 * 标签+数值对
 * ================================================================ */
void UI_DrawLabelValue(uint16_t x, uint16_t y,
                       char *label, char *value, char *unit,
                       uint16_t label_color, uint16_t value_color)
{
    /* 标签 (中文) */
    LCD_ShowChineseString(x, y, label, label_color, UI_BG_DARK);

    /* 数值 (ASCII) */
    LCD_ShowString(x + 56, y, value, value_color, UI_BG_DARK);

    /* 单位 */
    if (unit != 0 && unit[0] != '\0')
        LCD_ShowString(x + 56 + 28, y, unit, value_color, UI_BG_DARK);
}

/* ================================================================
 * 底部操作提示栏
 * ================================================================ */
void UI_DrawHints(char *hints)
{
    LCD_FillRect(0, 280, 240, 40, UI_BG_DARK);
    LCD_DrawFastHLine(0, 280, 240, GRAY);
    LCD_ShowChineseString(8, 286, hints, GRAY, UI_BG_DARK);
}

/* ================================================================
 * 管理页统一框架
 * ================================================================ */
void UI_DrawMgrPage(char *title, char *time_str,
                    char *summary_label, char *summary_value,
                    void *menu)
{
    /* 蓝色状态栏 */
    UI_DrawStatusBar(title, time_str);

    /* 当前值摘要区 */
    if (summary_label != 0 && summary_value != 0)
    {
        LCD_ShowChineseString(10, 30, summary_label, UI_TEXT_SECONDARY, UI_BG_DARK);
        LCD_ShowString(10, 50, summary_value, UI_ACCENT, UI_BG_DARK);
    }

    /* 菜单列表 */
    if (menu != 0)
        MENU_Draw((Menu_t *)menu);

    /* 底部提示 */
    UI_DrawHints("\xE4\xB8\x8A\xE4\xB8\x8B:\xE9\x80\x89\xE6\x8B\xA9  SET:\xE8\xBF\x9B\xE5\x85\xA5  \xE8\xBF\x94\xE5\x9B\x9E");
}

/* ================================================================
 * 温度三色规则
 *   安全: 240-260 (24.0-26.0°C) → 绿色
 *   警告: 230-239 或 261-279     → 黄色
 *   报警: <230 或 >280            → 红色
 * ================================================================ */
uint16_t UI_TempColor(int16_t temp_x10)
{
    if (temp_x10 >= 240 && temp_x10 <= 260) return UI_STATUS_OK;   /* 绿 */
    if ((temp_x10 >= 230 && temp_x10 < 240) ||
        (temp_x10 > 260 && temp_x10 <= 280)) return UI_STATUS_WARN; /* 黄 */
    return UI_STATUS_ERR;                                            /* 红 */
}

/* ================================================================
 * pH 三色规则
 *   安全: 8.2-8.3 → 绿色
 *   警告: 8.0-8.19 或 8.31-8.5 → 黄色
 *   报警: <8.0 或 >8.5 → 红色
 * ================================================================ */
uint16_t UI_PHColor(float ph_value)
{
    if (ph_value >= 8.2f && ph_value <= 8.3f) return UI_STATUS_OK;
    if ((ph_value >= 8.0f && ph_value < 8.2f) ||
        (ph_value > 8.3f && ph_value <= 8.5f)) return UI_STATUS_WARN;
    return UI_STATUS_ERR;
}

/* ================================================================
 * 温度 → 百分比 (18°C=0%, 32°C=100%)
 * ================================================================ */
uint8_t UI_TempPercent(int16_t temp_x10)
{
    int32_t pct;
    if (temp_x10 <= 180) return 0;
    if (temp_x10 >= 320) return 100;
    pct = ((int32_t)(temp_x10 - 180) * 100) / (320 - 180);
    return (uint8_t)pct;
}

/* ================================================================
 * pH → 百分比 (7.0=0%, 9.0=100%)
 * ================================================================ */
uint8_t UI_PHPercent(float ph_value)
{
    int32_t pct;
    if (ph_value <= 7.0f) return 0;
    if (ph_value >= 9.0f) return 100;
    pct = (int32_t)((ph_value - 7.0f) * 100) / 2;
    return (uint8_t)pct;
}
