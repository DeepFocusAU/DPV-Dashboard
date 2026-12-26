#include "DpvUi.h"
#include <DpvDefaults.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint32_t MENU_IDLE_MS = 60000;
static const uint32_t MENU_IDLE_DIVING_MS = 15000;  // Settings hide depth and time
static const int BANNER_HEIGHT = 22;  // Pages use this space when there is no banner
static const char *const ITEM_NAMES[DpvUi::ItemCount] = {
    "DPV", "Handset",
    "Dive mode", "Simulator", "Pair DPV", "Reset charge count", "Default", "Battery capacity", "Battery cells", "Single", "Doubles", "Radio range", "DPV sender Wi-Fi",
    "Single, use", "Single, cruise", "Single, max", "Doubles, use", "Doubles, cruise", "Doubles, max",
    "Water", "Units", "Compass", "Brightness", "Screen off after", "Sleep when still", "Flip screen", "Sensor Y arrow", "Wi-Fi", "Back"};

static const float METRES_PER_MILE = 1609.344f, FEET_PER_METRE = 3.28084f;

// The items of one menu, in order. Anything not listed for the others is in the
// handset's. The DPV's settings are hidden, but kept, when there is no DPV.
struct ItemList {
  DpvUi::Item items[DpvUi::ItemCount];
  int count = 0;
  void add(DpvUi::Item item) { items[count++] = item; }
  int find(DpvUi::Item item) const {
    for (int i = 0; i < count; i++) if (items[i] == item) return i;
    return 0;
  }
};

static DpvUi::Menu menuOf(DpvUi::Item item) {
  switch (item) {
    case DpvUi::ItemDiveMode:
    case DpvUi::ItemCompass:
    case DpvUi::ItemDpvMenu:
    case DpvUi::ItemHandsetMenu: return DpvUi::MenuTop;
    case DpvUi::ItemPair:
    case DpvUi::ItemRange:
    case DpvUi::ItemSenderWifi:
    case DpvUi::ItemResetCharge:
    case DpvUi::ItemCapacity:
    case DpvUi::ItemCells:
    case DpvUi::ItemDefault:
    case DpvUi::ItemSingleMenu:
    case DpvUi::ItemDoublesMenu: return DpvUi::MenuDpv;
    case DpvUi::ItemSingle:
    case DpvUi::ItemCruiseSingle:
    case DpvUi::ItemMaxSingle: return DpvUi::MenuSingle;
    case DpvUi::ItemDoubles:
    case DpvUi::ItemCruiseDoubles:
    case DpvUi::ItemMaxDoubles: return DpvUi::MenuDoubles;
    default: return DpvUi::MenuHandset;
  }
}

static ItemList itemsOf(DpvUi::Menu menu, const DpvSettings &s, const DpvModel &m) {
  ItemList list;
  if (menu == DpvUi::MenuTop) {
    list.add(DpvUi::ItemDiveMode);
    list.add(DpvUi::ItemCompass);
    if (!s.compassOnly()) list.add(DpvUi::ItemDpvMenu);
    list.add(DpvUi::ItemHandsetMenu);
  } else {
    for (int i = 0; i < DpvUi::ItemBack; i++) {
      DpvUi::Item item = (DpvUi::Item)i;
      if (item == DpvUi::ItemRange && !m.radioTest) continue;  // Only LoRa has it
      if (menuOf(item) == menu && item != DpvUi::ItemSimulator) list.add(item);
    }
    if (menu == DpvUi::MenuHandset) list.add(DpvUi::ItemSimulator);  // Last, as it is only for testing
  }
  list.add(DpvUi::ItemBack);
  return list;
}

// Values with a wide range are set a digit at a time, as buttons that only pulse
// can't be held to repeat
struct Digits {
  int count;
  int limit;  // Values stay below this
  int steps[3];
};
static Digits digitsOf(DpvUi::Item item) {
  switch (item) {
    case DpvUi::ItemCapacity: return {3, 4000, {1000, 100, 25}};
    case DpvUi::ItemMaxSingle:
    case DpvUi::ItemMaxDoubles: return {3, 4000, {1000, 100, 50}};
    case DpvUi::ItemCruiseSingle:
    case DpvUi::ItemCruiseDoubles: return {3, 4000, {1000, 100, 10}};
    case DpvUi::ItemSingle:
    case DpvUi::ItemDoubles: return {3, 1000, {100, 10, 1}};  // In tenths
    default: return {0, 0, {}};
  }
}

// Steps one digit round, leaving the others alone
static int stepDigit(int value, const Digits &d, int digit) {
  if (digit == 0) return (value + d.steps[0]) % d.limit;
  int range = d.steps[digit - 1];
  return value / range * range + (value % range + d.steps[digit]) % range;
}

static bool isUse(DpvUi::Item item) { return item == DpvUi::ItemSingle || item == DpvUi::ItemDoubles; }
// Which of a pair of settings an item is
static bool isDoubles(DpvUi::Item item) { return menuOf(item) == DpvUi::MenuDoubles; }

static void stepBattery(DpvProfile &p) {
  int next = 0;
  if (p.cells && p.battery == BatteryLithium) {
    p.cells = p.cells >= MOST_CELLS ? 0 : p.cells + 1;
    return;
  }
  for (int i = 0; p.cells && i < BATTERY_COUNT; i++) {
    if (BATTERIES[i].type == p.battery && BATTERIES[i].cells == p.cells) next = i + 1;
  }
  p.battery = next < BATTERY_COUNT ? BATTERIES[next].type : BatteryLithium;
  p.cells = next < BATTERY_COUNT ? BATTERIES[next].cells : FEWEST_CELLS;
}

static int wholeHeading(const DpvModel &m) { return (int)(m.heading + 0.5f) % 360; }

// Degrees to turn to reach the locked heading. Positive is right.
static int turnToLock(int locked, const DpvModel &m) { return (locked - wholeHeading(m) + 540) % 360 - 180; }

// Both have some slack, or they would flicker when the heading is on the limit
void DpvUi::steer(const DpvModel &model) {
  if (_lockedHeading < 0 || !model.headingValid) return;
  int turn = turnToLock(_lockedHeading, model);
  _onCourse = abs(turn) <= (_onCourse ? 3 : 2);
  if (abs(turn) < 170) _turnRight = turn > 0;  // Either way round is as good behind that
}

