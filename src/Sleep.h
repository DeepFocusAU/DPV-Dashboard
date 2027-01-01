/*
  Sleep.h - Deep sleep, until NEXT and SELECT are pressed together.
*/
#ifndef Sleep_h
#define Sleep_h

// Call first in setup(): the screen's pins are held still during sleep
void sleepReleasePins();
// Does not return: waking up is a restart. The screen must already be asleep.
void sleepUntilBothButtons();

#endif
