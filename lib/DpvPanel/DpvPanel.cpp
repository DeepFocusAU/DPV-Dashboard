// Speed matters more than size here
#pragma GCC optimize("O2")
#include "DpvPanel.h"

static uint32_t hashPixels(const uint16_t *p, int length) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < length; i += 2) {
    h = (h ^ (p[i] | (uint32_t)p[i + 1] << 16)) * 16777619u;
    // Multiplying only carries changes upwards. Without this, two changes near the
    // top could cancel out, and the row would not be sent.
    h ^= h >> 15;
  }
  return h;
}

DpvPanel::Change DpvPanel::changed(const uint16_t *row, int y) {
  const int width = Canvas::WIDTH / PARTS;
  Change c = {PARTS, 0};
  for (int i = 0; i < PARTS; i++) {
    uint32_t h = hashPixels(row + i * width, width);
    if (_drawn[y] && h == _hash[y][i] && y != _refresh) continue;
    _hash[y][i] = h;
    if (c.first == PARTS) c.first = i;
    c.end = i + 1;
  }
  _drawn[y] = true;
  if (c.end == 0) c.first = 0;
  return c;
}

void DpvPanel::show(Canvas &strip) {
  Change changes[MOST_ROWS];
  const int top = strip.top(), bottom = min(strip.bottom(), _height);
  for (int y = top; y < bottom; y++) changes[y - top] = changed(strip.row(y), y);

  _tft.startWrite();
  for (int y = top; y < bottom;) {
    Change c = changes[y - top];
    if (c.first == c.end) {
      y++;
      continue;
    }
    // Rows that follow on share one window, as setting it takes as long as sending much of a row
    int end = y + 1;
    for (; end < bottom && changes[end - top].first != changes[end - top].end; end++) {
      c.first = min(c.first, changes[end - top].first);
      c.end = max(c.end, changes[end - top].end);
    }
    int left = c.first * Canvas::WIDTH / PARTS, right = min(c.end * Canvas::WIDTH / PARTS, _width);
    if (right > left) {
      _tft.setAddrWindow(left, y, right - left, end - y);
      if (right - left == Canvas::WIDTH) _tft.writePixels(strip.row(y), Canvas::WIDTH * (end - y));
      else
        for (int r = y; r < end; r++) _tft.writePixels(strip.row(r) + left, right - left);
    }
    y = end;
  }
  _tft.endWrite();
  if (strip.bottom() >= _height) _refresh = (_refresh + 1) % _height;  // One a page, so a few seconds for all
}