UiActions DpvUi::handle(UiEvent event, DpvSettings &settings, const DpvModel &model, uint32_t now) {
  UiActions actions;
  _lastEventAt = now;

  if (!_inMenu) {
    if (event == UiNext) {
      _page = (Page)((_page + 1) % PageCount);
      if (_page == PagePower && settings.compassOnly()) _page = PageSettings;
      if (_page == PageRadio && !model.radioTest) _page = PageSettings;
    }
    if (event == UiSelect && _page == PageCompass) {
      if (_lockedHeading >= 0) _lockedHeading = -1;
      else if (model.headingValid) _lockedHeading = wholeHeading(model);
      steer(model);
    } else if (event == UiSelect) {
      _page = PageSettings;
      _inMenu = true;
      _menu = MenuTop;
      _item = ItemDiveMode;
    }
    return actions;
  }

  if (event != UiSelect) {
    _confirming = _showResult = false;
    if (_editing) {
      step(settings);
    } else {
      ItemList list = itemsOf(_menu, settings, model);
      _item = list.items[(list.find(_item) + 1) % list.count];
    }
    return actions;
  }

  if (_editing && _digit + 1 < digitsOf(_item).count) {
    _digit++;
    return actions;
  }
  if (_editing && _item == ItemDefault && _digit == 0 && _draftDefault >= 0) {  // The maker, then its model
    _digit = 1;
    return actions;
  }
  if (_editing) {
    _editing = false;
    if (_item == ItemDefault) {
      if (_draftDefault < 0) return actions;
      dpvDefaultApply(_draft, dpvDefault(_draftDefault));
    }
    if (_item == ItemSimulator) {
      actions.setSimulator = true;
      actions.simulator = _draftSimulator;
    } else {
      if (_draft.pairedSender != settings.pairedSender) {  // Pairing finished during the edit
        static_cast<DpvProfile &>(_draft) = settings;      // Don't give one DPV's settings to another
        _draft.pairedSender = settings.pairedSender;
      }
      settings = _draft;
      actions.saveSettings = true;
    }
    return actions;
  }

  switch (_item) {
    case ItemDpvMenu:
    case ItemHandsetMenu:
    case ItemSingleMenu:
    case ItemDoublesMenu:
      _menu = _item == ItemDpvMenu ? MenuDpv : _item == ItemSingleMenu ? MenuSingle : _item == ItemDoublesMenu ? MenuDoubles : MenuHandset;
      _item = itemsOf(_menu, settings, model).items[0];
      break;
    case ItemBack:
      if (_menu != MenuTop) {  // Stays on Back, so a second press leaves settings
        _menu = _menu == MenuSingle || _menu == MenuDoubles ? MenuDpv : MenuTop;
        break;
      }
      _inMenu = false;
      _page = PageMain;
      break;
    case ItemPair:
      actions.pair = _showResult = true;
      break;
    case ItemResetCharge:
      if (model.signalLost || model.resettingCharge) break;  // It would not arrive, or is on its way
      _showResult = actions.resetCharge = _confirming;
      _confirming = !_confirming;
      break;
    case ItemWifi: actions.wifi = model.wifiAllowed; break;
    case ItemSenderWifi:
      if (!model.wifiAllowed || model.signalLost || model.senderWifiAsking) break;
      actions.senderWifi = _showResult = true;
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
      _draftDefault = dpvDefaultFind(settings.defaultId);
      if (_draftDefault < 0) _draftDefault = 0;
      _editing = true;
      _digit = 0;
      break;
  }
  return actions;
}

void DpvUi::tick(uint32_t now, const DpvModel &model) {
  steer(model);
  if (model.compass == CompassCalibrating) _lastEventAt = now;  // Its countdown is in settings
  uint32_t idle = model.diving ? MENU_IDLE_DIVING_MS : MENU_IDLE_MS;
  if (_page == PageSettings && now - _lastEventAt > idle) {
    _page = PageMain;
    _menu = MenuTop;
    _inMenu = _editing = _confirming = _showResult = false;  // An unsaved edit is dropped
  }
}

void DpvUi::step(const DpvSettings &settings) {
  const Digits digits = digitsOf(_item);
  switch (_item) {
    case ItemDiveMode: _draft.diveMode = (DiveMode)((_draft.diveMode + 1) % DiveModeCount); break;
    case ItemSimulator:
      _draftSimulator = (SimulatorMode)((_draftSimulator + 1) % SimulatorModeCount);
      if (settings.compassOnly() && _draftSimulator == SimulatorSender) _draftSimulator = SimulatorFull;  // No sender
      break;
    case ItemCapacity: _draft.capacityWh = stepDigit(_draft.capacityWh, digits, _digit); break;
    case ItemDefault:
      _draftDefault = _digit ? dpvDefaultNextModel(_draftDefault) : dpvDefaultNextMaker(_draftDefault);
      break;
    case ItemCells: stepBattery(_draft); break;
    case ItemSingle:
    case ItemDoubles:
    case ItemCruiseSingle:
    case ItemCruiseDoubles:
    case ItemMaxSingle:
    case ItemMaxDoubles: {
      uint16_t *pair = isUse(_item) ? _draft.use : _item == ItemCruiseSingle || _item == ItemCruiseDoubles ? _draft.cruiseWatts : _draft.maxWatts;
      uint16_t &value = pair[isDoubles(_item)];
      value = stepDigit(value, digits, _digit);
      break;
    }
    case ItemRange: _draft.longRange = !_draft.longRange; break;
    case ItemWater: _draft.freshWater = !_draft.freshWater; break;
    case ItemUnits: _draft.imperial = !_draft.imperial; break;
    case ItemBrightness: _draft.brightness = _draft.brightness % 4 + 1; break;
    case ItemTimeout: _draft.screenTimeout = (_draft.screenTimeout + 1) % SCREEN_TIMEOUT_COUNT; break;
    case ItemSleep: _draft.sleepAfter = (_draft.sleepAfter + 1) % SLEEP_COUNT; break;
    case ItemFlip: _draft.flipScreen = !_draft.flipScreen; break;
    case ItemSensor: _draft.sensorDirection = (_draft.sensorDirection + 1) % SENSOR_DIRECTIONS; break;
    default: break;
  }
}

