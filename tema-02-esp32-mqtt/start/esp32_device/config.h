#pragma once

#include <Arduino.h>

// Configurare WiFi pentru Wokwi
const char* const WIFI_SSID = "Wokwi-GUEST";
const char* const WIFI_PASSWORD = "";

// Broker MQTT UTCN
const char* const BROKER_URI =
    "mqtt://control.aut.utcluj.ro:11188";

// Server pentru sincronizarea timpului
const char* const NTP_SERVER = "pool.ntp.org";

// Identificator student
const char* const STUDENT = "badarau-cristian-andrei";

// Identificator generat automat din adresa MAC
extern const char* const DEVICE_ID;

// Parametrii initiali
const uint32_t PERIOD_MS_INITIAL = 2000;
const float THRESHOLD_INITIAL = 45.0f;

// Interval minim intre alarme
const uint32_t MIN_INTERARRIVAL_MS = 5000;

// Activarea senzorului simulat pentru Wokwi
#define WOKWI_SIMULATION 1

// Construirea topicurilor MQTT
inline void make_topic(char* buf,
                       size_t size,
                       const char* kind) {

    snprintf(
        buf,
        size,
        "ssatr/%s/devices/%s/%s",
        STUDENT,
        DEVICE_ID,
        kind
    );
}