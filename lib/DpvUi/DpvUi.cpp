#include "DpvUi.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const uint32_t MENU_IDLE_MS = 60000;
static const char *const ITEM_NAMES[DpvUi::ItemCount] = {
    "Dive mode", "Simulator", "Pair DPV", "Reset charge count", "Battery capacity", "Use, single", "Use, doubles",
    "Water", "Compass", "Brightness", "Screen off after", "Flip screen", "Back"};

UiActions DpvUi::handle(UiEvent event, DpvSettings &settings, const DpvModel &model, uint32_t now) {
  UiActions actions;
  _lastEventAt = now;

  if (!_inMenu) {
    if (event == UiNext) _page = (Page)((_page + 1) % PageCount);
    if (event == UiSelect) {
      _page = PageSettings;
      _inMenu = true;
      _item = ItemDiveMode;
    }
    return actions;
  }

  if (event != UiSelect) {
    _confirming = false;
    if (_editing) step(model);
    else _item = (Item)((_item + 1) % ItemCount);
    return actions;
  }

  if (_editing) {
    _editing = false;
    if (_item == ItemSimulator) {
      actions.setSimulator = true;
      actions.simulator = _draftSimulator;
    } else {
      _draft.pairedSender = settings.pairedSender;  // Pairing may have finished during the edit
      settings = _draft;
      actions.saveSettings = true;
    }
    return actions;
  }

  switch (_item) {
    case ItemBack:
      _inMenu = false;
      _page = PageMain;
      break;
    case ItemPair:
      actions.pair = true;
      break;
    case ItemResetCharge:
      if (_confirming) actions.resetCharge = true;
      _confirming = !_confirming;
      break;
    case ItemCompass:
      if (model.compass != CompassNoSensor && model.compass != CompassCalibrating) actions.calibrateCompass = true;
      break;
    case ItemSimulator:
      if (!model.simulatorAllowed) break;
      _draftSimulator = model.simulator;
      _editing = true;
      break;
    default:
      _draft = settings;
      _editing = true;
      break;
  }
  return actions;
}

void DpvUi::tick(uint32_t now) {
  if (_page == PageSettings && now - _lastEventAt > MENU_IDLE_MS) {
    _page = PageMain;
    _inMenu = _editing = _confirming = false;  // An unsaved edit is dropped
  }
}

static uint8_t nextUse(uint8_t v) { return v == 0 ? 5 : (v >= 100 ? 0 : v + 1); }

void DpvUi::step(const DpvModel &) {
  switch (_item) {
    case ItemDiveMode: _draft.doubles = !_draft.doubles; break;
    case ItemSimulator: _draftSimulator = (SimulatorMode)((_draftSimulator + 1) % SimulatorModeCount); break;
    case ItemCapacity:
      _draft.capacityWh = _draft.capacityWh == 0 ? 200 : (_draft.capacityWh >= 3000 ? 0 : _draft.capacityWh + 25);
      break;
    case ItemSingle: _draft.whPer100mSingle = nextUse(_draft.whPer100mSingle); break;
    case ItemDoubles: _draft.whPer100mDoubles = nextUse(_draft.whPer100mDoubles); break;
    case ItemWater: _draft.freshWater = !_draft.freshWater; break;
    case ItemBrightness: _draft.brightness = _draft.brightness % 4 + 1; break;
    case ItemTimeout: _draft.screenTimeout = (_draft.screenTimeout + 1) % SCREEN_TIMEOUT_COUNT; break;
    case ItemFlip: _draft.flipScreen = !_draft.flipScreen; break;
    default: break;
  }
}

