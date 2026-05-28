#include "at24c32.h"
#include "i2c.h"

extern I2C_HandleTypeDef hi2c2;  /* I2C2: PB10=SCL, PB11=SDA */

void AT24C32_Init(void)
{
    /* I2C already initialized, nothing needed */
}

uint8_t AT24C32_Write(uint16_t addr, const uint8_t *data, uint16_t len)
{
    uint8_t buf[34];  /* 2 bytes addr + max 32 bytes page */
    uint16_t remaining = len;
    uint16_t offset = 0;

    while (remaining > 0)
    {
        uint8_t chunk = (remaining > 32) ? 32 : (uint8_t)remaining;

        buf[0] = (addr + offset) >> 8;
        buf[1] = (addr + offset) & 0xFF;
        for (uint8_t i = 0; i < chunk; i++)
            buf[2 + i] = data[offset + i];

        if (HAL_I2C_Master_Transmit(&hi2c2, AT24C32_ADDR << 1,
                                     buf, chunk + 2, 50) != HAL_OK)
            return 0;

        HAL_Delay(5);   /* EEPROM write cycle */
        offset += chunk;
        remaining -= chunk;
    }
    return 1;
}

uint8_t AT24C32_Read(uint16_t addr, uint8_t *data, uint16_t len)
{
    uint8_t reg[2];
    reg[0] = addr >> 8;
    reg[1] = addr & 0xFF;

    if (HAL_I2C_Master_Transmit(&hi2c2, AT24C32_ADDR << 1,
                                 reg, 2, 50) != HAL_OK)
        return 0;

    if (HAL_I2C_Master_Receive(&hi2c2, AT24C32_ADDR << 1,
                                data, len, 100) != HAL_OK)
        return 0;

    return 1;
}
