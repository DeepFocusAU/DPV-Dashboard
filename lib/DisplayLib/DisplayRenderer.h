/*
  DisplayRenderer.h - Library for representing a ccr unit DisplayRenderer
  Created by Damien Siviero, 2 July 2020
*/
#ifndef DisplayRenderer_h
#define DisplayRenderer_h

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "Battery.h"
#include "BottomTimer.h"
#include "FlickerFreePrint.h"
#include "Icons.cpp"
#include "CalibrationSettings.h"

#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSans24pt7b.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>


// Colour conversion tool RGB888 to RGB565 http://www.rinkydinkelectronics.com/calc_rgb565.php  
#define COLOUR_TEXT_TITLE 0xAEBF //0x07FF
#define COLOUR_TEXT_NORMAL 0xFFFF
#define COLOUR_TEXT_WARNING 0xF70A
#define COLOUR_TEXT_CRITICAL 0xF800
#define COLOUR_TEXT_SUCCESS 0x07E0
#define COLOUR_BACKGROUND 0x0000
#define COLOUR_PROGRESS 0xC618
#define COLOUR_SOLENOID 0xC618


#define COLOUR_BATTERY_LOW 0xF800
#define COLOUR_BATTERY_MID 0xF70A
#define COLOUR_BATTERY_MIDFULL 0x07E0
#define COLOUR_BATTERY_FULL 0x07E0


/*
// Pass 8-bit (each) R,G,B, get back 16-bit packed color
uint16_t Adafruit_ILI9341_AS::color565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
*/

#define LED_PWM_FREQUENCY 5000
#define LED_PWM_CHANNEL 0
#define LED_PWM_RESOLUTION 8

class DisplayRenderer 
{   
  public:
    DisplayRenderer();
    DisplayRenderer(Adafruit_ST7789* gfx, BottomTimer* bt, Battery* bat);
   
    void refresh(ErrorState error);
    void begin(bool flipped, uint8_t pinLightSensor);
    void renderTitles();
    void renderSplash(char* ver, char* title);
    void renderBattery();
    void setOrientation(bool flipped);
    void resetTimeout();
    unsigned long timeout;
    bool reset;    
    bool isTimedOut;  
      
    void initialisePWM(uint8_t pin, uint8_t channel, double freq, uint8_t res);  
    void setBrightness();
    void setBrightness(DisplayBrightness level);
     
  private:

    void degreeCount();
    void progress();
    void resetFont();
    void renderError(ErrorState error);
    void drawCentreString(const char *buf, int x, int y, int width);
    void setCursorCentre(const char *buf, int x, int y, int width);
    uint8_t getAmbientLight();

    DisplayBrightness brightness;
    uint8_t _channel;
    uint8_t _pinPWM;
    uint8_t _pinLightSensor;
    uint32_t lastMillis = 0;
    BottomTimer *_bt;
    Battery *_bat;
    int _counter = 1; 
    int _degrees = 0; 
    Adafruit_ST7789 *_gfx;
    Adafruit_GFX *h;    
    BatteryState soc = P00;

    FlickerFreePrint dDepth = FlickerFreePrint(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);
    FlickerFreePrint dTime = FlickerFreePrint(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);
    FlickerFreePrint dTemp = FlickerFreePrint(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);


    FlickerFreePrint dDPVSoc = FlickerFreePrint(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);
    FlickerFreePrint dDPVWatts = FlickerFreePrint(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);
    FlickerFreePrint dDPVWattHrs = FlickerFreePrint(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);

    FlickerFreePrint dDPVRngDist = FlickerFreePrint(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);
    FlickerFreePrint dDPVRngMin = FlickerFreePrint(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);
    FlickerFreePrint dCompass = FlickerFreePrint(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);

    FlickerFreePrint dBatVlt = FlickerFreePrint(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);
    FlickerFreePrint dBatPct = FlickerFreePrint(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);
};

#endif
