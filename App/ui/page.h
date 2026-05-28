#ifndef __PAGE_H
#define __PAGE_H

#include "main.h"
#include "key.h"

/* ================================================================
 * 页面 ID (v2.0 — 小米风格层级导航)
 * ================================================================ */
typedef enum
{
    /* ---- L1: 主页 ---- */
    PAGE_ID_HOME    = 0,

    /* ---- L2: 设备管理页 (从主页SET进入) ---- */
    PAGE_ID_TEMP   = 1,    /* 温度管理 */
    PAGE_ID_PH     = 2,    /* pH 管理 */
    PAGE_ID_WATER  = 3,    /* 水位管理 */
    PAGE_ID_LIGHT  = 4,    /* 灯光管理 */
    PAGE_ID_SYSTEM = 5,    /* 系统管理 */

    /* ---- 保留兼容 (后续清理) ---- */
    PAGE_ID_SENSOR  = 6,
    PAGE_ID_SETTING = 7,
    PAGE_ID_ABOUT   = 8,

    PAGE_ID_NUM              /* 哨兵值 = 9 */
} PageID_t;

/* 页面操作集 */
typedef struct
{
    void (*Init)(void);                     /* 进入页面时初始化 */
    void (*Draw)(void);                     /* 绘制/刷新页面 */
    void (*OnKey)(KeyMsg_t *pMsg);          /* 按键事件处理 */
} PageOps_t;

/* 全局页面注册表（在 page.c 中实现） */
extern const PageOps_t g_PageTable[PAGE_ID_NUM];

/* 页面管理器 */
void PAGE_Init(void);
void PAGE_Switch(PageID_t id);
void PAGE_Draw(void);
void PAGE_KeyHandler(KeyMsg_t *pMsg);
PageID_t PAGE_Current(void);

#endif
