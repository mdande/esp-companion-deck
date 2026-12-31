#pragma once
#include <Arduino.h>
#include <map>
#include <string>
struct Preferences {
    static std::map<std::string, std::string> &store() { static std::map<std::string, std::string> s; return s; }
    std::string ns;
    bool begin(const char *n, bool = false) { ns = std::string(n) + "/"; return true; }
    void end() {}
    bool has(const char *k) { return store().count(ns + k); }
    String getString(const char *k, const String &d) { return has(k) ? String(store()[ns + k].c_str()) : d; }
    uint32_t getUInt(const char *k, uint32_t d) { return has(k) ? std::stoul(store()[ns + k]) : d; }
    bool getBool(const char *k, bool d) { return has(k) ? store()[ns + k] == "1" : d; }
    size_t putString(const char *k, const String &v) { store()[ns + k] = v.c_str(); return v.length(); }
    size_t putUInt(const char *k, uint32_t v) { store()[ns + k] = std::to_string(v); return 4; }
    size_t putBool(const char *k, bool v) { store()[ns + k] = v ? "1" : "0"; return 1; }
    size_t putBytes(const char *k, const void *p, size_t n) { store()[ns + k].assign((const char *)p, n); return n; }
    size_t getBytesLength(const char *k) { return has(k) ? store()[ns + k].size() : 0; }
    size_t getBytes(const char *k, void *p, size_t n) { memcpy(p, store()[ns + k].data(), n); return n; }
};
