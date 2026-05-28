/**
 * ESP8266 驱动 (双向 MQTT 版)
 *
 * 支持:
 *   - 标准 MQTT CONNECT (含 username/password 认证)
 *   - PUBLISH (数据上报)
 *   - SUBSCRIBE (命令接收)
 *   - 接收 MQTT 报文并解析
 *   - 设备 ID 生成 (基于 MCU UID)
 */

#include "esp8266.h"
#include "usart.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ================================================================
 * 全局状态
 * ================================================================ */
static uint8_t  g_WiFiOK = 0;
static uint8_t  g_MQTTOK = 0;
static char     g_DeviceID[DEVICE_ID_LEN + 1];
static uint16_t g_PacketID = 1;           /* MQTT Packet ID */

/* 接收缓冲区 */
static uint8_t  g_RxBuf[ESP_RX_BUF_SIZE];
static uint16_t g_RxLen = 0;
static uint8_t  g_RxMqttBuf[ESP_RX_BUF_SIZE];  /* MQTT 报文缓冲 */
static uint16_t g_RxMqttLen = 0;

/* 命令回调 */
static ESP_CmdCallback g_CmdCallback = NULL;

/* ================================================================
 * 工具函数
 * ================================================================ */
static void ESP_Send(const char *data)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)data, strlen(data), 500);
}

static void ESP_SendLn(const char *cmd)
{
    ESP_Send(cmd);
    ESP_Send("\r\n");
}

static uint8_t ESP_WaitResp(const char *expect, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    g_RxLen = 0;
    memset(g_RxBuf, 0, sizeof(g_RxBuf));

    while ((HAL_GetTick() - start) < timeout_ms)
    {
        uint8_t ch;
        if (HAL_UART_Receive(&huart2, &ch, 1, 10) == HAL_OK)
        {
            if (g_RxLen < sizeof(g_RxBuf) - 1)
                g_RxBuf[g_RxLen++] = ch;
            g_RxBuf[g_RxLen] = '\0';

            if (strstr((char *)g_RxBuf, expect))
                return 1;
            if (strstr((char *)g_RxBuf, "ERROR"))
                return 0;
            if (strstr((char *)g_RxBuf, "FAIL"))
                return 0;
        }
    }
    return 0;
}

/* ---- 六位注册码 (全局, 在 ESP8266_Init 中生成) ---- */
static char g_RegCode[7] = "000000";   /* 6 位 + '\0' */

/* CRC-16/ARC 多项式 (与 ESP32 一致: 0xA001) */
static uint16_t CRC16_ARC(const uint8_t *data, uint8_t len)
{
    uint16_t crc = 0xFFFF;
    uint8_t i, j;
    for (i = 0; i < len; i++) {
        crc ^= data[i];
        for (j = 0; j < 8; j++) {
            if (crc & 0x0001)
                crc = (crc >> 1) ^ 0xA001;
            else
                crc = crc >> 1;
        }
    }
    return crc;
}

/* 生成设备 ID 和注册码 (基于 STM32 96-bit UID) */
static void ESP_GenDeviceID(void)
{
    uint32_t uid[3];
    uid[0] = HAL_GetUIDw0();
    uid[1] = HAL_GetUIDw1();
    uid[2] = HAL_GetUIDw2();

    /* 取 UID 后 4 字节，转为 8 位十六进制 DeviceID */
    uint32_t id = uid[2];
    snprintf(g_DeviceID, sizeof(g_DeviceID), "%08lX", (unsigned long)id);

    /* 注册码: 96-bit UID 整体做 CRC16，取后 6 位十进制 */
    uint8_t uid_bytes[12];
    uid_bytes[0]  = (uid[0] >> 24) & 0xFF;
    uid_bytes[1]  = (uid[0] >> 16) & 0xFF;
    uid_bytes[2]  = (uid[0] >>  8) & 0xFF;
    uid_bytes[3]  =  uid[0]        & 0xFF;
    uid_bytes[4]  = (uid[1] >> 24) & 0xFF;
    uid_bytes[5]  = (uid[1] >> 16) & 0xFF;
    uid_bytes[6]  = (uid[1] >>  8) & 0xFF;
    uid_bytes[7]  =  uid[1]        & 0xFF;
    uid_bytes[8]  = (uid[2] >> 24) & 0xFF;
    uid_bytes[9]  = (uid[2] >> 16) & 0xFF;
    uid_bytes[10] = (uid[2] >>  8) & 0xFF;
    uid_bytes[11] =  uid[2]        & 0xFF;

    uint16_t crc = CRC16_ARC(uid_bytes, 12);
    uint32_t code = crc % 1000000;
    snprintf(g_RegCode, sizeof(g_RegCode), "%06lu", (unsigned long)code);
}

