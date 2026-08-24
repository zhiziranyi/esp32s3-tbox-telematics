/**
 * chejis3 — ESP32-S3 T-Box (WiFi/MQTT/BLE)
 * UART1 ← F407 USART1: 接收车况数据, 上报云端
 *
 * 引脚: GPIO17(RX)←F407 PA9, GPIO18(TX)→F407 PA10
 */

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include "secrets.h"

/* ---- 配置 ---- */
#define MQTT_BROKER "test.mosquitto.org"
#define MQTT_PORT   1883
#define TOPIC_TELEM "cheji/telemetry"
#define TOPIC_CMD   "cheji/command"

/* ---- UART ---- */
#define UART_RX 17
#define UART_TX 18

/* ---- 全局 ---- */
WiFiClient   g_wifi;
PubSubClient g_mqtt(g_wifi);
static uint8_t g_rx_buf[256];
static int     g_rx_pos = 0;

/* ---- BLE ---- */
BLEServer *g_ble = NULL;
BLECharacteristic *g_ble_char = NULL;
bool g_ble_connected = false;

/* ---- 最新车况 ---- */
static uint16_t g_speed = 0;
static uint8_t  g_soc   = 0;
static uint16_t g_rpm   = 0;
static uint8_t  g_state = 0;
static uint8_t  g_mode  = 1;
static uint16_t g_volt  = 0;
static int16_t  g_curr  = 0;

/* ================================================================== */
/* UART 帧解析: 0xAA 0x55 CMD LEN DATA... CHK                         */
/* ================================================================== */
static void uart_parse(void)
{
    static unsigned long last_dbg = 0;
    int avail = Serial1.available();
    if (avail > 0 && millis() - last_dbg > 2000) {
        last_dbg = millis();
        Serial.printf("[UART] avail=%d rx_pos=%d\n", avail, g_rx_pos);
        /* 打印接收缓冲内容 (hex) */
        Serial.print("[HEX] ");
        for(int k=0;k<g_rx_pos&&k<60;k++) Serial.printf("%02X ",g_rx_buf[k]);
        Serial.println();
    }
    while (Serial1.available()) {
        uint8_t b = Serial1.read();
        g_rx_buf[g_rx_pos++] = b;
        if (g_rx_pos >= 250) g_rx_pos = 0;

        /* 查找帧头 0xAA 0x55 */
        for (int i = 0; i < g_rx_pos - 5; i++) {
            if (g_rx_buf[i] != 0xAA || g_rx_buf[i+1] != 0x55) continue;
            uint8_t cmd = g_rx_buf[i+2];
            uint8_t len = g_rx_buf[i+3];
            if (i + 5 + len > g_rx_pos) break;

            /* 校验 */
            uint8_t chk = cmd + len;
            for (int j = 0; j < len; j++) chk += g_rx_buf[i+4+j];
            if (chk != g_rx_buf[i+4+len]) { g_rx_pos = 0; return; }

            /* 打印原始帧 */
            Serial.printf("[RAW] ");
            for(int k=0;k<5+len;k++) Serial.printf("%02X ",g_rx_buf[i+k]);
            Serial.printf("  (cmd=%02X len=%d)\n",cmd,len);

            /* CMD 0x01: 车况上报 (18字节) */
            if (cmd == 0x01 && len >= 18) {
                uint8_t *d = &g_rx_buf[i+4];
                g_speed = (d[0]<<8)|d[1];       /* 0.1 km/h */
                g_soc   = d[2];
                g_rpm   = (d[10]<<8)|d[11];
                g_state = d[9];
                g_mode  = d[8];
                g_volt  = (d[14]<<8)|d[15];      /* 0.1V */
                g_curr  = (int16_t)((d[16]<<8)|d[17]); /* 0.1A */

                /* 更新BLE */
                if (g_ble_char && g_ble_connected) {
                    uint8_t ble[12];
                    ble[0]=d[0]; ble[1]=d[1];  /* speed */
                    ble[2]=d[2];               /* SOC */
                    ble[3]=d[10]; ble[4]=d[11]; /* RPM */
                    ble[5]=d[9];               /* state */
                    ble[6]=d[8];               /* mode */
                    ble[7]=d[14]; ble[8]=d[15]; /* voltage */
                    ble[9]=d[16]; ble[10]=d[17]; /* current */
                    ble[11]=d[7];              /* fault */
                    g_ble_char->setValue(ble, 12);
                    g_ble_char->notify();
                }
            }

            /* 跳过已处理帧 */
            int skip = i + 5 + len;
            memmove(g_rx_buf, g_rx_buf + skip, g_rx_pos - skip);
            g_rx_pos -= skip;
            break;
        }
    }
}

