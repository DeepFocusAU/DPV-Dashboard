/*
  Canvas.h - 320x240 off-screen drawing with anti-aliased text and shapes.

  Frames are drawn here and then copied to the panel, so nothing flickers and no
  old digits are left behind. A canvas can cover just a strip of the screen: draw
  the same page into each strip in turn to use less memory.

  Has no Arduino dependency, which lets the interface run on a PC for tests and
  screenshots (see tools/ui-preview).
*/
#ifndef Canvas_h
#define Canvas_h

#include <stddef.h>
#include <stdint.h>

struct Glyph {
  uint32_t offset;
  uint8_t width;
  uint8_t height;
  int8_t left;
  int8_t top;  // From the baseline, negative is up
  uint8_t advance;
};

struct Font {
  const uint8_t *data;
  const Glyph *glyphs;  // Characters 32 to 127, where 127 is the degree sign
  uint8_t capHeight;
};

// From the largest: capitals 57, 44, 39, 35, 31, 28, 24, 19, 14 and 10 high. The first six
// are bold and only have digits and . : -
extern const Font fontGiant;
extern const Font fontHero;
extern const Font fontBig;
extern const Font fontTall;
extern const Font fontMiddle;
extern const Font fontFigure;
extern const Font fontLarge;
extern const Font fontTitle;  // Bold
extern const Font fontBody;
extern const Font fontSmall;
extern const Font fontHeading;  // Bold, only the letters N, E, S and W
extern const Font fontCardinal;  // Bold too, as large as fontLarge, for figures, the same letters, C, F and degrees
extern const Font fontRose;      // Bold digits and %, the size of fontBody

typedef uint16_t Ink;  // RGB565, as sent to the panel
constexpr Ink rgb(int r, int g, int b) { return (Ink)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
static const Ink INK_BLACK = 0;
static const Ink INK_WHITE = 0xFFFF;             // Values
static const Ink INK_GREY = rgb(170, 170, 170);  // The smaller marks of the compass
static const Ink INK_LABEL = rgb(104, 184, 255); // Labels
static const Ink INK_DIM = rgb(48, 58, 70);      // Lines and empty bars
static const Ink INK_GREEN = rgb(56, 224, 112);  // Good
static const Ink INK_AMBER = rgb(255, 176, 0);   // Warning
static const Ink INK_YELLOW = rgb(255, 232, 0);  // Locked heading
static const Ink INK_RED = rgb(255, 48, 40);     // Alarm
static const Ink INK_SKY = rgb(16, 88, 184);
static const Ink INK_GROUND = rgb(128, 72, 24);

enum Align { AlignLeft, AlignCentre, AlignRight };

class Canvas {
  public:
    static const int WIDTH = 320;
    static const int HEIGHT = 240;

    // pixels holds WIDTH * height values, for the rows from top down
    Canvas(uint16_t *pixels, int top, int height) : _pixels(pixels), _top(top), _bottom(top + height) {}

    int top() const { return _top; }
    int bottom() const { return _bottom; }

    void clear();
    // Limits drawing to columns from left up to right
    void clipColumns(int left, int right) { _left = left; _right = right; }
    void clipNone() { clipColumns(0, WIDTH); }
    // Whether any of these rows are in this strip. Worth asking before working out what to draw.
    bool shows(int from, int to) const { return to >= _top && from < _bottom; }
    void fillRect(int x, int y, int w, int h, Ink ink);
    void roundRect(int x, int y, int w, int h, float radius, Ink ink);
    void line(float x0, float y0, float x1, float y1, float width, Ink ink);
    void ring(float cx, float cy, float radius, float width, Ink ink);
    // Artificial horizon disc. pitchPixels moves the horizon down when positive.
    void horizon(float cx, float cy, float radius, float rollDegrees, float pitchPixels, Ink sky, Ink ground);

    // y is the top of the capital letters. Returns the width drawn.
    int text(int x, int y, const char *s, const Font &font, Ink ink, Align align = AlignLeft);
    static int textWidth(const char *s, const Font &font);

    uint16_t *row(int y) { return _pixels + (y - _top) * WIDTH; }

  private:
    void blend(int x, int y, Ink ink, float coverage) { mix(x, y, ink, (int)(coverage * 32 + 0.5f)); }
    static void mixInto(uint16_t &p, Ink ink, int a);  // a of 32
    void mix(int x, int y, Ink ink, int amount);  // Of 32
    uint16_t *_pixels;
    int _top;
    int _bottom;
    int _left = 0;
    int _right = WIDTH;
};

#endif
