/**
 * @file  home.c
 * @brief SmartReefTank v2.0 — 小米风格主页仪表盘
 *
 * 布局 (240x320):
 *   Y=0    蓝色状态栏 "智能海缸" + 时间        h=22
 *   Y=28   5个数据卡片, 每个左侧可选中色条     h≈42/个
 *   Y=252  分隔线
 *   Y=256  操作提示 "↑↓选择 SET进入"           h=20
 *   Y=276  版本信息                            h=16
 *
 * 5个卡片: 温度 / pH / 水位 / 灯光 / 系统
 * UP/DOWN 循环选择卡片, SET 进入对应管理页
 */

#include "home.h"
#include "page.h"
#include "menu.h"
#include "lcd_ui.h"
#include "st7789.h"
#include "lcd_font.h"
#include "lcd_gfx.h"
#include "lcd_chinese.h"
#include "sensor_data.h"
#include "ds18b20.h"
#include "config_store.h"
#include "ds3231.h"
#include <stdio.h>

/* ================================================================
 * 常量定义 — 卡片布局
 * ================================================================ */
#define CARD_START_Y    28       /* 第一张卡片起始Y */
#define CARD_H          44       /* 每张卡片高度 */
#define CARD_GAP        4        /* 卡片间距 */
#define LABEL_X         12       /* 标签X坐标 */
#define VALUE_X         80       /* 数值X坐标 */
#define BAR_X           40       /* 进度条X */
#define BAR_W           180      /* 进度条宽度 */
#define BAR_H           10       /* 进度条高度 */
#define BAR_OFF_Y       22       /* 进度条相对卡片偏移Y */
#define SCALE_OFF_Y     12       /* 刻度相对进度条偏移Y */
#define LEFT_BAR_X      6        /* 左侧选中竖条X */
#define LEFT_BAR_W      3        /* 选中竖条宽度 */

/* 5个数据项 */
#define ITEM_NUM        5
typedef enum {
    ITEM_TEMP = 0,     /* 温度 */
    ITEM_PH,           /* pH值 */
    ITEM_WATER,        /* 水位 */
    ITEM_LIGHT,        /* 灯光 */
    ITEM_SYSTEM        /* 系统 */
} ItemID_t;

/* ================================================================
 * 模块状态
 * ================================================================ */
static uint8_t    g_Cursor = 0;              /* 当前选中卡片索引 0~4 */
static SensorData_t g_LastSensor;            /* 上次传感器数据(增量刷新) */
static int16_t   g_InitDone = 0;             /* 首次绘制标志 */

/* ---- 中文 UTF-8 字符串常量 ---- */
static const char STR_TITLE[]     = "\xE6\x99\xBA\xE8\x83\xBD\xE6\xB5\xB7\xE7\xBC\xB8";  /* 智能海缸 */
static const char STR_TEMP[]      = "\xE6\xB8\xA9\xE5\xBA\xA6";                          /* 温度 */
static const char STR_PH[]        = "pH\xE5\x80\xBC";                                   /* pH值 */
static const char STR_WATER[]     = "\xE6\xB0\xB4\xE4\xBD\x8D";                           /* 水位 */
static const char STR_LIGHT[]     = "\xE7\x81\xAF\xE5\x85\x89";                           /* 灯光 */
static const char STR_SYSTEM[]    = "\xE7\xB3\xBB\xE7\xBB\x9F";                           /* 系统 */
static const char STR_NORMAL[]    = "\xE6\xAD\xA3\xE5\xB8\xB8";                           /* 正常 */
static const char STR_LOW[] = "\xE7\xBC\xBA\xE6\xB0\xB4";                           /* 缺水 */
static const char STR_ON[]        = "\xE5\xBC\x80";                                       /* 开 */
static const char STR_OFF[]       = "\xE5\x85\xB3";                                       /* 关 */
static const char STR_AUTO[]      = "\xE8\x87\xAA\xE5\x8A\xA8";                           /* 自动 */
static const char STR_MANUAL[]    = "\xE6\x89\x8B\xE5\x8A\xA8";                           /* 手动 */
static const char STR_HINTS[]     = "\xE2\x86\x91\xE2\x86\x93:\xE9\x80\x89\xE6\x8B\xA9  SET:\xE8\xBF\x9B\xE5\x85\xA5";
/* ↑↓选择  SET:进入 */
static const char STR_VERSION[]   = "Smart Reef Tank v2.0";

/* 刻度标签 */
static const char STR_TEMP_SCALE[]  = "18  24  26  28 32";
static const char STR_PH_SCALE[]    = "7.0 8.0 8.2 8.39.0";

/* ================================================================
 * 辅助: 获取卡片的Y坐标
 * ================================================================ */
static uint16_t CardY(uint8_t idx)
{
    return CARD_START_Y + idx * (CARD_H + CARD_GAP);
}

