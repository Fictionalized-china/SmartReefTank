#ifndef __CONFIG_STORE_H
#define __CONFIG_STORE_H

#include "main.h"
#include "sensor_data.h"

/* ---- EEPROM memory map ---- */
#define CFG_MAGIC_ADDR      0x0000
#define CFG_MAGIC           0x4B46  /* "RF" = Reef */
#define CFG_SETTINGS_ADDR   0x0008
#define CFG_HISTORY_ADDR    0x0100
#define CFG_HISTORY_MAX     720     /* 24h * 30 days / 1h samples */
#define CFG_WIFI_ADDR       0x0400  /* WiFi 配置区 (远离历史区) */

#define WIFI_SSID_MAX       32
#define WIFI_PASS_MAX       32

/* ---- WiFi 配置结构 ---- */
typedef struct
{
    uint8_t  magic;                  /* 0xA5 = 已配置 */
    char     ssid[WIFI_SSID_MAX];
    char     pass[WIFI_PASS_MAX];
} WiFiConfig_t;

/* ---- History entry ---- */
typedef struct
{
    int16_t  temp;      /* temperature x10 */
    uint8_t  hour;      /* 0-23 */
    uint8_t  day;       /* 1-31 */
} HistoryEntry_t;

/* ---- API ---- */
void    CFG_Init(void);
void    CFG_SaveSettings(void);
void    CFG_LoadSettings(void);
void    CFG_AddHistory(void);

/* WiFi 配置 */
void    CFG_SaveWiFi(const char *ssid, const char *pass);
uint8_t CFG_LoadWiFi(char *ssid_out, char *pass_out);
uint8_t CFG_HasWiFiConfig(void);

/* Query stats */
int16_t CFG_GetMinTemp24h(void);
int16_t CFG_GetMaxTemp24h(void);
uint8_t CFG_GetHistoryCount(void);

#endif
