// The page is drawn again for each strip, so the shapes below work out which
// pixels a row needs before looking at any. Speed matters more than size here.
#pragma GCC optimize("O2")
#include "Canvas.h"
#include <math.h>
#include <string.h>

static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static int maxInt(int a, int b) { return a > b ? a : b; }
static int minInt(int a, int b) { return a < b ? a : b; }

void Canvas::clear() { memset(_pixels, 0, (_bottom - _top) * WIDTH * sizeof(uint16_t)); }

inline void Canvas::mixInto(uint16_t &p, Ink ink, int a) {
  if (a >= 32) {
    p = ink;
    return;
  }
  int r = p >> 11, g = (p >> 5) & 63, b = p & 31;
  r += ((ink >> 11) - r) * a / 32;
  g += (((ink >> 5) & 63) - g) * a / 32;
  b += ((ink & 31) - b) * a / 32;
  p = (uint16_t)(r << 11 | g << 5 | b);
}

void Canvas::mix(int x, int y, Ink ink, int a) {
  if (x < _left || y < _top || x >= _right || y >= _bottom || a <= 0) return;
  mixInto(_pixels[(y - _top) * WIDTH + x], ink, a);
}

void Canvas::fillRect(int x, int y, int w, int h, Ink ink) {
  int x0 = maxInt(x, _left), x1 = minInt(x + w, _right);
  for (int r = maxInt(y, _top); r < minInt(y + h, _bottom); r++) {
    uint16_t *p = row(r);
    for (int i = x0; i < x1; i++) p[i] = ink;
  }
}

void Canvas::roundRect(int x, int y, int w, int h, float radius, Ink ink) {
  if (w <= 0 || h <= 0 || y >= _bottom || y + h <= _top) return;
  radius = fminf(radius, fminf(w, h) / 2.0f);
  int corner = (int)ceilf(radius);
  fillRect(x + corner, y, w - 2 * corner, h, ink);
  fillRect(x, y + corner, corner, h - 2 * corner, ink);
  fillRect(x + w - corner, y + corner, corner, h - 2 * corner, ink);
  for (int j = 0; j < corner; j++) {
    bool upper = y + j >= _top && y + j < _bottom;
    bool lower = y + h - 1 - j >= _top && y + h - 1 - j < _bottom;
    if (!upper && !lower) continue;
    for (int i = 0; i < corner; i++) {
      float dx = radius - (i + 0.5f), dy = radius - (j + 0.5f);
      float c = clamp01(radius - sqrtf(dx * dx + dy * dy) + 0.5f);
      blend(x + i, y + j, ink, c);
      blend(x + w - 1 - i, y + j, ink, c);
      blend(x + i, y + h - 1 - j, ink, c);
      blend(x + w - 1 - i, y + h - 1 - j, ink, c);
    }
  }
}

void Canvas::line(float x0, float y0, float x1, float y1, float width, Ink ink) {
  const float half = width / 2;
  const int top = maxInt((int)floorf((y0 < y1 ? y0 : y1) - half - 1), _top);
  const int bottom = minInt((int)ceilf((y0 < y1 ? y1 : y0) + half + 1), _bottom - 1);
  if (top > bottom) return;  // Most lines, as each is asked for again in every strip
  const int left = maxInt((int)floorf((x0 < x1 ? x0 : x1) - half - 1), 0);
  const int right = minInt((int)ceilf((x0 < x1 ? x1 : x0) + half + 1), WIDTH - 1);

  float ux = x1 - x0, uy = y1 - y0;
  const float length = sqrtf(ux * ux + uy * uy);
  if (length > 0) { ux /= length; uy /= length; }
  const bool slanted = fabsf(uy) > 0.001f;
  const float slope = slanted ? ux / uy : 0, side = slanted ? (half + 1.5f) / fabsf(uy) : 0;  // A pixel more than needed
  for (int y = top; y <= bottom; y++) {
    const float py = y + 0.5f - y0;
    int from = left, to = right;
    if (slanted) {  // Where the line crosses this row
      const float middle = py * slope + x0;
      if (middle - side > from) from = (int)(middle - side);
      if (middle + side < to) to = (int)(middle + side) + 1;
    }
    for (int x = from; x <= to; x++) {
      const float px = x + 0.5f - x0;
      const float along = px * ux + py * uy;
      float distance;
      if (along >= 0 && along <= length && length > 0) {
        distance = fabsf(px * uy - py * ux);
      } else {  // Round ends. The root is slow on the ESP32, and only they need it.
        const float ex = along > 0 ? px - ux * length : px, ey = along > 0 ? py - uy * length : py;
        const float squared = ex * ex + ey * ey;
        if (squared >= (half + 0.5f) * (half + 0.5f)) continue;
        distance = sqrtf(squared);
      }
      if (distance < half + 0.5f) blend(x, y, ink, clamp01(half + 0.5f - distance));
    }
  }
}

