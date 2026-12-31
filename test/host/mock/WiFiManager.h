#pragma once
#include <Arduino.h>
#include <functional>
#include <vector>
struct WiFiManagerParameter {
    WiFiManagerParameter(const char *, const char *, const char *, int) {}
    const char *getValue() { return "192.168.1.10"; }
};
struct WiFiManager {
    std::function<void(WiFiManager *)> ap;
    std::function<void()> save;
    void addParameter(void *) {}
    void setMenu(std::vector<const char *> &) {}
    void setTitle(const char *) {}
    void setHostname(const char *) {}
    void setConnectTimeout(int) {}
    void setConfigPortalTimeout(int) {}
    void setAPCallback(std::function<void(WiFiManager *)> f) { ap = f; }
    void setSaveParamsCallback(std::function<void()> f) { save = f; }
    bool autoConnect(const char *);
    void resetSettings() {}
};
