/*
  DpvWifiStatus.h - What a screen shows while Wi-Fi is on. Has no Arduino dependency.
*/
#ifndef DpvWifiStatus_h
#define DpvWifiStatus_h

#include <stdint.h>

enum DpvWifiPhase : uint8_t { WifiOff, WifiJoining, WifiOn, WifiLoading };  // Loading new firmware

struct DpvWifiStatus {
  DpvWifiPhase phase = WifiOff;
  bool own = false;        // The board's own network, not the home one
  char network[33] = "";   // The one joined or made
  char password[17] = "";  // For the page, and to join the board's own network
  char address[24] = "";   // To open in a browser
  char message[40] = "";   // The last thing that happened, may be empty
  int percent = 0;         // Of the new firmware
  int rssi = 0;            // Home network's strength, dBm
};

#endif
