// Two buttons, checked every 5 ms in the background so no press is missed
// while the screen is being drawn.
#ifndef Buttons_h
#define Buttons_h

#include <DpvUi.h>

void buttonsBegin();
bool buttonsTake(UiEvent &event);

#endif
