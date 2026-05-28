#include "config_store.h"
#include "at24c32.h"
#include "ds3231.h"
#include <string.h>

static uint16_t g_HistCount = 0;

/* ================================================================
 * Initialization
 * ================================================================ */
void CFG_Init(void)
{
    AT24C32_Init();

    /* Check magic */
    uint16_t magic;
    if (AT24C32_Read(CFG_MAGIC_ADDR, (uint8_t *)&magic, 2) && magic == CFG_MAGIC)
    {
        CFG_LoadSettings();

        /* Read history count */
        AT24C32_Read(CFG_HISTORY_ADDR - 2, (uint8_t *)&g_HistCount, 2);
    }
    else
    {
        /* First boot: write magic and defaults */
        magic = CFG_MAGIC;
        AT24C32_Write(CFG_MAGIC_ADDR, (uint8_t *)&magic, 2);
        g_HistCount = 0;
        AT24C32_Write(CFG_HISTORY_ADDR - 2, (uint8_t *)&g_HistCount, 2);
        CFG_SaveSettings();
    }
}

/* ================================================================
 * Save / Load sensor settings
 * ================================================================ */
typedef struct
{
    int16_t  temp_target;
    int16_t  temp_hyst;
    int16_t  temp_high;
    int16_t  temp_low;
    uint8_t  light_on_h, light_on_m;
    uint8_t  light_off_h, light_off_m;
    uint8_t  alarm_enable;
    uint8_t  refill_seconds;
} PackedSettings_t;

void CFG_SaveSettings(void)
{
    PackedSettings_t s;
    s.temp_target   = g_Sensor.temp_target;
    s.temp_hyst     = g_Sensor.temp_hyst;
    s.temp_high     = g_Sensor.temp_high;
    s.temp_low      = g_Sensor.temp_low;
    s.light_on_h    = g_Sensor.light_on_h;
    s.light_on_m    = g_Sensor.light_on_m;
    s.light_off_h   = g_Sensor.light_off_h;
    s.light_off_m   = g_Sensor.light_off_m;
    s.alarm_enable  = g_Sensor.alarm_enable;
    s.refill_seconds = g_Sensor.refill_seconds;

    AT24C32_Write(CFG_SETTINGS_ADDR, (uint8_t *)&s, sizeof(s));
}

void CFG_LoadSettings(void)
{
    PackedSettings_t s;
    if (AT24C32_Read(CFG_SETTINGS_ADDR, (uint8_t *)&s, sizeof(s)))
    {
        g_Sensor.temp_target   = s.temp_target;
        g_Sensor.temp_hyst     = s.temp_hyst;
        g_Sensor.temp_high     = s.temp_high;
        g_Sensor.temp_low      = s.temp_low;
        g_Sensor.light_on_h    = s.light_on_h;
        g_Sensor.light_on_m    = s.light_on_m;
        g_Sensor.light_off_h   = s.light_off_h;
        g_Sensor.light_off_m   = s.light_off_m;
        g_Sensor.alarm_enable  = s.alarm_enable;
        g_Sensor.refill_seconds = s.refill_seconds;
    }
}

/* ================================================================
 * Temperature history
 * ================================================================ */
static uint8_t  last_history_hour = 0xFF;
static uint8_t  last_history_day  = 0xFF;

void CFG_AddHistory(void)
{
    RTC_Time_t t;
    if (!DS3231_ReadTime(&t)) return;

    if (t.hour == last_history_hour && t.day == last_history_day)
        return;

    HistoryEntry_t entry;
    entry.temp = g_Sensor.temperature;
    entry.hour = t.hour;
    entry.day  = t.day;

    uint16_t addr = CFG_HISTORY_ADDR + (g_HistCount % CFG_HISTORY_MAX) * sizeof(entry);
    AT24C32_Write(addr, (uint8_t *)&entry, sizeof(entry));

    g_HistCount++;
    if (g_HistCount > CFG_HISTORY_MAX) g_HistCount = CFG_HISTORY_MAX;

    AT24C32_Write(CFG_HISTORY_ADDR - 2, (uint8_t *)&g_HistCount, 2);

    last_history_hour = t.hour;
    last_history_day  = t.day;
}

uint8_t CFG_GetHistoryCount(void) { return g_HistCount; }

int16_t CFG_GetMinTemp24h(void)
{
    int16_t min = 999;
    uint8_t count = g_HistCount;

    for (uint8_t i = 0; i < count && i < 48; i++)
    {
        uint16_t idx = (count - 1 - i) % CFG_HISTORY_MAX;
        HistoryEntry_t e;
        uint16_t addr = CFG_HISTORY_ADDR + idx * sizeof(e);
        if (AT24C32_Read(addr, (uint8_t *)&e, sizeof(e)) && e.temp > -500 && e.temp < min)
            min = e.temp;
    }
    return (min == 999) ? g_Sensor.temperature : min;
}

int16_t CFG_GetMaxTemp24h(void)
{
    int16_t max = -999;
    uint8_t count = g_HistCount;

    for (uint8_t i = 0; i < count && i < 48; i++)
    {
        uint16_t idx = (count - 1 - i) % CFG_HISTORY_MAX;
        HistoryEntry_t e;
        uint16_t addr = CFG_HISTORY_ADDR + idx * sizeof(e);
        if (AT24C32_Read(addr, (uint8_t *)&e, sizeof(e)) && e.temp > -500 && e.temp > max)
            max = e.temp;
    }
    return (max == -999) ? g_Sensor.temperature : max;
}

/* ================================================================
 * WiFi 配置存储 (EEPROM 0x0400)
 * ================================================================ */
void CFG_SaveWiFi(const char *ssid, const char *pass)
{
    WiFiConfig_t w;
    uint8_t i;

    w.magic = 0xA5;

    for (i = 0; i < WIFI_SSID_MAX - 1 && ssid && ssid[i]; i++)
        w.ssid[i] = ssid[i];
    w.ssid[i] = '\0';

    for (i = 0; i < WIFI_PASS_MAX - 1 && pass && pass[i]; i++)
        w.pass[i] = pass[i];
    w.pass[i] = '\0';

    AT24C32_Write(CFG_WIFI_ADDR, (uint8_t *)&w, sizeof(w));
}

uint8_t CFG_LoadWiFi(char *ssid_out, char *pass_out)
{
    WiFiConfig_t w;
    uint8_t i;

    if (!AT24C32_Read(CFG_WIFI_ADDR, (uint8_t *)&w, sizeof(w)))
        return 0;

    if (w.magic != 0xA5) return 0;

    for (i = 0; i < WIFI_SSID_MAX && w.ssid[i]; i++)
        ssid_out[i] = w.ssid[i];
    ssid_out[i] = '\0';

    for (i = 0; i < WIFI_PASS_MAX && w.pass[i]; i++)
        pass_out[i] = w.pass[i];
    pass_out[i] = '\0';

    return 1;
}

uint8_t CFG_HasWiFiConfig(void)
{
    uint8_t magic;
    if (!AT24C32_Read(CFG_WIFI_ADDR, &magic, 1))
        return 0;
    return (magic == 0xA5);
}
