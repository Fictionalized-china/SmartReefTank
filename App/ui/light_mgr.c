#include "light_mgr.h"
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
 *  灯光管理页 — 子状态
 * ================================================================ */
typedef enum
{
    L_MENU   = 0,    /* 主菜单 */
    L_TIMER  = 1,    /* 定时设置 */
    L_MANUAL = 2     /* 手动开关 */
} SubState_t;

static SubState_t g_SubState;
static Menu_t      g_Menu;

/* ---- 编辑字段 ---- */
static int8_t g_EditField = -1;  /* -1=无  0=开时  1=开分  2=关时  3=关分 */

static const MenuItem_t s_MenuItems[] =
{
    { "\xe5\xae\x9a\xe6\x97\xb6\xe8\xae\xbe\xe7\xbd\xae",       0 }, /* 定时设置 */
    { "\xe6\x89\x8b\xe5\x8a\xa8\xe5\xbc\x80\xe5\x85\xb3",         1 }, /* 手动开关 */
    { "\xe8\xbf\x94\xe5\x9b\x9e",                                 2 }  /* 返回 */
};
#define MENU_ITEM_COUNT 3

/* ================================================================
 *  辅助: 格式化时间 HH:MM
 * ================================================================ */
static void FormatTime(uint8_t h, uint8_t m, char *buf)
{
    buf[0] = '0' + (h / 10);
    buf[1] = '0' + (h % 10);
    buf[2] = ':';
    buf[3] = '0' + (m / 10);
    buf[4] = '0' + (m % 10);
    buf[5] = '\0';
}

/* ================================================================
 *  子页面: 定时设置
 * ================================================================ */
