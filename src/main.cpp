#include <Arduino.h>
#include <esp_system.h>
#include <EEPROM.h>
#include "Battery.h"
#include "BottomTimer.h"
#include "DisplayRenderer.h"
#include "CalibrationSettings.h"
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h> // Hardware-specific library for ST7735
#include <Adafruit_ST7789.h>


//#include "Icons.cpp"

#include <IoAbstractionWire.h>
#include "ccrMenu_menu.h"

/*
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSans24pt7b.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
*/

 /*
#define TFT_CS 14 //for D32 Pro
#define TFT_DC 27 //for D32 Pro
#define TFT_RST 33 //for D32 Pro
#define TS_CS 12 //for D32 Pro
*/

// Lolin32 D32 Pro
#define WIRE_SDA_PIN 21 
#define WIRE_SCL_PIN 22
#define LIGHT_SENSOR_PIN 33

#define BATTERY_VDIV_MULTIPLIER 2.0f // Voltage divider multiplier
#define BATTERY_PIN 35
#define BATTERY_CELL_COUNT 1

/* 
Power Consumpotion Specs

Blank display, 0.30w (1.5w solenoid firing - no gas) - default CPU, 0.30w @ 80 freq
Standard display, 0.60w (2.09w solenoid firing - no gas)
*/
 

// then we setup the IO expander that the also set up in the designer for input.
IoAbstractionRef io8574 = ioUsingArduino(); //ioFrom8574(0x20, 0); // on addr 0x20 and interrupt pin 0
CcrSettings cs;
Battery bat(BATTERY_PIN, BATTERY_VDIV_MULTIPLIER, BATTERY_CELL_COUNT);

BatteryState soc = P00;
volatile ErrorState systemError = None;

BottomTimer bt;

#define DISPLAY_LED_PIN 13

#define LED_PWM_FREQUENCY 5000
#define LED_PWM_CHANNEL 0
#define LED_PWM_RESOLUTION 8

#define LIGHT_SENSOR_PIN 33



//Adafruit_ILI9341 gfx(TFT_CS, TFT_DC, TFT_RST);

Adafruit_ST7789 gfx(TFT_CS, TFT_DC, TFT_RST);

DisplayRenderer disp(&gfx, &bt, &bat);

//bool reset;

// Sequence of memory addresses important for in overun?
#define EEPROM_ADDRESS_STATE 0
#define EEPROM_ADDRESS_CALIBTRATION_SETTINGS 1
#define EEPROM_ADDRESS_CONTROLLER_SETTINGS 2

// Menu button pins
#define BUTTON_PIN_UP 15  // Not used, but reserve pin
#define BUTTON_PIN_DOWN 2
#define BUTTON_PIN_OK 34

#define MENU_TIMEOUT 5
#define MENU_CONFIGURATION_TIMEOUT 120000 // 2 min

// Set watchdown timer to 20 seconds, allow ample time for loop and calibration completion
#define wdtTimeout 20000  //time in ms to trigger the watchdog
hw_timer_t *timer = NULL;
volatile bool watchDogTripped;

// IRAM_ATTR local calls only, no serial.print
void IRAM_ATTR watchdogTimeout() {   
    watchDogTripped = true;
}

//
// this is the function called by the renderer every 1/5 second once the display is
// taken over, we pass this function to takeOverDisplay below.
//
void customLoop(unsigned int encoderValue, RenderPressMode clicked) { 
  
  //timerWrite(timer, 0); //reset timer (feed watchdog)
  
  // Hide configuration submenu to prevent in water calibration
  menuConfiguration.setVisible(millis() < MENU_CONFIGURATION_TIMEOUT);

  //long b = millis();
  
  if (disp.reset) {    
    //disp.reset = false;
    gfx.fillScreen(ILI9341_BLACK);  

    
    Serial.println("OnExit reset");
    disp.renderTitles();
  }

  // We are told when the button is pressed in by the boolean parameter.
  // When the button is clicked, we give back to the menu..
  if(clicked) {
    // Enter menu system
    renderer.giveBackDisplay();
  }
  else {      
    // TODO: add read delay to no burden battery too much
    bat.read(false);

    //Serial.println(bat.voltageNoLoad);
    
   
    bt.read();

    
    //Serial.print(".");

    // no error tripped
    systemError == ErrorState::None;
    
    if (watchDogTripped) {
      Serial.println("WatchDog Error");
      systemError = WatchDog;
    }
    
    //Serial.print("r2: ");
    //Serial.println(millis() - b);
    disp.refresh(systemError);

    if (disp.reset) {    
      disp.reset = false;      
      disp.renderTitles();
    }
    
    taskManager.runLoop();
  }
  
  //Serial.print("r3: ");
  //Serial.println(millis() - b);
}

