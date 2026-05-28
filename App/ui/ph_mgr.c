#include "ph_mgr.h"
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
 *  pH 管理页 — 子状态
 * ================================================================ */
typedef enum
{
    PH_MENU   = 0,    /* 主菜单 */
    PH_CALIB  = 1,    /* pH 校准 */
    PH_GRAPH  = 2     /* 24h 曲线 (预留) */
} SubState_t;

static SubState_t g_SubState;
static Menu_t      g_Menu;

/* ---- 菜单项 ---- */
static const MenuItem_t s_MenuItems[] =
{
    { "pH \xe6\xa0\xa1\xe5\x87\x86",           0 }, /* pH校准 */
    { "24H \xe6\x9b\xb2\xe7\xba\xbf",         1 }, /* 24h曲线 */
    { "\xe8\xbf\x94\xe5\x9b\x9e",               2 }  /* 返回 */
};
#define MENU_ITEM_COUNT 3

/* ---- 校准编辑态 ---- */
static int8_t  g_EditField = -1;  /* -1=未编辑  0=偏移  1=比例 */

/* ================================================================
 *  辅助: 浮点 → 字符串 (简单 itoa 风格)
 * ================================================================ */
static void FormatFloat(float val, char *buf)
{
    int16_t i_val = (int16_t)val;
    uint8_t frac = (uint8_t)((val - (float)i_val) * 100 + 0.5f);
    uint8_t p = 0;

    if (val < 0.0f && i_val == 0) {
        buf[p++] = '-';
        frac = (uint8_t)((-val) * 100 + 0.5f);
        i_val = 0;
    }

    if (i_val < 0) {
        buf[p++] = '-';
        i_val = -i_val;
    }
    buf[p++] = '0' + (i_val / 10);
    buf[p++] = '0' + (i_val % 10);
    buf[p++] = '.';
    buf[p++] = '0' + (frac / 10);
    buf[p++] = '0' + (frac % 10);
    buf[p]   = '\0';
}

/* ================================================================
 *  子页面: pH 校准
 * ================================================================ */
