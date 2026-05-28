#include "buzzer.h"

void BUZZER_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    BUZZER_OFF();

    /* 手动初始化 PD0，CubeMX 中未配置此引脚 */
    __HAL_RCC_GPIOD_CLK_ENABLE();

    GPIO_InitStruct.Pin   = BUZZER_Pin;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(BUZZER_GPIO_Port, &GPIO_InitStruct);

    BUZZER_OFF();
}

/**
 * @brief  蜂鸣器鸣叫指定毫秒（阻塞式，适合短提示音）
 * @param  ms : 鸣叫时长 ms
 * @retval None
 */
void BUZZER_Beep(uint16_t ms)
{
    BUZZER_ON();
    HAL_Delay(ms);
    BUZZER_OFF();
}
