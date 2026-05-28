#include "water_mgr.h"
#include "page.h"
#include "lcd_ui.h"
#include "st7789.h"
#include "lcd_font.h"
#include "lcd_chinese.h"
#include "menu.h"
#include "sensor_data.h"
#include "config_store.h"
#include "key.h"
#include "buzzer.h"

/* ================================================================
 *  水位管理页 — 子状态
 * ================================================================ */
typedef enum
{
    W_MENU   = 0,    /* 主菜单 */
    W_MANUAL = 1,    /* 手动控制 */
    W_CONFIG = 2     /* 参数配置 */
} SubState_t;

static SubState_t g_SubState;
static Menu_t      g_Menu;

static const MenuItem_t s_MenuItems[] =
{
    { "\xe6\x89\x8b\xe5\x8a\xa8\xe8\xa1\xa5\xe6\xb0\xb4",       0 }, /* 手动补水 */
    { "\xe5\x82\x85\xe6\x95\xb0\xe9\x85\x8d\xe7\xbd\xae",         1 }, /* 参数配置 */
    { "\xe8\xbf\x94\xe5\x9b\x9e",                                 2 }  /* 返回 */
};
#define MENU_ITEM_COUNT 3

/* ================================================================
 *  子页面: 手动补水
 * ================================================================ */
static void DrawManual(void)
{
    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    LCD_ShowString(10,26,"\xe6\x89\x8d\xe5\x8a\xa8\xe8\xa1\xa5\xe6\xb0\xb4",UI_TEXT_PRIMARY,UI_BG_DARK);

    /* 水位状态 */
    LCD_ShowString(30,70,g_Sensor.water_ok
            ? "\xe6\xb0\xb4\xe4\xbd\x8d:\xe6\xad\xa3\xe5\xb8\xb8"
            : "\xe6\xb0\xb4\xe4\xbd\x8d:\xe7\xbc\xba\xe6\xb0\xb4!",g_Sensor.water_ok ? UI_STATUS_OK : UI_STATUS_ERR,UI_BG_DARK);

    /* 水泵状态 */
    LCD_ShowString(30,105,g_Sensor.relay_pump
            ? "\xe8\xa1\xa5\xe6\xb0\xb4\xe6\xb3\xb5: RUN"
            : "\xe8\xa1\xa5\xe6\xb0\xb4\xe6\xb3\xb5: STOP",g_Sensor.relay_pump ? UI_STATUS_OK : UI_TEXT_DIM,UI_BG_DARK);

    /* 持续时间显示 */
    {
        char sec[6];
        uint8_t i = 0;
        sec[i++] = '0' + (g_Sensor.refill_seconds / 10);
        sec[i++] = '0' + (g_Sensor.refill_seconds % 10);
        sec[i++] = 's';
        sec[i] = '\0';
        LCD_ShowString(30,140,"\xe9\x99\x90\xe6\x97\xb6",UI_TEXT_SECONDARY,UI_BG_DARK);
        LCD_ShowString(100,140,sec,UI_TEXT_PRIMARY,UI_BG_DARK);
    }

    /* 状态条 */
    if (g_Sensor.water_ok) {
        UI_DrawHBar(30, 170, 180, 12, 100, UI_STATUS_OK);
    } else {
        UI_DrawHBar(30, 170, 180, 12, 15, UI_STATUS_ERR);
    }

    UI_DrawHints("SET:\xe5\xbc\x80\xe5\x85\xb3  BACK:\xe8\xbf\x94\xe5\x9b\x9e");
}

/* ================================================================
 *  子页面: 参数配置
 * ================================================================ */
static void DrawConfig(void)
{
    char sec[6];
    uint8_t i = 0;

    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    LCD_ShowString(10,26,"\xe5\x82\x85\xe6\x95\xb0\xe9\x85\x8d\xe7\xbd\xae",UI_TEXT_PRIMARY,UI_BG_DARK);

    sec[i++] = '0' + (g_Sensor.refill_seconds / 10);
    sec[i++] = '0' + (g_Sensor.refill_seconds % 10);
    sec[i++] = 's';
    sec[i]   = '\0';

    LCD_ShowString(30, 75,
        "\xe8\xa1\xa5\xe6\xb0\xb4\xe9\x99\x90\xe6\x97\xb6(\xe7\xa7\x92)",
        UI_TEXT_SECONDARY, UI_BG_DARK);
    LCD_ShowString(185,75,sec,UI_ACCENT,UI_BG_DARK);

    LCD_ShowString(30,115,"\xe2\x86\x91\xe2\x86\x93 \xe4\xbf\xae\xe6\x94\xb9  SET:\xe4\xbf\x9d\xe5\xad\x98",UI_TEXT_DIM,UI_BG_DARK);

    UI_DrawHints("BACK:\xe8\xbf\x94\xe5\x9b\x9e");
}