void DpvUi::valueText(Item item, const DpvModel &m, const DpvSettings &saved, char *out, size_t size) const {
  static const char *const SIMULATOR_NAMES[] = {"Off", "Handset only", "Sender only", "Both"};
  bool edited = _editing && item == _item;
  const DpvSettings &s = edited ? _draft : saved;
  const char *text = "";
  switch (item) {
    case ItemDiveMode: text = s.doubles ? "Doubles" : "Single"; break;
    case ItemSimulator:
      text = !m.simulatorAllowed ? "Surface only" : SIMULATOR_NAMES[edited ? _draftSimulator : m.simulator];
      break;
    case ItemPair:
      if (m.pairing) text = "Searching...";
      else if (s.pairedSender) { snprintf(out, size, "%04X", s.pairedSender); return; }
      else text = "Not paired";
      break;
    case ItemResetCharge: text = _confirming && item == _item ? "Press again" : ""; break;
    case ItemCapacity:
      if (s.capacityWh) { snprintf(out, size, "%u Wh", s.capacityWh); return; }
      text = "Not set";
      break;
    case ItemSingle:
    case ItemDoubles: {
      uint8_t v = item == ItemSingle ? s.whPer100mSingle : s.whPer100mDoubles;
      if (v) { snprintf(out, size, "%u Wh/100m", v); return; }
      text = "Not set";
      break;
    }
    case ItemWater: text = s.freshWater ? "Fresh" : "Salt"; break;
    case ItemCompass:
      switch (m.compass) {
        case CompassNoSensor: text = "No sensor"; break;
        case CompassNotCalibrated: text = "Needed"; break;
        case CompassCalibrating: snprintf(out, size, "Turn it, %d s", m.calibrationSeconds); return;
        case CompassFailed: text = "Failed"; break;
        case CompassReady: text = "Done"; break;
      }
      break;
    case ItemBrightness:
      snprintf(out, size, "%u%%", s.brightness * 25);
      return;
    case ItemTimeout:
      if (s.screenTimeout) { snprintf(out, size, "%u min", SCREEN_TIMEOUT_MINUTES[s.screenTimeout]); return; }
      text = "Never";
      break;
    case ItemFlip: text = s.flipScreen ? "Yes" : "No"; break;
    default: break;
  }
  snprintf(out, size, "%s", text);
}

void DpvUi::render(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  c.clear();
  renderStatus(c, m, s);
  if (_page == PageMain) renderMain(c, m);
  if (_page == PageAttitude) renderAttitude(c, m);
  if (_page == PageSettings) renderSettings(c, m, s);
}

void DpvUi::renderStatus(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  if (m.banner) {
    c.fillRect(0, 0, Canvas::WIDTH, 22, m.bannerLevel == BannerAlarm ? INK_RED : INK_AMBER);
    c.text(Canvas::WIDTH / 2, 6, m.banner, fontSmall, m.bannerLevel == BannerAlarm ? INK_WHITE : INK_BLACK,
           AlignCentre);
    return;
  }
  c.text(10, 6, _page == PageSettings ? "SETTINGS" : (s.doubles ? "DOUBLES" : "SINGLE"), fontSmall, INK_LABEL);
  if (m.handsetPercent >= 0) {
    char text[24];
    snprintf(text, sizeof(text), "HANDSET %d%%", m.handsetPercent);
    c.text(310, 6, text, fontSmall, m.handsetPercent < 20 ? INK_AMBER : INK_LABEL, AlignRight);
  }
}

static void formatTime(uint32_t seconds, char *out, size_t size) {
  snprintf(out, size, "%u:%02u", (unsigned)(seconds / 60), (unsigned)(seconds % 60));
}

static void labelled(Canvas &c, int x, int y, const char *label, const char *value, Align align) {
  c.text(x, y, label, fontSmall, INK_LABEL, align);
  c.text(x, y + 17, value, fontBody, INK_WHITE, align);
}

static void formatHeading(const DpvModel &m, char *out, size_t size) {
  if (m.headingValid) snprintf(out, size, "%03d\x7f", (int)(m.heading + 0.5f) % 360);
  else snprintf(out, size, "--");
}

