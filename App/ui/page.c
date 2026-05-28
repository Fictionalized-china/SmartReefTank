#include "page.h"
#include "ui_main.h"
#include "lcd_ui.h"
#include "st7789.h"
#include "lcd_font.h"
#include "key.h"
#include "buzzer.h"

/* ================================================================
 * 前向声明各页面入口 (v2.0 — 9 页面)
 * ================================================================ */

/* ---- L1: 主页 ---- */
extern void HomePage_Init(void);
extern void HomePage_Draw(void);
extern void HomePage_OnKey(KeyMsg_t *pMsg);

/* ---- L2: 设备管理页 (从主页SET进入) ---- */
extern void TempMgrPage_Init(void);
extern void TempMgrPage_Draw(void);
extern void TempMgrPage_OnKey(KeyMsg_t *pMsg);

extern void PHMgrPage_Init(void);
extern void PHMgrPage_Draw(void);
extern void PHMgrPage_OnKey(KeyMsg_t *pMsg);

extern void WaterMgrPage_Init(void);
extern void WaterMgrPage_Draw(void);
extern void WaterMgrPage_OnKey(KeyMsg_t *pMsg);

extern void LightMgrPage_Init(void);
extern void LightMgrPage_Draw(void);
extern void LightMgrPage_OnKey(KeyMsg_t *pMsg);

extern void SystemMgrPage_Init(void);
extern void SystemMgrPage_Draw(void);
extern void SystemMgrPage_OnKey(KeyMsg_t *pMsg);

/* ---- 保留兼容 (后续清理) ---- */
extern void SensorPage_Init(void);
extern void SensorPage_Draw(void);
extern void SensorPage_OnKey(KeyMsg_t *pMsg);

extern void SettingPage_Init(void);
extern void SettingPage_Draw(void);
extern void SettingPage_OnKey(KeyMsg_t *pMsg);

extern void AboutPage_Init(void);
extern void AboutPage_Draw(void);
extern void AboutPage_OnKey(KeyMsg_t *pMsg);

/* ================================================================
 * 页面注册表 (v2.0 — 9 项)
 * ================================================================ */
const PageOps_t g_PageTable[PAGE_ID_NUM] =
{
    /* ---- L1 主页 ---- */
    { HomePage_Init,     HomePage_Draw,     HomePage_OnKey     },   /* HOME(0)    */

    /* ---- L2 管理页 ---- */
    { TempMgrPage_Init,  TempMgrPage_Draw,  TempMgrPage_OnKey  },   /* TEMP(1)   */
    { PHMgrPage_Init,    PHMgrPage_Draw,    PHMgrPage_OnKey    },   /* PH(2)     */
    { WaterMgrPage_Init, WaterMgrPage_Draw, WaterMgrPage_OnKey },   /* WATER(3)  */
    { LightMgrPage_Init, LightMgrPage_Draw, LightMgrPage_OnKey },   /* LIGHT(4)  */
    { SystemMgrPage_Init,SystemMgrPage_Draw,SystemMgrPage_OnKey},   /* SYSTEM(5) */

    /* ---- 保留兼容 ---- */
    { SensorPage_Init,   SensorPage_Draw,   SensorPage_OnKey   },   /* SENSOR(6)  */
    { SettingPage_Init,  SettingPage_Draw,  SettingPage_OnKey  },   /* SETTING(7) */
    { AboutPage_Init,    AboutPage_Draw,    AboutPage_OnKey    }    /* ABOUT(8)   */
};

/* ================================================================
 * 页面管理器状态
 * ================================================================ */
static PageID_t g_CurrentPage = PAGE_ID_HOME;

/* ================================================================
 * 页面管理器实现
 * ================================================================ */

void PAGE_Init(void)
{
    g_CurrentPage = PAGE_ID_HOME;
    g_PageTable[g_CurrentPage].Init();
    g_PageTable[g_CurrentPage].Draw();
}

void PAGE_Switch(PageID_t id)
{
    if (id >= PAGE_ID_NUM) return;
    if (id == g_CurrentPage) return;

    BUZZER_Beep(30);    /* 切换页面提示音 */

    g_CurrentPage = id;
    g_PageTable[g_CurrentPage].Init();
    g_PageTable[g_CurrentPage].Draw();
}

void PAGE_Draw(void)
{
    g_PageTable[g_CurrentPage].Draw();
}

void PAGE_KeyHandler(KeyMsg_t *pMsg)
{
    g_PageTable[g_CurrentPage].OnKey(pMsg);
}

PageID_t PAGE_Current(void)
{
    return g_CurrentPage;
}
