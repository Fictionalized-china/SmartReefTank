/**
 * @file    fault_handler.c
 * @brief   Cortex-M3 异常诊断 + IWDG 恢复逻辑
 *
 * 当 HardFault/MemManage/BusFault/UsageFault 触发时:
 *   1. 蜂鸣器长鸣报警
 *   2. 在 LCD 上显示故障代码 + 堆栈信息
 *   3. 通过 USART2 输出完整寄存器转储
 *   4. 等待 3 秒后触发系统复位 (IWDG 超时)
 */

#include "main.h"
#include "st7789.h"
#include "lcd_font.h"
#include "lcd_ui.h"
#include "buzzer.h"
#include <stdio.h>
#include <string.h>

/* ================================================================
 * IWDG (独立看门狗)
 *   LSI ~40kHz, Prescaler=256 → 156.25Hz
 *   Reload=156 → 超时 ≈1s
 * ================================================================ */
void IWDG_Init(void)
{
    /* 使能 LSI */
    __HAL_RCC_LSI_ENABLE();
    while (!__HAL_RCC_GET_FLAG(RCC_FLAG_LSIRDY));

    /* IWDG 配置 */
    IWDG->KR  = 0x5555;                    /* 解锁 PR/RLR */
    IWDG->PR  = IWDG_PRESCALER_256;        /* 40kHz/256 = ~156Hz */
    IWDG->RLR = 156;                       /* 1s 超时 */
    IWDG->KR  = 0xCCCC;                    /* 启动 IWDG */
    IWDG->KR  = 0xAAAA;                    /* 首次喂狗 */
}

void IWDG_Refresh(void)
{
    IWDG->KR = 0xAAAA;
}

/* ================================================================
 * 异常诊断数据结构
 * ================================================================ */

/**
 * Cortex-M3 异常进入时硬件自动入栈的寄存器快照
 * (顺序: R0,R1,R2,R3,R12,LR,PC,xPSR)
 */
typedef struct __attribute__((packed))
{
    uint32_t r0;
    uint32_t r1;
    uint32_t r2;
    uint32_t r3;
    uint32_t r12;
    uint32_t lr;
    uint32_t pc;
    uint32_t xpsr;
} StackedRegs_t;

/* 全局快照 (volatile, 防止编译优化) */
static volatile StackedRegs_t g_FaultRegs;
static volatile const char    *g_FaultName = "?";
static volatile uint32_t       g_FaultCFSR = 0;
static volatile uint32_t       g_FaultHFSR = 0;

/* ================================================================
 * 通用异常捕获: 读取堆栈 + 硬件故障寄存器
 * ================================================================ */
static void FaultCapture(uint32_t *hardfault_args, const char *name)
{
    g_FaultName = name;
    g_FaultCFSR = (*((volatile uint32_t *)0xE000ED28));  /* CFSR */
    g_FaultHFSR = (*((volatile uint32_t *)0xE000ED2C));  /* HFSR */

    if (hardfault_args)
    {
        g_FaultRegs.r0   = hardfault_args[0];
        g_FaultRegs.r1   = hardfault_args[1];
        g_FaultRegs.r2   = hardfault_args[2];
        g_FaultRegs.r3   = hardfault_args[3];
        g_FaultRegs.r12  = hardfault_args[4];
        g_FaultRegs.lr   = hardfault_args[5];
        g_FaultRegs.pc   = hardfault_args[6];
        g_FaultRegs.xpsr = hardfault_args[7];
    }
}

/* ================================================================
 * 故障报警 + LCD 显示 + UART 转储
 * ================================================================ */
