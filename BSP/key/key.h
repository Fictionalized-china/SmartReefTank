#ifndef __KEY_H
#define __KEY_H

#include "main.h"

/* 按键 ID */
typedef enum
{
    KEY_ID_SET  = 0,
    KEY_ID_UP   = 1,
    KEY_ID_DOWN = 2,
    KEY_ID_BACK = 3,
    KEY_ID_NUM
} KeyID_t;

/* 按键事件 */
typedef enum
{
    KEY_EVENT_NONE      = 0,
    KEY_EVENT_SHORT     = 1,    /* 短按 */
    KEY_EVENT_LONG      = 2,    /* 长按（持续 1s） */
    KEY_EVENT_REPEAT    = 3     /* 长按连发（每 200ms） */
} KeyEvent_t;

/* 单键事件信息 */
typedef struct
{
    KeyID_t    id;
    KeyEvent_t event;
} KeyMsg_t;

/**
 * @brief  按键驱动初始化
 * @retval None
 */
void KEY_Init(void);

/**
 * @brief  按键扫描（每 10ms 调用一次）
 * @retval None
 */
void KEY_Scan(void);

/**
 * @brief  读取按键事件（非阻塞，FIFO出队）
 * @retval 1: 有事件  0: 无事件
 */
uint8_t KEY_GetEvent(KeyMsg_t *pMsg);

#endif