void DpvUi::valueText(Item item, const DpvModel &m, const DpvSettings &saved, char *out, size_t size) const {
  static const char *const MODE_NAMES[] = {"Single", "Doubles", "Compass"};
  static const char *const SIMULATOR_NAMES[] = {"Off", "Handset only", "Sender only", "Both", "Full"};
  static const char *const SENSOR_NAMES[SENSOR_DIRECTIONS] = {"Forward", "Right", "Back", "Left"};
  bool edited = _editing && item == _item;
  const DpvSettings &s = edited ? _draft : saved;
  const char *text = "";
  switch (item) {
    case ItemDiveMode: text = MODE_NAMES[s.diveMode]; break;
    case ItemDpvMenu:
      if (s.pairedSender) snprintf(out, size, "%04X  >", s.pairedSender);
      else snprintf(out, size, "Not paired  >");
      return;
    case ItemHandsetMenu: text = ">"; break;
    case ItemSimulator:
      text = !m.simulatorAllowed ? "Surface only" : SIMULATOR_NAMES[edited ? _draftSimulator : m.simulator];
      break;
    case ItemPair:
      if (m.pairing) text = "Searching...";
      else if (m.pairingFailed && _showResult && item == _item) text = "None found";
      else if (s.pairedSender) { snprintf(out, size, "%04X", s.pairedSender); return; }
      else text = "Not paired";
      break;
    case ItemResetCharge: 
      if (!_inMenu || item != _item) break;
      if (_confirming) text = m.signalLost ? "No signal" : "Press again";
      else if (_showResult) text = m.resettingCharge ? "Sending..." : m.chargeResetFailed ? "Failed" : "Done";
      else if (m.signalLost) text = "No signal";
      break;
    case ItemWifi: text = m.wifiAllowed ? "Off" : "Surface only"; break;
    case ItemSenderWifi:
      if (m.senderWifiAsking) text = "Sending...";
      else if (m.signalLost) text = "No signal";
      else if (!m.wifiAllowed) text = "Surface only";
      else if (m.senderWifiFailed && _showResult && item == _item) text = "Failed";
      else text = m.senderWifi ? "On" : "Off";
      break;
    case ItemCapacity:
      if (edited || s.capacityWh) { snprintf(out, size, edited ? "%04u Wh" : "%u Wh", s.capacityWh); return; }
      text = "Not set";
      break;
    case ItemCells:
      if (s.cells) {
        if (s.battery == BatteryLeadAcid) snprintf(out, size, "Lead acid %u V", s.cells * 2);
        else snprintf(out, size, "%s%uS  %.0f-%.0f V", s.battery == BatteryNimh ? "NiMH " : "", s.cells, s.emptyVolts(), s.fullVolts());
        return;
      }
      text = "Not set";
      break;
    case ItemDefault:
      if (edited) {
        text = _draftDefault < 0 ? "No change" : _digit ? dpvDefault(_draftDefault).name : dpvDefault(_draftDefault).maker;
      } else {
        int listed = dpvDefaultFind(s.defaultId);
        text = listed < 0 ? "Choose" : dpvDefault(listed).name;
      }
      break;
    case ItemSingleMenu:
    case ItemDoublesMenu: text = ">"; break;
    case ItemMaxSingle:
    case ItemMaxDoubles: {
      unsigned v = s.maxWatts[isDoubles(item)];
      if (edited || v) snprintf(out, size, edited ? "%04u W" : "%u W", v);
      else if (isDoubles(item)) snprintf(out, size, "As single");
      else snprintf(out, size, "%u A", FULL_POWER_AMPS);
      return;
    }
    case ItemCruiseSingle:
    case ItemCruiseDoubles: {
      unsigned v = s.cruiseWatts[isDoubles(item)];
      if (edited || v) { snprintf(out, size, edited ? "%04u W" : "%u W", v); return; }
      text = "Not set";
      break;
    }
    case ItemSingle:
    case ItemDoubles: {
      unsigned v = s.use[isDoubles(item)];
      if ((edited || v) && s.imperial) { snprintf(out, size, "%ld Wh/mi", lroundf(v * METRES_PER_MILE / 1000)); return; }
      if (edited || v) { snprintf(out, size, edited ? "%02u.%u Wh/100m" : "%u.%u Wh/100m", v / 10, v % 10); return; }
      text = "Not set";
      break;
    }
    case ItemRange: text = s.longRange ? "Long" : "Normal"; break;
    case ItemWater: text = s.freshWater ? "Fresh" : "Salt"; break;
    case ItemUnits: text = s.imperial ? "Stupid" : "Metric"; break;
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
    case ItemSleep:
      if (s.sleepAfter) { snprintf(out, size, "%u min", SLEEP_MINUTES[s.sleepAfter]); return; }
      text = "Never";
      break;
    case ItemFlip: text = s.flipScreen ? "Yes" : "No"; break;
    case ItemSensor: text = SENSOR_NAMES[s.sensorDirection % SENSOR_DIRECTIONS]; break;
    default: break;
  }
  snprintf(out, size, "%s", text);
}

// Red, amber and green each cover a third of the scale
static Ink chargeInk(float percent) {
  return percent * 3 < 100 ? INK_RED : (percent * 3 < 200 ? INK_AMBER : INK_GREEN);
}
static Ink powerInk(float percent) { return chargeInk(100 - percent); }

