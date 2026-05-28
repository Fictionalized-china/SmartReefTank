#include "temp_mgr.h"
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
 *  温度管理页 — 子状态
 * ================================================================ */
typedef enum
{
    MGR_MENU   = 0,    /* 主菜单列表 */
    MGR_RANGE  = 1,    /* 范围设置 (目标温度/回差) */
    MGR_SWITCH = 2,    /* 温控开关 */
    MGR_GRAPH  = 3     /* 24h 曲线图 */
} SubState_t;

static SubState_t g_SubState;
static Menu_t      g_Menu;

/* ---- 菜单项定义 ---- */
static const MenuItem_t s_MenuItems[] =
{
    { "\xE8\x8C\x83\xE5\x9B\xB4\xE8\xAE\xBE\xE7\xBD\xAE", 0 }, /* 范围设置 */
    { "\xE6\xB8\xA9\xE6\x8E\xA7\xE5\xBC\x80\xE5\x85\xB3", 1 }, /* 温控开关 */
    { "24H \xE6\x9B\xb2\xe7\xba\xbf",                     2 }, /* 24h曲线 */
    { "\xE8\xBF\x94\xE5\x9B\x9E",                           3 }, /* 返回 */
};
#define MENU_ITEM_COUNT  4

/* ================================================================
 *  辅助: 格式化温度 x10 → 字符串
 * ================================================================ */
static void FormatTemp(int16_t t_x10, char *buf)
{
    uint8_t i = 0;
    int16_t val = t_x10;
    if (val < 0) { buf[i++] = '-'; val = -val; }
    buf[i++] = '0' + (uint16_t)(val / 10);
    buf[i++] = '.';
    buf[i++] = '0' + (uint16_t)(val % 10);
    buf[i]   = '\0';
}

/* ================================================================
 *  子页面: 范围设置
 * ================================================================ */
