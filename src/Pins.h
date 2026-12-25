// LOLIN D32 Pro with the LOLIN TFT 2.4 shield on its TFT port.
// The port's own pins (TFT_CS 14, TFT_DC 27, TFT_RST 33, TFT_LED 32) come from the board definition.
// A LOLIN32 Lite uses the same pins, set in platformio.ini, apart from the sensors.
#ifndef Pins_h
#define Pins_h

static const int PIN_BUTTON_NEXT = 2;     // Pressed = high
static const int PIN_BUTTON_SELECT = 25;  // Pressed = high. Both use the chip's own pull-down.
// Kept high for the other side of each button, so its wires don't have to share the 3V pin.
// A button wired to 3V works too.
static const int PIN_NEXT_SUPPLY = 15;
static const int PIN_SELECT_SUPPLY = 13;
#ifdef DPV_LOLIN32_LITE  // Has no GPIO 21, and its LED is on 22
static const int PIN_SDA = 16;            // Motion sensor
static const int PIN_SCL = 17;
#else
static const int PIN_SDA = 21;
static const int PIN_SCL = 22;
#endif
#if defined(DPV_SCREEN_ST7789) && !defined(DPV_LOLIN32_LITE)
// The depth sensor board has no pull-ups. These two pins have 10k ones on the D32 Pro, for its microSD
// slot, which must stay empty.
static const int PIN_DEPTH_SDA = 19;
static const int PIN_DEPTH_SCL = 4;
static const int PIN_LORA_MISO = 34;      // Any pin can be an input, and nothing else sends to the handset over SPI
#else  // On the motion sensor's bus: the LOLIN 2.4 screen's cable uses 19, and a LOLIN32 Lite has no pull-ups
static const int PIN_DEPTH_SDA = PIN_SDA;
static const int PIN_DEPTH_SCL = PIN_SCL;
static const int PIN_LORA_MISO = 19;
#endif
static const int PIN_LORA_CS = 26;        // Optional LoRa module, which shares SCK 18 and MOSI 23 with the screen
static const int PIN_BATTERY = 35;        // Through a divider by 2: on the D32 Pro, but added by hand to the LOLIN32 Lite

#endif
