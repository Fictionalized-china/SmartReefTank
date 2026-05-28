#include "ui_main.h"

#include "lcd_ui.h"
#include "st7789.h"



/**
 * @brief  主页面
 * @retval None
 */
void UI_MainPage(void)
{
    /* 清屏 */
    LCD_Fill(BLACK);

    /* 状态栏 */
    UI_DrawStatusBar("Smart Reef Tank",
                     "12:30");

    /* 温度卡片 */
    UI_DrawCard(20,
                50,
                200,
                80,
                "Temperature",
                "26.6C",
                GREEN);

    /* pH卡片 */
    UI_DrawCard(20,
                150,
                200,
                80,
                "pH Value",
                "8.2",
                CYAN);
}