/**
 * ================================================================
 *  关于页 (v2.0 占位)
 *  系统信息已移至 system_mgr → 系统信息子页
 *  本文件仅保留空壳以兼容 page.c 注册表索引 PAGE_ID_ABOUT(8)
 * ================================================================
 */
#include "about.h"
#include "page.h"
#include "lcd_ui.h"
#include "st7789.h"
#include "lcd_font.h"
#include "lcd_chinese.h"

void AboutPage_Init(void) {}

void AboutPage_Draw(void)
{
    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);
    LCD_ShowString(10,26,"\xe5\x85\xb3\xe4\xba\x8e",UI_TEXT_PRIMARY,UI_BG_DARK);

    /* 小米风格简洁信息展示 */
    LCD_ShowString(20,70,"SmartReefTank V2.0",UI_ACCENT,UI_BG_DARK);
    LCD_ShowString(20,100,"MCU: STM32F103ZET6",UI_TEXT_DIM,UI_BG_DARK);
    LCD_ShowString(20,124,"LCD: ST7789 240x320",UI_TEXT_DIM,UI_BG_DARK);
    LCD_ShowString(20,148,"WiFi: ESP8266 MQTT",UI_TEXT_DIM,UI_BG_DARK);

    UI_DrawHints("BACK: \xe8\xbf\x94\xe5\x9b\x9e");
}

void AboutPage_OnKey(KeyMsg_t *pMsg)
{
    if (pMsg->event == KEY_EVENT_SHORT && pMsg->id == KEY_ID_BACK)
        PAGE_Switch(PAGE_ID_HOME);
}
