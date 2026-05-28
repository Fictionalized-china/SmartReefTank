#include "system_mgr.h"
#include "page.h"
#include "lcd_ui.h"
#include "st7789.h"
#include "lcd_font.h"
#include "lcd_chinese.h"
#include "menu.h"
#include "sensor_data.h"
#include "config_store.h"
#include "esp8266.h"
#include "key.h"
#include "buzzer.h"
#include <string.h>
#include <stdio.h>

/* ================================================================
 *  系统管理页 — 子状态
 * ================================================================ */
typedef enum
{
    S_MENU    = 0,    /* 主菜单 */
    S_ALARM   = 1,    /* 报警设置 */
    S_INFO    = 2,    /* 系统信息 */
    S_FACTORY = 3,    /* 恢复出厂 */
    S_WIFI    = 4,    /* WiFi 设置 */
    S_WIFI_SSID  = 5, /* 编辑 SSID */
    S_WIFI_PASS  = 6  /* 编辑 密码 */
} SubState_t;

static SubState_t g_SubState;
static Menu_t      g_Menu;

static const MenuItem_t s_MenuItems[] =
{
    { "\xe6\x8a\xa5\xe8\xad\xa6\xe8\xae\xbe\xe7\xbd\xae",       0 }, /* 报警设置 */
    { "WiFi\xe8\xae\xbe\xe7\xbd\xae",                             1 }, /* WiFi设置 */
    { "\xe7\xb3\xbb\xe7\xbb\x9f\xe4\xbf\xa1\xe6\x81\xaf",         2 }, /* 系统信息 */
    { "\xe6\x81\xa2\xe5\xa4\x8d\xe5\x87\xba\xe5\x8e\x82",         3 }, /* 恢复出厂 */
    { "\xe8\xbf\x94\xe5\x9b\x9e",                                 4 }  /* 返回 */
};
#define MENU_ITEM_COUNT 5

/* ================================================================
 *  字符输入器 — 虚拟键盘
 * ================================================================ */
#define CHAR_PALETTE_COLS  12   /* 每行字符数 */
#define CHAR_PALETTE_ROWS  3    /* 行数 */

/* 可打印字符集 (ASCII 32-126, 共95个, 分8页, 每页12字x3行=36个) */
static const char g_CharSet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    "abcdefghijklmnopqrstuvwxyz"
    "0123456789!@#$%^&*()_-+=.,";

static uint8_t  g_CharPage  = 0;       /* 当前字符页 */
static uint8_t  g_CharIdx   = 0;       /* 光标字符索引 0-35 */
static uint8_t  g_EditBuf[64];         /* 编辑缓冲区 */
static uint8_t  g_EditLen   = 0;       /* 当前编辑长度 */
static uint8_t  g_EditMax   = 0;       /* 最大允许长度 */

/* ---- 字符页内 36 个字符的索引 ---- */
static char GetPageChar(uint8_t idx)
{
    uint16_t pos = g_CharPage * (CHAR_PALETTE_COLS * CHAR_PALETTE_ROWS) + idx;
    if (pos >= sizeof(g_CharSet) - 1) return '\0';
    return g_CharSet[pos];
}