/* ================================================================
 * 绘制单个数据卡片
 * ================================================================ */

/* ---- 温度卡片 ---- */
static void DrawTempCard(uint8_t idx, uint8_t selected)
{
    uint16_t y = CardY(idx);
    char buf[20];
    int16_t t = g_Sensor.temperature;
    uint8_t pct;
    uint16_t clr;

    /* 清除卡片区域 */
    LCD_FillRect(0, y, 240, CARD_H, UI_BG_DARK);

    /* 左侧选中竖条 */
    UI_DrawLeftBar(LEFT_BAR_X, y, CARD_H, selected, UI_ACCENT);

    /* 标签 + 数值 */
    if (t == DS18B20_NODATA)
    {
        LCD_ShowChineseString(LABEL_X, y + 2, (char *)STR_TEMP, UI_TEXT_SECONDARY, UI_BG_DARK);
        LCD_ShowString(VALUE_X, y + 2, "404", UI_STATUS_ERR, UI_BG_DARK);
        UI_DrawHBar(BAR_X, y + BAR_OFF_Y, BAR_W, BAR_H, 0, UI_STATUS_ERR);
        LCD_ShowString(BAR_X, y + BAR_OFF_Y + SCALE_OFF_Y, (char *)STR_TEMP_SCALE, UI_TEXT_DIM, UI_BG_DARK);
    }
    else
    {
        pct = UI_TempPercent(t);
        clr = UI_TempColor(t);

        /* 标签 */
        LCD_ShowChineseString(LABEL_X, y + 2, (char *)STR_TEMP, UI_TEXT_SECONDARY, UI_BG_DARK);

        /* 数值 "26.6°C" */
        snprintf(buf, sizeof(buf), "%d.%d\xB0\x43", t/10, (t%10+10)%10);
        LCD_ShowString(VALUE_X, y + 2, buf, clr, UI_BG_DARK);

        /* 三色进度条 */
        UI_DrawHBar(BAR_X, y + BAR_OFF_Y, BAR_W, BAR_H, pct, clr);

        /* 刻度 */
        LCD_ShowString(BAR_X, y + BAR_OFF_Y + SCALE_OFF_Y, (char *)STR_TEMP_SCALE, UI_TEXT_DIM, UI_BG_DARK);
    }
}

/* ---- pH 卡片 ---- */
static void DrawPHCard(uint8_t idx, uint8_t selected)
{
    uint16_t y = CardY(idx);
    char buf[16];
    uint8_t pct;
    uint16_t clr;

    LCD_FillRect(0, y, 240, CARD_H, UI_BG_DARK);
    UI_DrawLeftBar(LEFT_BAR_X, y, CARD_H, selected, UI_ACCENT);

    pct = UI_PHPercent(g_Sensor.ph_value);
    clr = UI_PHColor(g_Sensor.ph_value);

    LCD_ShowChineseString(LABEL_X, y + 2, (char *)STR_PH, UI_TEXT_SECONDARY, UI_BG_DARK);
    snprintf(buf, sizeof(buf), "%.2f", g_Sensor.ph_value);
    LCD_ShowString(VALUE_X, y + 2, buf, clr, UI_BG_DARK);

    UI_DrawHBar(BAR_X, y + BAR_OFF_Y, BAR_W, BAR_H, pct, clr);
    LCD_ShowString(BAR_X, y + BAR_OFF_Y + SCALE_OFF_Y, (char *)STR_PH_SCALE, UI_TEXT_DIM, BLACK);
}

/* ---- 水位卡片 ---- */
static void DrawWaterCard(uint8_t idx, uint8_t selected)
{
    uint16_t y = CardY(idx);
    uint8_t pct = g_Sensor.water_ok ? 100 : 0;
    uint16_t clr = g_Sensor.water_ok ? UI_STATUS_OK : UI_STATUS_ERR;

    LCD_FillRect(0, y, 240, CARD_H, BLACK);
    UI_DrawLeftBar(LEFT_BAR_X, y, CARD_H, selected, UI_ACCENT);

    LCD_ShowChineseString(LABEL_X, y + 2, (char *)STR_WATER, UI_TEXT_SECONDARY, UI_BG_DARK);
    LCD_ShowChineseString(VALUE_X, y + 2,
        g_Sensor.water_ok ? (char *)STR_NORMAL : (char *)STR_LOW, clr, UI_BG_DARK);

    UI_DrawHBar(BAR_X, y + BAR_OFF_Y, BAR_W, BAR_H, pct, clr);
}

