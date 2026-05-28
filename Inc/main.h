/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define KEY_DOWN_Pin GPIO_PIN_2
#define KEY_DOWN_GPIO_Port GPIOE
#define KEY_BACK_Pin GPIO_PIN_3
#define KEY_BACK_GPIO_Port GPIOE
#define RELAY_LIGHT_Pin GPIO_PIN_0
#define RELAY_LIGHT_GPIO_Port GPIOC
#define RELAY_HEATER_Pin GPIO_PIN_1
#define RELAY_HEATER_GPIO_Port GPIOC
#define RELAY_PUMP_Pin GPIO_PIN_2
#define RELAY_PUMP_GPIO_Port GPIOC
#define LCD_CS_Pin GPIO_PIN_4
#define LCD_CS_GPIO_Port GPIOA
#define LCD_RST_Pin GPIO_PIN_0
#define LCD_RST_GPIO_Port GPIOB
#define LCD_DC_Pin GPIO_PIN_1
#define LCD_DC_GPIO_Port GPIOB
#define LCD_CSB10_Pin GPIO_PIN_10
#define LCD_CSB10_GPIO_Port GPIOB
#define WATER_LEVEL_Pin GPIO_PIN_8
#define WATER_LEVEL_GPIO_Port GPIOB
#define KEY_SET_Pin GPIO_PIN_0
#define KEY_SET_GPIO_Port GPIOE
#define KEY_UP_Pin GPIO_PIN_1
#define KEY_UP_GPIO_Port GPIOE

/* USER CODE BEGIN Private defines */
#define BUZZER_Pin       GPIO_PIN_0
#define BUZZER_GPIO_Port GPIOD
#define LED_Pin          GPIO_PIN_1
#define LED_GPIO_Port    GPIOD
/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
