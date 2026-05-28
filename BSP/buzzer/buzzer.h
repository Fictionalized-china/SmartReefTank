#ifndef __BUZZER_H
#define __BUZZER_H

#include "main.h"

/* 蜂鸣器引脚宏（当前未在 CubeMX 中配置，需在 main.c 中手动初始化） */
#ifndef BUZZER_Pin
#define BUZZER_Pin       GPIO_PIN_0
#define BUZZER_GPIO_Port GPIOD
#endif

#define BUZZER_ON()   HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET)
#define BUZZER_OFF()  HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET)
#define BUZZER_TOG()  HAL_GPIO_TogglePin(BUZZER_GPIO_Port, BUZZER_Pin)

void BUZZER_Init(void);
void BUZZER_Beep(uint16_t ms);

#endif