static void DrawCalib(void)
{
    char buf[12];
    char voff[10], vscl[10];

    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    /* 标题 */
    LCD_ShowString(10,26,"pH \xe6\xa0\xa1\xe5\x87\x86",UI_TEXT_PRIMARY,UI_BG_DARK);

    /* 当前 pH 实时值 */
    FormatFloat(g_Sensor.ph_value, buf);
    LCD_ShowString(20,56,"\xe5\xbd\x93\xe5\x89\x8d pH",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(120,56,buf,UI_PHColor(g_Sensor.ph_value),UI_BG_DARK);

    /* pH 进度条 */
    {
        uint8_t pct = UI_PHPercent(g_Sensor.ph_value);
        UI_DrawHBar(20, 76, 200, 10, pct, UI_PHColor(g_Sensor.ph_value));
    }

    /* 刻度 */
    UI_DrawHBarWithScale(20, 90, 200, 4, 50, UI_BAR_BG,
        "7.0  8.0  8.2  8.5  9.0", UI_TEXT_DIM);

    /* 偏移量 */
    FormatFloat(g_Sensor.ph_offset, voff);
    LCD_ShowString(20, 120,
        "\xe5\x81\x8f\xe7\xa7\xbb\xe9\x87\x8f (offset)",
        (g_EditField == 0) ? UI_ACCENT : UI_TEXT_SECONDARY, UI_BG_DARK);
    LCD_ShowString(180,120,voff,(g_EditField == 0) ? UI_ACCENT : UI_TEXT_PRIMARY,UI_BG_DARK);

    /* 比例系数 */
    FormatFloat(g_Sensor.ph_scale, vscl);
    LCD_ShowString(20, 152,
        "\xe6\xaf\x94\xe4\xbe\x8b (scale)",
        (g_EditField == 1) ? UI_ACCENT : UI_TEXT_SECONDARY, UI_BG_DARK);
    LCD_ShowString(180,152,vscl,(g_EditField == 1) ? UI_ACCENT : UI_TEXT_PRIMARY,UI_BG_DARK);

    /* 编辑指示 */
    if (g_EditField >= 0) {
        LCD_ShowString(40,186,"\xe2\x97\x80\xe2\x96\xb6 \xe4\xb8\x8a\xe4\xb8\x8b\xe4\xbf\xae\xe6\x94\xb9  SET:\xe7\xa1\xae\xe8\xae\xa4",UI_ACCENT,UI_BG_DARK);
    } else {
        LCD_ShowString(30,186,"UP/DOWN:\xe9\x80\x89\xe6\x8b\xa9\xe5\xad\x97\xe6\xae\xb5  SET:\xe7\xbc\x96\xe8\xbe\x91",UI_TEXT_DIM,UI_BG_DARK);
    }

    UI_DrawHints("BACK:\xe8\xbf\x94\xe5\x9b\x9e");
}

/* ================================================================
 *  子页面: 曲线 (预留框架)
 * ================================================================ */
static void DrawGraph(void)
{
    char buf[10];

    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    LCD_ShowString(10,26,"24H pH \xe6\x9b\xb2\xe7\xba\xbf",UI_TEXT_PRIMARY,UI_BG_DARK);

    FormatFloat(g_Sensor.ph_value, buf);
    LCD_ShowString(80,100,"\xe5\xbe\x85\xe5\xae\x9e\xe7\x8e\xb0...",UI_TEXT_DIM,UI_BG_DARK);

    LCD_ShowString(20,100,"\xe5\xbd\x93\xe5\x89\x8d:",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(80,100,buf,UI_PHColor(g_Sensor.ph_value),UI_BG_DARK);

    UI_DrawHints("BACK:\xe8\xbf\x94\xe5\x9b\x9e");
}

/* ================================================================
 *  主菜单
 * ================================================================ */
static void DrawMenu(void)
{
    char cur[10];
    FormatFloat(g_Sensor.ph_value, cur);

    UI_DrawMgrPage(
        "pH \xe7\xae\xa1\xe7\x90\x86",
        "",
        "\xe5\xbd\x93\xe5\x89\x8D",
        cur,
        &g_Menu
    );
}

/* ================================================================
 *  页面入口
 * ================================================================ */
void PHMgrPage_Init(void)
{
    g_SubState = PH_MENU;
    g_EditField = -1;

    MENU_Init(&g_Menu, s_MenuItems, MENU_ITEM_COUNT,
              20, 56, 28, 7);
    g_Menu.cursor = 0;
}

void PHMgrPage_Draw(void)
{
    switch (g_SubState)
    {
    case PH_MENU:   DrawMenu();   break;
    case PH_CALIB:  DrawCalib();  break;
    case PH_GRAPH:  DrawGraph();  break;
    }
}

/* ================================================================
 *  按键处理
 * ================================================================ */
void PHMgrPage_OnKey(KeyMsg_t *pMsg)
{
    if (pMsg->id != KEY_ID_SET && pMsg->id != KEY_ID_UP &&
        pMsg->id != KEY_ID_DOWN && pMsg->id != KEY_ID_BACK)
        return;

    switch (g_SubState)
    {
    case PH_MENU:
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
                    if (sel == 0)       { g_SubState = PH_CALIB; g_EditField = -1; }
                    else if (sel == 1)  g_SubState = PH_GRAPH;
                    else if (sel == 2)  PAGE_Switch(PAGE_ID_HOME);
                    BUZZER_Beep(20);
                    PHMgrPage_Draw();
                }
                break;
            case KEY_ID_BACK:
                PAGE_Switch(PAGE_ID_HOME);
                break;
            }
        }
        break;

    case PH_CALIB:
        if (pMsg->event == KEY_EVENT_SHORT || pMsg->event == KEY_EVENT_REPEAT)
        {
            if (g_EditField < 0) {
                /* 选择字段模式 */
                switch (pMsg->id)
                {
                case KEY_ID_UP:   g_EditField = 0;  DrawCalib(); break;
                case KEY_ID_DOWN: g_EditField = 1;  DrawCalib(); break;
                case KEY_ID_SET:
                    CFG_SaveSettings();
                    BUZZER_Beep(30);
                    g_SubState = PH_MENU;
                    g_EditField = -1;
                    PHMgrPage_Draw();
                    break;
                case KEY_ID_BACK:
                    g_SubState = PH_MENU;
                    g_EditField = -1;
                    PHMgrPage_Draw();
                    break;
                }
            } else {
                /* 编辑字段模式 */
                switch (pMsg->id)
                {
                case KEY_ID_UP:
                    if (g_EditField == 0) {
                        g_Sensor.ph_offset += 0.01f;
                        if (g_Sensor.ph_offset > 2.0f) g_Sensor.ph_offset = 2.0f;
                    } else {
                        g_Sensor.ph_scale += 0.01f;
                        if (g_Sensor.ph_scale > 3.0f) g_Sensor.ph_scale = 3.0f;
                    }
                    DrawCalib();
                    break;
                case KEY_ID_DOWN:
                    if (g_EditField == 0) {
                        g_Sensor.ph_offset -= 0.01f;
                        if (g_Sensor.ph_offset < -2.0f) g_Sensor.ph_offset = -2.0f;
                    } else {
                        g_Sensor.ph_scale -= 0.01f;
                        if (g_Sensor.ph_scale < 0.1f) g_Sensor.ph_scale = 0.1f;
                    }
                    DrawCalib();
                    break;
                case KEY_ID_SET:
                    g_EditField = -1;
                    BUZZER_Beep(15);
                    DrawCalib();
                    break;
                case KEY_ID_BACK:
                    g_EditField = -1;
                    g_SubState = PH_MENU;
                    PHMgrPage_Draw();
                    break;
                }
            }
        }
        break;

    case PH_GRAPH:
        if (pMsg->event == KEY_EVENT_SHORT && pMsg->id == KEY_ID_BACK)
        {
            g_SubState = PH_MENU;
            PHMgrPage_Draw();
        }
        break;
    }
}