/* ================================================================== */
/* MQTT                                                               */
/* ================================================================== */
static void mqtt_cb(char *topic, byte *payload, unsigned int length)
{
    Serial.printf("[MQTT] Recv: %s (%uB)\n", topic, length);
}

static void mqtt_connect(void)
{
    if (g_mqtt.connected()) return;
    g_mqtt.setServer(MQTT_BROKER, MQTT_PORT);
    g_mqtt.setCallback(mqtt_cb);
    String id = "cheji-" + WiFi.macAddress();
    if (g_mqtt.connect(id.c_str())) {
        Serial.printf("[MQTT] Connected to %s\n", MQTT_BROKER);
        g_mqtt.subscribe(TOPIC_CMD);
    }
}

static void mqtt_publish(void)
{
    static unsigned long last = 0;
    if (millis() - last < 1000) return;
    last = millis();
    if (!g_mqtt.connected()) { mqtt_connect(); return; }

    char json[256];
    snprintf(json, sizeof(json),
        "{\"speed\":%d,\"soc\":%d,\"rpm\":%d,\"state\":%d,\"mode\":%d,\"volt\":%d,\"curr\":%d}",
        g_speed, g_soc, g_rpm, g_state, g_mode, g_volt, g_curr);
    g_mqtt.publish(TOPIC_TELEM, json);
    Serial.printf("[MQTT] Pub: %s\n", json);
}

/* ================================================================== */
/* BLE                                                                */
/* ================================================================== */
class BLE_CB : public BLEServerCallbacks {
    void onConnect(BLEServer *s) override    { g_ble_connected = true;  Serial.println("[BLE] Connected"); }
    void onDisconnect(BLEServer *s) override { g_ble_connected = false; Serial.println("[BLE] Disconnected"); BLEDevice::startAdvertising(); }
};

static void ble_init(void)
{
    BLEDevice::init("CHEJI-TBOX");
    g_ble = BLEDevice::createServer();
    g_ble->setCallbacks(new BLE_CB());

    BLEService *svc = g_ble->createService("4fafc201-1fb5-459e-8fcc-c5c9c331914b");
    g_ble_char = svc->createCharacteristic(
        "beb5483e-36e1-4688-b7f5-ea07361b26a8",
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);

    /* Remote control characteristic */
    BLECharacteristic *cmd = svc->createCharacteristic(
        "beb5483e-36e1-4688-b7f5-ea07361b26a9",
        BLECharacteristic::PROPERTY_WRITE);

    svc->start();
    BLEAdvertising *adv = BLEDevice::getAdvertising();
    adv->addServiceUUID("4fafc201-1fb5-459e-8fcc-c5c9c331914b");
    adv->setScanResponse(true);
    BLEDevice::startAdvertising();
    Serial.println("[BLE] Advertising as CHEJI-TBOX");
}

/* ================================================================== */
/* WiFi                                                               */
/* ================================================================== */
static void wifi_connect(void)
{
    if (WiFi.status() == WL_CONNECTED) return;
    Serial.printf("[WiFi] Connecting to %s...\n", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    int retry = 0;
    while (WiFi.status() != WL_CONNECTED && retry++ < 30) {
        delay(500); Serial.print(".");
    }
    if (WiFi.status() == WL_CONNECTED)
        Serial.printf("\n[WiFi] OK IP:%s\n", WiFi.localIP().toString().c_str());
    else
        Serial.println("\n[WiFi] FAILED");
}

/* ================================================================== */
/* Setup & Loop                                                       */
/* ================================================================== */
void setup()
{
    Serial.begin(115200);
    Serial1.begin(115200, SERIAL_8N1, UART_RX, UART_TX);
    delay(300);
    Serial.println("\n=== CHEJI-S3 T-Box ===");

    wifi_connect();
    ble_init();
    mqtt_connect();
}

void loop()
{
    uart_parse();
    mqtt_publish();
    if (g_mqtt.connected()) g_mqtt.loop();
    delay(5);
}