static void compassTape(Canvas &c, int y, const DpvModel &m) {
  static const char *const NAMES[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  const float cx = 160, pixelsPerDegree = 1.65f;
  if (!m.headingValid) {
    c.fillRect(10, y + 7, 300, 1, INK_DIM);
    return;
  }
  for (int mark = 0; mark < 360; mark += 15) {
    float offset = fmodf(mark - m.heading + 540, 360) - 180;
    if (fabsf(offset) > 88) continue;
    float x = cx + offset * pixelsPerDegree;
    if (mark % 45) c.line(x, y + 5, x, y + 10, 1.5f, INK_LABEL);
    else c.text((int)(x + 0.5f), y + 3, NAMES[mark / 45], fontSmall, mark == 0 ? INK_RED : (mark % 90 ? INK_LABEL : INK_WHITE), AlignCentre);
  }
  c.line(cx, y + 15, cx, y + 20, 3, INK_AMBER);
}

void DpvUi::renderMain(Canvas &c, const DpvModel &m) const {
  char text[24];

  // Depth and time
  c.text(10, 31, "DEPTH m", fontSmall, INK_LABEL);
  snprintf(text, sizeof(text), m.depthValid ? "%.1f" : "--", m.depth);
  c.text(8, 48, text, fontHero, INK_WHITE);
  c.text(310, 31, "TIME", fontSmall, INK_LABEL, AlignRight);
  formatTime(m.diveSeconds, text, sizeof(text));
  if (!m.depthValid) snprintf(text, sizeof(text), "--");
  // Use a smaller size when both would not fit side by side
  if (m.diveSeconds >= 6000 || (m.depth >= 100 && m.diveSeconds >= 600)) c.text(310, 60, text, fontLarge, INK_WHITE, AlignRight);
  else c.text(312, 48, text, fontHero, INK_WHITE, AlignRight);

  compassTape(c, 99, m);

  // Horizon, heading, range
  const float cx = 36, cy = 144, r = 24;
  if (m.attitudeValid) c.horizon(cx, cy, r, m.roll, m.pitch * 0.8f, INK_SKY, INK_GROUND);
  c.ring(cx, cy, r, 1.5f, INK_LABEL);
  c.line(cx - 12, cy, cx - 5, cy, 2.5f, INK_WHITE);
  c.line(cx + 5, cy, cx + 12, cy, 2.5f, INK_WHITE);

  c.text(82, 120, "HEADING", fontSmall, INK_LABEL);
  formatHeading(m, text, sizeof(text));
  c.text(81, 138, text, fontLarge, INK_WHITE);

  c.text(310, 120, "RANGE", fontSmall, INK_LABEL, AlignRight);
  if (!m.rangeValid) snprintf(text, sizeof(text), "--");
  else if (m.rangeMetres >= 1000) snprintf(text, sizeof(text), "%.1f km", floorf(m.rangeMetres / 100) / 10);
  else snprintf(text, sizeof(text), "%d m", (int)(m.rangeMetres / 10) * 10);
  c.text(310, 138, text, fontLarge, INK_WHITE, AlignRight);

  // DPV battery
  c.roundRect(10, 178, 300, 8, 4, INK_DIM);
  Ink charge = m.chargePercent < CHARGE_ALARM_PERCENT ? INK_RED
               : (m.chargePercent < CHARGE_WARNING_PERCENT ? INK_AMBER : INK_GREEN);
  if (m.chargeValid && m.chargePercent > 0) {
    int w = (int)(300 * fminf(m.chargePercent, 100) / 100);
    c.roundRect(10, 178, w < 8 ? 8 : w, 8, 4, charge);
  }
  snprintf(text, sizeof(text), m.chargeValid ? "%d%%" : "--", (int)m.chargePercent);
  labelled(c, 10, 198, "BATTERY", text, AlignLeft);
  snprintf(text, sizeof(text), m.chargeValid ? "%d Wh" : "--", (int)m.wattHoursLeft);
  labelled(c, 96, 198, "LEFT", text, AlignLeft);
  snprintf(text, sizeof(text), m.dpvValid ? "%.1f V" : "--", m.volts);
  labelled(c, 238, 198, "VOLTS", text, AlignRight);
  snprintf(text, sizeof(text), m.dpvValid ? "%.1f A" : "--", m.amps);
  labelled(c, 310, 198, "AMPS", text, AlignRight);
}

void DpvUi::renderAttitude(Canvas &c, const DpvModel &m) const {
  char text[24];
  const float cx = 106, cy = 131, r = 94, pixelsPerDegree = 2.4f;

  if (m.attitudeValid) {
    c.horizon(cx, cy, r, m.roll, m.pitch * pixelsPerDegree, INK_SKY, INK_GROUND);
    float a = -m.roll * 0.01745329f;
    float ux = cosf(a), uy = sinf(a);
    for (int degrees = -60; degrees <= 60; degrees += 10) {
      if (degrees == 0) continue;
      float offset = (m.pitch - degrees) * pixelsPerDegree;
      if (fabsf(offset) > r - 30) continue;
      float mx = cx - uy * offset, my = cy + ux * offset;
      float half = degrees % 20 == 0 ? 26 : 14;
      c.line(mx - ux * half, my - uy * half, mx + ux * half, my + uy * half, 1.5f, INK_WHITE);
      if (degrees % 20 == 0) {
        snprintf(text, sizeof(text), "%d", degrees < 0 ? -degrees : degrees);
        c.text((int)(mx + ux * 38), (int)(my + uy * 38) - 5, text, fontSmall, INK_WHITE, AlignCentre);
      }
    }
    // Roll pointer moves against the fixed scale
    float p = (m.roll - 90) * 0.01745329f;
    c.line(cx + cosf(p) * (r - 14), cy + sinf(p) * (r - 14), cx + cosf(p) * (r - 3), cy + sinf(p) * (r - 3), 4,
           INK_AMBER);
  } else {
    c.text((int)cx, 170, "NO SENSOR", fontBody, INK_LABEL, AlignCentre);
  }
  static const int MARKS[] = {-60, -45, -30, -20, -10, 0, 10, 20, 30, 45, 60};
  for (int mark : MARKS) {
    float p = (mark - 90) * 0.01745329f;
    float outer = mark % 30 == 0 ? r + 8 : r + 5;
    c.line(cx + cosf(p) * r, cy + sinf(p) * r, cx + cosf(p) * outer, cy + sinf(p) * outer, 1.5f, INK_LABEL);
  }
  c.ring(cx, cy, r, 1.5f, INK_LABEL);
  // The DPV
  c.line(cx - 46, cy, cx - 18, cy, 4, INK_AMBER);
  c.line(cx + 18, cy, cx + 46, cy, 4, INK_AMBER);
  c.ring(cx, cy, 3, 3, INK_AMBER);

  snprintf(text, sizeof(text), m.depthValid ? "%.1f" : "--", m.depth);
  c.text(310, 32, "DEPTH m", fontSmall, INK_LABEL, AlignRight);
  c.text(310, 48, text, fontLarge, INK_WHITE, AlignRight);
  formatTime(m.diveSeconds, text, sizeof(text));
  if (!m.depthValid) snprintf(text, sizeof(text), "--");
  c.text(310, 85, "TIME", fontSmall, INK_LABEL, AlignRight);
  c.text(310, 101, text, fontLarge, INK_WHITE, AlignRight);
  formatHeading(m, text, sizeof(text));
  c.text(310, 138, "HEADING", fontSmall, INK_LABEL, AlignRight);
  c.text(310, 154, text, fontLarge, INK_WHITE, AlignRight);

  snprintf(text, sizeof(text), m.attitudeValid ? "%+d\x7f" : "--", (int)lroundf(m.roll));
  labelled(c, 262, 198, "ROLL", text, AlignRight);
  snprintf(text, sizeof(text), m.attitudeValid ? "%+d\x7f" : "--", (int)lroundf(m.pitch));
  labelled(c, 310, 198, "PITCH", text, AlignRight);
}

void DpvUi::renderSettings(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  const int rowHeight = 30, top = 27, visible = 7;
  int first = _inMenu ? _item - 3 : 0;
  if (first > ItemCount - visible) first = ItemCount - visible;
  if (first < 0) first = 0;

  for (int i = 0; i < visible; i++) {
    Item item = (Item)(first + i);
    int y = top + i * rowHeight;
    bool selected = _inMenu && item == _item;
    bool editingThis = selected && _editing;
    char value[32];
    valueText(item, m, s, value, sizeof(value));
    int valueWidth = Canvas::textWidth(value, fontBody);

    if (selected && !editingThis) c.roundRect(4, y, 306, rowHeight - 2, 6, INK_WHITE);
    if (editingThis) c.roundRect(302 - valueWidth - 10, y, valueWidth + 18, rowHeight - 2, 6, INK_WHITE);
    c.text(12, y + 7, ITEM_NAMES[item], fontBody, selected && !editingThis ? INK_BLACK : INK_WHITE);
    c.text(302, y + 7, value, fontBody, selected ? INK_BLACK : INK_LABEL, AlignRight);
  }
  // Scroll position
  c.roundRect(314, top, 3, 208, 1.5f, INK_DIM);
  c.roundRect(314, top + first * 208 / ItemCount, 3, visible * 208 / ItemCount, 1.5f, INK_LABEL);
}