void Fault_Diagnose(void)
{
    char buf[64];

    /* 禁用全局中断, 但保留 USART 用于输出 */
    __disable_irq();

    /* ---- 1. 蜂鸣器长鸣 (3秒) ---- */
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_0, GPIO_PIN_SET); /* PD0 蜂鸣器 */
    HAL_Delay(200);                                     /* 短促一声后持续 */
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_0, GPIO_PIN_RESET);

    /* ---- 2. LCD 显示故障信息 ---- */
    LCD_Fill(BLACK);
    LCD_ShowString(4, 4,  "=== SYSTEM FAULT ===", 0xF800, 0x0000);

    snprintf(buf, sizeof(buf), "%s", (const char *)g_FaultName);
    LCD_ShowString(4, 22, buf, 0xFFFF, 0x0000);

    snprintf(buf, sizeof(buf), "PC:0x%08lX", (unsigned long)g_FaultRegs.pc);
    LCD_ShowString(4, 42, buf, 0xFFE0, 0x0000);

    snprintf(buf, sizeof(buf), "LR:0x%08lX", (unsigned long)g_FaultRegs.lr);
    LCD_ShowString(4, 58, buf, 0x8410, 0x0000);

    snprintf(buf, sizeof(buf), "CFSR:0x%08lX", (unsigned long)g_FaultCFSR);
    LCD_ShowString(4, 76, buf, 0x8410, 0x0000);

    LCD_ShowString(4, 100, "Resetting in 3s...", 0xFFE0, 0x0000);

    /* ---- 3. USART2 完整寄存器转储 (ESP8266 TX 引脚) ---- */
    {
        const char *msg;
        char hex[16];

        msg = "\r\n========== SYSTEM FAULT ==========\r\n";
        HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), 100);

        snprintf(hex, sizeof(hex), "Type: %s\r\n", (const char *)g_FaultName);
        HAL_UART_Transmit(&huart2, (uint8_t *)hex, strlen(hex), 100);

        snprintf(hex, sizeof(hex), "CFSR: 0x%08lX  HFSR: 0x%08lX\r\n",
                 (unsigned long)g_FaultCFSR, (unsigned long)g_FaultHFSR);
        HAL_UART_Transmit(&huart2, (uint8_t *)hex, strlen(hex), 100);

        snprintf(hex, sizeof(hex), "R0:0x%08lX R1:0x%08lX R2:0x%08lX R3:0x%08lX\r\n",
                 (unsigned long)g_FaultRegs.r0, (unsigned long)g_FaultRegs.r1,
                 (unsigned long)g_FaultRegs.r2, (unsigned long)g_FaultRegs.r3);
        HAL_UART_Transmit(&huart2, (uint8_t *)hex, strlen(hex), 100);

        snprintf(hex, sizeof(hex), "R12:0x%08lX LR:0x%08lX PC:0x%08lX\r\n",
                 (unsigned long)g_FaultRegs.r12,
                 (unsigned long)g_FaultRegs.lr,
                 (unsigned long)g_FaultRegs.pc);
        HAL_UART_Transmit(&huart2, (uint8_t *)hex, strlen(hex), 100);

        snprintf(hex, sizeof(hex), "xPSR:0x%08lX\r\n",
                 (unsigned long)g_FaultRegs.xpsr);
        HAL_UART_Transmit(&huart2, (uint8_t *)hex, strlen(hex), 100);

        msg = "Resetting via IWDG timeout...\r\n==================================\r\n";
        HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), 100);
    }

    /* ---- 4. 等待 3 秒让用户看到, 然后 IWDG 超时复位 ---- */
    HAL_Delay(3000);
    while (1);  /* IWDG 将在 ~1s 内触发复位 */
}

/* ================================================================
 * 具体异常处理入口 (在 stm32f1xx_it.c 中调用)
 * ================================================================ */

void HardFault_Capture(uint32_t *sp)
{
    FaultCapture(sp, "HardFault");
}

void MemManage_Capture(uint32_t *sp)
{
    FaultCapture(sp, "MemManage");
}

void BusFault_Capture(uint32_t *sp)
{
    FaultCapture(sp, "BusFault");
}

void UsageFault_Capture(uint32_t *sp)
{
    FaultCapture(sp, "UsageFault");
}
