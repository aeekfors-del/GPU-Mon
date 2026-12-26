#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Arduino_GFX_Library.h>
#include "Config.h"

#define GFX_BL 38
Arduino_DataBus *bus = new Arduino_ESP32QSPI(6, 47, 18, 7, 48, 5);
Arduino_GFX *gfx = new Arduino_RM67162(bus, 17, 0);

WiFiClient espClient;
PubSubClient mqtt(espClient);

float p100_temp = NAN;
float k80_temp = NAN;
unsigned long lastDataTime = 0;
unsigned long lastHeartbeat = 0;
bool dataReceived = false;
unsigned long lastMqttAttempt = 0;

void drawStaticGrid() {
    gfx->fillScreen(BLACK);
    gfx->setTextColor(WHITE);
    gfx->setTextSize(2);

    // P100 слева, K80 справа
    gfx->setCursor(20, 30);
    gfx->println("P100");
    gfx->setCursor(290, 30);
    gfx->println("K80");

    // Статус внизу
    gfx->setCursor(20, 210);
    gfx->setTextSize(1);
    gfx->println("Connecting...");
}

void drawTemp(float temp, int xPos, bool valid) {
    gfx->fillRect(xPos, 60, 220, 70, BLACK);
    gfx->setCursor(xPos, 70);
    gfx->setTextSize(4);
    gfx->setTextColor(valid ? WHITE : RED);
    if (valid) gfx->printf("%.1f C", temp);
    else gfx->println("--.- C");
}

void updateStatus(const char* status) {
    gfx->fillRect(20, 210, 300, 20, BLACK);
    gfx->setCursor(20, 210);
    gfx->setTextSize(1);
    gfx->setTextColor(GREEN);
    gfx->println(status);
}

void drawInfo() {
    int rssi = WiFi.RSSI();
    unsigned long up = millis() / 1000;
    unsigned long h = up / 3600;
    unsigned long m = (up % 3600) / 60;
    unsigned long s = up % 60;

    gfx->fillRect(20, 150, 200, 40, BLACK);
    gfx->setTextColor(WHITE);
    gfx->setTextSize(1);
    gfx->setCursor(20, 150);
    gfx->printf("RSSI: %d dBm", rssi);
    gfx->setCursor(20, 170);
    gfx->printf("UP: %02lu:%02lu:%02lu", h, m, s);
}
void mqttCallback(char* topic, byte* payload, unsigned int length) {
    String msg = "";
    for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
    
    Serial.printf("[MQTT] %s: %s\n", topic, msg.c_str());
    
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, msg);
    if (error) {
        Serial.println("[ERR] JSON parse failed");
        return;
    }
    
    // ArduinoJson v7: используем is<float>() вместо containsKey()
    if (doc["p100_c"].is<float>() || doc["gpu1_c"].is<float>()) {
        p100_temp = doc["p100_c"].is<float>() ? doc["p100_c"].as<float>() : doc["gpu1_c"].as<float>();
        drawTemp(p100_temp, 80, true);
        lastDataTime = millis();
        dataReceived = true;
    }
    if (doc["k80_c"].is<float>() || doc["gpu2_c"].is<float>()) {
        k80_temp = doc["k80_c"].is<float>() ? doc["k80_c"].as<float>() : doc["gpu2_c"].as<float>();
        drawTemp(k80_temp, 280, true);
        lastDataTime = millis();
        dataReceived = true;
    }
}

void reconnectMqtt() {
    Serial.print("[MQTT] Connecting...");
    if (mqtt.connect("GPU_Mon_S3_01", MQTT_USER, MQTT_PASS)) {
        Serial.println("OK");
        mqtt.subscribe(MQTT_TOPIC_GPU_TEMP);
        updateStatus("MQTT OK");
    } else {
        Serial.printf("failed, rc=%d\n", mqtt.state());
        updateStatus("MQTT failed");
    }
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n[BOOT] GPU_Mon v1.2 PubSubClient");

    gfx->begin();
    gfx->setRotation(3);  // Попробуй 3 вместо 1
    gfx->fillScreen(BLACK);
    pinMode(GFX_BL, OUTPUT);
    digitalWrite(GFX_BL, HIGH);
    drawStaticGrid();

    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.print("[WiFi] Connecting");
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("\n[WiFi] IP: " + WiFi.localIP().toString());
    updateStatus("WiFi OK");
    drawInfo();

    mqtt.setServer(MQTT_BROKER, MQTT_PORT);
    mqtt.setCallback(mqttCallback);
    mqtt.setKeepAlive(60);
    
    delay(2000);
    
    reconnectMqtt();
    lastMqttAttempt = millis();
}

void loop() {

        if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[WiFi] Lost connection, reconnecting...");
        updateStatus("WiFi reconnecting...");
        WiFi.reconnect();
        delay(5000);
        return;
    }
    
    if (!mqtt.connected()) {
        if (millis() - lastMqttAttempt > 5000) {
            reconnectMqtt();
            lastMqttAttempt = millis();
        }
    } else {
        mqtt.loop();
    }

    if (millis() - lastHeartbeat > 60000) {
        JsonDocument doc;
        doc["uptime"] = millis() / 1000;
        doc["rssi"] = WiFi.RSSI();
        doc["p100_c"] = p100_temp;
        doc["k80_c"] = k80_temp;
        char buffer[256];
        serializeJson(doc, buffer);
        mqtt.publish(MQTT_TOPIC_HEARTBEAT, buffer);
        Serial.printf("[HB] %s\n", buffer);
        lastHeartbeat = millis();
    }

    if (dataReceived && millis() - lastDataTime > 30000) {
        drawTemp(0, 20, false);
        drawTemp(0, 290, false);
        updateStatus("Data timeout");
        dataReceived = false;
    }

        static unsigned long lastInfo = 0;
    if (millis() - lastInfo > 5000) {
        drawInfo();
        lastInfo = millis();
    }

    delay(100);
}