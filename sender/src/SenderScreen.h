// Status on the T-Display's built in 240x135 screen, for bench testing
#ifndef SenderScreen_h
#define SenderScreen_h

#include <DpvTelemetry.h>

void senderScreenBegin();
void senderScreenShow(const DpvTelemetry &reading, bool sent);

#endif
