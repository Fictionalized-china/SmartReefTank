/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "i2c.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"
//#include "lcd_font.h"
#include "st7789.h"
#include "ui_main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "key.h"
#include "buzzer.h"
#include "page.h"
#include "home.h"
#include "sensor_data.h"
#include "ds3231.h"
#include "esp8266.h"
#include "config_store.h"
#include "fault_handler.h"
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

I2C_HandleTypeDef hi2c2;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* IWDG 看门狗: 1s 超时, 主循环中每轮喂狗 */
  IWDG_Init();

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_SPI1_Init();
  MX_TIM2_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */

/* SPI 提速: 1MHz → 4MHz */
hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_2;
HAL_SPI_Init(&hspi1);

/* GPIOG 时钟使能 (DS18B20 使用 PG11) */
__HAL_RCC_GPIOG_CLK_ENABLE();

/* I2C2 初始化 (PB10=SCL, PB11=SDA) — DS3231+AT24C32 用 */
__HAL_RCC_GPIOB_CLK_ENABLE();
__HAL_RCC_I2C2_CLK_ENABLE();
{
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_10 | GPIO_PIN_11;
    g.Mode = GPIO_MODE_AF_OD;
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &g);
}
hi2c2.Instance = I2C2;
hi2c2.Init.ClockSpeed = 100000;
hi2c2.Init.DutyCycle = I2C_DUTYCYCLE_2;
hi2c2.Init.OwnAddress1 = 0;
hi2c2.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
hi2c2.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
hi2c2.Init.OwnAddress2 = 0;
hi2c2.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
hi2c2.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
if (HAL_I2C_Init(&hi2c2) != HAL_OK) Error_Handler();

LCD_Init();
KEY_Init();
BUZZER_Init();
DS3231_Init();
SENSOR_Init();
CFG_Init();
ESP8266_Init();

/* 尝试加载保存的 WiFi 配置 (用户通过 UI 设置过的) */
{
    char saved_ssid[WIFI_SSID_MAX];
    char saved_pass[WIFI_PASS_MAX];
    if (CFG_LoadWiFi(saved_ssid, saved_pass) && saved_ssid[0])
    {
        ESP8266_Connect(saved_ssid, saved_pass);
    }
}

ESP8266_SetCmdCallback(CMD_Execute);  /* 注册 MQTT 命令回调 */
PAGE_Init();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* ---- 喂狗: 主循环每轮刷新, 1s 不喂即复位 ---- */
    IWDG_Refresh();

    /* ---- 按键扫描（每 10ms）---- */
    static uint32_t last_scan = 0;
    if (HAL_GetTick() - last_scan >= 10)
    {
        last_scan = HAL_GetTick();
        KEY_Scan();
    }

    /* ---- ESP8266 接收处理 (每轮循环都跑，非阻塞) ---- */
    ESP8266_Process();

    /* ---- 按键事件处理 ---- */
    KeyMsg_t msg;
    while (KEY_GetEvent(&msg))
    {
        PAGE_KeyHandler(&msg);
    }

    /* ---- 传感器数据更新（每 2 秒）---- */
    static uint32_t last_sensor = 0;
    if (HAL_GetTick() - last_sensor >= 2000)
    {
        last_sensor = HAL_GetTick();
        SENSOR_Update();

        /* 更新时间 */
        DS3231_GetTimeStr(NULL, 0);

        /* 记录温度历史 */
        CFG_AddHistory();

        /* 推送数据到云端 (ESP8266 MQTT) */
        if (ESP8266_IsConnected())
        {
            /* --- 传感器数据 + 控制状态 (data 主题) --- */
            char json[256];
            snprintf(json, sizeof(json),
                "{\"t\":%d.%d,\"ph\":%.1f,\"w\":%d,\"l\":%d,\"h\":%d,\"p\":%d,"
                "\"mode\":%d,\"tt\":%d.%d,"
                "\"th\":%d.%d,\"tl\":%d.%d,\"alarm\":%d,"
                "\"lon\":\"%02d:%02d\",\"loff\":\"%02d:%02d\","
                "\"refill\":%d}",
                g_Sensor.temperature / 10,
                (g_Sensor.temperature % 10 + 10) % 10,
                g_Sensor.ph_value,
                g_Sensor.water_ok,
                g_Sensor.relay_light,
                g_Sensor.relay_heater,
                g_Sensor.relay_pump,
                /* ---- 控制参数 ---- */
                g_Sensor.ctrl_mode,
                g_Sensor.temp_target / 10,
                (g_Sensor.temp_target % 10 + 10) % 10,
                g_Sensor.temp_high / 10,
                (g_Sensor.temp_high % 10 + 10) % 10,
                g_Sensor.temp_low / 10,
                (g_Sensor.temp_low % 10 + 10) % 10,
                g_Sensor.alarm_enable,
                g_Sensor.light_on_h, g_Sensor.light_on_m,
                g_Sensor.light_off_h, g_Sensor.light_off_m,
                g_Sensor.refill_seconds);
            ESP8266_SendData(json);

            /* 同时发布 status (含注册码)，方便小程序随时配对 */
            {
                char reg[8], dev[16];
                ESP8266_GetRegCode(reg);
                ESP8266_GetDeviceID(dev);
                char st[128];
                snprintf(st, sizeof(st),
                         "{\"reg_code\":\"%s\",\"device\":\"%s\",\"online\":1,\"model\":\"STM32F103ZE\"}",
                         reg, dev);
                ESP8266_SendStatus(st);
            }
        }

        /* 仅刷新变化的数据，不重绘整个屏幕（无闪烁） */
        if (PAGE_Current() == PAGE_ID_HOME)
        {
            HomePage_DrawData();
        }
    }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV2;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* HAL 库错误: 通过 IWDG 自动复位, 不再永久死锁 */
  __disable_irq();
  while (1)
  {
    /* IWDG 将在 ~1s 内触发系统复位 */
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