// The DPV's charge, or a message about it, along the bottom of every page
static void dpvBattery(Canvas &c, const DpvModel &m) {
  if (m.dpvMessage) {
    c.fillRect(0, 219, Canvas::WIDTH, Canvas::HEIGHT - 219, m.dpvAlarm ? INK_RED : INK_AMBER);
    c.text(Canvas::WIDTH / 2, 223, m.dpvMessage, fontBody, m.dpvAlarm ? INK_WHITE : INK_BLACK, AlignCentre);
    return;
  }
  // A battery that says whose charge this is, in the colour of the bar
  const Ink ink = m.chargeValid ? chargeInk(m.chargePercent) : INK_LABEL;
  c.roundRect(10, 222, 38, 16, 5, ink);
  c.roundRect(11, 223, 36, 14, 4, INK_BLACK);
  c.roundRect(49, 227, 2, 6, 1, ink);
  c.text(29, 225, "DPV", fontSmall, ink, AlignCentre);

  const int x = 58, y = 223, width = 194, height = 12;
  c.roundRect(x, y + 1, width, height, height / 2, INK_DIM);
  if (m.chargeValid && m.chargePercent > 0) {
    int w = (int)(width * fminf(m.chargePercent, 100) / 100);
    c.roundRect(x, y + 1, w < height ? height : w, height, height / 2, ink);
  }
  char text[16];
  snprintf(text, sizeof(text), m.chargeValid ? "%d%%" : "--", (int)m.chargePercent);
  bool low = m.chargeValid && batteryLow(m.chargePercent);
  c.text(310, y, text, fontBody, low ? INK_RED : INK_WHITE, AlignRight);
}

void DpvUi::render(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  c.clear();
  if (m.banner) {
    c.fillRect(0, 0, Canvas::WIDTH, BANNER_HEIGHT, INK_RED);
    c.text(Canvas::WIDTH / 2, 4, m.banner, fontBody, INK_WHITE, AlignCentre);
  }
  if (!s.compassOnly()) dpvBattery(c, m);  // Without it, pages use the space
  if (_page == PageMain) renderMain(c, m, s);
  if (_page == PageCompass) renderCompass(c, m, s);
  if (_page == PageAttitude) renderAttitude(c, m, s);
  if (_page == PagePower) renderPower(c, m, s);
  if (_page == PageRadio) renderRadio(c, m, s);
  if (_page == PageSettings) renderSettings(c, m, s);
}

static long temperatureShown(const DpvModel &m, const DpvSettings &s) {
  return lroundf(s.imperial ? m.waterTemperature * 1.8f + 32 : m.waterTemperature);
}

static const int BATTERY_WIDTH = 45, ICON_HEIGHT = 16;  // The width includes the tip
static const int BAR_WIDTH = 4, BAR_PITCH = 6, SIGNAL_WIDTH = SignalBars::MOST * BAR_PITCH - (BAR_PITCH - BAR_WIDTH);

// The handset's own battery. x and y are its top left corner.
static void handsetBattery(Canvas &c, int x, int y, int percent) {
  const int width = BATTERY_WIDTH - 3;
  char text[16];
  if (percent > 100) percent = 100;
  c.roundRect(x + width + 1, y + 5, 2, 6, 1, INK_LABEL);
  int w = width * percent / 100;
  if (w < 4) w = 4;
  snprintf(text, sizeof(text), "%d%%", percent);
  Ink ink = chargeInk(percent);
  if (batteryLow(percent)) {  // Red text, on black as it can't be read on a red fill
    c.roundRect(x, y, width, ICON_HEIGHT, 5, INK_RED);
    c.roundRect(x + 1, y + 1, width - 2, ICON_HEIGHT - 2, 4, INK_BLACK);
    c.text(x + width / 2, y + 3, text, fontSmall, INK_RED, AlignCentre);
    return;
  }
  c.roundRect(x, y, width, ICON_HEIGHT, 5, INK_DIM);
  // Green and amber need black text, and red and the empty part white
  c.clipColumns(x, x + w);
  c.roundRect(x, y, width, ICON_HEIGHT, 5, ink);
  c.text(x + width / 2, y + 3, text, fontSmall, ink == INK_RED ? INK_WHITE : INK_BLACK, AlignCentre);
  c.clipColumns(x + w, x + width);
  c.text(x + width / 2, y + 3, text, fontSmall, INK_WHITE, AlignCentre);
  c.clipNone();
}

// How well the DPV is heard: rising bars, as on a phone
static void signalBars(Canvas &c, int x, int y, int bars) {
  for (int i = 0; i < SignalBars::MOST; i++) {
    int height = ICON_HEIGHT - 3 * (SignalBars::MOST - 1 - i);
    c.roundRect(x + i * BAR_PITCH, y + ICON_HEIGHT - height, BAR_WIDTH, height, 1, i < bars ? INK_WHITE : INK_DIM);
  }
}

// The top of the main, compass and power pages: a label at each end and, with equal gaps
// between them, water temperature, the DPV's signal and the handset's battery. y is the
// top of the labels.
static void topRow(Canvas &c, int y, const char *left, const char *right, const DpvModel &m, const DpvSettings &s,
                   bool temperature = true) {
  char text[16] = "";
  if (temperature && m.depthValid) {
    snprintf(text, sizeof(text), "%ld\x7f%c", temperatureShown(m, s), s.imperial ? 'F' : 'C');
  } else if (temperature) {
    snprintf(text, sizeof(text), "--");
  }
  const bool signal = m.signalBars >= 0, battery = m.handsetPercent >= 0;  // No battery when running from USB
  const int textWidth = Canvas::textWidth(text, fontBody);

  int x = 10 + c.text(10, y, left, fontSmall, INK_LABEL);
  int space = 310 - c.text(310, y, right, fontSmall, INK_LABEL, AlignRight) - x;
  int gaps = 1;
  if (temperature) { space -= textWidth; gaps++; }
  if (signal) { space -= SIGNAL_WIDTH; gaps++; }
  if (battery) { space -= BATTERY_WIDTH; gaps++; }
  // The next gap, so that what doesn't divide evenly is spread over them
  auto gap = [&] { int g = space / gaps; space -= g; gaps--; return g; };

  if (temperature) {
    x += gap();
    c.text(x, y - 2, text, fontBody, INK_WHITE);
    x += textWidth;
  }
  if (signal) {
    x += gap();
    signalBars(c, x, y - 3, m.signalBars);
    x += SIGNAL_WIDTH;
  }
  if (battery) handsetBattery(c, x + gap(), y - 3, m.handsetPercent);
}

static void formatTime(uint32_t seconds, char *out, size_t size) {
  snprintf(out, size, "%u:%02u", (unsigned)(seconds / 60), (unsigned)(seconds % 60));
}

static bool timeKnown(const DpvModel &m) { return m.depthValid || m.diving; }

