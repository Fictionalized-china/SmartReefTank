/**
 * ================================================================
 *  设置页 (v2.0 占位)
 *  功能已分散至 temp_mgr / ph_mgr / water_mgr / light_mgr / system_mgr
 *  本文件仅保留空壳以兼容 page.c 注册表索引 PAGE_ID_SETTING(7)
 * ================================================================
 */
#include "setting.h"
#include "page.h"
#include "lcd_ui.h"
#include "st7789.h"
#include "lcd_font.h"
#include "lcd_chinese.h"

void SettingPage_Init(void) {}

void SettingPage_Draw(void)
{
    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);
    LCD_ShowString(10,26,"\xe8\xae\xbe\xe7\xbd\xae",UI_TEXT_PRIMARY,UI_BG_DARK);
    LCD_ShowString(30,100,"\xe5\x8a\x9f\xe8\x83\xbd\xe5\xb7\xb2\xe7\xa7\xbb\xe8\x87\xb3\xe5\x90\x84\xe7\xae\xa1\xe7\x90\x86\xe9\xa1\xb5",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(50,140,"BACK: \xe8\xbf\x94\xe5\x9b\x9e\xe4\xb8\xbb\xe9\xa1\xb5",UI_TEXT_DIM,UI_BG_DARK);
}

void SettingPage_OnKey(KeyMsg_t *pMsg)
{
    if (pMsg->event == KEY_EVENT_SHORT && pMsg->id == KEY_ID_BACK)
        PAGE_Switch(PAGE_ID_HOME);
}
