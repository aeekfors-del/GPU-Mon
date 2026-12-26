#pragma once

#define WIFI_SSID     "Bestoloch"
#define WIFI_PASS     "511794sinikon"

#define MQTT_BROKER   "10.10.100.14"
#define MQTT_PORT     1883
const char* MQTT_USER = "orangepi";
const char* MQTT_PASS = "orangepi";

#define MQTT_TOPIC_GPU_TEMP     "iris/hw/gpu_server/temp"
#define MQTT_TOPIC_HEARTBEAT    "iris/hw/display_01/heartbeat"

#define DATA_TIMEOUT_MS         30000
#define HEARTBEAT_INTERVAL_MS   60000