//
// We have an option on the menu to take over the display, this function is called when that
// option is chosen.
//
void CALLBACK_FUNCTION onTakeOverDisplay(int /*id*/) {
    // in order to take over rendering onto the display we just request the display
    // at which point tcMenu will stop rendering until the display is "given back".
    // Don't forget that LiquidCrystalIO uses task manager and things can be happening
    // in the background. Always ensure all operations with the LCD occur on the rendering
    // call back.

    renderer.takeOverDisplay(customLoop);
}

void startupTest() {

  // Test something...

}  


void saveSettings() {
  
    EEPROM.write(EEPROM_ADDRESS_STATE, 1);
    EEPROM.put(EEPROM_ADDRESS_CALIBTRATION_SETTINGS, cs);
    EEPROM.commit();
}

void setMenuDisplayTimeOut(uint32_t duration) {

  uint32_t val;

  switch (duration) {
    case 3600000:
      val = 5; break;
    case 1800000:
      val = 4; break;
    case 600000:
      val = 3; break;
    case 300000:
      val = 2; break;
    case 60000:
      val = 1; break;
    case 0: // None
    default:
      val = 0; break;
  }

  menuDisplayTimeOut.setCurrentValue(val, true);
}

void CALLBACK_FUNCTION onDisplayTimeOut(int id) {
      
  switch (menuDisplayTimeOut.getCurrentValue()) {
    case 5:
      disp.timeout = 3600000; break;   // 60min
    case 4:
      disp.timeout = 1800000; break; // 30min
    case 3:
      disp.timeout = 600000; break;  // 10min
    case 2:
      disp.timeout = 300000; break;  // 5min
    case 1:
      disp.timeout = 60000; break;   // 1min
    case 0:
    default:
      disp.timeout = 0; break;
  }

  cs.displayTimeout = disp.timeout;

  saveSettings();

  Serial.println("onDisplayTimeOut");
  Serial.println(disp.timeout);
}
 
void setMenuFlipScreen(bool flipped) {
  menuConfigurationFlipScreen.setCurrentValue(flipped, true);
}

void CALLBACK_FUNCTION onFlipScreen(int id) {

  cs.flipScreen = (bool)menuConfigurationFlipScreen.getCurrentValue();
  disp.setOrientation(cs.flipScreen);

  saveSettings();

  // Exit menu of flip screen to reset menu orientation
  onExit(-1);

  Serial.print("menu_onFlipScreen: ");  
  Serial.println(cs.flipScreen);
}

void CALLBACK_FUNCTION onExit(int id) {
  disp.reset = true;
  renderer.takeOverDisplay(customLoop);
}

void setMenuDisplayBrightness(DisplayBrightness b) {
   
  uint8_t val;

  switch (b) {
    case L100:
      val = 4; break;
    case L75:
      val = 3; break;
    case L50:
      val = 2; break;
    case L25:
      val = 1; break;
    case LAuto:
    default:
      val = 0; break;
  }

  menuDisplayBrightness.setCurrentValue(val, true);
}


void CALLBACK_FUNCTION onSetPoint(int id) { }
void CALLBACK_FUNCTION onSolenoidOffTime(int id) { }
void CALLBACK_FUNCTION onCalibrate(int id) { }
void CALLBACK_FUNCTION onCalGasChange(int id) { }
void CALLBACK_FUNCTION onMode(int id) { }


void CALLBACK_FUNCTION onDisplayBrightness(int id) {

  DisplayBrightness b;

  switch (menuDisplayBrightness.getCurrentValue()) {
    case 4:
      b = L100; break;
    case 3:
      b = L75; break;
    case 2:
      b = L50; break;
    case 1:
      b = L25; break;
    case 0:
    default:
      b = LAuto; break;
  }

  disp.setBrightness(b);
  cs.displayBrighness = b;

  saveSettings();

  Serial.print("menu_brightness: ");  
  Serial.println(cs.displayBrighness);
}