/* ---- 绘制字符输入界面 ---- */
static void DrawCharInput(const char *title, uint8_t is_pass)
{
    uint8_t row, col, i;
    char ch[2] = {0, 0};
    uint16_t color;

    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    /* 标题 */
    LCD_ShowString(6, 26, (char *)title, UI_TEXT_PRIMARY, UI_BG_DARK);

    /* 横线分隔 */
    LCD_DrawFastHLine(0, 44, 240, UI_TEXT_DIM);

    /* 当前已输入内容 (密码用 '*' 显示) */
    {
        char buf[33];
        uint8_t j;
        for (j = 0; j < g_EditLen && j < 32; j++)
            buf[j] = (is_pass) ? '*' : g_EditBuf[j];
        buf[j] = '\0';

        /* 输入框背景 */
        LCD_FillRect(8, 52, 224, 20, UI_BAR_BG);
        LCD_DrawRect(8, 52, 224, 20, UI_ACCENT);
        LCD_ShowString(12, 54, buf, UI_TEXT_PRIMARY, UI_BAR_BG);

        /* 光标闪烁指示 */
        if (j < g_EditMax)
            LCD_ShowString(12 + j * 6, 54, "_", UI_ACCENT, UI_BAR_BG);
    }

    /* 字符选择区标签 */
    LCD_ShowString(6, 80, "\xe8\xaf\xb7\xe9\x80\x89\xe6\x8b\xa9\xe5\xad\x97\xe7\xac\xa6:", UI_TEXT_SECONDARY, UI_BG_DARK);

    /* 3x12 字符网格 */
    for (row = 0; row < CHAR_PALETTE_ROWS; row++)
    {
        for (col = 0; col < CHAR_PALETTE_COLS; col++)
        {
            i = row * CHAR_PALETTE_COLS + col;
            ch[0] = GetPageChar(i);
            if (!ch[0]) { ch[0] = ' '; }

            if (i == g_CharIdx)
            {
                /* 选中字符高亮 */
                LCD_FillRect(6 + col * 19, 96 + row * 34, 18, 28, UI_ACCENT);
                color = UI_BG_DARK;
            }
            else
            {
                color = UI_TEXT_PRIMARY;
            }

            LCD_ShowString(10 + col * 19, 102 + row * 34, ch, color,
                           (i == g_CharIdx) ? UI_ACCENT : UI_BG_DARK);
        }
    }

    /* 分页信息 */
    {
        char pg[16];
        snprintf(pg, sizeof(pg), "\xe9\xa1\xb5:%d/3", g_CharPage + 1);
        LCD_ShowString(6, 262, pg, UI_TEXT_DIM, UI_BG_DARK);
    }

    /* 底部操作提示 */
    UI_DrawHints("UP/DOWN:\xe7\xa7\xbb  SET:\xe8\xbe\x93\xe5\x85\xa5  BACK:\xe5\x88\xa0/\xe8\xbf\x94");
}

/* ---- 字符输入按键处理 ---- */
static void CharInputOnKey(KeyMsg_t *pMsg, uint8_t is_pass,
                           char *out_buf, uint8_t max_len,
                           uint8_t *done)
{
    if (pMsg->event != KEY_EVENT_SHORT && pMsg->event != KEY_EVENT_REPEAT)
        return;

    switch (pMsg->id)
    {
    case KEY_ID_UP:
        if (g_CharIdx >= CHAR_PALETTE_COLS)
            g_CharIdx -= CHAR_PALETTE_COLS;
        else
        {
            /* 上一页 */
            if (g_CharPage > 0) { g_CharPage--; g_CharIdx += CHAR_PALETTE_COLS * (CHAR_PALETTE_ROWS - 1); }
        }
        *done = 0;
        break;

    case KEY_ID_DOWN:
        if (g_CharIdx < CHAR_PALETTE_COLS * (CHAR_PALETTE_ROWS - 1))
            g_CharIdx += CHAR_PALETTE_COLS;
        else
        {
            /* 下一页 */
            if (g_CharPage < 2) { g_CharPage++; g_CharIdx -= CHAR_PALETTE_COLS * (CHAR_PALETTE_ROWS - 1); }
        }
        *done = 0;
        break;

    case KEY_ID_SET:
        {
            /* 输入选中字符 */
            char c = GetPageChar(g_CharIdx);
            if (c && g_EditLen < max_len)
            {
                g_EditBuf[g_EditLen++] = c;
                g_EditBuf[g_EditLen] = '\0';
            }
            BUZZER_Beep(15);
            *done = 0;
        }
        break;

    case KEY_ID_BACK:
        if (g_EditLen > 0)
        {
            /* 删除最后一个字符 */
            g_EditLen--;
            g_EditBuf[g_EditLen] = '\0';
            *done = 0;
        }
        else
        {
            /* 长按返回 = 确认保存 */
            if (pMsg->event == KEY_EVENT_SHORT)
            {
                /* 短按且无内容时，视为返回上一级 */
                *done = 1;
            }
        }
        break;

    default:
        break;
    }
}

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
 *  子页面: 报警设置 (不变)
 * ================================================================ */
