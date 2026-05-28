#ifndef __SENSOR_DATA_H
#define __SENSOR_DATA_H

#include "main.h"

/* ---- 传感器全局数据 ---- */
typedef struct
{
    int16_t  temperature;     /* 温度 x10，如 266 = 26.6°C */
    uint16_t ph_adc;          /* pH 传感器 ADC 原始值 (0-4095) */
    float    ph_value;        /* pH 计算值 */
    uint8_t  water_ok;        /* 1=水位正常 0=缺水 */
    uint8_t  relay_light;     /* 灯光继电器 */
    uint8_t  relay_heater;    /* 加热棒继电器 */
    uint8_t  relay_pump;      /* 水泵继电器 */

    /* ---- 控制参数 ---- */
    uint8_t  ctrl_mode;       /* 0=手动  1=自动 */
    int16_t  temp_target;     /* 目标温度 x10，默认 255 (25.5°C) */
    int16_t  temp_hyst;       /* 回差 x10，默认 5 (0.5°C) */

    /* ---- 灯光定时 ---- */
    uint8_t  light_on_h;      /* 开灯 小时 (0-23) */
    uint8_t  light_on_m;      /* 开灯 分钟 (0-59) */
    uint8_t  light_off_h;     /* 关灯 小时 (0-23) */
    uint8_t  light_off_m;     /* 关灯 分钟 (0-59) */

    /* ---- 报警参数 ---- */
    uint8_t  alarm_enable;    /* 1=启用报警 */
    int16_t  temp_high;       /* 高温报警 x10，默认 300 (30.0°C) */
    int16_t  temp_low;        /* 低温报警 x10，默认 180 (18.0°C) */

    /* ---- pH 校准 ---- */
    float    ph_offset;       /* pH 偏移量 */
    float    ph_scale;        /* pH 比例系数，默认 1.0 */

    /* ---- 补水 ---- */
    uint8_t  refill_seconds;  /* 补水最长运行秒数，默认 10 */
} SensorData_t;

extern SensorData_t g_Sensor;

void SENSOR_Init(void);
void SENSOR_Update(void);

/* 手动继电器控制 */
void Relay_Light(uint8_t on);
void Relay_Heater(uint8_t on);
void Relay_Pump(uint8_t on);

/* 控制模式切换 */
void SetCtrlMode(uint8_t auto_mode);
uint8_t GetCtrlMode(void);

/* MQTT 命令执行 (解析 JSON 并操作继电器/参数) */
uint8_t CMD_Execute(const char *json);

#endif
