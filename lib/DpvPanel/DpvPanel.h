/*
  DpvPanel.h - Copies a Canvas to an Adafruit SPI colour screen, sending only
  the rows that changed since last time.
*/
#ifndef DpvPanel_h
#define DpvPanel_h

#include <Adafruit_SPITFT.h>
#include <Canvas.h>

class DpvPanel {
  public:
    // Shows the top left width x height part of the page
    DpvPanel(Adafruit_SPITFT &tft, int width, int height) : _tft(tft), _width(width), _height(height) {}
    void show(Canvas &strip);
    void redrawAll() { memset(_drawn, 0, sizeof(_drawn)); }  // After changing rotation

  private:
    Adafruit_SPITFT &_tft;
    int _width;
    int _height;
    bool _drawn[Canvas::HEIGHT] = {};
    uint32_t _rowHash[Canvas::HEIGHT];
    int _refresh = 0;  // Row sent next even if it is the same, in case the screen lost it
};

#endif