void ESP8266_GetDeviceID(char *buf)
{
    strcpy(buf, g_DeviceID);
}

void ESP8266_GetRegCode(char *buf)
{
    strcpy(buf, g_RegCode);
}

/* ================================================================
 * MQTT 报文构造
 * ================================================================ */

/* 写入变长剩余长度，返回写入字节数 */
static uint8_t MQTT_WriteRemLen(uint8_t *buf, uint32_t len)
{
    uint8_t i = 0;
    do {
        uint8_t byte = len & 0x7F;
        len >>= 7;
        if (len > 0) byte |= 0x80;
        buf[i++] = byte;
    } while (len > 0);
    return i;
}

/* 构造 MQTT CONNECT 报文 */
static uint16_t MQTT_BuildConnect(uint8_t *buf)
{
    uint16_t idx = 0;
    uint8_t client_id[32];
    snprintf((char *)client_id, sizeof(client_id), "stm32_%s", g_DeviceID);

    /* 可变头: Protocol Name "MQTT" + Protocol Level 4 */
    uint8_t var_header[] = {
        0x00, 0x04, 'M', 'Q', 'T', 'T',  /* Protocol Name */
        0x04,                              /* Protocol Level (MQTT 3.1.1) */
        0x02,                              /* Connect Flags: Clean Session */
        0x00, 0x3C                         /* Keep Alive: 60s */
    };

    uint8_t user_len = strlen(ESP_MQTT_USER);
    uint8_t pass_len = strlen(ESP_MQTT_PASS);

    /* 计算载荷长度 */
    uint16_t payload_len = 2 + strlen((char *)client_id);  /* Client ID */
    if (user_len > 0)
        payload_len += 2 + user_len;       /* Username */
    if (pass_len > 0)
        payload_len += 2 + pass_len;       /* Password */

    /* 更新 Connect Flags */
    if (user_len > 0) var_header[7] |= 0x80;  /* Username Flag */
    if (pass_len > 0) var_header[7] |= 0x40;  /* Password Flag */

    uint32_t remaining = sizeof(var_header) + payload_len;

    /* 固定头 */
    buf[idx++] = 0x10;  /* CONNECT */
    idx += MQTT_WriteRemLen(&buf[idx], remaining);

    /* 可变头 */
    memcpy(&buf[idx], var_header, sizeof(var_header));
    idx += sizeof(var_header);

    /* 载荷: Client ID */
    buf[idx++] = (strlen((char *)client_id) >> 8) & 0xFF;
    buf[idx++] = strlen((char *)client_id) & 0xFF;
    memcpy(&buf[idx], client_id, strlen((char *)client_id));
    idx += strlen((char *)client_id);

    /* 载荷: Username */
    if (user_len > 0) {
        buf[idx++] = (user_len >> 8) & 0xFF;
        buf[idx++] = user_len & 0xFF;
        memcpy(&buf[idx], ESP_MQTT_USER, user_len);
        idx += user_len;
    }

    /* 载荷: Password */
    if (pass_len > 0) {
        buf[idx++] = (pass_len >> 8) & 0xFF;
        buf[idx++] = pass_len & 0xFF;
        memcpy(&buf[idx], ESP_MQTT_PASS, pass_len);
        idx += pass_len;
    }

    return idx;
}

