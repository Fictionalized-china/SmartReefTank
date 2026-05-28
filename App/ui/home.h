#ifndef __HOME_H
#define __HOME_H

#include "key.h"

void HomePage_Init(void);
void HomePage_Draw(void);
void HomePage_OnKey(KeyMsg_t *pMsg);

/* 传感器更新时调用：仅刷新变化的数据（不重绘静态布局） */
void HomePage_DrawData(void);

#endif
