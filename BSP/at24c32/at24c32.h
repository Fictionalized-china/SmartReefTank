#ifndef __AT24C32_H
#define __AT24C32_H

#include "main.h"

#define AT24C32_ADDR    0x57    /* 7-bit I2C address */

void AT24C32_Init(void);
uint8_t AT24C32_Write(uint16_t addr, const uint8_t *data, uint16_t len);
uint8_t AT24C32_Read(uint16_t addr, uint8_t *data, uint16_t len);

#endif