/* 构造 MQTT SUBSCRIBE 报文 */
static uint16_t MQTT_BuildSubscribe(uint8_t *buf, const char *topic, uint8_t qos)
{
    uint16_t idx = 0;
    uint8_t topic_len = strlen(topic);

    uint32_t remaining = 2 + 2 + topic_len + 1;  /* PID + Topic Len + Topic + QoS */

    /* 固定头 */
    buf[idx++] = 0x82;  /* SUBSCRIBE */
    idx += MQTT_WriteRemLen(&buf[idx], remaining);

    /* Packet ID */
    buf[idx++] = (g_PacketID >> 8) & 0xFF;
    buf[idx++] = g_PacketID & 0xFF;
    g_PacketID++;

    /* Topic */
    buf[idx++] = (topic_len >> 8) & 0xFF;
    buf[idx++] = topic_len & 0xFF;
    memcpy(&buf[idx], topic, topic_len);
    idx += topic_len;

    /* QoS */
    buf[idx++] = qos;

    return idx;
}

/* 构造 MQTT PUBLISH 报文 */
static uint16_t MQTT_BuildPublish(uint8_t *buf, const char *topic, const char *payload)
{
    uint16_t idx = 0;
    uint8_t topic_len = strlen(topic);
    uint16_t payload_len = strlen(payload);
    uint32_t remaining = 2 + topic_len + payload_len;

    /* 固定头 */
    buf[idx++] = 0x30;  /* PUBLISH, QoS 0, Retain 0 */
    idx += MQTT_WriteRemLen(&buf[idx], remaining);

    /* Topic */
    buf[idx++] = (topic_len >> 8) & 0xFF;
    buf[idx++] = topic_len & 0xFF;
    memcpy(&buf[idx], topic, topic_len);
    idx += topic_len;

    /* Payload */
    memcpy(&buf[idx], payload, payload_len);
    idx += payload_len;

    return idx;
}

/* ================================================================
 * TCP 发送 MQTT 报文
 * ================================================================ */
static uint8_t ESP_TcpSend(uint8_t *data, uint16_t len)
{
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%d", len);
    ESP_SendLn(cmd);
    if (!ESP_WaitResp(">", 3000)) return 0;

    HAL_UART_Transmit(&huart2, data, len, 1000);
    HAL_Delay(30);
    return ESP_WaitResp("SEND OK", 2000);
}

/* 建立 TCP 连接到 MQTT Broker */
static uint8_t ESP_TcpConnect(void)
{
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"TCP\",\"%s\",%d",
             ESP_MQTT_BROKER, ESP_MQTT_PORT);
    ESP_SendLn(cmd);
    return ESP_WaitResp("CONNECT", 5000);
}

/* 关闭 TCP 连接 */
static void ESP_TcpClose(void)
{
    ESP_SendLn("AT+CIPCLOSE");
    ESP_WaitResp("OK", 2000);
}

/* ================================================================
 * MQTT 连接流程
 * ================================================================ */
static uint8_t ESP_MqttConnect(void)
{
    uint8_t buf[256];
    uint16_t len;

    /* 1. TCP 连接 */
    if (!ESP_TcpConnect()) {
        return 0;
    }

    /* 2. MQTT CONNECT */
    len = MQTT_BuildConnect(buf);
    if (!ESP_TcpSend(buf, len)) {
        ESP_TcpClose();
        return 0;
    }

    /* 等待 CONNACK (0x20 0x02 0x00 0x00) */
    HAL_Delay(200);

    return 1;  /* 简化: 不验证 CONNACK，直接认为成功 */
}

/* 订阅主题 */
static void ESP_MqttSubscribe(const char *topic)
{
    uint8_t buf[256];
    uint16_t len = MQTT_BuildSubscribe(buf, topic, 1);
    ESP_TcpSend(buf, len);
}

/* ================================================================
 * 接收 MQTT 报文解析
 * ================================================================ */

/* 从 ESP8266 UART 接收中提取 +IPD 数据并解析 MQTT PUBLISH */
static void ESP_ParseIPD(void)
{
    char *ipd = strstr((char *)g_RxBuf, "+IPD,");
    if (!ipd) return;

    /* 格式: +IPD,<len>:<mqtt_data> */
    ipd += 5;  /* 跳过 "+IPD," */
    int data_len = atoi(ipd);

    /* 找到冒号 */
    char *colon = strchr(ipd, ':');
    if (!colon) return;
    colon++;

    /* 复制 MQTT 数据 */
    int avail = g_RxLen - (colon - (char *)g_RxBuf);
    if (avail < data_len) return;

    g_RxMqttLen = (data_len < sizeof(g_RxMqttBuf)) ? data_len : sizeof(g_RxMqttBuf) - 1;
    memcpy(g_RxMqttBuf, colon, g_RxMqttLen);
    g_RxMqttBuf[g_RxMqttLen] = '\0';
}

