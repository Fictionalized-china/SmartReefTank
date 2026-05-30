/**
 * SmartReefTank - ESP32-S3-N16R8 MQTT 通信测试 Demo
 * 
 * 功能:
 *   1. WiFi 连接 (华哥家3)
 *   2. MQTT 连接 EMQX 公共 Broker (broker-cn.emqx.io:1883)
 *   3. 六位注册码: 基于 ESP32 MAC 地址后 6 位 (一机一码)
 *   4. 每 10s 模拟发布传感器数据 → smartreef/test/data
 *   5. 订阅 smartreef/test/command 接收控制指令
 *   6. 订阅 smartreef/test/register 响应配对请求
 *   7. 串口输出调试日志
 * 
 * 硬件: ESP32-S3-N16R8 (USB CDC, 16MB Flash, 8MB PSRAM)
 * 框架: Arduino (PlatformIO)
 * 
 * 依赖:
 *   - PubSubClient (knolleary)
 *   - ArduinoJson (bblanchon)
 */

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

/* ==================== 配置 ==================== */

// WiFi
const char* WIFI_SSID     = "shuaigedewifi";
const char* WIFI_PASS     = "2037940560";

// MQTT (EMQX 公共 Broker 国内节点, 免费无需认证)
const char* MQTT_HOST     = "broker-cn.emqx.io";
const int   MQTT_PORT     = 1883;
const char* MQTT_USER     = "";
const char* MQTT_PASS     = "";
const char* MQTT_CLIENT_ID = "ESP32S3_SmartReef_Test";

// 主题
const char* TOPIC_DATA    = "smartreef/test/data";
const char* TOPIC_COMMAND = "smartreef/test/command";
const char* TOPIC_STATUS  = "smartreef/test/status";
const char* TOPIC_REGISTER = "smartreef/test/register";

// 上报间隔 (ms)
const unsigned long REPORT_INTERVAL = 10000;

/* ==================== 六位注册码 ==================== */

/**
 * 基于 ESP32 MAC 地址生成 6 位数字注册码
 * 算法: 取 MAC 地址 6 字节 → 计算 CRC16 → 取后 6 位十进制
 * 一机一码，烧录不变，唯一且固定
 */
char g_RegCode[7] = "000000";   // 6位 + '\0'

static void genRegCode() {
    uint8_t mac[6];
    WiFi.macAddress(mac);   // ESP32 默认 STA MAC
    
    /* CRC-16/ARC (与 STM32 使用相同多项式 0xA001) */
    uint16_t crc = 0xFFFF;
    for (int i = 0; i < 6; i++) {
        crc ^= mac[i];
        for (int j = 0; j < 8; j++) {
            if (crc & 0x0001)
                crc = (crc >> 1) ^ 0xA001;
            else
                crc = crc >> 1;
        }
    }
    
    /* 取后 6 位 (CRC16 最大 65535，取模确保 6 位) */
    uint32_t code = crc % 1000000;
    snprintf(g_RegCode, sizeof(g_RegCode), "%06lu", (unsigned long)code);
    
    Serial.printf("[REG] Device MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    Serial.printf("[REG] CRC16: 0x%04X → RegCode: %s\n", crc, g_RegCode);
}

/* ==================== 全局变量 ==================== */

WiFiClient    wifiClient;
PubSubClient  mqttClient(wifiClient);

unsigned long lastReport = 0;
unsigned long lastBlink  = 0;
bool ledState = false;

// 模拟传感器数据
float mockTemp     = 25.5;
float mockPH       = 8.2;
int   mockWater    = 1;      // 1=正常, 0=缺水
bool  mockLight    = false;
bool  mockHeater   = false;
bool  mockPump     = false;

/* ==================== 函数声明 ==================== */

void wifiConnect();
void mqttConnect();
void mqttCallback(char* topic, byte* payload, unsigned int length);
void publishSensorData();
void publishRegCode();
void executeCommand(const char* cmd);

/* ==================== Setup ==================== */

void setup() {
    // USB CDC 串口 (ESP32-S3 原生 USB)
    Serial.begin(115200);
    delay(1000);

    Serial.println();
    Serial.println("========================================");
    Serial.println(" SmartReefTank - ESP32-S3 MQTT Test");
    Serial.println("========================================");
    Serial.printf(" Chip:      %s (Rev %d)\n", ESP.getChipModel(), ESP.getChipRevision());
    Serial.printf(" Flash:     %d MB\n", ESP.getFlashChipSize() / (1024 * 1024));
    Serial.printf(" PSRAM:     %d MB\n", ESP.getPsramSize() / (1024 * 1024));
    Serial.printf(" Free Heap: %d KB\n", ESP.getFreeHeap() / 1024);
    Serial.println("----------------------------------------");

    // 板载 LED (大多数 ESP32-S3 板 LED 在 GPIO48)
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);

    // WiFi
    wifiConnect();

    // 生成注册码 (WiFi 之后，因为需要 MAC)
    genRegCode();

    // MQTT
    mqttClient.setServer(MQTT_HOST, MQTT_PORT);
    mqttClient.setCallback(mqttCallback);
    mqttClient.setBufferSize(512);
    mqttConnect();

    Serial.println("========================================");
    Serial.println(" Setup Complete! Starting loop...");
    Serial.println("========================================\n");
}

