#include "sensor_data.h"
#include "ds18b20.h"
#include "ds3231.h"
#include "adc.h"
#include "gpio.h"
#include "buzzer.h"
#include "config_store.h"

SensorData_t g_Sensor;

/* ================================================================
 * 传感器初始化
 * ================================================================ */
void SENSOR_Init(void)
{
    DS18B20_Init();

    g_Sensor.temperature  = 0;
    g_Sensor.ph_adc       = 0;
    g_Sensor.ph_value     = 7.0f;
    g_Sensor.water_ok     = 1;
    g_Sensor.relay_light  = 0;
    g_Sensor.relay_heater = 0;
    g_Sensor.relay_pump   = 0;

    /* 控制参数默认值 */
    g_Sensor.ctrl_mode    = 1;     /* 默认自动模式 */
    g_Sensor.temp_target  = 255;   /* 25.5°C */
    g_Sensor.temp_hyst    = 5;     /* ±0.5°C 回差 */
    g_Sensor.light_on_h   = 8;     /* 8:00 开灯 */
    g_Sensor.light_on_m   = 0;
    g_Sensor.light_off_h  = 20;    /* 20:00 关灯 */
    g_Sensor.light_off_m  = 0;

    /* 报警默认值 */
    g_Sensor.alarm_enable = 1;
    g_Sensor.temp_high    = 300;  /* 30.0°C */
    g_Sensor.temp_low     = 180;  /* 18.0°C */

    /* pH 校准 */
    g_Sensor.ph_offset    = 0.0f;
    g_Sensor.ph_scale     = 1.0f;

    /* 补水 */
    g_Sensor.refill_seconds = 10;

    /* 继电器初始全关 */
    Relay_Light(0);
    Relay_Heater(0);
    Relay_Pump(0);
}

/* ================================================================
 * 自动控制逻辑
 * ================================================================ */
static void AutoControl(void)
{
    int16_t t = g_Sensor.temperature;

    /* --- 加热棒：低于 (目标-回差) 开启，高于目标 关闭 --- */
    if (t < (g_Sensor.temp_target - g_Sensor.temp_hyst))
    {
        Relay_Heater(1);
    }
    else if (t >= g_Sensor.temp_target)
    {
        Relay_Heater(0);
    }

    /* --- 补水：水位低时开泵，恢复正常关泵 --- */
    if (!g_Sensor.water_ok)
    {
        Relay_Pump(1);
    }
    else
    {
        Relay_Pump(0);
    }

    /* --- 灯光：根据 RTC 时间自动开关 --- */
    {
        RTC_Time_t now;
        if (DS3231_ReadTime(&now))
        {
            uint16_t now_min = now.hour * 60 + now.min;
            uint16_t on_min  = g_Sensor.light_on_h  * 60 + g_Sensor.light_on_m;
            uint16_t off_min = g_Sensor.light_off_h * 60 + g_Sensor.light_off_m;

            if (now_min >= on_min && now_min < off_min)
                Relay_Light(1);
            else
                Relay_Light(0);
        }
    }
}

/* ================================================================
 * 报警检测
 * ================================================================ */
static void CheckAlarm(void)
{
    if (!g_Sensor.alarm_enable) return;

    uint8_t alarm = 0;

    /* 温度超限 */
    if (g_Sensor.temperature != DS18B20_NODATA)
    {
        if (g_Sensor.temperature >= g_Sensor.temp_high) alarm = 1;
        if (g_Sensor.temperature <= g_Sensor.temp_low)  alarm = 1;
    }

    /* 水位过低 */
    if (!g_Sensor.water_ok) alarm = 1;

    /* 蜂鸣器报警（每 2s 响一声） */
    if (alarm)
        BUZZER_Beep(80);
}

/* ================================================================
 * 传感器数据更新（主循环中每 2 秒调用一次）
 * ================================================================ */
void SENSOR_Update(void)
{
    /* --- DS18B20 温度 --- */
    if (DS18B20_StartConvert())
    {
        HAL_Delay(100);
        g_Sensor.temperature = DS18B20_ReadTemp();
    }

    /* --- ADC pH 采样（取 8 次平均）--- */
    {
        uint32_t sum = 0;
        for (uint8_t i = 0; i < 8; i++)
        {
            HAL_ADC_Start(&hadc1);
            if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK)
            {
                sum += HAL_ADC_GetValue(&hadc1);
            }
            HAL_ADC_Stop(&hadc1);
        }
        g_Sensor.ph_adc = (uint16_t)(sum / 8);

        float voltage = (g_Sensor.ph_adc * 3.3f) / 4095.0f;
        g_Sensor.ph_value = (voltage * 4.24f) * g_Sensor.ph_scale + g_Sensor.ph_offset;
    }

    /* --- 水位检测（浮球开关）--- */
    g_Sensor.water_ok = (HAL_GPIO_ReadPin(WATER_LEVEL_GPIO_Port, WATER_LEVEL_Pin)
                         == GPIO_PIN_RESET) ? 1 : 0;

    /* --- 自动控制 --- */
    if (g_Sensor.ctrl_mode)
    {
        AutoControl();
    }

    /* --- 报警检测 --- */
    CheckAlarm();
}

/* ================================================================
 * 继电器控制
 * ================================================================ */
