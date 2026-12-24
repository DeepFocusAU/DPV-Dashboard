#include "DpvPanel.h"

static uint32_t hashRow(const uint16_t *p, int length) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < length; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

void DpvPanel::show(Canvas &strip) {
  _tft.startWrite();
  for (int y = strip.top(); y < min(strip.bottom(), _height); y++) {
    uint16_t *row = strip.row(y);
    uint32_t h = hashRow(row, _width);
    if (_drawn[y] && h == _rowHash[y] && y != _refresh) continue;
    _rowHash[y] = h;
    _drawn[y] = true;
    _tft.setAddrWindow(0, y, _width, 1);
    _tft.writePixels(row, _width);
  }
  _tft.endWrite();
  if (strip.bottom() >= _height) _refresh = (_refresh + 1) % _height;  // One a page, so a few seconds for all
}