static const char *depthLabel(const DpvModel &m, const DpvSettings &s) {
  if (m.depthValid && !m.diving) return "PRESS mbar";
  return s.imperial ? "DEPTH ft" : "DEPTH m";
}

static void formatDepth(const DpvModel &m, const DpvSettings &s, char *out, size_t size) {
  if (!m.depthValid) snprintf(out, size, "--");
  else if (!m.diving) snprintf(out, size, "%ld", lroundf(m.pressure));
  else if (s.imperial) snprintf(out, size, "%ld", lroundf(m.depth * FEET_PER_METRE));
  else snprintf(out, size, "%.1f", m.depth);
}

// Rounded down, with a second decimal below 1
static void formatRange(bool valid, float metres, const DpvSettings &s, char *out, size_t size) {
  float range = metres / (s.imperial ? METRES_PER_MILE : 1000);
  if (!valid) snprintf(out, size, "--");
  else if (range < 1) snprintf(out, size, "%.2f", floorf(range * 100 + 0.01f) / 100);
  else snprintf(out, size, "%.1f", floorf(range * 10 + 0.01f) / 10);
}

static void labelled(Canvas &c, int x, int y, const char *label, const char *value, Align align) {
  c.text(x, y, label, fontSmall, INK_LABEL, align);
  c.text(x, y + 17, value, fontBody, INK_WHITE, align);
}

static void formatHeading(const DpvModel &m, char *out, size_t size) {
  if (m.headingValid) snprintf(out, size, "%03d\x7f", wholeHeading(m));
  else snprintf(out, size, "--");
}

// x is the left edge and y the middle
static void turnArrow(Canvas &c, int x, int y, int width, bool right) {
  for (int i = 0; i < width; i++) {
    int half = i * 4 / 5;
    c.fillRect(right ? x + width - 1 - i : x + i, y - half, 1, 2 * half + 1, INK_YELLOW);
  }
}

