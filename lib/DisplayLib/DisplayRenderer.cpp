/*
  DisplayRenderer.cpp - ibrary for representing a ccr oxygen DisplayRenderer
  Created by Damien Siviero, 2 July 2020
*/
#include "DisplayRenderer.h"

#define CALIBRATION_SUCCESS_DELAY 5000
#define CALIBRATION_FAILURE_DELAY 2000

#define PPO2_MIN 0.18f
#define PPO2_MID 0.5f
#define PPO2_MAX 1.60f

DisplayRenderer::DisplayRenderer() { }

DisplayRenderer::DisplayRenderer(Adafruit_ST7789* gfx, BottomTimer* bt, Battery* b) {

    _gfx = gfx;   
    _bt = bt; 
    _bat = b; 

    dDepth.setGraphicsDevice(gfx);
    dTime.setGraphicsDevice(gfx);
    dTemp.setGraphicsDevice(gfx);
    dDPVSoc.setGraphicsDevice(gfx);
    dDPVWattHrs.setGraphicsDevice(gfx);
    dDPVWatts.setGraphicsDevice(gfx);
    dDPVRngDist.setGraphicsDevice(gfx);
    dDPVRngMin.setGraphicsDevice(gfx);
    dCompass.setGraphicsDevice(gfx);
    dBatVlt.setGraphicsDevice(gfx);
    dBatPct.setGraphicsDevice(gfx);
}

void DisplayRenderer::setOrientation(bool flipped) {
    uint8_t o = (flipped) ? 1 : 3;
    _gfx->setRotation(o);  
}

void DisplayRenderer::begin(bool flipped, uint8_t pinLightSensor) {
    
    _gfx->init(240, 320);           // Init ST7789 320x240
    //_gfx->begin(0);
    _gfx->fillScreen(COLOUR_BACKGROUND);  
    setOrientation(flipped);    

    _pinLightSensor = pinLightSensor;
    
    // Setup input mode for light sensor pin
    pinMode(pinLightSensor, INPUT);
}

void DisplayRenderer::initialisePWM(uint8_t pin, uint8_t ch, double freq, uint8_t res) {

  _channel = ch;
  _pinPWM = pin;

  // configure LED PWM functionalitites
  ledcSetup(ch, freq, res);

  // attach the channel to the GPIO to be controlled
  ledcAttachPin(pin, ch);
}

void DisplayRenderer::setBrightness() { 
  setBrightness(brightness);
}

// Returns ambient light percentage
uint8_t DisplayRenderer::getAmbientLight() {  
  
  float reading = analogRead(_pinLightSensor); //Read light level
  
  /*
  Serial.print("reading=");
  Serial.print(reading, 2);
  */

  uint8_t pct = (int)(reading / 4095 * 100);
  //float square_ratio = reading / 4095; //Get percent of maximum value (1023)
  //square_ratio = pow(square_ratio, 2.0);
  
  /*
  Serial.print("; pct=");
  Serial.println(pct);
  */
  
  return pct;
}

void DisplayRenderer::setBrightness(DisplayBrightness level) {

/*
  Serial.print("brightness=");
  Serial.println(brightness);
  */

  if (_pinPWM > 0) {
    uint8_t val;

    switch (level) {
      case L100:
        val = 255; break;
      case L75:
        val = 190; break;
      case L50:
        val = 127; break;
      case L25:
        val = 64; break;
      case LNone:
        val = 0; break;
      case LAuto:
      default:
        // TODO: HACK, pct range = 46-100, fudge to 25-100, sensor reading not report below this
        val = map(getAmbientLight(), 25, 100, 25, 255);
        
      /*
      Serial.print("auto=");
      Serial.println(val);
      */
        
        break;
    }
    
    ledcWrite(LED_PWM_CHANNEL, val);

    if (level != LNone) {
      brightness = level;
    }
  }
}

void DisplayRenderer::drawCentreString(const char *buf, int x, int y, int width)
{
    int16_t x1, y1;
    uint16_t w, h;
    _gfx->getTextBounds(buf, x, y, &x1, &y1, &w, &h); //calc width of new string

    int spacer = (width - w) / 2;

    _gfx->setCursor(x + spacer, y + h);
    _gfx->print(buf);

    resetTimeout();
}

void DisplayRenderer::setCursorCentre(const char *buf, int x, int y, int width)
{
    int16_t x1, y1;
    uint16_t w, h;
    _gfx->getTextBounds(buf, x, y, &x1, &y1, &w, &h); //calc width of new string

    int spacer = (width - w) / 2;

    _gfx->setCursor(x + spacer, y + h);
    //_gfx->print(buf);
}

void DisplayRenderer::progress() {
  
  if (_counter > 159) {
    _counter = 1;    
    _gfx->fillRect(0, 237, 320, 2, COLOUR_BACKGROUND);
  }

  int x = (_counter * 2) - 1;

  _gfx->fillRect(x, 237, 2, 2, COLOUR_PROGRESS);

  _counter++;
}

