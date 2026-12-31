// GitHub, as far as the deck knows it: the latest release and one release file.
#pragma once
#include <Arduino.h>
#include <NetworkClientSecure.h>
#define HTTPC_STRICT_FOLLOW_REDIRECTS 1
struct MockGitHub { std::string latest, requested; int fileStatus = 200, fileSize = 1000; };
extern MockGitHub g_github;
struct HTTPClient {
    std::string url;
    void setUserAgent(const char *) {} void setTimeout(int) {} void setFollowRedirects(int) {} void collectHeaders(const char **, int) {}
    bool begin(NetworkClientSecure &, const String &u) { url = g_github.requested = u.c_str(); return true; }
    bool isLatest() { return url.size() > 7 && url.substr(url.size() - 7) == "/latest"; }
    int GET() { return isLatest() ? 302 : g_github.fileStatus; }
    int getSize() { return g_github.fileSize; }
    String header(const char *) { return String(g_github.latest.c_str()); }
    int &getStream() { static int s; return s; }
    void end() {}
};
