#ifndef __MENU_H
#define __MENU_H

#include "main.h"

/**
 * @brief  通用菜单项结构
 *         用于设置页面中的列表导航
 */
typedef struct
{
    const char *name;       /* 菜单项显示名称 */
    uint8_t     id;         /* 菜单项唯一 ID */
} MenuItem_t;

/**
 * @brief  菜单管理器
 *         渲染菜单列表 + 光标导航
 */
typedef struct
{
    const MenuItem_t *items;    /* 菜单项数组指针 */
    uint8_t           count;    /* 菜单项总数 */
    int8_t            cursor;   /* 当前光标位置（-1 = 不在菜单中） */
    uint16_t          pos_x;    /* 菜单绘制区域 X */
    uint16_t          pos_y;    /* 菜单绘制区域 Y */
    uint16_t          item_h;   /* 每个菜单项高度 */
    uint16_t          max_visible;  /* 最多同时显示几项 */
    uint8_t           scroll;   /* 滚动偏移 */
} Menu_t;

void MENU_Init(Menu_t *menu,
               const MenuItem_t *items,
               uint8_t count,
               uint16_t x,
               uint16_t y,
               uint16_t item_h,
               uint16_t max_visible);

void MENU_Draw(Menu_t *menu);

void MENU_CursorUp(Menu_t *menu);
void MENU_CursorDown(Menu_t *menu);

/**
 * @brief  增量移动光标并仅刷新变化的行（比全量重绘快得多）
 * @param  menu       : 菜单对象
 * @param  old_cursor : 移动前的光标位置
 */
void MENU_CursorMoveUp(Menu_t *menu);
void MENU_CursorMoveDown(Menu_t *menu);

int8_t MENU_GetSelected(Menu_t *menu);

#endif
