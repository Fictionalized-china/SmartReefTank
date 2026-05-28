#include "menu.h"
#include "st7789.h"
#include "lcd_font.h"
#include "lcd_gfx.h"
#include "lcd_chinese.h"

void MENU_Init(Menu_t *menu,
               const MenuItem_t *items,
               uint8_t count,
               uint16_t x,
               uint16_t y,
               uint16_t item_h,
               uint16_t max_visible)
{
    menu->items       = items;
    menu->count       = count;
    menu->cursor      = 0;
    menu->pos_x       = x;
    menu->pos_y       = y;
    menu->item_h      = item_h;
    menu->max_visible = max_visible;
    menu->scroll      = 0;
}

void MENU_Draw(Menu_t *menu)
{
    uint8_t visible_start = menu->scroll;
    uint8_t visible_end   = visible_start + menu->max_visible;
    if (visible_end > menu->count) visible_end = menu->count;

    for (uint8_t i = visible_start; i < visible_end; i++)
    {
        uint8_t  row   = i - visible_start;
        uint16_t y     = menu->pos_y + row * menu->item_h;
        uint8_t  is_sel = (menu->cursor >= 0 && i == (uint8_t)menu->cursor);

        /* 选中行高亮 */
        if (is_sel)
        {
            LCD_FillRect(menu->pos_x, y, 220, menu->item_h, BLUE);
            LCD_ShowChineseString(menu->pos_x + 6, y + 4, (char *)menu->items[i].name, WHITE, BLUE);
        }
        else
        {
            LCD_FillRect(menu->pos_x, y, 220, menu->item_h, BLACK);
            LCD_ShowChineseString(menu->pos_x + 6, y + 4, (char *)menu->items[i].name, WHITE, BLACK);

            /* 分隔线 */
            if (i < (menu->count - 1))
            {
                LCD_DrawFastHLine(menu->pos_x, y + menu->item_h - 1, 220, GRAY);
            }
        }
    }

    /* 滚动条指示 */
    if (menu->count > menu->max_visible)
    {
        uint16_t bar_h = (menu->max_visible * menu->item_h * menu->max_visible) / menu->count;
        uint16_t bar_y = menu->pos_y + (menu->scroll * menu->item_h * menu->max_visible) / menu->count;
        uint16_t bar_x = menu->pos_x + 222;
        LCD_FillRect(bar_x, menu->pos_y, 4, menu->max_visible * menu->item_h, GRAY);
        LCD_FillRect(bar_x, bar_y, 4, bar_h, WHITE);
    }
}

void MENU_CursorUp(Menu_t *menu)
{
    if (menu->cursor < 0) return;
    if (menu->cursor > 0)
    {
        menu->cursor--;
        if (menu->cursor < (int8_t)menu->scroll)
        {
            menu->scroll = menu->cursor;
        }
    }
    else
    {
        /* 回绕 */
        menu->cursor = menu->count - 1;
        if (menu->count > menu->max_visible)
        {
            menu->scroll = menu->count - menu->max_visible;
        }
    }
}

void MENU_CursorDown(Menu_t *menu)
{
    if (menu->cursor < 0) return;
    if (menu->cursor < (int8_t)(menu->count - 1))
    {
        menu->cursor++;
        if (menu->cursor >= (int8_t)(menu->scroll + menu->max_visible))
        {
            menu->scroll = menu->cursor - menu->max_visible + 1;
        }
    }
    else
    {
        /* 回绕 */
        menu->cursor = 0;
        menu->scroll = 0;
    }
}

int8_t MENU_GetSelected(Menu_t *menu)
{
    return menu->cursor;
}

/* ================================================================
 * 增量光标移动：仅刷新变化行（比全量重绘快 5-10 倍）
 * ================================================================ */
static void MENU_DrawRow(Menu_t *menu, uint8_t idx, uint8_t selected)
{
    uint8_t row = idx - menu->scroll;
    uint16_t y = menu->pos_y + row * menu->item_h;

    if (selected)
    {
        LCD_FillRect(menu->pos_x, y, 220, menu->item_h, BLUE);
        LCD_ShowChineseString(menu->pos_x + 6, y + 4,
                       (char *)menu->items[idx].name, WHITE, BLUE);
    }
    else
    {
        LCD_FillRect(menu->pos_x, y, 220, menu->item_h, BLACK);
        LCD_ShowChineseString(menu->pos_x + 6, y + 4,
                       (char *)menu->items[idx].name, WHITE, BLACK);
        if (idx < (menu->count - 1))
            LCD_DrawFastHLine(menu->pos_x, y + menu->item_h - 1, 220, GRAY);
    }
}

void MENU_CursorMoveUp(Menu_t *menu)
{
    int8_t old = menu->cursor;
    uint8_t old_scroll = menu->scroll;
    MENU_CursorUp(menu);

    if (menu->scroll != old_scroll)
        MENU_Draw(menu);   /* 滚动了，必须全量重绘 */
    else
    {
        MENU_DrawRow(menu, old, 0);
        MENU_DrawRow(menu, menu->cursor, 1);
    }
}

void MENU_CursorMoveDown(Menu_t *menu)
{
    int8_t old = menu->cursor;
    uint8_t old_scroll = menu->scroll;
    MENU_CursorDown(menu);

    if (menu->scroll != old_scroll)
        MENU_Draw(menu);
    else
    {
        MENU_DrawRow(menu, old, 0);
        MENU_DrawRow(menu, menu->cursor, 1);
    }
}
