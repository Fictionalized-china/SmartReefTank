#ifndef __SENSOR_H
#define __SENSOR_H

#include "key.h"

void SensorPage_Init(void);
void SensorPage_Draw(void);
void SensorPage_OnKey(KeyMsg_t *pMsg);

#endif