static void DrawTimer(void)
{
    char on_str[8], off_str[8];
    const char *field_labels[] = {
        "\xe5\xbc\x80\xe7\x81\xaf \xe6\x97\xb6",   /* 开灯 时 */
        "\xe5\xbc\x80\xe7\x81\xaf \xe5\x88\x86",   /* 开灯 分 */
        "\xe5\x85\xb3\xe7\x81\xaf \xe6\x97\xb6",   /* 关灯 时 */
        "\xe5\x85\xb3\xe7\x81\xaf \xe5\x88\x86"    /* 关灯 分 */
    };
    uint8_t vals[] = {
        g_Sensor.light_on_h, g_Sensor.light_on_m,
        g_Sensor.light_off_h, g_Sensor.light_off_m
    };
    char vbuf[4];

    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    LCD_ShowString(10,26,"\xe5\xae\x9a\xe6\x97\xb6\xe8\xae\xbe\xe7\xbd\xae",UI_TEXT_PRIMARY,UI_BG_DARK);

    /* 当前时间显示 */
    FormatTime(g_Sensor.light_on_h, g_Sensor.light_on_m, on_str);
    FormatTime(g_Sensor.light_off_h, g_Sensor.light_off_m, off_str);

    LCD_ShowString(30,62,"\xe5\xbc\x80:",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(75,62,on_str,UI_STATUS_OK,UI_BG_DARK);

    LCD_ShowString(140,62,"\xe5\x85\xb3:",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(185,62,off_str,UI_TEXT_DIM,UI_BG_DARK);

    /* 时间轴可视化 (24h 横条) */
    {
        uint16_t on_px  = (uint16_t)(g_Sensor.light_on_h  * 10 +
                                     g_Sensor.light_on_m  / 6);
        uint16_t off_px = (uint16_t)(g_Sensor.light_off_h * 10 +
                                     g_Sensor.light_off_m / 6);

        /* 背景 240px = 24h → 每 px ≈ 6min */
        UI_DrawHBar(20, 88, 200, 14, 100, UI_BAR_BG);

        /* 灯亮区间 (简化: 从on到off画一横条) */
        if (off_px > on_px) {
            LCD_FillRect(20 + on_px, 88,
                         20 + off_px - 1, 101, UI_STATUS_OK);
        } else if (on_px > off_px) {
            /* 跨午夜 */
            LCD_FillRect(20 + on_px, 88, 219, 101, UI_STATUS_OK);
            LCD_FillRect(20, 88, 20 + off_px - 1, 101, UI_STATUS_OK);
        }

        /* 刻度 */
        LCD_ShowString(18,104,"0    6   12   18   24",UI_TEXT_DIM,UI_BG_DARK);
    }

    /* 编辑字段列表 */
    for (int i = 0; i < 4; i++)
    {
        uint16_t yc = 130 + (uint16_t)i * 26;
        uint16_t col = (g_EditField == i) ? UI_ACCENT : UI_TEXT_SECONDARY;
        uint16_t vcol = (g_EditField == i) ? UI_ACCENT : UI_TEXT_PRIMARY;

        LCD_ShowString(25, yc, (char *)field_labels[i], col, UI_BG_DARK);

        vbuf[0] = '0' + (vals[i] / 10);
        vbuf[1] = '0' + (vals[i] % 10);
        vbuf[2] = '\0';
        LCD_ShowString(150,yc,vbuf,vcol,UI_BG_DARK);
    }

    if (g_EditField >= 0) {
        UI_DrawHints("\xe2\x86\x91\xe2\x86\x93:\xe4\xbf\xae\xe6\x94\xb9  SET:\xe7\xa1\xae\xe8\xae\xa4  BACK:\xe8\xbf\x94\xe5\x9b\x9e");
    } else {
        UI_DrawHints("UP/DOWN:\xe9\x80\x89\xe6\x8b\xa9  SET:\xe7\xbc\x96\xe8\xbe\x91");
    }
}

/* ================================================================
 *  子页面: 手动开关
 * ================================================================ */
static void DrawManual(void)
{
    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    LCD_ShowString(10,26,"\xe6\x89\x8b\xe5\x8a\xa8\xe5\xbc\x80\xe5\x85\xb3",UI_TEXT_PRIMARY,UI_BG_DARK);

    /* 大字状态 */
    LCD_ShowString(50,90,g_Sensor.relay_light
            ? "\xe7\x81\xaf\xe5\x85\x89: ON"
            : "\xe7\x81\xaf\xe5\x85\x89: OFF",g_Sensor.relay_light ? UI_STATUS_OK : UI_TEXT_DIM,UI_BG_DARK);

    /* 状态指示条 */
    UI_DrawHBar(40, 135, 160, 20,
        g_Sensor.relay_light ? 100 : 0,
        g_Sensor.relay_light ? UI_STATUS_OK : UI_BAR_BG);

    UI_DrawHints("SET:\xe5\x88\x87\xe6\x8d\xa2  BACK:\xe8\xbf\x94\xe5\x9b\x9e");
}

/* ================================================================
 *  主菜单
 * ================================================================ */
static void DrawMenu(void)
{
    const char *st = g_Sensor.relay_light ? "ON" : "OFF";

    UI_DrawMgrPage(
        "\xe7\x81\xaf\xe5\x85\x89\xe7\xae\xa1\xe7\x90\x86",
        "",
        "\xe7\x8a\xb6\xe6\x80\x81",
        (char *)st,
        &g_Menu
    );
}

/* ================================================================
 *  页面入口
 * ================================================================ */
void LightMgrPage_Init(void)
{
    g_SubState = L_MENU;
    g_EditField = -1;

    MENU_Init(&g_Menu, s_MenuItems, MENU_ITEM_COUNT,
              20, 56, 28, 7);
    g_Menu.cursor = 0;
}

void LightMgrPage_Draw(void)
{
    switch (g_SubState)
    {
    case L_MENU:   DrawMenu();   break;
    case L_TIMER:  DrawTimer();  break;
    case L_MANUAL: DrawManual(); break;
    }
}

/* ================================================================
 *  按键处理
 * ================================================================ */
void LightMgrPage_OnKey(KeyMsg_t *pMsg)
{
    if (pMsg->id != KEY_ID_SET && pMsg->id != KEY_ID_UP &&
        pMsg->id != KEY_ID_DOWN && pMsg->id != KEY_ID_BACK)
        return;

    switch (g_SubState)
    {
    case L_MENU:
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
                    if (sel == 0)      { g_SubState = L_TIMER;  g_EditField = -1; }
                    else if (sel == 1) g_SubState = L_MANUAL;
                    else if (sel == 2) PAGE_Switch(PAGE_ID_HOME);
                    BUZZER_Beep(20);
                    LightMgrPage_Draw();
                }
                break;
            case KEY_ID_BACK:
                PAGE_Switch(PAGE_ID_HOME);
                break;
            }
        }
        break;

    case L_TIMER:
        if (pMsg->event == KEY_EVENT_SHORT || pMsg->event == KEY_EVENT_REPEAT)
        {
            if (g_EditField < 0) {
                switch (pMsg->id)
                {
                case KEY_ID_UP:   g_EditField = 0;  DrawTimer(); break;
                case KEY_ID_DOWN: g_EditField = 0;  DrawTimer(); break;
                case KEY_ID_SET:  g_EditField = 0;  DrawTimer(); break;
                case KEY_ID_BACK:
                    g_SubState = L_MENU;
                    LightMgrPage_Draw();
                    break;
                }
            } else {
                uint8_t *fields[] = {
                    &g_Sensor.light_on_h, &g_Sensor.light_on_m,
                    &g_Sensor.light_off_h, &g_Sensor.light_off_m
                };
                uint8_t maxs[] = { 23, 59, 23, 59 };

                switch (pMsg->id)
                {
                case KEY_ID_UP:
                    (*fields[g_EditField])++;
                    if (*fields[g_EditField] > maxs[g_EditField])
                        *fields[g_EditField] = 0;
                    DrawTimer();
                    break;
                case KEY_ID_DOWN:
                    if (*fields[g_EditField] == 0)
                        *fields[g_EditField] = maxs[g_EditField];
                    else
                        (*fields[g_EditField])--;
                    DrawTimer();
                    break;
                case KEY_ID_SET:
                    CFG_SaveSettings();
                    BUZZER_Beep(25);
                    if (++g_EditField > 3) {
                        g_EditField = -1;
                        g_SubState = L_MENU;
                        LightMgrPage_Draw();
                    } else {
                        DrawTimer();
                    }
                    break;
                case KEY_ID_BACK:
                    CFG_SaveSettings();
                    g_EditField = -1;
                    g_SubState = L_MENU;
                    LightMgrPage_Draw();
                    break;
                }
            }
        }
        break;

    case L_MANUAL:
        if (pMsg->event == KEY_EVENT_SHORT)
        {
            switch (pMsg->id)
            {
            case KEY_ID_SET:
                Relay_Light(!g_Sensor.relay_light);
                BUZZER_Beep(20);
                DrawManual();
                break;
            case KEY_ID_BACK:
                g_SubState = L_MENU;
                LightMgrPage_Draw();
                break;
            }
        }
        break;
    }
}