/* 解析 MQTT PUBLISH 报文，提取 topic 和 payload */
static void ESP_ParseMqttPublish(void)
{
    if (g_RxMqttLen < 4) return;

    uint8_t *pkt = g_RxMqttBuf;
    uint8_t type = pkt[0] & 0xF0;

    /* 只处理 PUBLISH (0x30) */
    if (type != 0x30) return;

    /* 解析剩余长度 */
    uint32_t rem_len = 0;
    uint8_t mul = 1;
    uint8_t idx = 1;
    while (idx < 4 && (pkt[idx] & 0x80)) {
        rem_len += (pkt[idx] & 0x7F) * mul;
        mul *= 128;
        idx++;
    }
    if (idx >= 4) return;
    rem_len += pkt[idx] * mul;
    idx++;

    /* 解析 Topic */
    if (idx + 2 > g_RxMqttLen) return;
    uint16_t topic_len = (pkt[idx] << 8) | pkt[idx + 1];
    idx += 2;

    char topic[128];
    if (topic_len >= sizeof(topic)) topic_len = sizeof(topic) - 1;
    memcpy(topic, &pkt[idx], topic_len);
    topic[topic_len] = '\0';
    idx += topic_len;

    /* Payload */
    uint16_t payload_len = g_RxMqttLen - idx;
    char payload[256];
    if (payload_len >= sizeof(payload)) payload_len = sizeof(payload) - 1;
    memcpy(payload, &pkt[idx], payload_len);
    payload[payload_len] = '\0';

    /* 调用回调 */
    if (g_CmdCallback && payload_len > 0) {
        g_CmdCallback(payload);
    }

    /* 清空 MQTT 缓冲 */
    g_RxMqttLen = 0;
}

/* ================================================================
 * 初始化
 * ================================================================ */
void ESP8266_Init(void)
{
    ESP_GenDeviceID();
    HAL_Delay(1000);  /* ESP8266 上电 */

    /* AT 测试 */
    ESP_SendLn("AT");
    if (!ESP_WaitResp("OK", 2000)) return;

    /* Station 模式 */
    ESP_SendLn("AT+CWMODE=1");
    ESP_WaitResp("OK", 2000);
    HAL_Delay(300);

    /* 连接 WiFi */
    ESP_Send("AT+CWJAP=\"");
    ESP_Send(ESP_WIFI_SSID);
    ESP_Send("\",\"");
    ESP_Send(ESP_WIFI_PASS);
    ESP_SendLn("\"");
    if (ESP_WaitResp("OK", 12000)) {
        g_WiFiOK = 1;
    }
}

uint8_t ESP8266_IsConnected(void)
{
    return g_WiFiOK && g_MQTTOK;
}

void ESP8266_SetCmdCallback(ESP_CmdCallback cb)
{
    g_CmdCallback = cb;
}

/* ================================================================
 * 发送数据 (PUBLISH)
 * ================================================================ */
