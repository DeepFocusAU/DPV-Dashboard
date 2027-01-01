/*
  DpvPanel.h - Copies a Canvas to an Adafruit SPI colour screen, sending only
  the parts of rows that changed since last time.
*/
#ifndef DpvPanel_h
#define DpvPanel_h

#include <Adafruit_SPITFT.h>
#include <Canvas.h>

class DpvPanel {
  public:
    // Shows the top left width x height part of the page
    DpvPanel(Adafruit_SPITFT &tft, int width, int height) : _tft(tft), _width(width), _height(height) {}
    void show(Canvas &strip);  // At most MOST_ROWS high
    void redrawAll() { memset(_drawn, 0, sizeof(_drawn)); }  // After changing rotation

    static const int MOST_ROWS = 40;

  private:
    static const int PARTS = 8;  // Of a row, each checked for changes

    // The range of parts to send, or first == end for none
    struct Change {
      uint8_t first;
      uint8_t end;
    };
    Change changed(const uint16_t *row, int y);

    Adafruit_SPITFT &_tft;
    int _width;
    int _height;
    bool _drawn[Canvas::HEIGHT] = {};
    uint32_t _hash[Canvas::HEIGHT][PARTS];
    int _refresh = 0;  // Row sent next even if it is the same, in case the screen lost it
};

#endif