void loadSettings()
{
  EEPROM.begin(1000);
  
  Serial.println("load settings...");
    
  if (EEPROM.read(EEPROM_ADDRESS_STATE) != 255) {   

    //CalibrationSettings cs;

    EEPROM.get(EEPROM_ADDRESS_CALIBTRATION_SETTINGS, cs); 
    
    Serial.println("gettin from eeprom...");                 
                 
    Serial.print("flipScreen=");
    Serial.print(cs.flipScreen);
    Serial.print(";timeout=");
    Serial.println(cs.displayTimeout);  
    Serial.print(";brightness=");
    Serial.println(cs.displayBrighness);  

    disp.setOrientation(cs.flipScreen);
    setMenuFlipScreen(cs.flipScreen);

    disp.timeout = cs.displayTimeout;  
    setMenuDisplayTimeOut(disp.timeout);    

    disp.setBrightness(cs.displayBrighness);  
    setMenuDisplayBrightness(cs.displayBrighness);   

    disp.setBrightness(DisplayBrightness::L100) ;

  }
  else {        
    Serial.println("calbiration needed...");

    // Set calibration error to force calibration
    systemError = Calibration;
  }
}

void onOKPress(pinid_t key, bool heldDown) {

  disp.resetTimeout();

  // If timed out, show screen on refresh
  if (disp.isTimedOut) {    
    disp.setBrightness();
  }

  Serial.println("onOkPress");
}

void onDownPress(pinid_t key, bool heldDown) {

  disp.resetTimeout();

  if (disp.isTimedOut) {
    disp.reset = true;
    disp.setBrightness();
  } 
  else {
    
  }
  

    // TODO: wake up if in sleep
  Serial.println("onDownPress");
}



void setup() {  

  // Slow CPU frequency down to save power
  setCpuFrequencyMhz(80);
  
  /*
  // Setup atchdog timer
  timer = timerBegin(0, 80, true);                      //timer 0, div 80
  timerAttachInterrupt(timer, &watchdogTimeout, true);  //attach callback
  timerAlarmWrite(timer, wdtTimeout, false);            //set time in us
  timerAlarmEnable(timer);                              //enable interrupt
  */

  Serial.begin(115200);
  
  disp.initialisePWM(DISPLAY_LED_PIN, LED_PWM_CHANNEL, LED_PWM_FREQUENCY, LED_PWM_RESOLUTION);
  
  // Set I2C pins for ESP32
  Wire.begin(WIRE_SDA_PIN, WIRE_SCL_PIN);

  loadSettings();

  bt.init();
  bt.timerStart();
  

  disp.begin(cs.flipScreen, LIGHT_SENSOR_PIN);

 //   Serial.print("gfx.init");
  //gfx.setRotation(1);
  //disp.setBrightness(LAuto);
  //disp.renderSplash('0.1'), "Fingers Crossed");
  
//    Serial.print("disp.renderSplash");
  
  
    //startupTest();

  // Set reset timeout for the menu to disappear 
  renderer.setResetIntervalTimeSeconds(MENU_TIMEOUT);

  // When the renderer times out and is about to reset to main menu, you can get a callback.
  // For example if the menu should only be displayed during configuration.
  //
  // Call BEFORE setupMenu to ensure it takes effect immediately, call AFTER setupMenu if you
  // want to start in menu mode, but then apply the reset handler from that point onwards.
  
  renderer.setResetCallback([] {
      disp.reset = true;
      renderer.takeOverDisplay(customLoop);
  });
  
  setupMenu();
  
  switches.initialiseInterrupt(io8574, false);  
  taskManager.addInterrupt(switches.getIoAbstraction(), BUTTON_PIN_OK, CHANGE);
  taskManager.addInterrupt(switches.getIoAbstraction(), BUTTON_PIN_DOWN, CHANGE);
  
  // Ignore up pin
  menuMgr.initForUpDownOk(&renderer, &menuSetPoint, BUTTON_PIN_DOWN, BUTTON_PIN_UP, BUTTON_PIN_OK);
  
  //menuMgr.initForUpDownOk(&renderer, &menuSetPoint, 2, 15, 34);
  
  Serial.print("menuMgr.initForUpDownOk");
  
  //TODO: fix bug, can't seem to call 
  //switches.onRelease(BUTTON_PIN_DOWN, onDownPress); 

  switches.addSwitch(BUTTON_PIN_OK, onOKPress); 
  switches.addSwitch(BUTTON_PIN_DOWN, onDownPress); 
}

void loop() {
  taskManager.runLoop();
}