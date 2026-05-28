#include "ds18b20.h"

/* ================================================================
 * DWT 微秒延时（不依赖时钟频率，自适应 SystemCoreClock）
 * ================================================================ */
static void DWT_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    DWT->CYCCNT = 0;
}

static void DWT_DelayUs(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000);
    while ((DWT->CYCCNT - start) < ticks);
}

/* ================================================================
 * OneWire 协议层
 * ================================================================ */

static uint8_t OW_Reset(void)
{
    uint8_t presence;

    DS18B20_OUT_LOW();
    DWT_DelayUs(500);

    DS18B20_IN_PULLUP();
    DWT_DelayUs(70);

    presence = (DS18B20_READ() == GPIO_PIN_RESET) ? 1 : 0;

    DWT_DelayUs(410);
    return presence;
}

static void OW_WriteBit(uint8_t bit)
{
    if (bit)
    {
        DS18B20_OUT_LOW();
        DWT_DelayUs(2);
        DS18B20_IN_PULLUP();
        DWT_DelayUs(62);
    }
    else
    {
        DS18B20_OUT_LOW();
        DWT_DelayUs(65);
        DS18B20_IN_PULLUP();
        DWT_DelayUs(2);
    }
}

static uint8_t OW_ReadBit(void)
{
    uint8_t bit;

    DS18B20_OUT_LOW();
    DWT_DelayUs(2);
    DS18B20_IN_PULLUP();
    DWT_DelayUs(8);

    bit = (DS18B20_READ() == GPIO_PIN_SET) ? 1 : 0;

    DWT_DelayUs(50);
    return bit;
}

static void OW_WriteByte(uint8_t data)
{
    for (uint8_t i = 0; i < 8; i++)
    {
        OW_WriteBit(data & 0x01);
        data >>= 1;
    }
}

static uint8_t OW_ReadByte(void)
{
    uint8_t data = 0;
    for (uint8_t i = 0; i < 8; i++)
    {
        data >>= 1;
        if (OW_ReadBit())
            data |= 0x80;
    }
    return data;
}

/* ================================================================
 * DS18B20 应用层
 * ================================================================ */

void DS18B20_Init(void)
{
    DWT_Init();

    /* 初始化引脚为输入上拉 */
    DS18B20_IN_PULLUP();
}

uint8_t DS18B20_StartConvert(void)
{
    if (!OW_Reset())
        return 0;

    OW_WriteByte(0xCC);   /* Skip ROM */
    OW_WriteByte(0x44);   /* Convert T */
    return 1;
}

int16_t DS18B20_ReadTemp(void)
{
    uint8_t lsb, msb;
    int16_t temp;

    if (!OW_Reset())
        return DS18B20_NODATA;   /* 传感器未应答 */

    OW_WriteByte(0xCC);   /* Skip ROM */
    OW_WriteByte(0xBE);   /* Read Scratchpad */

    lsb = OW_ReadByte();
    msb = OW_ReadByte();

    /* 不需要校验和其他字节，直接 Reset 结束读取 */
    OW_Reset();

    temp = ((int16_t)msb << 8) | lsb;

    /* DS18B20 默认 12-bit 分辨率，精度 0.0625°C
     * 返回温度 x10：temp * 10 / 16
     */
    return (temp * 10) / 16;
}
