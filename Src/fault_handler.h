#ifndef __FAULT_HANDLER_H
#define __FAULT_HANDLER_H

#include <stdint.h>

/* IWDG 看门狗 */
void IWDG_Init(void);
void IWDG_Refresh(void);

/* 异常诊断 (LCD + UART 输出寄存器) */
void Fault_Diagnose(void);

/* 各个异常捕获函数 (在 it.c 汇编跳转后调用) */
void HardFault_Capture(uint32_t *sp);
void MemManage_Capture(uint32_t *sp);
void BusFault_Capture(uint32_t *sp);
void UsageFault_Capture(uint32_t *sp);

#endif
