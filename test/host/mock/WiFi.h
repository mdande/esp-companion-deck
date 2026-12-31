#pragma once
#include <Arduino.h>
#define WL_CONNECTED 3
struct IPAddress { String toString() const { return "192.168.1.77"; } };
struct MockWiFi {
    int state = WL_CONNECTED;
    int status() { return state; }
    String SSID() { return "Studio"; }
    IPAddress localIP() { return {}; }
    void setAutoReconnect(bool) {}
    void setSleep(bool) {}
};
extern MockWiFi WiFi;