/* ================================================================
 *  主菜单
 * ================================================================ */
static void DrawMenu(void)
{
    const char *status = g_Sensor.water_ok
        ? "\xe6\xad\xa3\xe5\xb8\xb8"
        : "\xe7\xbc\xba\xe6\xb0\xb4";

    UI_DrawMgrPage(
        "\xe6\xb0\xb4\xe4\xbd\x8d\xe7\xae\xa1\xe7\x90\x86",
        "",
        "\xe7\x8a\xb6\xe6\x80\x81",
        (char *)status,
        &g_Menu
    );
}

/* ================================================================
 *  页面入口
 * ================================================================ */
void WaterMgrPage_Init(void)
{
    g_SubState = W_MENU;
    MENU_Init(&g_Menu, s_MenuItems, MENU_ITEM_COUNT,
              20, 56, 28, 7);
    g_Menu.cursor = 0;
}

void WaterMgrPage_Draw(void)
{
    switch (g_SubState)
    {
    case W_MENU:   DrawMenu();   break;
    case W_MANUAL: DrawManual(); break;
    case W_CONFIG: DrawConfig(); break;
    }
}

/* ================================================================
 *  按键处理
 * ================================================================ */
void WaterMgrPage_OnKey(KeyMsg_t *pMsg)
{
    if (pMsg->id != KEY_ID_SET && pMsg->id != KEY_ID_UP &&
        pMsg->id != KEY_ID_DOWN && pMsg->id != KEY_ID_BACK)
        return;

    switch (g_SubState)
    {
    case W_MENU:
        if (pMsg->event == KEY_EVENT_SHORT)
        {
            switch (pMsg->id)
            {
            case KEY_ID_UP:
                MENU_CursorMoveUp(&g_Menu);
                break;
            case KEY_ID_DOWN:
                MENU_CursorMoveDown(&g_Menu);
                break;
            case KEY_ID_SET:
                {
                    int8_t sel = MENU_GetSelected(&g_Menu);
                    if (sel == 0)      g_SubState = W_MANUAL;
                    else if (sel == 1) g_SubState = W_CONFIG;
                    else if (sel == 2) PAGE_Switch(PAGE_ID_HOME);
                    BUZZER_Beep(20);
                    WaterMgrPage_Draw();
                }
                break;
            case KEY_ID_BACK:
                PAGE_Switch(PAGE_ID_HOME);
                break;
            }
        }
        break;

    case W_MANUAL:
        if (pMsg->event == KEY_EVENT_SHORT)
        {
            switch (pMsg->id)
            {
            case KEY_ID_SET:
                Relay_Pump(!g_Sensor.relay_pump);
                BUZZER_Beep(20);
                DrawManual();
                break;
            case KEY_ID_BACK:
                g_SubState = W_MENU;
                WaterMgrPage_Draw();
                break;
            }
        }
        break;

    case W_CONFIG:
        if (pMsg->event == KEY_EVENT_SHORT || pMsg->event == KEY_EVENT_REPEAT)
        {
            switch (pMsg->id)
            {
            case KEY_ID_UP:
                if (g_Sensor.refill_seconds < 60)
                    g_Sensor.refill_seconds++;
                DrawConfig();
                break;
            case KEY_ID_DOWN:
                if (g_Sensor.refill_seconds > 1)
                    g_Sensor.refill_seconds--;
                DrawConfig();
                break;
            case KEY_ID_SET:
                CFG_SaveSettings();
                BUZZER_Beep(30);
                g_SubState = W_MENU;
                WaterMgrPage_Draw();
                break;
            case KEY_ID_BACK:
                g_SubState = W_MENU;
                WaterMgrPage_Draw();
                break;
            }
        }
        break;
    }
}
