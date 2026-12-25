// LOLIN D32 Pro with the LOLIN TFT 2.4 shield on its TFT port.
// The port's own pins (TFT_CS 14, TFT_DC 27, TFT_RST 33, TFT_LED 32) come from the board definition.
// A LOLIN32 Lite uses the same pins, set in platformio.ini, apart from the sensors.
#ifndef Pins_h
#define Pins_h

static const int PIN_BUTTON_NEXT = 2;     // Pressed = high
static const int PIN_BUTTON_SELECT = 25;  // Pressed = high. Both use the chip's own pull-down.
#ifdef DPV_LOLIN32_LITE  // Has no GPIO 21, and its LED is on 22
static const int PIN_SDA = 16;            // Depth and motion sensors
static const int PIN_SCL = 17;
#else
static const int PIN_SDA = 21;
static const int PIN_SCL = 22;
#endif
static const int PIN_LORA_CS = 26;        // Optional LoRa module, which shares SCK 18, MISO 19 and MOSI 23
static const int PIN_BATTERY = 35;        // Through a divider by 2: on the D32 Pro, but added by hand to the LOLIN32 Lite

#endif