/* ---- 灯光卡片 ---- */
static void DrawLightCard(uint8_t idx, uint8_t selected)
{
    uint16_t y = CardY(idx);
    char buf[24];
    uint16_t clr = g_Sensor.relay_light ? UI_STATUS_OK : UI_TEXT_DIM;

    LCD_FillRect(0, y, 240, CARD_H, BLACK);
    UI_DrawLeftBar(LEFT_BAR_X, y, CARD_H, selected, UI_ACCENT);

    /* 标题 + 状态 */
    LCD_ShowChineseString(LABEL_X, y + 2, (char *)STR_LIGHT, UI_TEXT_SECONDARY, UI_BG_DARK);

    /* 开/关 + 时间 */
    snprintf(buf, sizeof(buf), "%s %02d:%02d-%02d:%02d",
             g_Sensor.relay_light ? (char *)STR_ON : (char *)STR_OFF,
             g_Sensor.light_on_h, g_Sensor.light_on_m,
             g_Sensor.light_off_h, g_Sensor.light_off_m);
    LCD_ShowString(VALUE_X - 16, y + 2, buf, clr, UI_BG_DARK);

    /* 灯光剩余时间进度条 (简化版: 开灯期间绿色填充) */
    if (g_Sensor.relay_light)
    {
        UI_DrawHBar(BAR_X, y + BAR_OFF_Y, BAR_W, BAR_H, 70, UI_STATUS_OK);
        LCD_ShowString(BAR_X, y + BAR_OFF_Y + SCALE_OFF_Y, "\xE8\xBF\x90\xE8\xA1\x8C\xE4\xB8\xAD", UI_TEXT_DIM, UI_BG_DARK);
    }
    else
    {
        UI_DrawHBar(BAR_X, y + BAR_OFF_Y, BAR_W, BAR_H, 0, UI_TEXT_DIM);
        LCD_ShowString(BAR_X, y + BAR_OFF_Y + SCALE_OFF_Y, "\xE5\xB7\xB2\xE5\x85\xB3\xE9\x97\xAD", UI_TEXT_DIM, UI_BG_DARK);
    }
}

/* ---- 系统卡片 ---- */
static void DrawSystemCard(uint8_t idx, uint8_t selected)
{
    uint16_t y = CardY(idx);
    char buf[24];

    LCD_FillRect(0, y, 240, CARD_H, UI_BG_DARK);
    UI_DrawLeftBar(LEFT_BAR_X, y, CARD_H, selected, UI_ACCENT);

    /* 模式 */
    LCD_ShowChineseString(LABEL_X, y + 2, (char *)STR_SYSTEM, UI_TEXT_SECONDARY, UI_BG_DARK);
    LCD_ShowChineseString(VALUE_X, y + 2,
        g_Sensor.ctrl_mode ? (char *)STR_AUTO : (char *)STR_MANUAL,
        g_Sensor.ctrl_mode ? UI_STATUS_OK : UI_TEXT_SECONDARY, UI_BG_DARK);

    /* 继电器状态简报: 灯● 热○ 泵○ */
    snprintf(buf, sizeof(buf), "\xE7\x81\xAF%c \xE7\x83\xAD%c \xE6%B3%B5%c",
             g_Sensor.relay_light ? '\xB7' : '\xBA',  /* ●/○ UTF-8 */
             g_Sensor.relay_heater ? '\xB7' : '\xBA',
             g_Sensor.relay_pump ? '\xB7' : '\xBA');

    /* 报警状态 */
    if (g_Sensor.alarm_enable)
        LCD_ShowChineseString(VALUE_X + 60, y + 2, "\xE6\x8A\xA5\xE8\xAD\xA6ON", UI_STATUS_WARN, UI_BG_DARK);
    else
        LCD_ShowChineseString(VALUE_X + 60, y + 2, "\xE6\x8A\xA5\xE8\xAD\xA6OFF", UI_TEXT_DIM, UI_BG_DARK);
}

/* ================================================================
 * 分发: 绘制指定索引的卡片
 * ================================================================ */
static void DrawItem(uint8_t idx, uint8_t selected)
{
    switch (idx)
    {
    case ITEM_TEMP:   DrawTempCard(idx, selected);   break;
    case ITEM_PH:     DrawPHCard(idx, selected);     break;
    case ITEM_WATER:  DrawWaterCard(idx, selected);  break;
    case ITEM_LIGHT:  DrawLightCard(idx, selected);  break;
    case ITEM_SYSTEM: DrawSystemCard(idx, selected); break;
    default: break;
    }
}

/* ================================================================
 * 全量绘制主页
 * ================================================================ */
static void DrawFull(void)
{
    uint8_t i;

    LCD_Fill(UI_BG_DARK);

    /* 状态栏 */
    UI_DrawStatusBar((char *)STR_TITLE, g_TimeStr);

    /* 5 个数据卡片 */
    for (i = 0; i < ITEM_NUM; i++)
        DrawItem(i, (i == g_Cursor));

    /* 底部分隔线 */
    LCD_DrawFastHLine(0, 252, 240, GRAY);

    /* 操作提示 */
    LCD_ShowChineseString(8, 256, (char *)STR_HINTS, UI_TEXT_DIM, UI_BG_DARK);

    /* 版本信息 */
    LCD_ShowString(8, 276, (char *)STR_VERSION, UI_TEXT_DIM, UI_BG_DARK);

    g_LastSensor = g_Sensor;
    g_LastSensor.temperature = -999;  /* 强制首次刷新所有字段 */
    g_InitDone = 1;
}

