#pragma once
#include <Arduino.h>
enum { WIFI_OFF, WIFI_STA, WIFI_AP };
enum { WL_NO_SSID_AVAIL = 1, WL_CONNECTED = 3, WL_DISCONNECTED = 6 };
enum { WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT = 15, WIFI_REASON_AUTH_FAIL = 202, WIFI_REASON_HANDSHAKE_TIMEOUT = 204 };
enum arduino_event_id_t { ARDUINO_EVENT_WIFI_STA_DISCONNECTED = 5 };
struct arduino_event_info_t { struct { unsigned char reason; } wifi_sta_disconnected; };
struct IPAddress { String toString() { return "127.0.0.1"; } };
extern bool homeInRange, homeRefuses;
struct FakeWiFi {
  void persistent(bool) {}
  void mode(int) {}
  void setHostname(const char *) {}
  void (*handler)(arduino_event_id_t, arduino_event_info_t) = nullptr;
  void onEvent(void (*f)(arduino_event_id_t, arduino_event_info_t), arduino_event_id_t) { handler = f; }
  void begin(const char *, const char *) {
    if (homeRefuses) handler(ARDUINO_EVENT_WIFI_STA_DISCONNECTED, {{WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT}});
  }
  void setSleep(bool) {}
  void disconnect(bool) {}
  void softAPdisconnect(bool) {}
  bool softAP(const char *, const char *password) { return strlen(password) >= 8; }
  IPAddress softAPIP() { return {}; }
  IPAddress localIP() { return {}; }
  int status() { return homeRefuses ? WL_DISCONNECTED : homeInRange ? WL_CONNECTED : WL_NO_SSID_AVAIL; }
  int RSSI() { return -58; }
};
extern FakeWiFi WiFi;