void Relay_Light(uint8_t on)
{
    g_Sensor.relay_light = on;
    HAL_GPIO_WritePin(RELAY_LIGHT_GPIO_Port, RELAY_LIGHT_Pin,
                      on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void Relay_Heater(uint8_t on)
{
    g_Sensor.relay_heater = on;
    HAL_GPIO_WritePin(RELAY_HEATER_GPIO_Port, RELAY_HEATER_Pin,
                      on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void Relay_Pump(uint8_t on)
{
    g_Sensor.relay_pump = on;
    HAL_GPIO_WritePin(RELAY_PUMP_GPIO_Port, RELAY_PUMP_Pin,
                      on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void SetCtrlMode(uint8_t auto_mode)
{
    g_Sensor.ctrl_mode = auto_mode;
    if (!auto_mode)
    {
        /* 切手动时关闭所有继电器 */
        Relay_Light(0);
        Relay_Heater(0);
        Relay_Pump(0);
    }
}

uint8_t GetCtrlMode(void)
{
    return g_Sensor.ctrl_mode;
}

/* ================================================================
 * MQTT 命令执行 (从小程序/云端下发的 JSON 命令)
 * ================================================================ */
#include <string.h>
#include <stdlib.h>

/**
 * 简易 JSON 解析: 从 JSON 字符串中提取 "cmd" 字段的值
 * 输入: {"cmd":"light_on"}
 * 输出: light_on
 */
static uint8_t JSON_GetCmd(const char *json, char *cmd_out, uint8_t max_len)
{
    const char *key = "\"cmd\":\"";
    const char *start = strstr(json, key);
    if (!start) return 0;

    start += strlen(key);
    const char *end = strchr(start, '\"');
    if (!end) return 0;

    uint8_t len = (end - start) < max_len ? (end - start) : max_len;
    memcpy(cmd_out, start, len);
    cmd_out[len] = '\0';
    return 1;
}

/**
 * 从 JSON 中提取整数值 "val"
 */
static int16_t JSON_GetVal(const char *json)
{
    const char *key = "\"val\":";
    const char *start = strstr(json, key);
    if (!start) return 0;
    start += strlen(key);
    return (int16_t)(atof(start) * 10);  /* 温度值 x10 */
}

/**
 * 从 JSON 中提取字符串值 (如 "val":"08:00")
 * 返回: 1=成功, 0=未找到
 */
static uint8_t JSON_GetValStr(const char *json, char *out, uint8_t max_len)
{
    const char *key = "\"val\":\"";
    const char *start = strstr(json, key);
    if (!start) return 0;
    start += strlen(key);
    const char *end = strchr(start, '\"');
    if (!end) return 0;
    uint8_t len = ((uint8_t)(end - start)) < max_len ? (uint8_t)(end - start) : max_len;
    memcpy(out, start, len);
    out[len] = '\0';
    return 1;
}

/**
 * 执行 MQTT 命令
 * 返回 1 表示已处理
 */
uint8_t CMD_Execute(const char *json)
{
    char cmd[32];
    if (!JSON_GetCmd(json, cmd, sizeof(cmd)))
        return 0;

    /* ---- 开关控制 ---- */
    if (strcmp(cmd, "light_on") == 0) {
        Relay_Light(1);
        return 1;
    }
    if (strcmp(cmd, "light_off") == 0) {
        Relay_Light(0);
        return 1;
    }
    if (strcmp(cmd, "heater_on") == 0) {
        Relay_Heater(1);
        return 1;
    }
    if (strcmp(cmd, "heater_off") == 0) {
        Relay_Heater(0);
        return 1;
    }
    if (strcmp(cmd, "pump_on") == 0) {
        Relay_Pump(1);
        return 1;
    }
    if (strcmp(cmd, "pump_off") == 0) {
        Relay_Pump(0);
        return 1;
    }

    /* ---- 参数设置 ---- */
    if (strcmp(cmd, "set_temp") == 0) {
        int16_t val = JSON_GetVal(json);
        if (val >= 50 && val <= 400) {  /* 5.0 ~ 40.0°C */
            g_Sensor.temp_target = val;
        }
        return 1;
    }
    if (strcmp(cmd, "set_alarm") == 0) {
        int16_t val = JSON_GetVal(json);
        g_Sensor.alarm_enable = val ? 1 : 0;
        return 1;
    }

    /* ---- 模式切换 ---- */
    if (strcmp(cmd, "mode_auto") == 0) {
        SetCtrlMode(1);
        return 1;
    }
    if (strcmp(cmd, "mode_manual") == 0) {
        SetCtrlMode(0);
        return 1;
    }

    /* ---- 查询 ---- */
    if (strcmp(cmd, "ping") == 0) {
        /* 心跳，下次数据上报时自动包含状态 */
        return 1;
    }

    /* ---- 灯光定时设置 ---- */
    if (strcmp(cmd, "set_light_on") == 0) {
        char ts[8];
        if (JSON_GetValStr(json, ts, sizeof(ts)) && strlen(ts) >= 4) {
            g_Sensor.light_on_h = (ts[0] - '0') * 10 + (ts[1] - '0');
            g_Sensor.light_on_m = (ts[3] - '0') * 10 + (ts[4] - '0');
            CFG_SaveSettings();
        }
        return 1;
    }
    if (strcmp(cmd, "set_light_off") == 0) {
        char ts[8];
        if (JSON_GetValStr(json, ts, sizeof(ts)) && strlen(ts) >= 4) {
            g_Sensor.light_off_h = (ts[0] - '0') * 10 + (ts[1] - '0');
            g_Sensor.light_off_m = (ts[3] - '0') * 10 + (ts[4] - '0');
            CFG_SaveSettings();
        }
        return 1;
    }

    /* ---- 补水控制 ---- */
    if (strcmp(cmd, "pump_toggle") == 0) {
        Relay_Pump(!g_Sensor.relay_pump);
        return 1;
    }

    return 0;  /* 未知命令 */
}