static void DrawAlarm(void)
{
    char high[8], low[8];

    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    LCD_ShowString(10,26,"\xe6\x8a\xa5\xe8\xad\xa6\xe8\xae\xbe\xe7\xbd\xae",UI_TEXT_PRIMARY,UI_BG_DARK);

    /* 报警开关 */
    LCD_ShowString(25,60,g_Sensor.alarm_enable ? "\xe6\x8a\xa5\xe8\xad\xa6: \xe5\xbc\x80" : "\xe6\x8a\xa5\xe8\xad\xa6: \xe5\x85\xb3",g_Sensor.alarm_enable ? UI_STATUS_ERR : UI_TEXT_DIM,UI_BG_DARK);

    /* 高温报警阈值 */
    FormatTemp(g_Sensor.temp_high, high);
    LCD_ShowString(25,98,"\xe9\xab\x98\xe6\xb8\xa9\xe9\x98\x88\xe5\x80\xbc",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(160,98,high,UI_STATUS_WARN,UI_BG_DARK);

    /* 高温条 */
    {
        uint8_t pct = UI_TempPercent(g_Sensor.temp_high);
        UI_DrawHBar(25, 118, 190, 8, pct, UI_STATUS_WARN);
    }

    /* 低温报警阈值 */
    FormatTemp(g_Sensor.temp_low, low);
    LCD_ShowString(25,145,"\xe4\xbd\x8e\xe6\xb8\xa9\xe9\x98\x88\xe5\x80\xbc",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(160,145,low,UI_STATUS_OK,UI_BG_DARK);

    /* 低温条 */
    {
        uint8_t pct = UI_TempPercent(g_Sensor.temp_low);
        UI_DrawHBar(25, 165, 190, 8, pct, UI_STATUS_OK);
    }

    UI_DrawHints("\xe2\x86\x91\xe2\x86\x93:\xe4\xbf\xae\xe6\x94\xb9  SET:\xe5\x88\x87\xe6\x8d\xa2  BACK:\xe8\xbf\x94\xe5\x9b\x9e");
}

/* ---- 报警编辑态字段 ---- */
static int8_t g_AlarmField = -1;  /* -1=无  0=高温  1=低温  2=开关 */

/* ================================================================
 *  子页面: 系统信息
 * ================================================================ */
static void DrawInfo(void)
{
    char temp[8];
    char ph[10];

    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    LCD_ShowString(10,26,"\xe7\xb3\xbb\xe7\xbb\x9f\xe4\xbf\xa1\xe6\x81\xaf",UI_TEXT_PRIMARY,UI_BG_DARK);

    /* 固件版本 */
    LCD_ShowString(20,58,"\xe7\x89\x88\xe6\x9c\xac: V2.0",UI_TEXT_SECONDARY,UI_BG_DARK);

    /* MCU 型号 */
    LCD_ShowString(20,84,"MCU: STM32F103ZET6",UI_TEXT_DIM,UI_BG_DARK);

    /* 当前传感器汇总 */
    FormatTemp(g_Sensor.temperature, temp);
    LCD_ShowString(20,116,"\xe6\xb8\xa9:",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(65,116,temp,UI_TempColor(g_Sensor.temperature),UI_BG_DARK);

    {
        uint8_t i;
        float v = g_Sensor.ph_value;
        ph[0] = '0' + (int)v;
        ph[1] = '.';
        i = (uint8_t)((v - (int)v) * 100 + 0.5f);
        ph[2] = '0' + (i / 10);
        ph[3] = '0' + (i % 10);
        ph[4] = '\0';
    }
    LCD_ShowString(120,116,"pH:",UI_TEXT_SECONDARY,UI_BG_DARK);
    LCD_ShowString(148,116,ph,UI_PHColor(g_Sensor.ph_value),UI_BG_DARK);

    LCD_ShowString(20,146,g_Sensor.water_ok ? "\xe6\xb0\xb4:\xe6\xad\xa3" : "\xe6\xb0\xb4:\xe7\xbc\xba",g_Sensor.water_ok ? UI_STATUS_OK : UI_STATUS_ERR,UI_BG_DARK);

    /* 控制模式 */
    LCD_ShowString(20,176,g_Sensor.ctrl_mode ? "\xe6\xa8\xa1\xe5\xbc\x8f:\xe8\x87\xaa" : "\xe6\xa8\xa1\xe5\xbc\x8f:\xe6\x89\x8b",UI_TEXT_SECONDARY,UI_BG_DARK);

    /* WiFi 状态 */
    {
        char wifi_info[32];
        snprintf(wifi_info, sizeof(wifi_info), "WiFi: %s",
                 ESP8266_GetWiFiStatus() ? "\xe5\xb7\xb2\xe8\xbf\x9e" : "\xe6\x9c\xaa\xe8\xbf\x9e");
        LCD_ShowString(20,206,wifi_info,
                       ESP8266_GetWiFiStatus() ? UI_STATUS_OK : UI_TEXT_DIM,
                       UI_BG_DARK);
    }

    /* EEPROM 状态 */
    LCD_ShowString(20,236,"EEPROM: OK",UI_STATUS_OK,UI_BG_DARK);

    UI_DrawHints("BACK:\xe8\xbf\x94\xe5\x9b\x9e");
}

/* ================================================================
 *  子页面: 恢复出厂
 * ================================================================ */
static void DrawFactory(void)
{
    static uint8_t confirm_step = 0;  /* 0=提示  1=二次确认 */

    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    LCD_ShowString(10,26,"\xe6\x81\xa2\xe5\xa4\x8d\xe5\x87\xba\xe5\x8e\x82",UI_STATUS_ERR,UI_BG_DARK);

    if (!confirm_step) {
        LCD_ShowString(30,90,"\xe7\xa1\xae\xe5\xae\x9a\xe8\xa6\x81\xe6\xb8\x85\xe9\x99\xa4\xe6\x89\x80\xe6\x9c\x89\xe8\xae\xbe\xe7\xbd\xae?",UI_TEXT_PRIMARY,UI_BG_DARK);

        LCD_ShowString(35,130,"SET: \xe7\xa1\xae\xe8\xae\xa4",UI_ACCENT,UI_BG_DARK);
        LCD_ShowString(120,130,"BACK: \xe5\x8f\x96\xe6\xb6\x88",UI_TEXT_DIM,UI_BG_DARK);
    } else {
        LCD_ShowString(40,100,"\xe2\x9c\x93 \xe5\xb7\xb2\xe6\xb8\x85\xe9\x99\xa4! \xe9\x87\x8d\xe5\x90\xaf\xe4\xb8\xad...",UI_STATUS_OK,UI_BG_DARK);
    }

    UI_DrawHints("");
}

/* ================================================================
 *  子页面: WiFi 设置
 * ================================================================ */

static char g_WiFiSSID[WIFI_SSID_MAX];
static char g_WiFiPass[WIFI_PASS_MAX];

/* ---- WiFi 主菜单 ---- */
static void DrawWiFiMenu(void)
{
    char buf[64];
    uint8_t has_wifi = CFG_HasWiFiConfig();

    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);

    LCD_ShowString(10, 26, "WiFi \xe8\xae\xbe\xe7\xbd\xae", UI_TEXT_PRIMARY, UI_BG_DARK);

    /* 当前 WiFi 信息区 */
    if (has_wifi)
    {
        CFG_LoadWiFi(g_WiFiSSID, g_WiFiPass);
        snprintf(buf, sizeof(buf), "SSID: %s", g_WiFiSSID);
        LCD_ShowString(14, 54, buf, UI_TEXT_SECONDARY, UI_BG_DARK);

        {
            uint8_t j, len = strlen(g_WiFiPass);
            LCD_ShowString(14, 74, "PASS: ", UI_TEXT_SECONDARY, UI_BG_DARK);
            for (j = 0; j < len && j < 20; j++) buf[j] = '*';
            buf[j] = '\0';
            LCD_ShowString(56, 74, buf, UI_TEXT_DIM, UI_BG_DARK);
        }

        /* 连接状态 */
        LCD_ShowString(14, 100,
            ESP8266_GetWiFiStatus() ? "\xe7\x8a\xb6\xe6\x80\x81: \xe5\xb7\xb2\xe8\xbf\x9e\xe6\x8e\xa5" : "\xe7\x8a\xb6\xe6\x80\x81: \xe6\x9c\xaa\xe8\xbf\x9e\xe6\x8e\xa5",
            ESP8266_GetWiFiStatus() ? UI_STATUS_OK : UI_STATUS_WARN,
            UI_BG_DARK);
    }
    else
    {
        LCD_ShowString(14, 60, "\xe6\x9c\xaa\xe9\x85\x8d\xe7\xbd\xae WiFi", UI_TEXT_DIM, UI_BG_DARK);
    }

    /* 操作按钮区 (参考图片中的表格风格) */
    /* 行1: 编辑 SSID */
    LCD_DrawFastHLine(10, 130, 220, UI_TEXT_DIM);
    LCD_FillRect(10, 134, 220, 30, has_wifi ? UI_BAR_BG : UI_BG_DARK);
    LCD_ShowString(20, 141, "\xe7\xbc\x96\xe8\xbe\x91 SSID", UI_TEXT_PRIMARY, UI_BAR_BG);
    LCD_ShowString(160, 141, "SET>", UI_ACCENT, UI_BAR_BG);

    /* 行2: 编辑密码 */
    LCD_FillRect(10, 168, 220, 30, UI_BG_DARK);
    LCD_ShowString(20, 175, "\xe7\xbc\x96\xe8\xbe\x91\xe5\xaf\x86\xe7\xa0\x81", UI_TEXT_PRIMARY, UI_BG_DARK);
    LCD_ShowString(160, 175, "SET>", UI_ACCENT, UI_BG_DARK);

    /* 行3: 连接 */
    LCD_FillRect(10, 202, 220, 30, UI_BG_DARK);
    LCD_ShowString(20, 209, "\xe8\xbf\x9e\xe6\x8e\xa5 WiFi", UI_TEXT_PRIMARY, UI_BG_DARK);
    LCD_ShowString(160, 209, "SET>", UI_STATUS_OK, UI_BG_DARK);

    /* 返回 */
    LCD_FillRect(10, 236, 220, 30, UI_BG_DARK);
    LCD_ShowString(20, 243, "\xe8\xbf\x94\xe5\x9b\x9e", UI_TEXT_DIM, UI_BG_DARK);
    LCD_ShowString(160, 243, "BACK>", UI_TEXT_DIM, UI_BG_DARK);

    UI_DrawHints("");
}

static uint8_t g_WiFiRow = 0;  /* 0=SSID 1=密码 2=连接 3=返回 */

/* ---- WiFi 连接中提示 ---- */
static void DrawWiFiConnecting(void)
{
    LCD_FillRect(0, 22, 240, 298, UI_BG_DARK);
    LCD_ShowString(30, 100, "\xe6\xad\xa3\xe5\x9c\xa8\xe8\xbf\x9e\xe6\x8e\xa5 WiFi...", UI_ACCENT, UI_BG_DARK);
    LCD_ShowString(30, 130, g_WiFiSSID, UI_TEXT_PRIMARY, UI_BG_DARK);
    LCD_ShowString(50, 160, "\xe8\xaf\xb7\xe7\xa8\x8d\xe5\x80\x99...", UI_TEXT_DIM, UI_BG_DARK);
}

/* ================================================================
 *  主菜单
 * ================================================================ */
static void DrawMenu(void)
{
    const char *mode = g_Sensor.ctrl_mode ? "AUTO" : "MANUAL";

    UI_DrawMgrPage(
        "\xe7\xb3\xbb\xe7\xbb\x9f\xe7\xae\xa1\xe7\x90\x86",
        "",
        "\xe6\xa8\xa1\xe5\xbc\x8f",
        (char *)mode,
        &g_Menu
    );
}

/* ================================================================
 *  页面入口
 * ================================================================ */
void SystemMgrPage_Init(void)
{
    g_SubState = S_MENU;
    g_AlarmField = -1;
    g_WiFiRow = 0;

    MENU_Init(&g_Menu, s_MenuItems, MENU_ITEM_COUNT,
              20, 56, 28, 7);
    g_Menu.cursor = 0;
}

void SystemMgrPage_Draw(void)
{
    switch (g_SubState)
    {
    case S_MENU:      DrawMenu();           break;
    case S_ALARM:     DrawAlarm();          break;
    case S_INFO:      DrawInfo();           break;
    case S_FACTORY:   DrawFactory();        break;
    case S_WIFI:      DrawWiFiMenu();       break;
    case S_WIFI_SSID: DrawCharInput("\xe8\xbe\x93\xe5\x85\xa5 SSID", 0); break;
    case S_WIFI_PASS: DrawCharInput("\xe8\xbe\x93\xe5\x85\xa5\xe5\xaf\x86\xe7\xa0\x81", 1); break;
    }
}

/* ================================================================
 *  按键处理
 * ================================================================ */
void SystemMgrPage_OnKey(KeyMsg_t *pMsg)
{
    if (pMsg->id != KEY_ID_SET && pMsg->id != KEY_ID_UP &&
        pMsg->id != KEY_ID_DOWN && pMsg->id != KEY_ID_BACK)
        return;

    switch (g_SubState)
    {
    /* ============================================================ */
    /*  主菜单                                                        */
    /* ============================================================ */
    case S_MENU:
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
                    if (sel == 0)      { g_SubState = S_ALARM;   g_AlarmField = -1; }
                    else if (sel == 1) { g_SubState = S_WIFI;    g_WiFiRow = 0; }
                    else if (sel == 2) g_SubState = S_INFO;
                    else if (sel == 3) g_SubState = S_FACTORY;
                    else if (sel == 4) PAGE_Switch(PAGE_ID_HOME);
                    BUZZER_Beep(20);
                    SystemMgrPage_Draw();
                }
                break;
            case KEY_ID_BACK:
                PAGE_Switch(PAGE_ID_HOME);
                break;
            }
        }
        break;

    /* ============================================================ */
    /*  报警设置                                                      */
    /* ============================================================ */
    case S_ALARM:
        if (pMsg->event == KEY_EVENT_SHORT || pMsg->event == KEY_EVENT_REPEAT)
        {
            if (g_AlarmField < 0) {
                switch (pMsg->id)
                {
                case KEY_ID_UP:   g_AlarmField = 0; DrawAlarm(); break;
                case KEY_ID_DOWN: g_AlarmField = 0; DrawAlarm(); break;
                case KEY_ID_SET:  g_AlarmField = 0; DrawAlarm(); break;
                case KEY_ID_BACK:
                    CFG_SaveSettings();
                    g_AlarmField = -1;
                    g_SubState = S_MENU;
                    SystemMgrPage_Draw();
                    break;
                }
            } else {
                switch (pMsg->id)
                {
                case KEY_ID_UP:
                    if (g_AlarmField == 0) {
                        g_Sensor.temp_high += 5;
                        if (g_Sensor.temp_high > 400) g_Sensor.temp_high = 400;
                    } else if (g_AlarmField == 1) {
                        g_Sensor.temp_low += 5;
                        if (g_Sensor.temp_low > 350) g_Sensor.temp_low = 350;
                    } else {
                        g_Sensor.alarm_enable = !g_Sensor.alarm_enable;
                    }
                    DrawAlarm();
                    break;
                case KEY_ID_DOWN:
                    if (g_AlarmField == 0) {
                        g_Sensor.temp_high -= 5;
                        if (g_Sensor.temp_high < 250) g_Sensor.temp_high = 250;
                    } else if (g_AlarmField == 1) {
                        g_Sensor.temp_low -= 5;
                        if (g_Sensor.temp_low < 100) g_Sensor.temp_low = 100;
                    } else {
                        g_Sensor.alarm_enable = !g_Sensor.alarm_enable;
                    }
                    DrawAlarm();
                    break;
                case KEY_ID_SET:
                    if (++g_AlarmField > 2) {
                        CFG_SaveSettings();
                        BUZZER_Beep(25);
                        g_AlarmField = -1;
                        g_SubState = S_MENU;
                        SystemMgrPage_Draw();
                    } else {
                        DrawAlarm();
                    }
                    break;
                case KEY_ID_BACK:
                    CFG_SaveSettings();
                    g_AlarmField = -1;
                    g_SubState = S_MENU;
                    SystemMgrPage_Draw();
                    break;
                }
            }
        }
        break;

    /* ============================================================ */
    /*  系统信息                                                      */
    /* ============================================================ */
    case S_INFO:
        if (pMsg->event == KEY_EVENT_SHORT && pMsg->id == KEY_ID_BACK)
        {
            g_SubState = S_MENU;
            SystemMgrPage_Draw();
        }
        break;

    /* ============================================================ */
    /*  恢复出厂                                                      */
    /* ============================================================ */
    case S_FACTORY:
        if (pMsg->event == KEY_EVENT_SHORT)
        {
            switch (pMsg->id)
            {
            case KEY_ID_SET:
                g_Sensor.temp_target  = 255;
                g_Sensor.temp_hyst    = 5;
                g_Sensor.ctrl_mode   = 1;
                g_Sensor.light_on_h  = 8;
                g_Sensor.light_on_m  = 0;
                g_Sensor.light_off_h = 20;
                g_Sensor.light_off_m = 0;
                g_Sensor.alarm_enable = 1;
                g_Sensor.temp_high   = 300;
                g_Sensor.temp_low    = 180;
                g_Sensor.ph_offset   = 0.0f;
                g_Sensor.ph_scale    = 1.0f;
                g_Sensor.refill_seconds = 10;
                CFG_SaveSettings();
                BUZZER_Beep(50);
                DrawFactory();
                break;
            case KEY_ID_BACK:
                g_SubState = S_MENU;
                SystemMgrPage_Draw();
                break;
            }
        }
        break;

    /* ============================================================ */
    /*  WiFi 设置主菜单                                               */
    /* ============================================================ */
    case S_WIFI:
        if (pMsg->event == KEY_EVENT_SHORT)
        {
            switch (pMsg->id)
            {
            case KEY_ID_UP:
                g_WiFiRow = (g_WiFiRow + 3) % 4; /* 循环上移 */
                DrawWiFiMenu();
                break;
            case KEY_ID_DOWN:
                g_WiFiRow = (g_WiFiRow + 1) % 4; /* 循环下移 */
                DrawWiFiMenu();
                break;
            case KEY_ID_SET:
                switch (g_WiFiRow)
                {
                case 0: /* 编辑 SSID */
                    {
                        uint8_t j;
                        g_EditLen = 0;
                        g_CharPage = 0;
                        g_CharIdx = 0;
                        g_EditMax = WIFI_SSID_MAX - 1;
                        /* 预填现有 SSID */
                        if (CFG_LoadWiFi(g_WiFiSSID, g_WiFiPass))
                        {
                            g_EditLen = strlen(g_WiFiSSID);
                            memcpy(g_EditBuf, g_WiFiSSID, g_EditLen);
                            g_EditBuf[g_EditLen] = '\0';
                        }
                        else
                        {
                            memset(g_EditBuf, 0, sizeof(g_EditBuf));
                        }
                        g_SubState = S_WIFI_SSID;
                        BUZZER_Beep(20);
                        SystemMgrPage_Draw();
                    }
                    break;
                case 1: /* 编辑密码 */
                    {
                        g_EditLen = 0;
                        g_CharPage = 0;
                        g_CharIdx = 0;
                        g_EditMax = WIFI_PASS_MAX - 1;
                        /* 预填现有密码 */
                        if (CFG_LoadWiFi(g_WiFiSSID, g_WiFiPass))
                        {
                            g_EditLen = strlen(g_WiFiPass);
                            memcpy(g_EditBuf, g_WiFiPass, g_EditLen);
                            g_EditBuf[g_EditLen] = '\0';
                        }
                        else
                        {
                            memset(g_EditBuf, 0, sizeof(g_EditBuf));
                        }
                        g_SubState = S_WIFI_PASS;
                        BUZZER_Beep(20);
                        SystemMgrPage_Draw();
                    }
                    break;
                case 2: /* 连接 WiFi */
                    {
                        uint8_t has = CFG_LoadWiFi(g_WiFiSSID, g_WiFiPass);
                        if (has && g_WiFiSSID[0])
                        {
                            DrawWiFiConnecting();
                            ESP8266_Connect(g_WiFiSSID, g_WiFiPass);
                            /* 返回 WiFi 菜单 */
                            g_SubState = S_WIFI;
                            DrawWiFiMenu();
                        }
                        else
                        {
                            /* 无配置，提示先设置 */
                            DrawWiFiMenu();
                        }
                    }
                    break;
                case 3: /* 返回 */
                    g_SubState = S_MENU;
                    SystemMgrPage_Draw();
                    break;
                }
                break;
            case KEY_ID_BACK:
                g_SubState = S_MENU;
                SystemMgrPage_Draw();
                break;
            }
        }
        break;

    /* ============================================================ */
    /*  字符输入: SSID                                                */
    /* ============================================================ */
    case S_WIFI_SSID:
        {
            uint8_t done = 0;
            CharInputOnKey(pMsg, 0, g_WiFiSSID, WIFI_SSID_MAX - 1, &done);

            if (done)
            {
                /* 保存 SSID */
                memcpy(g_WiFiSSID, g_EditBuf, g_EditLen);
                g_WiFiSSID[g_EditLen] = '\0';
                CFG_SaveWiFi(g_WiFiSSID, g_WiFiPass);

                g_SubState = S_WIFI;
                SystemMgrPage_Draw();
            }
            else
            {
                DrawCharInput("\xe8\xbe\x93\xe5\x85\xa5 SSID", 0);
            }
        }
        break;

    /* ============================================================ */
    /*  字符输入: 密码                                                */
    /* ============================================================ */
    case S_WIFI_PASS:
        {
            uint8_t done = 0;
            CharInputOnKey(pMsg, 1, g_WiFiPass, WIFI_PASS_MAX - 1, &done);

            if (done)
            {
                /* 保存密码 */
                memcpy(g_WiFiPass, g_EditBuf, g_EditLen);
                g_WiFiPass[g_EditLen] = '\0';
                CFG_SaveWiFi(g_WiFiSSID, g_WiFiPass);

                g_SubState = S_WIFI;
                SystemMgrPage_Draw();
            }
            else
            {
                DrawCharInput("\xe8\xbe\x93\xe5\x85\xa5\xe5\xaf\x86\xe7\xa0\x81", 1);
            }
        }
        break;
    }
}
