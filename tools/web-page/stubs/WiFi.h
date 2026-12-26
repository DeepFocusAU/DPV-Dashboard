#pragma once
#include <Arduino.h>
enum { WIFI_OFF, WIFI_STA, WIFI_AP };
enum { WL_NO_SSID_AVAIL = 1, WL_CONNECTED = 3 };
struct IPAddress { String toString() { return "127.0.0.1"; } };
extern bool homeInRange;
struct FakeWiFi {
  void persistent(bool) {}
  void mode(int) {}
  void setHostname(const char *) {}
  void begin(const char *, const char *) {}
  void setSleep(bool) {}
  void disconnect(bool) {}
  void softAPdisconnect(bool) {}
  bool softAP(const char *, const char *password) { return strlen(password) >= 8; }
  IPAddress softAPIP() { return {}; }
  IPAddress localIP() { return {}; }
  int status() { return homeInRange ? WL_CONNECTED : WL_NO_SSID_AVAIL; }
  int RSSI() { return -58; }
};
extern FakeWiFi WiFi;
