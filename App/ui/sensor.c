/**
 * ================================================================
 *  传感器页 (v2.0 占位)
 *  数据已集成至主页卡片 + 各管理页曲线图
 *  本文件仅保留空壳以兼容 page.c 注册表索引 PAGE_ID_SENSOR(6)
 * ================================================================
 */
#include "sensor.h"
#include "page.h"
#include "lcd_ui.h"
#include "st7789.h"
#include "lcd_font.h"
#include "lcd_chinese.h"

void SensorPage_Init(void) {}

void SensorPage_Draw(void)
{
    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);
    LCD_ShowString(10,26,"\xe4\xbc\xa0\xe6\x84\x9f\xe5\x99\xa8",UI_TEXT_PRIMARY,UI_BG_DARK);
    LCD_ShowString(30,100,"\xe6\x95\xb0\xe6\x8d\xae\xe5\xb7\xb2\xe7\xa7\xbb\xe8\x87\xb3\xe4\xb8\xbb\xe9\xa1\xb5\xe5\x8d\xa1\xe7\x89\x87",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(50,140,"BACK: \xe8\xbf\x94\xe5\x9b\x9e\xe4\xb8\xbb\xe9\xa1\xb5",UI_TEXT_DIM,UI_BG_DARK);
}

void SensorPage_OnKey(KeyMsg_t *pMsg)
{
    if (pMsg->event == KEY_EVENT_SHORT && pMsg->id == KEY_ID_BACK)
        PAGE_Switch(PAGE_ID_HOME);
}
