// Status on the board's built in screen, for bench testing.
// SenderScreen.cpp is for the T-Display, SenderOled.cpp for the ESP32-C3.
#ifndef SenderScreen_h
#define SenderScreen_h

#include <DpvTelemetry.h>

void senderScreenBegin();
void senderScreenShow(const DpvTelemetry &reading, bool sent);

#endif