/* ==================== Loop ==================== */

void loop() {
    // MQTT 保活
    if (!mqttClient.connected()) {
        mqttConnect();
    }
    mqttClient.loop();

    // 定时上报传感器数据
    unsigned long now = millis();
    if (now - lastReport >= REPORT_INTERVAL) {
        lastReport = now;
        publishSensorData();
        publishRegCode();    // 同时发布注册码，方便小程序随时配对

        // 模拟数据波动
        mockTemp += random(-5, 5) * 0.1;
        mockTemp = constrain(mockTemp, 20.0, 30.0);
        mockPH   += random(-2, 2) * 0.01;
        mockPH   = constrain(mockPH, 7.5, 8.5);
    }

    // LED 心跳闪烁
    if (now - lastBlink >= 500) {
        lastBlink = now;
        ledState = !ledState;
        digitalWrite(LED_BUILTIN, ledState);
    }
}

/* ==================== WiFi ==================== */

void wifiConnect() {
    Serial.printf("[WiFi] Connecting to %s", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    int retry = 0;
    while (WiFi.status() != WL_CONNECTED && retry < 40) {
        delay(500);
        Serial.print(".");
        retry++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println(" OK!");
        Serial.printf("[WiFi] IP: %s\n", WiFi.localIP().toString().c_str());
        Serial.printf("[WiFi] RSSI: %d dBm\n", WiFi.RSSI());
    } else {
        Serial.println(" FAILED! Will retry...");
    }
}

/* ==================== MQTT ==================== */

void mqttConnect() {
    Serial.printf("[MQTT] Connecting to %s:%d ... ", MQTT_HOST, MQTT_PORT);

    if (mqttClient.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS)) {
        Serial.println("OK!");

        // 订阅命令主题
        if (mqttClient.subscribe(TOPIC_COMMAND)) {
            Serial.printf("[MQTT] Subscribed: %s\n", TOPIC_COMMAND);
        } else {
            Serial.printf("[MQTT] Subscribe FAILED: %s\n", TOPIC_COMMAND);
        }

        // 订阅配对主题 (小程序通过此主题请求配对)
        if (mqttClient.subscribe(TOPIC_REGISTER)) {
            Serial.printf("[MQTT] Subscribed: %s\n", TOPIC_REGISTER);
        } else {
            Serial.printf("[MQTT] Subscribe FAILED: %s\n", TOPIC_REGISTER);
        }

        // 发布在线状态 (含注册码)
        publishRegCode();

    } else {
        Serial.printf("FAILED (rc=%d), retry in 5s\n", mqttClient.state());
        delay(5000);
    }
}

/* ==================== 发布注册码 ==================== */