void DisplayRenderer::renderBattery() {

  int x = 0;
  int y = 180;
  int length = 48;

  resetFont();

  BatteryState old = soc;

  // If controller show SoC as load, else display no load
  soc = _bat->getStateOfChargeIncrement(false);

  if (soc != old) {
    
    _gfx->fillRect(x, y, length, length, COLOUR_BACKGROUND);

    switch (soc) {
      case Critical:
        _gfx->drawBitmap(x, y, bmpBatteryCritical, length, length, COLOUR_BATTERY_LOW); break;
      case P00:
      case P11:
        _gfx->drawBitmap(x, y, bmpBattery00, length, length, COLOUR_BATTERY_LOW); break;
      case P25:
        _gfx->drawBitmap(x, y, bmpBattery25, length, length, COLOUR_BATTERY_MID); break;
      case P50:
        _gfx->drawBitmap(x, y, bmpBattery50, length, length, COLOUR_BATTERY_MIDFULL); break;
      case P75:
        _gfx->drawBitmap(x, y, bmpBattery75, length, length, COLOUR_BATTERY_FULL); break;
      case P99:
        _gfx->drawBitmap(x, y, bmpBattery99, length, length, COLOUR_BATTERY_FULL); break;
      case Charging:
        _gfx->drawBitmap(x, y, bmpBatteryCharging, length, length, COLOUR_BATTERY_FULL); break;
    }
  }

  int xLabel = 46;  
  int xVal = 50; 
  y = 200;
  
  _gfx->setFont(&FreeSans12pt7b); 

  char outstr[3];
  char o[9];  
  
  y = 224;
  
  _gfx->setCursor(xLabel, y);
  //_gfx->print("N:");
  //_gfx->setCursor(xPer, y);
  //_gfx->print("%");

  //dtostrf(_bat->voltageNoLoad,3, 1, outstr);

  int p = _bat->getStateOfCharge(false);
    // Limit battery percent to 99 for display
  if (p > 99) p = 99;

  String s;
  s.concat(p);
  s.concat("%");
  s.toCharArray(o, 9);
  
  _gfx->setCursor(xVal, y);
  dBatVlt.setTextColor(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);  
  dBatVlt.print(o); 
  
}

void DisplayRenderer::renderError(ErrorState error)
{
  if (error != None) {
    _gfx->drawBitmap(194, 180, bmpCaution, 48, 48, COLOUR_TEXT_CRITICAL);
  }  
  else
  {
    _gfx->fillRect(194, 180, 48, 48, COLOUR_BACKGROUND);
  }
  
}

void DisplayRenderer::resetTimeout() {
  lastMillis = millis();
  Serial.println("resetTimeout()");
}

void DisplayRenderer::degreeCount() {
  _degrees++;

  if (_degrees == 360) _degrees = 0;
}

void DisplayRenderer::refresh(ErrorState error) {

  resetFont();
  
  setBrightness();
  
    progress();
    
  if (timeout != 0) {

    unsigned long x =  lastMillis + timeout;  

    

/*
    Serial.print("t=");
    Serial.print(timeout);
    Serial.print("x=");
    Serial.print(x);
    Serial.print("; milli=");
    Serial.println(millis());
    */

    // Do nothing if screen timeout = zero
    if(millis() > lastMillis + timeout) {    
      
      //Serial.println("screen blackout");

      // Fill black safety back in case PWM brightness fails (don't want a frozen screen scenario)
      _gfx->fillRect(0, 0, 320, 240, COLOUR_BACKGROUND);

      // Drop brightness to blackout screen and save power
      setBrightness(LNone);
      isTimedOut = true;
      return;
    }    
  }

  isTimedOut = false;

  // Reset brightness after timeout, if auto ambient level will be reset
  setBrightness();

  _gfx->setFont(&FreeSansBold24pt7b);  
  
  int y = 70;
        
  _gfx->setCursor(0, y);
  dDepth.print(_bt->depth, 1);   

  String t = (String)_bt->diveTime.absoluteMinutes;
  t.concat(":");
  t.concat(_bt->diveTime.seconds);

  char time[7];

  

  t.toCharArray(time, 7);

  _gfx->setCursor(114, y);
  dTime.print(time);   


  _gfx->setCursor(224, y);
  dTemp.print(_bt->temperature, 1);   

  y = 150;
    
        
  _gfx->setCursor(0, y);
  dDPVSoc.print("68%");   

  _gfx->setCursor(114, y);
  dDPVWattHrs.print("654");   

  _gfx->setCursor(224, y);
  dDPVWatts.print("102");   
  
  y = 230;
  
  _gfx->setCursor(224, y);
  dCompass.print("260");   


  _gfx->setFont(&FreeSansBold12pt7b);  
  _gfx->setCursor(114, y -20);
  dDPVRngDist.print("2600m");    
  _gfx->setCursor(114, y);
  dDPVRngMin.print("95min");   




    
  renderBattery();

  //error = ErrorState::None;
  //renderError(error);  

  progress();
}

void DisplayRenderer::renderTitles() {
  
  // Reset and clear progress
  _gfx->fillRect(0, 237, 320, 2, COLOUR_BACKGROUND);  
  _counter = 1;

  // Reset battery Soc so new icon gets rendered
  soc = P00;

  // Reset to default font  
  resetFont();

  int y = 4;

  _gfx->setFont(&FreeSans9pt7b);   
  _gfx->setTextColor(COLOUR_TEXT_TITLE, COLOUR_BACKGROUND);
  

  drawCentreString("Depth", 0, y, 100);
  drawCentreString("Time", 110, y, 100);
  drawCentreString("Temp", 220, y, 100);
  
  y = 90;
  
  drawCentreString("DPV SoC", 0, y, 100);
  drawCentreString("DPV wHrs", 110, y, 100);
  drawCentreString("DPV Watts", 220, y, 100);
  
  y = 160;
  
  drawCentreString("DPV Range", 110, y, 100);
  drawCentreString("Compass", 220, y, 100);
}

void DisplayRenderer::resetFont() {  
    _gfx->setTextSize(1);   // Fixes font bug, resets gfx     
}

void DisplayRenderer::renderSplash(char* ver, char* title) {

    _gfx->fillScreen(COLOUR_BACKGROUND);  
    
    resetFont();


    _gfx->setFont(&FreeSans12pt7b); 
    _gfx->setTextColor(COLOUR_TEXT_NORMAL, COLOUR_BACKGROUND);  
    drawCentreString(ver, 0, 140, 320);
    drawCentreString(title, 0, 170, 320);
}