// The headings slide past a fixed red line. locked is -1 for none. When it is out
// of view, an arrow at that end shows the way to turn.
static void compassTape(Canvas &c, int y, const DpvModel &m, int locked, bool turnRight) {
  static const char *const NAMES[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  const float cx = 160, pixelsPerDegree = 2;
  if (!m.headingValid) {
    c.fillRect(10, y + 11, 300, 2, INK_DIM);
    return;
  }
  for (int mark = 0; mark < 360; mark += 15) {
    float offset = fmodf(mark - m.heading + 540, 360) - 180;
    if (fabsf(offset) > 90) continue;  // Off the screen
    float x = cx + offset * pixelsPerDegree;
    if (mark % 45) c.line(x, y + 7, x, y + 17, 3, INK_LABEL);
    else c.text((int)(x + 0.5f), y + 3, NAMES[mark / 45], fontHeading, mark % 90 ? INK_LABEL : INK_WHITE, AlignCentre);
  }
  if (locked >= 0) {
    float offset = fmodf(locked - m.heading + 540, 360) - 180;
    float x = cx + offset * pixelsPerDegree;
    if (fabsf(offset) <= 78) {
      c.line(x, y + 1, x, y + 23, 6, INK_YELLOW);
    } else {
      c.fillRect(turnRight ? 296 : 0, y, 24, 25, INK_BLACK);
      turnArrow(c, turnRight ? 301 : 3, y + 12, 16, turnRight);
    }
  }
  c.line(cx, y, cx, y + 24, 3, INK_RED);
}

// Roll and pitch move the horizon line, whose short mark points up. Yaw moves N
// around the edge, where the top is straight ahead.
static void attitudeDial(Canvas &c, float cx, float cy, float r, const DpvModel &m) {
  c.ring(cx, cy, r, 1.5f, INK_LABEL);
  if (m.attitudeValid) {
    float a = -m.roll * 0.01745329f;
    float ux = cosf(a), uy = sinf(a);
    float limit = r - 8;  // Keeps the line in view when steep
    float offset = fmaxf(-limit, fminf(limit, m.pitch * r / 33));
    float mx = cx - uy * offset, my = cy + ux * offset;
    float half = sqrtf(r * r - offset * offset) - 3;
    c.line(mx - ux * half, my - uy * half, mx + ux * half, my + uy * half, 2, INK_WHITE);
    c.line(mx, my, mx + uy * r / 4, my - ux * r / 4, 2, INK_WHITE);
  }
  c.line(cx - r * 0.5f, cy, cx - r * 0.2f, cy, 3, INK_AMBER);
  c.line(cx + r * 0.2f, cy, cx + r * 0.5f, cy, 3, INK_AMBER);
  if (m.headingValid) {
    float p = (-m.heading - 90) * 0.01745329f;
    float nx = cx + cosf(p) * r, ny = cy + sinf(p) * r;
    c.line(nx, ny, nx, ny, 15, INK_BLACK);
    c.text((int)lroundf(nx), (int)lroundf(ny) - 5, "N", fontSmall, INK_RED, AlignCentre);
  }
}

// Power being used now, out of the motor's maximum
static void motorBar(Canvas &c, int cx, int top, int bottom, const DpvModel &m) {
  const int width = 22, y = top + 15, height = bottom - 19 - y;
  c.text(cx, top, "MOTOR", fontSmall, INK_LABEL, AlignCentre);
  c.roundRect(cx - width / 2, y, width, height, 5, INK_DIM);
  if (m.motorValid && m.motorPercent >= 1) {
    int h = (int)(height * fminf(m.motorPercent, 100) / 100);
    if (h < 6) h = 6;
    c.roundRect(cx - width / 2, y + height - h, width, h, 5, powerInk(m.motorPercent));
  }
  char text[16];
  if (m.motorValid) snprintf(text, sizeof(text), "%d%%", (int)lroundf(fminf(m.motorPercent, 999)));
  else snprintf(text, sizeof(text), "--");
  c.text(cx, bottom - 14, text, fontBody, INK_WHITE, AlignCentre);
}

void DpvUi::renderMain(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  char text[24];
  struct Layout { int top, hero, tape, middle, radius; };
  static const Layout FULL = {8, 26, 77, 160, 46}, BELOW_BANNER = {29, 45, 93, 167, 40};
  Layout at = m.banner ? BELOW_BANNER : FULL;
  const bool noDpv = s.compassOnly();
  if (noDpv) {
    at.middle += 10;
    at.radius += 8;
  }

  // Depth and time
  topRow(c, at.top, depthLabel(m, s), "TIME", m, s, !noDpv);
  formatDepth(m, s, text, sizeof(text));
  int depthWidth = c.text(8, at.hero, text, fontHero, INK_WHITE);
  formatTime(m.diveSeconds, text, sizeof(text));
  if (!timeKnown(m)) snprintf(text, sizeof(text), "--");
  // Use a smaller size when both would not fit side by side
  if (depthWidth + Canvas::textWidth(text, fontHero) > 296) c.text(310, at.hero + 12, text, fontLarge, INK_WHITE, AlignRight);
  else c.text(312, at.hero, text, fontHero, INK_WHITE, AlignRight);

  compassTape(c, at.tape, m, _lockedHeading, _turnRight);

  // Motor (or temperature without a DPV), attitude and heading, side by side
  if (noDpv) {
    c.text(38, at.middle - 32, s.imperial ? "TEMP \x7f" "F" : "TEMP \x7f" "C", fontSmall, INK_LABEL, AlignCentre);
    if (m.depthValid) snprintf(text, sizeof(text), "%ld", temperatureShown(m, s));
    else snprintf(text, sizeof(text), "--");
    c.text(38, at.middle - 12, text, fontLarge, INK_WHITE, AlignCentre);
  } else {
    motorBar(c, 35, at.middle - at.radius - 6, at.middle + at.radius + 6, m);
  }
  attitudeDial(c, 128, at.middle, at.radius, m);

  const int cx = 250, value = at.middle - 22;
  if (_lockedHeading < 0) {
    c.text(cx, value - 19, "HEADING", fontSmall, INK_LABEL, AlignCentre);
  } else {
    snprintf(text, sizeof(text), "LOCK %03d\x7f", _lockedHeading);
    c.text(cx, value - 19, text, fontSmall, INK_YELLOW, AlignCentre);
  }
  if (!m.headingValid) {
    c.text(cx, value, "--", fontHero, INK_WHITE, AlignCentre);
    return;
  }
  snprintf(text, sizeof(text), "%03d", wholeHeading(m));
  int width = c.text(cx, value, text, fontHero, INK_WHITE, AlignCentre);
  c.ring(cx + width / 2 + 3, value + 4, 3, 2, INK_WHITE);
  if (_lockedHeading < 0) return;

  // The arrow is on the side to turn to
  if (_onCourse) {
    c.text(cx, value + 53, "ON COURSE", fontBody, INK_GREEN, AlignCentre);
  } else {
    snprintf(text, sizeof(text), "%d\x7f", abs(turnToLock(_lockedHeading, m)));
    c.text(cx, value + 53, text, fontBody, INK_YELLOW, AlignCentre);
    turnArrow(c, _turnRight ? cx + 32 : cx - 46, value + 60, 14, _turnRight);
  }
}

// Everything about the DPV's battery and motor
void DpvUi::renderPower(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  struct Layout { int top, hero, middle, bottom; };
  static const Layout FULL = {8, 26, 92, 155}, BELOW_BANNER = {30, 47, 104, 161};
  const Layout &at = m.banner ? BELOW_BANNER : FULL;
  char text[24];
  auto large = [&](int x, int y, const char *label, Align align, Ink ink = INK_WHITE) {
    c.text(x, y, label, fontSmall, INK_LABEL, align);
    c.text(x, y + 17, text, fontLarge, ink, align);
  };

  topRow(c, at.top, s.imperial ? "RANGE mi" : "RANGE km", "DPV MODE", m, s);
  formatRange(m.rangeValid, m.rangeMetres, s, text, sizeof(text));
  c.text(8, at.hero, text, fontHero, INK_WHITE);
  c.text(310, at.hero + 10, s.doubles() ? "Doubles" : "Single", fontLarge, INK_WHITE, AlignRight);

  snprintf(text, sizeof(text), m.dpvValid ? "%.1f" : "--", m.volts);
  bool outside = m.dpvValid && s.cells &&
                 (m.volts < s.emptyVolts() || m.volts > s.fullVolts() * 1.012f);
  large(10, at.middle, "VOLTS", AlignLeft, outside ? INK_RED : INK_WHITE);
  snprintf(text, sizeof(text), m.dpvValid ? "%.1f" : "--", m.amps);
  large(160, at.middle, "AMPS", AlignCentre);
  snprintf(text, sizeof(text), m.dpvValid ? "%ld" : "--", lroundf(m.volts * m.amps));
  large(310, at.middle, "WATTS", AlignRight);

  snprintf(text, sizeof(text), m.leftValid ? "%d" : "--", (int)m.wattHoursLeft);
  large(10, at.bottom, "LEFT Wh", AlignLeft);
  snprintf(text, sizeof(text), m.dpvValid ? "%d" : "--", (int)m.wattHoursUsed);
  large(160, at.bottom, "USED Wh", AlignCentre);
  formatRange(m.maxRangeValid, m.maxRangeMetres, s, text, sizeof(text));
  large(310, at.bottom, s.imperial ? "AT MAX mi" : "AT MAX km", AlignRight);
}

// How well the DPV is heard. Large, to be read through a housing during a range test.
void DpvUi::renderRadio(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  const int top = m.banner ? 30 : 8;
  char text[24];
  c.text(10, top, "SIGNAL dBm", fontSmall, INK_LABEL);
  if (!m.radioWorking) {
    c.text(160, top + 70, "NO RADIO", fontLarge, INK_RED, AlignCentre);
    c.text(160, top + 105, "Check the LoRa module's wires", fontBody, INK_WHITE, AlignCentre);
    return;
  }
  snprintf(text, sizeof(text), m.radioHeard ? "%d" : "--", m.radioRssi);
  c.text(8, top + 18, text, fontHero, INK_WHITE);
  c.text(310, top, "SNR dB", fontSmall, INK_LABEL, AlignRight);
  snprintf(text, sizeof(text), m.radioHeard ? "%.1f" : "--", m.radioSnr);
  c.text(310, top + 28, text, fontLarge, INK_WHITE, AlignRight);

  snprintf(text, sizeof(text), "HEARD, LAST %d s", m.radioWindowSeconds);
  c.text(10, top + 88, text, fontSmall, INK_LABEL);
  snprintf(text, sizeof(text), m.radioPercent >= 0 ? "%d%%" : "--", m.radioPercent);
  c.text(10, top + 106, text, fontLarge, m.radioPercent < 0 ? INK_WHITE : chargeInk(m.radioPercent));
  c.text(310, top + 88, "SILENT FOR", fontSmall, INK_LABEL, AlignRight);
  snprintf(text, sizeof(text), m.radioHeard ? "%lu s" : "--", (unsigned long)m.radioSilentSeconds);
  c.text(310, top + 106, text, fontLarge, INK_WHITE, AlignRight);

  // The range in use, and why it is not the one in settings
  int width = c.text(10, top + 158, m.radioLong ? "Long range" : "Normal range", fontBody, INK_WHITE);
  if (m.radioLong != s.longRange) {
    c.text(20 + width, top + 158, !s.pairedSender ? "DPV not paired" : m.radioRefused ? "Sender didn't change" : "Changing...", fontBody, INK_AMBER);
  }
}

// A dial that turns under a fixed red line, with the locked heading marked on it
void DpvUi::renderCompass(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  static const char *const CARDINALS[] = {"N", "E", "S", "W"};
  struct Layout { int top, value, cy, radius; };
  static const Layout FULL = {8, 24, 132, 106}, BELOW_BANNER = {30, 45, 139, 91};
  Layout at = m.banner ? BELOW_BANNER : FULL;
  const int extra = s.compassOnly() ? 20 : 0;
  if (extra) {
    at.cy += 8;
    at.radius += 8;
  }
  const int cx = 160, cy = at.cy, r = at.radius, bottom = 216 + extra;
  char text[24];

  topRow(c, at.top, depthLabel(m, s), "TIME", m, s);
  formatDepth(m, s, text, sizeof(text));
  c.text(10, at.value, text, fontLarge, INK_WHITE);
  formatTime(m.diveSeconds, text, sizeof(text));
  if (!timeKnown(m)) snprintf(text, sizeof(text), "--");
  // Three digit minutes only clear the dial in the smaller size
  c.text(310, at.value, text, m.diveSeconds >= 6000 ? fontBody : fontLarge, INK_WHITE, AlignRight);

  // The dial runs off behind the battery line
  const float heading = m.headingValid ? m.heading : 0;
  for (int mark = 0; mark < 360; mark += 5) {
    float p = (mark - heading - 90) * 0.01745329f;
    float ux = cosf(p), uy = sinf(p);
    if (cy + uy * r > bottom) continue;
    int length = mark % 30 == 0 ? 11 : (mark % 10 == 0 ? 8 : 5);
    c.line(cx + ux * (r - length), cy + uy * (r - length), cx + ux * r, cy + uy * r, mark % 30 == 0 ? 2.5f : 1.5f,
           mark % 30 == 0 ? INK_WHITE : INK_LABEL);
    if (mark % 30 || !m.headingValid) continue;
    int x = cx + (int)lroundf(ux * (r - 23)), y = cy + (int)lroundf(uy * (r - 23));
    if (mark % 90 == 0) {
      c.text(x, y - 9, CARDINALS[mark / 90], fontHeading, mark == 0 ? INK_RED : INK_WHITE, AlignCentre);
    } else {
      snprintf(text, sizeof(text), "%d", mark);
      c.text(x, y - 5, text, fontSmall, INK_LABEL, AlignCentre);
    }
  }

  if (!m.headingValid) {
    c.text(cx, cy - 12, "--", fontLarge, INK_WHITE, AlignCentre);
    c.text(cx, cy + 30, m.compass == CompassNoSensor ? "NO SENSOR"
                        : m.compass == CompassCalibrating ? "CALIBRATING" : "NOT CALIBRATED",
           fontSmall, INK_LABEL, AlignCentre);
  } else {
    snprintf(text, sizeof(text), "%03d", wholeHeading(m));
    int width = c.text(cx, cy - 22, text, fontHero, INK_WHITE, AlignCentre);
    c.ring(cx + width / 2 + 3, cy - 18, 3, 2, INK_WHITE);
  }

  c.text(10, 176 + extra, "LOCK", fontSmall, INK_LABEL);
  if (_lockedHeading < 0) {
    c.text(10, 193 + extra, "--", fontBody, INK_WHITE);
  } else {
    snprintf(text, sizeof(text), "%03d\x7f", _lockedHeading);
    c.text(10, 193 + extra, text, fontBody, INK_YELLOW);
  }

  if (_lockedHeading >= 0 && m.headingValid) {
    float p = (_lockedHeading - heading - 90) * 0.01745329f;
    float x = cx + cosf(p) * (r - 4), y = cy + sinf(p) * (r - 4);
    if (y < bottom - 4) c.line(x, y, x, y, 12, INK_YELLOW);

    if (_onCourse) {
      c.text(cx, cy + 32, "ON COURSE", fontSmall, INK_GREEN, AlignCentre);
    } else {
      snprintf(text, sizeof(text), "%d\x7f", abs(turnToLock(_lockedHeading, m)));
      int half = c.text(cx, cy + 31, text, fontBody, INK_YELLOW, AlignCentre) / 2;
      turnArrow(c, _turnRight ? cx + half + 8 : cx - half - 18, cy + 38, 10, _turnRight);
    }
  }

  c.line(cx, cy - r - 1, cx, cy - r + 13, 3, INK_RED);
}

void DpvUi::renderAttitude(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  char text[24];
  struct Layout { int radius, top, depth, time, heading, rollPitch; };
  static const Layout FULL = {88, 8, 25, 58, 107, 158}, BELOW_BANNER = {78, 30, 45, 73, 116, 160};
  Layout at = m.banner ? BELOW_BANNER : FULL;
  const int extra = s.compassOnly() ? 20 : 0;
  if (extra) {
    at.radius += 6;
    at.time += 5;
    at.heading += 10;
    at.rollPitch += 16;
  }
  const float r = at.radius, cx = 102, cy = 189 + extra - r, pixelsPerDegree = 2.4f;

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
    c.text((int)cx, (int)cy + 39, "NO SENSOR", fontBody, INK_LABEL, AlignCentre);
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

  formatDepth(m, s, text, sizeof(text));
  c.text(310, at.top, depthLabel(m, s), fontSmall, INK_LABEL, AlignRight);
  c.text(310, at.depth, text, fontLarge, INK_WHITE, AlignRight);
  formatTime(m.diveSeconds, text, sizeof(text));
  if (!timeKnown(m)) snprintf(text, sizeof(text), "--");
  c.text(310, at.time, "TIME", fontSmall, INK_LABEL, AlignRight);
  c.text(310, at.time + 16, text, fontLarge, INK_WHITE, AlignRight);
  formatHeading(m, text, sizeof(text));
  c.text(310, at.heading, "HEADING", fontSmall, INK_LABEL, AlignRight);
  c.text(310, at.heading + 16, text, fontLarge, INK_WHITE, AlignRight);

  snprintf(text, sizeof(text), m.attitudeValid ? "%+d\x7f" : "--", (int)lroundf(m.roll));
  labelled(c, 262, at.rollPitch, "ROLL", text, AlignRight);
  snprintf(text, sizeof(text), m.attitudeValid ? "%+d\x7f" : "--", (int)lroundf(m.pitch));
  labelled(c, 310, at.rollPitch, "PITCH", text, AlignRight);

  compassTape(c, 193 + extra, m, _lockedHeading, _turnRight);
}

void DpvUi::renderWifi(Canvas &c, const DpvWifiStatus &w, const char *version) {
  char text[48];
  c.clear();
  auto row = [&](int y, const char *label, const char *value, const Font &font = fontLarge) {
    c.text(10, y, label, fontSmall, INK_LABEL);
    // Too wide for the screen in the large size
    c.text(10, y + 17, value, Canvas::textWidth(value, font) > Canvas::WIDTH - 20 ? fontBody : font, INK_WHITE);
  };
  if (w.phase == WifiLoading) {
    c.text(160, 50, "LOADING FIRMWARE, %", fontBody, INK_WHITE, AlignCentre);
    snprintf(text, sizeof(text), "%d", w.percent);
    c.text(160, 85, text, fontHero, INK_WHITE, AlignCentre);
    c.roundRect(20, 150, 280, 12, 6, INK_DIM);
    int width = 280 * w.percent / 100;
    if (width > 0) c.roundRect(20, 150, width < 12 ? 12 : width, 12, 6, INK_GREEN);
    c.text(160, 185, "Don't turn the handset off", fontBody, INK_AMBER, AlignCentre);
    return;
  }
  c.text(310, 8, version, fontSmall, INK_LABEL, AlignRight);
  if (w.phase == WifiJoining) {
    row(8, "JOINING WI-FI", w.network);
    c.text(10, 70, "Up to 15 seconds", fontBody, INK_WHITE);
  } else {
    row(8, w.own ? "1. JOIN THIS WI-FI" : "ON WI-FI", w.network);
    row(64, w.own ? "2. OPEN IN A BROWSER" : "OPEN IN A BROWSER", w.address);
    row(120, "PASSWORD", w.password);
    if (!w.own) {
      snprintf(text, sizeof(text), "%d dBm", w.rssi);
      c.text(310, 120, "SIGNAL", fontSmall, INK_LABEL, AlignRight);
      c.text(310, 142, text, fontBody, w.rssi < -75 ? INK_AMBER : INK_WHITE, AlignRight);
    }
    c.text(10, 182, w.message, fontBody, INK_AMBER);
  }
  c.text(160, 218, "SELECT turns Wi-Fi off", fontBody, INK_WHITE, AlignCentre);
}

void DpvUi::renderSettings(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  const int rowHeight = 30, top = m.banner ? 27 : 1, visible = (m.banner ? 6 : 7) + (s.compassOnly() ? 1 : 0);
  const int height = visible * rowHeight - 2;
  const ItemList list = itemsOf(_menu, s, m);
  const int count = list.count;
  int first = _inMenu ? list.find(_item) - 3 : 0;
  if (first > count - visible) first = count - visible;
  if (first < 0) first = 0;

  for (int i = 0; i < visible && i < count; i++) {
    Item item = list.items[first + i];
    int y = top + i * rowHeight;
    bool selected = _inMenu && item == _item;
    bool editingThis = selected && _editing;
    char value[32];
    valueText(item, m, s, value, sizeof(value));
    int valueWidth = Canvas::textWidth(value, fontBody);

    if (selected && !editingThis) c.roundRect(4, y, 306, rowHeight - 2, 6, INK_WHITE);
    if (editingThis) c.roundRect(302 - valueWidth - 10, y, valueWidth + 18, rowHeight - 2, 6, INK_WHITE);
    int nameWidth = c.text(12, y + 7, ITEM_NAMES[item], fontBody, selected && !editingThis ? INK_BLACK : INK_WHITE);
    const Digits digits = digitsOf(item);
    if (editingThis && digits.count) {
      if (s.imperial && isUse(item)) {  // Set in metric steps, which don't match the digits shown
        static const char *const STEPS[] = {", big", ", small", ", fine"};
        c.text(12 + nameWidth, y + 7, STEPS[_digit], fontBody, INK_AMBER);
      } else {  // The last part of 1000, 100, 25 is two digits, and a use has a point before its last
        int digitWidth = Canvas::textWidth("0", fontBody);
        int width = _digit == 2 && !isUse(item) ? 2 * digitWidth : digitWidth;
        int point = _digit == 2 && isUse(item) ? Canvas::textWidth(".", fontBody) : 0;
        c.roundRect(302 - valueWidth + _digit * digitWidth + point - 1, y + 3, width + 2, rowHeight - 8, 3, INK_AMBER);
      }
    }
    c.text(302, y + 7, value, fontBody, selected ? INK_BLACK : INK_LABEL, AlignRight);
  }
  if (count <= visible) return;
  // Scroll position
  c.roundRect(314, top, 3, height, 1.5f, INK_DIM);
  c.roundRect(314, top + first * height / count, 3, visible * height / count, 1.5f, INK_LABEL);
}