static void DrawRange(void)
{
    char val[8];

    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    /* 标题行 */
    LCD_ShowString(10,26,"\xE8\x8C\x83\xE5\x9B\xB4\xE8\xAE\xBE\xE7\xBD\xAE",UI_TEXT_PRIMARY,UI_BG_DARK);

    /* 目标温度显示 */
    FormatTemp(g_Sensor.temp_target, val);
    LCD_ShowString(20,60,"\xE7\x9B\xAE\xE6\xA0\x87\xE6\xB8\xA9\xE5\xBA\xA6",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(130,60,val,UI_ACCENT,UI_BG_DARK);

    /* 目标温度进度条 + 刻度 */
    {
        uint8_t pct = UI_TempPercent(g_Sensor.temp_target);
        uint16_t col = UI_TempColor(g_Sensor.temp_target);
        UI_DrawHBarWithScale(20, 82, 200, 12, pct, col,
            "18  24  26  28 32", UI_TEXT_DIM);
    }

    /* 回差显示 */
    LCD_ShowString(20,118,"\xE5\x9B\x9E\xE5\xB7\xAE",UI_TEXT_SECONDARY,UI_BG_DARK);
    FormatTemp(g_Sensor.temp_hyst, val);
    LCD_ShowString(130,118,val,UI_ACCENT,UI_BG_DARK);

    /* 提示 */
    UI_DrawHints("\xE4\xB8\x8A\xE4\xB8\x8B:\xE4\xBF\xAE\xE6\x94\xB9  SET:\xE4\xBF\x9D\xE5\xAD\x98  BACK:\xE8\xBF\x94\xE5\x9B\x9E");
}

static void DrawRangeData(void)
{
    /* 增量刷新: 只重绘数值区域 */
    char val[8];
    FormatTemp(g_Sensor.temp_target, val);
    LCD_FillRect(130, 60, 180, 76, UI_BG_DARK);
    LCD_ShowString(130,60,val,UI_ACCENT,UI_BG_DARK);
}

/* ================================================================
 *  子页面: 温控开关
 * ================================================================ */
static void DrawSwitch(void)
{
    char cur[8];
    char tgt[8];
    const char *state_str;

    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    /* 标题 */
    LCD_ShowString(10,26,"\xE6\xB8\xA9\xE6\x8E\xA7\xE5\xBC\x80\xE5\x85\xB3",UI_TEXT_PRIMARY,UI_BG_DARK);

    /* 当前实时温度 */
    FormatTemp(g_Sensor.temperature, cur);
    LCD_ShowString(30,70,"\xE5\xBD\x93\xE5\x89\x8D\xE6\xB8\xA9\xE5\xBA\xA6",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(150,70,cur,UI_TempColor(g_Sensor.temperature),UI_BG_DARK);

    /* 实时温度进度条 */
    {
        uint8_t pct = UI_TempPercent(g_Sensor.temperature);
        UI_DrawHBar(30, 92, 180, 14, pct, UI_TempColor(g_Sensor.temperature));
    }

    /* 开关状态大字显示 */
    state_str = (g_Sensor.ctrl_mode)
        ? "\xe8\x87\xaa\xe5\x8a\xa8"   /* 自动 */
        : "\xe6\x89\x8b\xe5\x8a\xa8";  /* 手动 */

    LCD_ShowString(50,140,"\xe6\x8e\xa7\xe5\x88\xb6\xe6\xa8\xa1\xe5\xbc\x8f",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(140, 140, (char *)state_str,
        g_Sensor.ctrl_mode ? UI_STATUS_OK : UI_TEXT_PRIMARY, UI_BG_DARK);

    /* 目标温度参考 */
    FormatTemp(g_Sensor.temp_target, tgt);
    LCD_ShowString(50,175,"\xe7\x9b\xae\xe6\xa0\x87",UI_TEXT_DIM,UI_BG_DARK);
    LCD_ShowString(110,175,tgt,UI_ACCENT,UI_BG_DARK);

    /* 继电器状态 */
    LCD_ShowString(50,205,g_Sensor.relay_heater ? "\xe5\x8a\xa0\xe7\x83\xad:ON" : "\xe5\x8a\xa0\xe7\x83\xad:OFF",g_Sensor.relay_heater ? UI_STATUS_ERR : UI_TEXT_DIM,UI_BG_DARK);

    UI_DrawHints("SET:\xe5\x88\x87\xe6\x8d\xa2  BACK:\xe8\xbf\x94\xe5\x9b\x9e");
}

/* ================================================================
 *  子页面: 24h 温度曲线
 * ================================================================ */
#define GRAPH_X     20
#define GRAPH_Y     52
#define GRAPH_W     200
#define GRAPH_H     160

static void DrawGraph(void)
{
    uint8_t count, i;
    HistoryEntry_t entry;
    int16_t min_t, max_t, range;
    int16_t last_x = -1, last_y = -1;

    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    /* 标题 */
    LCD_ShowString(10,26,"24H \xe6\xb8\xa9\xe5\xba\xa6\xe6\x9b\xb2\xe7\xba\xbf",UI_TEXT_PRIMARY,UI_BG_DARK);

    /* 绘图区背景 */
    LCD_FillRect(GRAPH_X, GRAPH_Y, GRAPH_W, GRAPH_H, UI_BG_DARK);
    LCD_DrawRect(GRAPH_X, GRAPH_Y, GRAPH_W, GRAPH_H, UI_TEXT_DIM);

    /* Y轴标签 */
    LCD_ShowString(2,GRAPH_Y,"32",UI_TEXT_DIM,UI_BG_DARK);
    LCD_ShowString(2,GRAPH_Y + GRAPH_H - 12,"18",UI_TEXT_DIM,UI_BG_DARK);

    /* X轴标签 */
    LCD_ShowString(GRAPH_X + GRAPH_W - 20,GRAPH_Y + GRAPH_H + 2,"24H",UI_TEXT_DIM,UI_BG_DARK);

    /* 获取数据范围 */
    min_t = CFG_GetMinTemp24h();
    max_t = CFG_GetMaxTemp24h();

    if (min_t >= max_t) {
        min_t = 180;  /* 18.0 default low */
        max_t = 300;  /* 30.0 default high */
    }

    range = max_t - min_t;
    if (range < 10) range = 10;

    /* 遍历历史数据绘制曲线点 */
    count = CFG_GetHistoryCount();
    if (count == 0) {
        LCD_ShowString(GRAPH_X + 60, GRAPH_Y + GRAPH_H / 2,
            "(No Data)", UI_TEXT_DIM, UI_BG_DARK);
        return;
    }

    for (i = 0; i < count && i < 24; i++)
    {
        /* 从EEPROM逐条读取 (内联方式, 与 config_store.c 一致) */
        uint16_t idx = (count - 1 - (uint8_t)i) % CFG_HISTORY_MAX;
        uint16_t addr = CFG_HISTORY_ADDR + idx * sizeof(entry);
        extern uint8_t AT24C32_Read(uint16_t addr, uint8_t *buf, uint16_t len);

        if (!AT24C32_Read(addr, (uint8_t *)&entry, sizeof(entry)))
            continue;
        if (entry.temp == 0 && entry.hour == 0) continue;

        /* 映射到绘图坐标 */
        int16_t px = GRAPH_X + (int16_t)(i * GRAPH_W / 24);
        int16_t py = GRAPH_Y + GRAPH_H - 1 -
                     (int16_t)((int32_t)(entry.temp - min_t) * GRAPH_H / range);

        /* 边界钳制 */
        if (py < GRAPH_Y) py = GRAPH_Y;
        if (py > GRAPH_Y + GRAPH_H - 1) py = GRAPH_Y + GRAPH_H - 1;

        /* 画线段 */
        if (last_x >= 0) {
            LCD_DrawLine(last_x, last_y, px, py, UI_ACCENT);
        }
        /* 画点 (用小方块代替 FillCircle) */
        LCD_DrawPixel(px, py, UI_STATUS_OK);
        LCD_DrawPixel(px-1, py, UI_STATUS_OK);
        LCD_DrawPixel(px+1, py, UI_STATUS_OK);
        LCD_DrawPixel(px, py-1, UI_STATUS_OK);

        last_x = px;
        last_y = py;
    }

    /* 当前值标注 */
    {
        char now[8];
        FormatTemp(g_Sensor.temperature, now);
        LCD_ShowString(GRAPH_X + 5,GRAPH_Y + 4,now,UI_ACCENT,UI_BG_DARK);
    }

    UI_DrawHints("BACK:\xe8\xbf\x94\xe5\x9b\x9e");
}

/* ================================================================
 *  主菜单绘制
 * ================================================================ */
static void DrawMenu(void)
{
    char cur_val[8];
    FormatTemp(g_Sensor.temperature, cur_val);

    UI_DrawMgrPage(
        "\xe6\xb8\xa9\xe5\xba\xa6\xe7\xae\xa1\xe7\x90\x86",   /* title */
        "",                                                      /* time */
        "\xe5\xbd\x93\xe5\x89\x8d",                             /* summary label */
        cur_val,                                                 /* summary value */
        &g_Menu                                                  /* menu */
    );
}

/* ================================================================
 *  页面入口
 * ================================================================ */
void TempMgrPage_Init(void)
{
    g_SubState = MGR_MENU;
    MENU_Init(&g_Menu, s_MenuItems, MENU_ITEM_COUNT,
              20, 56, 28, 7);
    g_Menu.cursor = 0;
}

void TempMgrPage_Draw(void)
{
    switch (g_SubState)
    {
    case MGR_MENU:   DrawMenu();   break;
    case MGR_RANGE:  DrawRange();  break;
    case MGR_SWITCH: DrawSwitch(); break;
    case MGR_GRAPH:  DrawGraph();  break;
    }
}

/* ================================================================
 *  按键处理
 * ================================================================ */
void TempMgrPage_OnKey(KeyMsg_t *pMsg)
{
    if (pMsg->id != KEY_ID_SET && pMsg->id != KEY_ID_UP &&
        pMsg->id != KEY_ID_DOWN && pMsg->id != KEY_ID_BACK)
        return;

    switch (g_SubState)
    {
    case MGR_MENU:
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
                    if (sel == 0)       g_SubState = MGR_RANGE;
                    else if (sel == 1)  g_SubState = MGR_SWITCH;
                    else if (sel == 2)  g_SubState = MGR_GRAPH;
                    else if (sel == 3)  PAGE_Switch(PAGE_ID_HOME);
                    BUZZER_Beep(20);
                    TempMgrPage_Draw();
                }
                break;
            case KEY_ID_BACK:
                PAGE_Switch(PAGE_ID_HOME);
                break;
            }
        }
        break;

    case MGR_RANGE:
        if (pMsg->event == KEY_EVENT_SHORT || pMsg->event == KEY_EVENT_REPEAT)
        {
            switch (pMsg->id)
            {
            case KEY_ID_UP:
                g_Sensor.temp_target += 5;   /* +0.5 C */
                if (g_Sensor.temp_target > 320) g_Sensor.temp_target = 320;
                DrawRangeData();
                break;
            case KEY_ID_DOWN:
                g_Sensor.temp_target -= 5;   /* -0.5 C */
                if (g_Sensor.temp_target < 180) g_Sensor.temp_target = 180;
                DrawRangeData();
                break;
            case KEY_ID_SET:
                CFG_SaveSettings();
                BUZZER_Beep(30);
                g_SubState = MGR_MENU;
                TempMgrPage_Draw();
                break;
            case KEY_ID_BACK:
                g_SubState = MGR_MENU;
                TempMgrPage_Draw();
                break;
            }
        }
        break;

    case MGR_SWITCH:
        if (pMsg->event == KEY_EVENT_SHORT)
        {
            switch (pMsg->id)
            {
            case KEY_ID_SET:
                g_Sensor.ctrl_mode = !g_Sensor.ctrl_mode;
                SetCtrlMode(g_Sensor.ctrl_mode);
                CFG_SaveSettings();
                BUZZER_Beep(25);
                DrawSwitch();
                break;
            case KEY_ID_BACK:
                g_SubState = MGR_MENU;
                TempMgrPage_Draw();
                break;
            }
        }
        break;

    case MGR_GRAPH:
        if (pMsg->event == KEY_EVENT_SHORT && pMsg->id == KEY_ID_BACK)
        {
            g_SubState = MGR_MENU;
            TempMgrPage_Draw();
        }
        break;
    }
}
