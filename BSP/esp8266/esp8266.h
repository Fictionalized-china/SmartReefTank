#ifndef __ESP8266_H
#define __ESP8266_H

#include "main.h"
#include <stdint.h>

/* ---- 引脚 ---- */
#define ESP_TX_PIN     GPIO_PIN_2     /* PA2  → ESP RX */
#define ESP_RX_PIN     GPIO_PIN_3     /* PA3  → ESP TX */
#define ESP_PORT       GPIOA

/* ---- WiFi 默认配置 (出厂/首次上电) ---- */
#define ESP_WIFI_SSID     "华哥家3"
#define ESP_WIFI_PASS     "wssmkz000"

/* ---- EMQX 公共 Broker (国内节点，长期免费) ---- */
/* 支持 TCP 1883 (ESP8266) + WSS 8084 (小程序) */
#define ESP_MQTT_BROKER   "broker-cn.emqx.io"
#define ESP_MQTT_PORT     1883
#define ESP_MQTT_USER     ""             /* 公共 Broker 无需认证 */
#define ESP_MQTT_PASS     ""

/* ---- 设备 ID (基于 MCU UID) ---- */
#define DEVICE_ID_LEN     8

/* ---- MQTT 主题 ---- */
#define ESP_MQTT_TOPIC_DATA     "smartreef/%s/data"
#define ESP_MQTT_TOPIC_COMMAND  "smartreef/%s/command"
#define ESP_MQTT_TOPIC_STATUS   "smartreef/%s/status"
#define ESP_MQTT_TOPIC_REGISTER "smartreef/%s/register"
#define ESP_MQTT_TOPIC_CONFIG   "smartreef/%s/config"

/* ---- 接收缓冲区 ---- */
#define ESP_RX_BUF_SIZE    512

/* ---- WiFi SSID/PASS 最大长度 ---- */
#define ESP_WIFI_SSID_MAX  32
#define ESP_WIFI_PASS_MAX  32

/* ---- API ---- */
void ESP8266_Init(void);
void ESP8266_Connect(const char *ssid, const char *pass);  /* 运行时切换 WiFi */
void ESP8266_SendData(const char *json);
void ESP8266_SendStatus(const char *json);
void ESP8266_SendConfig(const char *json);   /* 配置同步上报 */
uint8_t ESP8266_IsConnected(void);
void ESP8266_Process(void);              /* 主循环中调用，处理接收到的 MQTT 消息 */
void ESP8266_GetDeviceID(char *buf);     /* 获取设备 ID (8 位十六进制) */
void ESP8266_GetRegCode(char *buf);     /* 获取注册码 (6 位数字) */
uint8_t ESP8266_GetWiFiStatus(void);    /* 获取 WiFi 连接状态: 0=未连接 1=已连接 */

/* 命令回调: 收到 JSON 命令时调用，返回 1 表示已处理 */
typedef uint8_t (*ESP_CmdCallback)(const char *json);
void ESP8266_SetCmdCallback(ESP_CmdCallback cb);

#endif
