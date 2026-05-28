#include "key.h"

/* ---------- 配置 ---------- */
#define KEY_SCAN_PERIOD     10      /* 扫描周期 ms */
#define KEY_DEBOUNCE_CNT    3       /* 消抖确认次数 */
#define KEY_LONG_TICKS      (1000 / KEY_SCAN_PERIOD)  /* 长按判定 1s */
#define KEY_REPEAT_TICKS    (200  / KEY_SCAN_PERIOD)  /* 连发间隔 200ms */
#define KEY_FIFO_SIZE       8       /* 事件队列深度 */

/* ---------- 按键引脚表 ---------- */
typedef struct
{
    GPIO_TypeDef *port;
    uint16_t      pin;
} KeyPin_t;

static const KeyPin_t g_KeyPins[KEY_ID_NUM] =
{
    { KEY_SET_GPIO_Port,  KEY_SET_Pin  },
    { KEY_UP_GPIO_Port,   KEY_UP_Pin   },
    { KEY_DOWN_GPIO_Port, KEY_DOWN_Pin },
    { KEY_BACK_GPIO_Port, KEY_BACK_Pin }
};

/* ---------- 按键状态 ---------- */
typedef struct
{
    uint8_t  raw;           /* 当前原始电平（0=按下） */
    uint8_t  stable;        /* 消抖后的稳定状态 */
    uint8_t  last_stable;   /* 上一次稳定状态 */
    uint16_t press_ticks;   /* 按下持续 tick 数 */
    uint8_t  long_flag;     /* 长按已触发标志 */
    uint8_t  repeat_cnt;    /* 连发计数器 */
} KeyState_t;

static KeyState_t g_Keys[KEY_ID_NUM];

/* ---------- 事件队列 ---------- */
static KeyMsg_t g_KeyFIFO[KEY_FIFO_SIZE];
static uint8_t  g_FifoWr = 0;
static uint8_t  g_FifoRd = 0;

/* ================================================================
 * 内部辅助
 * ================================================================ */

static void KEY_PushEvent(KeyID_t id, KeyEvent_t evt)
{
    uint8_t next = (g_FifoWr + 1) % KEY_FIFO_SIZE;
    if (next == g_FifoRd) return;   /* 队列满，丢弃 */

    g_KeyFIFO[g_FifoWr].id    = id;
    g_KeyFIFO[g_FifoWr].event = evt;
    g_FifoWr = next;
}

/* ================================================================
 * 公开接口
 * ================================================================ */

void KEY_Init(void)
{
    for (uint8_t i = 0; i < KEY_ID_NUM; i++)
    {
        /* CubeMX 已配置为上拉输入，无需重复 Init */
        g_Keys[i].raw          = 1;
        g_Keys[i].stable       = 1;
        g_Keys[i].last_stable  = 1;
        g_Keys[i].press_ticks  = 0;
        g_Keys[i].long_flag    = 0;
        g_Keys[i].repeat_cnt   = 0;
    }

    g_FifoWr = 0;
    g_FifoRd = 0;
}

void KEY_Scan(void)
{
    static uint8_t debounce[KEY_ID_NUM] = {0};

    for (uint8_t i = 0; i < KEY_ID_NUM; i++)
    {
        /* 读取原始电平（上拉输入：按下 = 0） */
        g_Keys[i].raw =
            (HAL_GPIO_ReadPin(g_KeyPins[i].port, g_KeyPins[i].pin) == GPIO_PIN_RESET) ? 0 : 1;

        /* --- 消抖 --- */
        if (g_Keys[i].raw == g_Keys[i].stable)
        {
            debounce[i] = 0;
        }
        else
        {
            debounce[i]++;
            if (debounce[i] >= KEY_DEBOUNCE_CNT)
            {
                g_Keys[i].stable = g_Keys[i].raw;
                debounce[i] = 0;
            }
        }

        /* --- 边沿检测 --- */
        uint8_t pressed  = (g_Keys[i].last_stable == 1) && (g_Keys[i].stable == 0);
        uint8_t released = (g_Keys[i].last_stable == 0) && (g_Keys[i].stable == 1);

        if (pressed)
        {
            g_Keys[i].press_ticks = 0;
            g_Keys[i].long_flag   = 0;
            g_Keys[i].repeat_cnt  = 0;
        }
        else if (g_Keys[i].stable == 0)
        {
            /* 持续按下的处理 */
            g_Keys[i].press_ticks++;

            /* 长按触发 */
            if (!g_Keys[i].long_flag && g_Keys[i].press_ticks >= KEY_LONG_TICKS)
            {
                g_Keys[i].long_flag = 1;
                g_Keys[i].repeat_cnt = 0;
                KEY_PushEvent((KeyID_t)i, KEY_EVENT_LONG);
            }

            /* 长按连发 */
            if (g_Keys[i].long_flag)
            {
                g_Keys[i].repeat_cnt++;
                if (g_Keys[i].repeat_cnt >= KEY_REPEAT_TICKS)
                {
                    g_Keys[i].repeat_cnt = 0;
                    KEY_PushEvent((KeyID_t)i, KEY_EVENT_REPEAT);
                }
            }
        }
        else if (released)
        {
            /* 释放时：如果还没触发过长按，就是短按 */
            if (!g_Keys[i].long_flag)
            {
                KEY_PushEvent((KeyID_t)i, KEY_EVENT_SHORT);
            }
        }

        g_Keys[i].last_stable = g_Keys[i].stable;
    }
}

uint8_t KEY_GetEvent(KeyMsg_t *pMsg)
{
    if (g_FifoRd == g_FifoWr) return 0;    /* 队列空 */

    pMsg->id    = g_KeyFIFO[g_FifoRd].id;
    pMsg->event = g_KeyFIFO[g_FifoRd].event;
    g_FifoRd = (g_FifoRd + 1) % KEY_FIFO_SIZE;

    return 1;
}