void Canvas::ring(float cx, float cy, float radius, float width, Ink ink) {
  float outer = radius + width / 2 + 0.5f, inner = radius - width / 2 - 0.5f;
  for (int y = maxInt((int)(cy - outer), _top); y <= minInt((int)(cy + outer), _bottom - 1); y++) {
    float dy = y + 0.5f - cy;
    // The empty middle of this row, a pixel less than it could be
    float gap = inner > 0 && dy * dy < inner * inner ? sqrtf(inner * inner - dy * dy) - 1 : 0;
    int gapFrom = (int)ceilf(cx - gap), gapTo = (int)floorf(cx + gap) - 1;
    float side = outer * outer > dy * dy ? sqrtf(outer * outer - dy * dy) + 1 : 1;  // A pixel more than needed
    for (int x = maxInt((int)(cx - side), 0); x <= (int)(cx + side); x++) {
      if (gap > 1 && x == gapFrom && gapTo > x) x = gapTo;
      float dx = x + 0.5f - cx;
      float dSq = dx * dx + dy * dy;
      if (dSq > outer * outer || (inner > 0 && dSq < inner * inner)) continue;
      blend(x, y, ink, clamp01(width / 2 + 0.5f - fabsf(sqrtf(dSq) - radius)));
    }
  }
}

void Canvas::horizon(float cx, float cy, float radius, float rollDegrees, float pitchPixels, Ink sky, Ink ground) {
  // Right side down tilts the outside world the other way
  float a = -rollDegrees * 0.01745329f;
  float nx = -sinf(a), ny = cosf(a);
  for (int y = maxInt((int)(cy - radius), _top); y <= minInt((int)(cy + radius), _bottom - 1); y++) {
    float dy = y + 0.5f - cy;
    if (dy * dy > radius * radius) continue;
    float side = sqrtf(radius * radius - dy * dy);
    uint16_t *p = row(y);
    int first = maxInt((int)ceilf(cx - side - 0.5f), _left), last = minInt((int)floorf(cx + side - 0.5f), _right - 1);
    const float start = dy * ny - pitchPixels;
    for (int x = first; x <= last; x++) {
      float below = (x + 0.5f - cx) * nx + start;
      p[x] = below > 0 ? ground : sky;
      if (below > -2 && below < 2) blend(x, y, INK_WHITE, clamp01(1.5f - fabsf(below)));
    }
  }
}

int Canvas::textWidth(const char *s, const Font &font) {
  int w = 0;
  for (; *s; s++) {
    uint8_t c = (uint8_t)*s;
    if (c >= 32 && c <= 127) w += font.glyphs[c - 32].advance;
  }
  return w;
}

// Of 32, for each of the 16 shades in a font. Dividing is slow on the ESP32.
static const uint8_t SHADES[] = {0, 2, 4, 6, 9, 11, 13, 15, 17, 19, 21, 23, 26, 28, 30, 32};

int Canvas::text(int x, int y, const char *s, const Font &font, Ink ink, Align align) {
  int width = textWidth(s, font);
  if (align == AlignCentre) x -= width / 2;
  if (align == AlignRight) x -= width;
  int baseline = y + font.capHeight;
  if (y - font.capHeight >= _bottom || baseline + font.capHeight <= _top) return width;
  for (; *s; s++) {
    uint8_t c = (uint8_t)*s;
    if (c < 32 || c > 127) continue;
    const Glyph &g = font.glyphs[c - 32];
    const uint8_t *data = font.data + g.offset;
    int first = maxInt(_top - (baseline + g.top), 0), last = minInt(_bottom - (baseline + g.top), g.height);
    const int left = x + g.left;
    const int from = maxInt(_left - left, 0), to = minInt(_right - left, g.width);
    for (int gy = first; gy < last; gy++) {
      uint16_t *p = row(baseline + g.top + gy) + left + from;
      int i = gy * g.width + from;
      for (int gx = from; gx < to; gx++, i++, p++) {
        const uint8_t v = (i & 1) ? (data[i >> 1] & 15) : (data[i >> 1] >> 4);
        if (v == 15) *p = ink;
        else if (v) mixInto(*p, ink, SHADES[v]);
      }
    }
    x += g.advance;
  }
  return width;
}