void ESP8266_SendData(const char *json)
{
    if (!g_WiFiOK) return;

    /* 每次发送前确保 MQTT 连接 */
    if (!g_MQTTOK) {
        g_MQTTOK = ESP_MqttConnect();
        if (!g_MQTTOK) return;

        /* 订阅命令主题 */
        char topic[64];
        snprintf(topic, sizeof(topic), ESP_MQTT_TOPIC_COMMAND, g_DeviceID);
        ESP_MqttSubscribe(topic);

        /* 订阅配对主题 */
        snprintf(topic, sizeof(topic), ESP_MQTT_TOPIC_REGISTER, g_DeviceID);
        ESP_MqttSubscribe(topic);

        /* 发送上线状态 (含注册码) */
        char status[128];
        snprintf(status, sizeof(status),
                 "{\"reg_code\":\"%s\",\"device\":\"%s\",\"online\":1,\"model\":\"STM32F103ZE\"}",
                 g_RegCode, g_DeviceID);
        ESP8266_SendStatus(status);
    }

    /* 构造 PUBLISH 报文 */
    uint8_t mqtt_pkt[512];
    char topic[64];
    snprintf(topic, sizeof(topic), ESP_MQTT_TOPIC_DATA, g_DeviceID);
    uint16_t len = MQTT_BuildPublish(mqtt_pkt, topic, json);

    if (!ESP_TcpSend(mqtt_pkt, len)) {
        /* TCP 发送失败，标记断连 */
        g_MQTTOK = 0;
        ESP_TcpClose();
    }
}

/* 发送状态 (PUBLISH) */
void ESP8266_SendStatus(const char *json)
{
    if (!g_WiFiOK) return;

    uint8_t mqtt_pkt[512];
    char topic[64];
    snprintf(topic, sizeof(topic), ESP_MQTT_TOPIC_STATUS, g_DeviceID);
    uint16_t len = MQTT_BuildPublish(mqtt_pkt, topic, json);

    if (!g_MQTTOK) {
        g_MQTTOK = ESP_MqttConnect();
        if (!g_MQTTOK) return;
    }

    if (!ESP_TcpSend(mqtt_pkt, len)) {
        g_MQTTOK = 0;
        ESP_TcpClose();
    }
}

/* 发送配置 (PUBLISH to config topic) */
void ESP8266_SendConfig(const char *json)
{
    if (!g_WiFiOK) return;

    uint8_t mqtt_pkt[512];
    char topic[64];
    snprintf(topic, sizeof(topic), ESP_MQTT_TOPIC_CONFIG, g_DeviceID);
    uint16_t len = MQTT_BuildPublish(mqtt_pkt, topic, json);

    /* 自动连接 */
    if (!g_MQTTOK) {
        g_MQTTOK = ESP_MqttConnect();
        if (!g_MQTTOK) return;
    }

    if (!ESP_TcpSend(mqtt_pkt, len)) {
        g_MQTTOK = 0;
        ESP_TcpClose();
    }
}

/* ================================================================
 * 主循环处理 (检查 UART 接收)
 * ================================================================ */
void ESP8266_Process(void)
{
    /* 非阻塞读取 UART */
    uint8_t ch;
    while (HAL_UART_Receive(&huart2, &ch, 1, 1) == HAL_OK)
    {
        if (g_RxLen < sizeof(g_RxBuf) - 1)
            g_RxBuf[g_RxLen++] = ch;
        else
            g_RxLen = 0;  /* 溢出重置 */
    }

    /* 检测 +IPD */
    if (g_RxLen > 0 && strstr((char *)g_RxBuf, "+IPD,"))
    {
        ESP_ParseIPD();
        ESP_ParseMqttPublish();
        g_RxLen = 0;  /* 处理完清空 */
    }

    /* 防止缓冲区无限增长 */
    if (g_RxLen > ESP_RX_BUF_SIZE - 10)
        g_RxLen = 0;
}

/* ================================================================
 * 运行时切换 WiFi (用户通过 UI 设置)
 * ================================================================ */
void ESP8266_Connect(const char *ssid, const char *pass)
{
    if (!ssid || !ssid[0]) return;

    /* 断开当前 MQTT */
    g_MQTTOK = 0;
    ESP_TcpClose();

    /* Station 模式 */
    ESP_SendLn("AT+CWMODE=1");
    ESP_WaitResp("OK", 2000);
    HAL_Delay(300);

    /* 连接新 WiFi */
    ESP_Send("AT+CWJAP=\"");
    ESP_Send(ssid);
    ESP_Send("\",\"");
    if (pass && pass[0]) ESP_Send(pass);
    ESP_SendLn("\"");

    if (ESP_WaitResp("OK", 15000))
    {
        g_WiFiOK = 1;
    }
    else
    {
        g_WiFiOK = 0;
    }
}

uint8_t ESP8266_GetWiFiStatus(void)
{
    return g_WiFiOK;
}
