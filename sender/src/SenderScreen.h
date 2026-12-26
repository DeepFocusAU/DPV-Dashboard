// Status on the board's built in screen, for bench testing.
// SenderScreen.cpp is for the T-Display, SenderOled.cpp for the boards with an OLED.
#ifndef SenderScreen_h
#define SenderScreen_h

#include <DpvTelemetry.h>
#include <DpvWifiStatus.h>

struct SenderStatus {
  DpvTelemetry reading = {};
  bool sent = false;  // The latest one
  uint32_t sentCount = 0;
  uint32_t failedCount = 0;
  bool commandHeard = false;  // From the handset
  bool longRange = false;     // LoRa only
  int commandRssi = 0;        // dBm. Only measured with LoRa.
  DpvWifiStatus wifi;         // Shown in place of the readings while it is on
};

// False if the screen does not answer. The T-Display's can't be checked.
bool senderScreenBegin();
void senderScreenShow(const SenderStatus &status);

// OLED only
void senderScreenPower(bool on);
void senderScreenNextPage();

#endif