/* ================================================================
 * 增量刷新 (仅重绘变化的数据)
 * ================================================================ */
static void DrawData(void)
{
    /* 更新时间 */
    LCD_FillRect(188, 3, 48, 16, UI_BLUE_BAR);
    LCD_ShowString(188, 3, g_TimeStr, WHITE, UI_BLUE_BAR);

    /* 温度变化 → 重绘温度卡片 */
    if (g_Sensor.temperature != g_LastSensor.temperature ||
        g_InitDone == 0)
    {
        DrawItem(ITEM_TEMP, (g_Cursor == ITEM_TEMP));
    }

    /* pH 变化 → 重绘pH卡片 */
    if (g_Sensor.ph_adc != g_LastSensor.ph_adc || g_InitDone == 0)
    {
        DrawItem(ITEM_PH, (g_Cursor == ITEM_PH));
    }

    /* 水位变化 → 重绘水位卡片 */
    if (g_Sensor.water_ok != g_LastSensor.water_ok || g_InitDone == 0)
    {
        DrawItem(ITEM_WATER, (g_Cursor == ITEM_WATER));
    }

    /* 继电器变化 → 重绘灯光+系统卡片 */
    if (g_Sensor.relay_light != g_LastSensor.relay_light ||
        g_Sensor.relay_heater != g_LastSensor.relay_heater ||
        g_Sensor.relay_pump != g_LastSensor.relay_pump ||
        g_InitDone == 0)
    {
        DrawItem(ITEM_LIGHT, (g_Cursor == ITEM_LIGHT));
        DrawItem(ITEM_SYSTEM, (g_Cursor == ITEM_SYSTEM));
    }

    /* 控制模式变化 → 重绘系统卡片 */
    if (g_Sensor.ctrl_mode != g_LastSensor.ctrl_mode || g_InitDone == 0)
    {
        DrawItem(ITEM_SYSTEM, (g_Cursor == ITEM_SYSTEM));
    }

    g_LastSensor = g_Sensor;
}

/* ================================================================
 * 光标切换时仅刷新前后两张卡片的选中态
 * ================================================================ */
static void RefreshCursor(uint8_t old_idx, uint8_t new_idx)
{
    if (old_idx != new_idx)
    {
        /* 擦除旧选中竖线 */
        UI_DrawLeftBar(LEFT_BAR_X, CardY(old_idx), CARD_H, 0, 0);
        /* 绘制新选中竖线 */
        UI_DrawLeftBar(LEFT_BAR_X, CardY(new_idx), CARD_H, 1, UI_ACCENT);
    }
}

/* ================================================================
 * 页面操作接口 (PageOps_t)
 * ================================================================ */

void HomePage_Init(void)
{
    g_Cursor = 0;
    g_InitDone = 0;
}

void HomePage_Draw(void)
{
    DrawFull();
    DrawData();
}

void HomePage_DrawData(void)
{
    DrawData();
}

void HomePage_OnKey(KeyMsg_t *pMsg)
{
    uint8_t old_cursor;

    if (pMsg->event != KEY_EVENT_SHORT) return;

    old_cursor = g_Cursor;

    switch (pMsg->id)
    {
    case KEY_ID_UP:
        g_Cursor = (g_Cursor + ITEM_NUM - 1) % ITEM_NUM;  /* 向上循环 */
        RefreshCursor(old_cursor, g_Cursor);
        break;

    case KEY_ID_DOWN:
        g_Cursor = (g_Cursor + 1) % ITEM_NUM;              /* 向下循环 */
        RefreshCursor(old_cursor, g_Cursor);
        break;

    case KEY_ID_SET:
        /* 进入对应管理页 */
        switch (g_Cursor)
        {
        case ITEM_TEMP:   PAGE_Switch(PAGE_ID_TEMP);   break;
        case ITEM_PH:     PAGE_Switch(PAGE_ID_PH);     break;
        case ITEM_WATER:  PAGE_Switch(PAGE_ID_WATER);  break;
        case ITEM_LIGHT:  PAGE_Switch(PAGE_ID_LIGHT);  break;
        case ITEM_SYSTEM: PAGE_Switch(PAGE_ID_SYSTEM); break;
        default: break;
        }
        break;

    case KEY_ID_BACK:
        /* 主页不处理BACK，可扩展为锁屏等 */
        break;

    default: break;
    }
}