void publishRegCode() {
    StaticJsonDocument<128> doc;
    doc["reg_code"] = g_RegCode;
    doc["device"]   = "ESP32S3_Test";
    doc["online"]   = true;
    doc["model"]    = "ESP32-S3-N16R8";
    
    char buffer[128];
    serializeJson(doc, buffer);
    
    if (mqttClient.publish(TOPIC_STATUS, buffer)) {
        Serial.printf("[MQTT] >> Published status with reg_code: %s\n", g_RegCode);
    }
}

/* ==================== MQTT 回调 ==================== */

void mqttCallback(char* topic, byte* payload, unsigned int length) {
    // 确保字符串结束
    char msg[256];
    unsigned int copyLen = min(length, (unsigned int)255);
    memcpy(msg, payload, copyLen);
    msg[copyLen] = '\0';

    Serial.printf("\n[MQTT] << Received on [%s]: %s\n", topic, msg);

    // 检查是否为配对请求 (register 主题)
    if (strcmp(topic, TOPIC_REGISTER) == 0) {
        StaticJsonDocument<128> doc;
        DeserializationError err = deserializeJson(doc, msg);
        if (!err && doc.containsKey("cmd") && strcmp(doc["cmd"], "pair") == 0) {
            Serial.println("[REG] Pair request received, re-publishing reg_code");
            publishRegCode();
            return;
        }
    }

    // 解析 JSON 命令 (command 主题)
    StaticJsonDocument<256> doc;
    DeserializationError err = deserializeJson(doc, msg);

    if (err) {
        Serial.printf("[MQTT] JSON parse error: %s\n", err.c_str());
        return;
    }

    const char* cmd = doc["cmd"];
    if (cmd) {
        executeCommand(cmd);
    } else {
        Serial.println("[MQTT] No 'cmd' field in message, treating as raw command");
        executeCommand(msg);
    }
}

/* ==================== 命令执行 ==================== */

void executeCommand(const char* cmd) {
    Serial.printf("[CMD] Executing: %s\n", cmd);

    if (strcmp(cmd, "light_on") == 0) {
        mockLight = true;
        Serial.println("  -> Light ON");
    }
    else if (strcmp(cmd, "light_off") == 0) {
        mockLight = false;
        Serial.println("  -> Light OFF");
    }
    else if (strcmp(cmd, "heater_on") == 0) {
        mockHeater = true;
        Serial.println("  -> Heater ON");
    }
    else if (strcmp(cmd, "heater_off") == 0) {
        mockHeater = false;
        Serial.println("  -> Heater OFF");
    }
    else if (strcmp(cmd, "pump_on") == 0) {
        mockPump = true;
        Serial.println("  -> Pump ON");
    }
    else if (strcmp(cmd, "pump_off") == 0) {
        mockPump = false;
        Serial.println("  -> Pump OFF");
    }
    else if (strcmp(cmd, "ping") == 0) {
        Serial.println("  -> PONG!");
        mqttClient.publish(TOPIC_STATUS, "{\"status\":\"pong\"}");
    }
    else if (strcmp(cmd, "status") == 0) {
        publishSensorData();
    }
    else {
        Serial.printf("  -> Unknown command: %s\n", cmd);
    }
}

/* ==================== 发布传感器数据 ==================== */

void publishSensorData() {
    StaticJsonDocument<256> doc;

    doc["temp"]     = mockTemp;
    doc["ph"]       = mockPH;
    doc["water"]    = mockWater;
    doc["light"]    = mockLight;
    doc["heater"]   = mockHeater;
    doc["pump"]     = mockPump;
    doc["rssi"]     = WiFi.RSSI();
    doc["heap"]     = ESP.getFreeHeap();
    doc["uptime"]   = millis() / 1000;

    char buffer[256];
    serializeJson(doc, buffer);

    if (mqttClient.publish(TOPIC_DATA, buffer)) {
        Serial.printf("[MQTT] >> Published to %s\n", TOPIC_DATA);
        Serial.printf("       Data: %s\n", buffer);
    } else {
        Serial.println("[MQTT] >> Publish FAILED!");
    }
}
