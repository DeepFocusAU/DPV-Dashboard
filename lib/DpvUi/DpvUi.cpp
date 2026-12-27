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
    "Water", "End dive delay", "Units", "Compass", "Brightness", "Screen off after", "Sleep when still", "Flip screen", "Sensor Y arrow", "Attitude zero", "Wi-Fi", "Back"};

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
  int range = d.steps[digit - 1], below = value % range, step = d.steps[digit];
  below += digit == d.count - 1 ? step - below % step : step;  // The last lands on whole steps, whatever it was before
  return value / range * range + below % range;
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
    if (_item == ItemZero) {
      actions.zero = _draftZero;
      _showResult = _draftZero == ZeroNow;
      return actions;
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
    case ItemSensor:
      if (model.attitudeForward) break;  // Attitude zero found forward itself
      _draft = settings;
      _editing = true;
      break;
    case ItemZero:
      if (model.compass == CompassNoSensor || model.zeroing) break;
      _draftZero = ZeroNow;
      _canRemoveZero = model.attitudeZeroed;
      _editing = true;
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
  const float roll = fabsf(model.roll);
  if (!model.attitudeValid || roll < (_lean ? 4 : 5)) _lean = 0;  // The gap stops the colour flickering
  else if (!_lean || roll < 170) _lean = model.roll > 0 ? 1 : -1;  // Upside down, left and right are as near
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
    case ItemEndDive: _draft.endDiveAfter = (_draft.endDiveAfter + 1) % END_DIVE_COUNT; break;
    case ItemSleep: _draft.sleepAfter = (_draft.sleepAfter + 1) % SLEEP_COUNT; break;
    case ItemFlip: _draft.flipScreen = !_draft.flipScreen; break;
    case ItemSensor: _draft.sensorDirection = (_draft.sensorDirection + 1) % SENSOR_DIRECTIONS; break;
    case ItemZero:
      _draftZero = _draftZero == ZeroNow ? (_canRemoveZero ? ZeroRemove : ZeroNothing) : _draftZero == ZeroRemove ? ZeroNothing : ZeroNow;
      break;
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
      if (s.name[0] && s.pairedSender) snprintf(out, size, "%s  >", s.name);
      else if (s.pairedSender) snprintf(out, size, "%04X  >", s.pairedSender);
      else snprintf(out, size, "Not paired  >");
      return;
    case ItemHandsetMenu: text = ">"; break;
    case ItemSimulator:
      text = !m.simulatorAllowed ? "Surface only" : SIMULATOR_NAMES[edited ? _draftSimulator : m.simulator];
      break;
    case ItemPair:
      if (m.pairing) text = "Searching...";
      else if (m.pairingFailed && _showResult && item == _item) text = "None found";
      else if (s.pairedSender) {
        snprintf(out, size, s.name[0] ? "%s  %04X" : "%s%04X", s.name, s.pairedSender);
        if (Canvas::textWidth(out, fontBody) > 190) snprintf(out, size, "%s", s.name);  // No room for both
        return;
      }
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
    case ItemEndDive: {
      const int seconds = END_DIVE_SECONDS[s.endDiveAfter];
      snprintf(out, size, seconds < 60 ? "%d s" : "%d min", seconds < 60 ? seconds : seconds / 60);
      return;
    }
    case ItemSleep:
      if (s.sleepAfter) { snprintf(out, size, "%u min", SLEEP_MINUTES[s.sleepAfter]); return; }
      text = "Never";
      break;
    case ItemFlip: text = s.flipScreen ? "Yes" : "No"; break;
    case ItemZero:
      if (edited) text = _draftZero == ZeroNow ? "Zero now" : _draftZero == ZeroRemove ? "Remove" : "Cancel";
      else if (m.zeroLift) text = "Lift nose, hold";
      else if (m.zeroing) text = "Hold level...";
      else if (_showResult && item == _item) text = m.zeroFailed ? "Failed, it moved" : m.attitudeForward ? "Done" : "Done, no lift";
      else if (m.compass == CompassNoSensor) text = "No sensor";
      else text = !m.attitudeZeroed ? "Not set" : m.attitudeForward ? "Set" : "Set, no lift";
      break;
    case ItemSensor:
      if (m.attitudeForward) { text = "By zero"; break; }
      text = SENSOR_NAMES[s.sensorDirection % SENSOR_DIRECTIONS]; break;
    default: break;
  }
  snprintf(out, size, "%s", text);
}

// Red, amber and green each cover a third of the scale
static Ink chargeInk(float percent) {
  return percent * 3 < 100 ? INK_RED : (percent * 3 < 200 ? INK_AMBER : INK_GREEN);
}
static Ink powerInk(float percent) { return chargeInk(100 - percent); }

// Where the DPV's line at the bottom starts. Pages without it can use the space.
static const int DPV_TOP = 214;

// The DPV's charge, or a message about it
static void dpvBattery(Canvas &c, const DpvModel &m) {
  if (m.dpvMessage) {
    c.fillRect(0, DPV_TOP, Canvas::WIDTH, Canvas::HEIGHT - DPV_TOP, m.dpvAlarm ? INK_RED : INK_AMBER);
    const Font &font = Canvas::textWidth(m.dpvMessage, fontTitle) <= 304 ? fontTitle : fontBody;
    c.text(Canvas::WIDTH / 2, 227 - font.capHeight / 2, m.dpvMessage, font, m.dpvAlarm ? INK_WHITE : INK_BLACK, AlignCentre);
    return;
  }
  // A battery that says whose charge this is, in the colour of the bar
  const Ink ink = m.chargeValid ? chargeInk(m.chargePercent) : INK_LABEL;
  c.roundRect(8, 217, 48, 21, 6, ink);
  c.roundRect(10, 219, 44, 17, 4, INK_BLACK);
  c.roundRect(57, 223, 3, 9, 1, ink);
  c.text(32, 221, "DPV", fontBody, ink, AlignCentre);

  const int x = 68, y = 220, width = 164, height = 16;
  c.roundRect(x, y, width, height, height / 2, INK_DIM);
  if (m.chargeValid && m.chargePercent > 0) {
    int w = (int)(width * fminf(m.chargePercent, 100) / 100);
    c.roundRect(x, y, w < height ? height : w, height, height / 2, ink);
  }
  char text[16];
  snprintf(text, sizeof(text), m.chargeValid ? "%d%%" : "--", (int)m.chargePercent);
  bool low = m.chargeValid && batteryLow(m.chargePercent);
  c.text(312, 218, text, fontTitle, low ? INK_RED : INK_WHITE, AlignRight);
}

void DpvUi::render(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  c.clear();
  if (m.banner) {
    c.fillRect(0, 0, Canvas::WIDTH, BANNER_HEIGHT, m.bannerGuides ? INK_SKY : INK_RED);
    c.text(Canvas::WIDTH / 2, 2, m.banner, fontTitle, INK_WHITE, AlignCentre);
  }
  if (!s.compassOnly() && _page != PageCompass) dpvBattery(c, m);  // The compass page shows it only when something is wrong
  if (_page == PageMain) renderMain(c, m, s);
  if (_page == PageCompass) renderCompass(c, m, s);
  if (_page == PageAttitude) renderAttitude(c, m, s);
  if (_page == PagePower) renderPower(c, m, s);
  if (_page == PageRadio) renderRadio(c, m, s);
  if (_page == PageSettings) renderSettings(c, m, s);
}

static void formatTemperature(const DpvModel &m, const DpvSettings &s, char *out, size_t size) {
  float shown = roundf((s.imperial ? m.waterTemperature * 1.8f + 32 : m.waterTemperature) * 10) / 10;
  if (shown == 0) shown = 0;  // Not -0.0
  if (m.depthValid) snprintf(out, size, "%.1f", shown);
  else snprintf(out, size, "--");
}

static const int BATTERY_WIDTH = 57, ICON_HEIGHT = 20;  // The width includes the tip
static const int BAR_WIDTH = 5, BAR_PITCH = 7, SIGNAL_WIDTH = SignalBars::MOST * BAR_PITCH - (BAR_PITCH - BAR_WIDTH);

// The handset's own battery. x and y are its top left corner.
// Larger than the usual size, the text is bold and as large as fits
static void handsetBattery(Canvas &c, int x, int y, int percent, int fullWidth = BATTERY_WIDTH, int height = ICON_HEIGHT) {
  const int width = fullWidth - 3;
  char text[16];
  if (percent > 100) percent = 100;
  c.roundRect(x + width + 1, y + height / 2 - 4, 2, 8, 1, INK_LABEL);
  int w = width * percent / 100;
  if (w < 4) w = 4;
  snprintf(text, sizeof(text), "%d%%", percent);
  const Font *font = &fontBody;
  if (height > ICON_HEIGHT) font = Canvas::textWidth(text, fontTitle) <= width - 6 ? &fontTitle : &fontRose;
  const int middle = x + width / 2, textY = y + (height - font->capHeight) / 2;
  Ink ink = chargeInk(percent);
  if (batteryLow(percent)) {  // Red text, on black as it can't be read on a red fill
    c.roundRect(x, y, width, height, 5, INK_RED);
    c.roundRect(x + 2, y + 2, width - 4, height - 4, 4, INK_BLACK);
    c.text(middle, textY, text, *font, INK_RED, AlignCentre);
    return;
  }
  c.roundRect(x, y, width, height, 5, INK_DIM);
  // Green and amber need black text, and red and the empty part white
  c.clipColumns(x, x + w);
  c.roundRect(x, y, width, height, 5, ink);
  c.text(middle, textY, text, *font, ink == INK_RED ? INK_WHITE : INK_BLACK, AlignCentre);
  c.clipColumns(x + w, x + width);
  c.text(middle, textY, text, *font, INK_WHITE, AlignCentre);
  c.clipNone();
}

// How well the DPV is heard: rising bars, as on a phone
static void signalBars(Canvas &c, int x, int y, int bars) {
  for (int i = 0; i < SignalBars::MOST; i++) {
    int height = ICON_HEIGHT - 3 * (SignalBars::MOST - 1 - i);
    c.roundRect(x + i * BAR_PITCH, y + ICON_HEIGHT - height, BAR_WIDTH, height, 1, i < bars ? INK_WHITE : INK_DIM);
  }
}

// The top of the main and power pages: a label at each end and, with equal gaps between
// them, the DPV's signal and the handset's battery. y is the top of the labels.
static void topRow(Canvas &c, int y, const char *left, const char *right, const DpvModel &m, Ink rightInk = INK_LABEL) {
  const bool signal = m.signalBars >= 0, battery = m.handsetPercent >= 0;  // No battery when running from USB
  const int icons = y + (fontBody.capHeight - ICON_HEIGHT) / 2;

  int x = 10 + c.text(10, y, left, fontBody, INK_LABEL);
  int space = 310 - c.text(310, y, right, fontBody, rightInk, AlignRight) - x;
  int gaps = 1;
  if (signal) { space -= SIGNAL_WIDTH; gaps++; }
  if (battery) { space -= BATTERY_WIDTH; gaps++; }
  // The next gap, so that what doesn't divide evenly is spread over them
  auto gap = [&] { int g = space / gaps; space -= g; gaps--; return g; };

  if (signal) {
    x += gap();
    signalBars(c, x, icons, m.signalBars);
    x += SIGNAL_WIDTH;
  }
  if (battery) handsetBattery(c, x + gap(), icons, m.handsetPercent);
}

static void formatTime(uint32_t seconds, char *out, size_t size) {
  snprintf(out, size, "%u:%02u", (unsigned)(seconds / 60), (unsigned)(seconds % 60));
}

static bool timeKnown(const DpvModel &m) { return m.depthValid || m.diving || m.surfaced; }

// Bottom time or, after a dive, the time at the surface: green, so that they can't be mixed up
static const char *timeLabel(const DpvModel &m) { return m.surfaced ? "SURF TIME" : "TIME"; }
static Ink timeInk(const DpvModel &m) { return m.surfaced ? INK_GREEN : INK_WHITE; }
static void formatTime(const DpvModel &m, char *out, size_t size) {
  if (timeKnown(m)) formatTime(m.surfaced ? m.surfaceSeconds : m.diveSeconds, out, size);
  else snprintf(out, size, "--");
}

// Seconds are smaller than minutes
static const Font &secondsFont(const Font &minutes) {
  if (&minutes == &fontGiant) return fontBig;
  if (&minutes == &fontHero) return fontMiddle;
  if (&minutes == &fontBig) return fontCardinal;
  if (&minutes == &fontTall) return fontCardinal;
  if (&minutes == &fontMiddle || &minutes == &fontFigure) return fontTitle;
  return fontRose;
}

// A figure, or a time as minutes:seconds, with y at its top
static int figureWidth(const char *text, const Font &font) {
  const char *seconds = strchr(text, ':');
  if (!seconds) return Canvas::textWidth(text, font);
  char minutes[16];
  snprintf(minutes, sizeof(minutes), "%.*s", (int)(seconds - text), text);
  return Canvas::textWidth(minutes, font) + Canvas::textWidth(seconds, secondsFont(font));
}

static void drawFigure(Canvas &c, int x, int y, const char *text, const Font &font, Ink ink, Align align) {
  if (align == AlignRight) x -= figureWidth(text, font);
  const char *seconds = strchr(text, ':');
  if (!seconds) {
    c.text(x, y, text, font, ink);
    return;
  }
  char minutes[16];
  snprintf(minutes, sizeof(minutes), "%.*s", (int)(seconds - text), text);
  const Font &small = secondsFont(font);
  x += c.text(x, y, minutes, font, ink);
  c.text(x, y + font.capHeight - small.capHeight, seconds, small, ink);
}

// A dial that text beside it has to stay clear of
struct Round { float x, y, r; };
static const Font *const FIGURES[] = {&fontHero, &fontBig, &fontTall, &fontMiddle, &fontFigure, &fontCardinal, &fontTitle, &fontRose, &fontBody};

// The largest figures, up to a height, that fit between the left or right edge of the
// screen and a dial. They stand on y, or hang from it. Returns their height.
static int besideDial(Canvas &c, const Round &dial, int y, bool hang, const char *text, int highest, Ink ink, Align align) {
  static const int EDGE = 4;
  const Font *font = nullptr;
  bool fits = false;
  for (const Font *f : FIGURES) {
    if (f->capHeight > highest || (f == &fontRose && !strpbrk(text, "0123456789"))) continue;  // It has no letters
    font = f;
    const float width = figureWidth(text, *f) + EDGE;
    const float top = hang ? y : y - f->capHeight, bottom = top + f->capHeight;
    const float dx = align == AlignLeft ? dial.x - width : Canvas::WIDTH - width - dial.x;
    const float dy = dial.y < top ? top - dial.y : dial.y > bottom ? dial.y - bottom : 0;
    fits = dx > 0 && dx * dx + dy * dy >= dial.r * dial.r;
    if (fits) break;
  }
  if (!fits) {  // The smallest covers the ends of a few marks instead
    const int width = figureWidth(text, *font) + EDGE + 3;
    c.fillRect(align == AlignLeft ? 0 : Canvas::WIDTH - width, (hang ? y : y - font->capHeight) - 3, width, font->capHeight + 6, INK_BLACK);
  }
  drawFigure(c, align == AlignLeft ? EDGE : Canvas::WIDTH - EDGE, hang ? y : y - font->capHeight, text, *font, ink, align);
  return font->capHeight;
}

static const char *depthLabel(const DpvModel &m, const DpvSettings &s) {
  if (m.depthValid && !m.diving) return "SURFACE";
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

static void formatHeading(const DpvModel &m, char *out, size_t size) {
  if (m.headingValid) snprintf(out, size, "%03d", wholeHeading(m));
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
    if (mark % 45) c.line(x, y + 7, x, y + 17, 3, INK_GREY);
    else c.text((int)(x + 0.5f), y + 3, NAMES[mark / 45], fontHeading, mark ? INK_WHITE : INK_RED, AlignCentre);
  }
  // The N is red, as the centre line is. So a line that would cross it is only drawn above and below.
  const float north = cx + (fmodf(540 - m.heading, 360) - 180) * pixelsPerDegree;
  auto upright = [&](float x, float width, float inset, Ink ink) {
    if (fabsf(x - north) > 13) {
      c.line(x, y + inset, x, y + 24 - inset, width, ink);
      return;
    }
    const int across = (int)width + 3, left = (int)(x + 0.5f) - across / 2;
    c.fillRect(left, y - 3, across, 5, ink);
    c.fillRect(left, y + 23, across, 5, ink);
  };
  if (locked >= 0) {
    float offset = fmodf(locked - m.heading + 540, 360) - 180;
    float x = cx + offset * pixelsPerDegree;
    if (fabsf(offset) <= 78) {
      upright(x, 6, 1, INK_YELLOW);
    } else {
      c.fillRect(turnRight ? 296 : 0, y, 24, 25, INK_BLACK);
      turnArrow(c, turnRight ? 301 : 3, y + 12, 16, turnRight);
    }
  }
  upright(cx, 3, 0, INK_RED);
}

static const int LABEL_GAP = 7;  // Between a label and its figure, on the attitude and power pages

// Under the top row: the two main figures of a page, standing on the same line, in the largest
// sizes that fit side by side
static void topFigures(Canvas &c, int top, int baseline, const char *left, const char *right, Ink rightInk, int gap = 3) {
  static const Font *const SIZES[][2] = {{&fontGiant, &fontHero}, {&fontGiant, &fontBig}, {&fontGiant, &fontMiddle},
                                         {&fontHero, &fontHero}, {&fontHero, &fontBig}, {&fontHero, &fontMiddle},
                                         {&fontBig, &fontMiddle}, {&fontBig, &fontCardinal}};
  const Font *const *size = nullptr;
  for (const auto &pair : SIZES) {
    size = pair;
    if (baseline - pair[0]->capHeight < top + 14 + gap) continue;
    if (Canvas::textWidth(left, *pair[0]) + figureWidth(right, *pair[1]) <= 298) break;
  }
  c.text(7, baseline - size[0]->capHeight, left, *size[0], INK_WHITE);
  drawFigure(c, 313, baseline - size[1]->capHeight, right, *size[1], rightInk, AlignRight);
}

// Roll and pitch only: a thick bar that leans with the DPV, so the right end is down when it is
// rolled right. That is the opposite of the attitude page, which shows the horizon as a plane
// does (Damien, 2026-12-26). With pitch it moves as the horizon does, behind an amber dot for
// level. White near level, red rolled left and green rolled right. It stays within WIDE and HIGH
// of the middle.
static void leanBar(Canvas &c, float cx, float cy, const DpvModel &m, int lean) {
  static const float WIDE = 38, HIGH = 31, THICK = 10;
  static const float MOST_PITCH = 30, PIXELS_PER_DEGREE = 0.85f;
  if (!m.attitudeValid) {
    c.text((int)cx, (int)cy - fontCardinal.capHeight / 2, "--", fontCardinal, INK_WHITE, AlignCentre);
    return;
  }
  const float a = m.roll * 0.01745329f, ux = cosf(a), uy = sinf(a);
  const float offset = fmaxf(-MOST_PITCH, fminf(MOST_PITCH, m.pitch)) * PIXELS_PER_DEGREE;
  const float dx = -uy * offset, dy = ux * offset;  // The middle of the bar
  // Each end stops at the side of the area
  auto reach = [&](float x, float y) {
    float most = WIDE - THICK / 2;
    if (fabsf(x) > 0.01f) most = fminf(most, ((WIDE - THICK / 2) - (x > 0 ? dx : -dx)) / fabsf(x));
    if (fabsf(y) > 0.01f) most = fminf(most, ((HIGH - THICK / 2) - (y > 0 ? dy : -dy)) / fabsf(y));
    return most;
  };
  const float ahead = reach(ux, uy), behind = reach(-ux, -uy);
  c.line(cx + dx - ux * behind, cy + dy - uy * behind, cx + dx + ux * ahead, cy + dy + uy * ahead, THICK,
         lean < 0 ? INK_RED : lean > 0 ? INK_GREEN : INK_WHITE);
  c.line(cx, cy, cx, cy, 14, INK_BLACK);
  c.line(cx, cy, cx, cy, 9, INK_AMBER);
}

void DpvUi::renderMain(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  char text[24];
  const bool noDpv = s.compassOnly();
  // Depth and time stand on the same line, then the strip and the row below it, with equal
  // gaps. With a locked heading that row is higher, as the turn to it goes underneath, unless
  // there is no DPV line at the bottom.
  struct Layout { int top, figures, tape, row; };
  static const Layout FULL[] = {{5, 83, 95, 132}, {5, 83, 88, 120}, {5, 83, 101, 144}};
  static const Layout BELOW_BANNER[] = {{27, 90, 100, 135}, {27, 90, 92, 120}, {27, 90, 105, 145}};
  const Layout &at = (m.banner ? BELOW_BANNER : FULL)[noDpv ? 2 : _lockedHeading >= 0 ? 1 : 0];
  const int row = at.row, figures = row + 66;

  topRow(c, at.top, depthLabel(m, s), timeLabel(m), m, m.surfaced ? INK_GREEN : INK_LABEL);
  char depth[16];
  formatDepth(m, s, depth, sizeof(depth));
  formatTime(m, text, sizeof(text));
  topFigures(c, at.top, at.figures, depth, text, timeInk(m));

  compassTape(c, at.tape, m, _lockedHeading, _turnRight);

  // Motor (or temperature without a DPV), attitude and heading, side by side
  const int x = noDpv ? 10 : 33;
  if (noDpv) {
    c.text(x, row, s.imperial ? "TEMP \x7f" "F" : "TEMP \x7f" "C", fontBody, INK_LABEL);
    formatTemperature(m, s, text, sizeof(text));
  } else {
    // Power being used now, out of the motor's maximum
    c.text(x, row, "MOTOR %", fontBody, INK_LABEL);
    const int height = figures - row;
    c.roundRect(8, row, 18, height, 5, INK_DIM);
    if (m.motorValid && m.motorPercent >= 1) {
      int h = (int)(height * fminf(m.motorPercent, 100) / 100);
      if (h < 6) h = 6;
      c.roundRect(8, figures - h, 18, h, 5, powerInk(m.motorPercent));
    }
    if (m.motorValid) snprintf(text, sizeof(text), "%d", (int)lroundf(fminf(m.motorPercent, 999)));
    else snprintf(text, sizeof(text), "--");
  }
  // The horizon bar is midway between two digits of motor power and the heading, so three are smaller
  const int middle = noDpv ? 167 : (x + Canvas::textWidth("00", fontBig) + 313 - Canvas::textWidth("000", fontHero)) / 2;
  const Font &font = x + Canvas::textWidth(text, fontBig) <= middle - 40 ? fontBig : fontMiddle;
  c.text(x, figures - font.capHeight, text, font, INK_WHITE);

  leanBar(c, middle, row + 47, m, _lean);

  if (_lockedHeading < 0) {
    c.text(312, row, "HEADING \x7f", fontBody, INK_LABEL, AlignRight);
  } else {
    snprintf(text, sizeof(text), "LOCK %03d", _lockedHeading);
    c.text(312, row, text, fontBody, INK_YELLOW, AlignRight);
  }
  formatHeading(m, text, sizeof(text));
  c.text(313, figures - fontHero.capHeight, text, fontHero, INK_WHITE, AlignRight);
  if (_lockedHeading < 0 || !m.headingValid) return;

  // The arrow is on the side to turn to
  const int cx = 262, turnY = figures + 7;
  if (_onCourse) {
    c.text(312, turnY, "ON COURSE", fontBody, INK_GREEN, AlignRight);
  } else {
    snprintf(text, sizeof(text), "%d\x7f", abs(turnToLock(_lockedHeading, m)));
    c.text(cx, turnY, text, fontTitle, INK_YELLOW, AlignCentre);
    turnArrow(c, _turnRight ? cx + 33 : cx - 49, turnY + 9, 16, _turnRight);
  }
}

// Three texts across the page. The middle one moves aside if one next to it is wide.
static void threeAcross(Canvas &c, int y, const char *const texts[3], const Font &font, const Ink inks[3]) {
  static const int LEFT = 8, RIGHT = 312, GAP = 8;
  const int half = Canvas::textWidth(texts[1], font) / 2;
  const int least = LEFT + Canvas::textWidth(texts[0], font) + GAP + half;
  const int most = RIGHT - Canvas::textWidth(texts[2], font) - GAP - half;
  int middle = Canvas::WIDTH / 2;
  if (least > most) middle = (least + most) / 2;
  else if (middle < least) middle = least;
  else if (middle > most) middle = most;
  c.text(LEFT, y, texts[0], font, inks[0]);
  c.text(middle, y, texts[1], font, inks[1], AlignCentre);
  c.text(RIGHT, y, texts[2], font, inks[2], AlignRight);
}

// Labels at y with their figures below, all three in the largest size that fits
static void threeFigures(Canvas &c, int y, const char *const labels[3], const char *const texts[3], const Ink inks[3]) {
  static const Ink LABELS[3] = {INK_LABEL, INK_LABEL, INK_LABEL};
  threeAcross(c, y, labels, fontBody, LABELS);
  static const Font *const SIZES[] = {&fontFigure, &fontCardinal, &fontTitle};
  const Font *font = nullptr;
  for (const Font *f : SIZES) {
    font = f;
    int width = 0;
    for (int i = 0; i < 3; i++) width += Canvas::textWidth(texts[i], *f);
    if (width <= 304 - 2 * 10) break;
  }
  threeAcross(c, y + 14 + LABEL_GAP + fontFigure.capHeight - font->capHeight, texts, *font, inks);
}

// Everything about the DPV's battery and motor
void DpvUi::renderPower(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  char a[16], b[16], d[16];
  topRow(c, m.banner ? 27 : 5, s.imperial ? "RANGE mi" : "RANGE km", s.imperial ? "TEMP \x7f" "F" : "TEMP \x7f" "C", m);
  formatRange(m.rangeValid, m.rangeMetres, s, a, sizeof(a));
  formatTemperature(m, s, b, sizeof(b));
  topFigures(c, m.banner ? 27 : 5, m.banner ? 88 : 86, a, b, INK_WHITE, LABEL_GAP);

  const bool outside = m.dpvValid && s.cells && (m.volts < s.emptyVolts() || m.volts > s.fullVolts() * 1.012f);
  const Ink inks[3] = {outside ? INK_RED : INK_WHITE, INK_WHITE, INK_WHITE}, white[3] = {INK_WHITE, INK_WHITE, INK_WHITE};
  const char *const texts[3] = {a, b, d};
  snprintf(a, sizeof(a), m.dpvValid ? "%.1f" : "--", m.volts);
  snprintf(b, sizeof(b), m.dpvValid ? "%.1f" : "--", m.amps);
  snprintf(d, sizeof(d), m.dpvValid ? "%ld" : "--", lroundf(m.volts * m.amps));
  static const char *const NOW[3] = {"VOLTS", "AMPS", "WATTS"};
  threeFigures(c, 98, NOW, texts, inks);

  snprintf(a, sizeof(a), m.leftValid ? "%d" : "--", (int)m.wattHoursLeft);
  snprintf(b, sizeof(b), m.dpvValid ? "%d" : "--", (int)m.wattHoursUsed);
  formatRange(m.maxRangeValid, m.maxRangeMetres, s, d, sizeof(d));
  static const char *const ENERGY[2][3] = {{"LEFT Wh", "USED Wh", "AT MAX km"}, {"LEFT Wh", "USED Wh", "AT MAX mi"}};
  threeFigures(c, 158, ENERGY[s.imperial], texts, white);
}

// How well the DPV is heard. Large, to be read through a housing during a range test.
void DpvUi::renderRadio(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  struct Layout { int bar, height, top; };
  static const Layout FULL = {8, 30, 48}, BELOW_BANNER = {28, 20, 56};
  const Layout &at = m.banner ? BELOW_BANNER : FULL;
  const int top = at.top, second = top + 80;
  char text[24];
  if (!m.radioWorking) {
    c.text(160, 85, "NO RADIO", fontLarge, INK_RED, AlignCentre);
    c.text(160, 120, "Check the LoRa module's wires", fontBody, INK_WHITE, AlignCentre);
    return;
  }

  // Red, amber or green, and longer when stronger
  const int width = Canvas::WIDTH - 20;
  c.roundRect(10, at.bar, width, at.height, 6, INK_DIM);
  if (m.radioStrength < 0) {
    c.text(160, at.bar + at.height / 2 - fontBody.capHeight / 2, "NO SIGNAL", fontBody, INK_WHITE, AlignCentre);
  } else {
    int w = width * m.radioStrength / 100;
    c.roundRect(10, at.bar, w < 12 ? 12 : w, at.height, 6, chargeInk(m.radioStrength));
  }

  c.text(10, top, "SIGNAL dBm", fontSmall, INK_LABEL);
  snprintf(text, sizeof(text), m.radioHeard ? "%d" : "--", m.radioRssi);
  c.text(8, top + 18, text, fontHero, INK_WHITE);
  c.text(310, top, "SNR dB", fontSmall, INK_LABEL, AlignRight);
  snprintf(text, sizeof(text), m.radioHeard ? "%.1f" : "--", m.radioSnr);
  c.text(310, top + 28, text, fontLarge, INK_WHITE, AlignRight);

  snprintf(text, sizeof(text), "HEARD, LAST %d s", m.radioWindowSeconds);
  c.text(10, second, text, fontSmall, INK_LABEL);
  snprintf(text, sizeof(text), m.radioPercent >= 0 ? "%d%%" : "--", m.radioPercent);
  c.text(10, second + 18, text, fontLarge, m.radioPercent < 0 ? INK_WHITE : chargeInk(m.radioPercent));
  c.text(310, second, "SILENT FOR", fontSmall, INK_LABEL, AlignRight);
  snprintf(text, sizeof(text), m.radioHeard ? "%lu s" : "--", (unsigned long)m.radioSilentSeconds);
  c.text(310, second + 18, text, fontLarge, INK_WHITE, AlignRight);

  // The range in use, and why it is not the one in settings
  int rangeWidth = c.text(10, second + 61, m.radioLong ? "Long range" : "Normal range", fontBody, INK_WHITE);
  if (m.radioLong != s.longRange) {
    c.text(20 + rangeWidth, second + 61, !s.pairedSender ? "DPV not paired" : m.radioRefused ? "Sender didn't change" : "Changing...", fontBody, INK_AMBER);
  }
}

// A dial that turns under a fixed red line, with the locked heading marked on it. It is as
// large as the figures in the corners allow, and runs off the bottom of the screen a little.
void DpvUi::renderCompass(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  static const char *const CARDINALS[] = {"N", "E", "S", "W"};
  const int cx = 160, cy = 138, r = 112;
  const Round dial = {(float)cx, (float)cy, r + 2.0f};
  char text[24];

  // The DPV's line only comes up for a fault or a charge that is getting low. The corners
  // move up for it and the dial goes on behind, so that a signal that comes and goes
  // doesn't move the rest.
  const bool showDpv = !s.compassOnly() && (m.dpvMessage || (m.chargeValid && batteryLow(m.chargePercent)));

  const float heading = m.headingValid ? m.heading : 0;
  // Each mark is the one before turned by 5 degrees, as sines are slow on the ESP32
  static const float STEP_COS = 0.99619470f, STEP_SIN = 0.08715574f;
  float ux = cosf((-heading - 95) * 0.01745329f), uy = sinf((-heading - 95) * 0.01745329f);
  for (int mark = 0; mark < 360; mark += 5) {
    const float before = ux;
    ux = ux * STEP_COS - uy * STEP_SIN;
    uy = uy * STEP_COS + before * STEP_SIN;
    if (!c.shows((int)(cy + uy * (r - 30)) - 16, (int)(cy + uy * (r - 30)) + 16) &&
        !c.shows((int)(cy + uy * r) - 16, (int)(cy + uy * r) + 16)) continue;
    const bool major = mark % 30 == 0;
    int length = major ? 13 : (mark % 10 == 0 ? 10 : 6);
    c.line(cx + ux * (r - length), cy + uy * (r - length), cx + ux * (r - 2), cy + uy * (r - 2),
           major ? 4 : (mark % 10 == 0 ? 2.5f : 1.5f), major ? INK_WHITE : INK_GREY);
    if (!major || !m.headingValid) continue;
    int x = cx + (int)lroundf(ux * (r - 30)), y = cy + (int)lroundf(uy * (r - 30));
    if (showDpv && y + 12 > DPV_TOP - 2) continue;  // Better none than half of one
    if (mark % 90 == 0) {
      c.text(x, y - 12, CARDINALS[mark / 90], fontCardinal, mark == 0 ? INK_RED : INK_WHITE, AlignCentre);
    } else {
      snprintf(text, sizeof(text), "%d", mark);
      c.text(x, y - 7, text, fontRose, INK_LABEL, AlignCentre);
    }
  }

  formatHeading(m, text, sizeof(text));
  c.text(cx, cy - 27, text, fontHero, INK_WHITE, AlignCentre);
  if (!m.headingValid) {
    c.text(cx, cy + 32, m.compass == CompassNoSensor ? "NO SENSOR"
                        : m.compass == CompassCalibrating ? "CALIBRATING" : "NOT CALIBRATED",
           fontBody, INK_LABEL, AlignCentre);
  } else if (_lockedHeading >= 0) {
    float p = (_lockedHeading - heading - 90) * 0.01745329f;
    float x = cx + cosf(p) * (r - 7), y = cy + sinf(p) * (r - 7);
    c.line(x, y, x, y, 15, INK_YELLOW);
    if (_onCourse) {
      c.text(cx, cy + 25, "ON COURSE", fontBody, INK_GREEN, AlignCentre);
    } else {
      snprintf(text, sizeof(text), "%d\x7f", abs(turnToLock(_lockedHeading, m)));
      int half = c.text(cx, cy + 25, text, fontTitle, INK_YELLOW, AlignCentre) / 2;
      turnArrow(c, _turnRight ? cx + half + 5 : cx - half - 19, cy + 34, 14, _turnRight);
    }
  }
  c.line(cx, cy - r - 1, cx, cy - r + 15, 5, INK_RED);

  // Depth and time, without labels to leave the space to the figures
  const int top = m.banner ? BANNER_HEIGHT + 3 : 3;
  formatDepth(m, s, text, sizeof(text));
  int height = besideDial(c, dial, top, true, text, fontMiddle.capHeight, INK_WHITE, AlignLeft);
  if (_lockedHeading >= 0) {
    snprintf(text, sizeof(text), "%03d", _lockedHeading);
    const int y = top + height + 7;
    height = besideDial(c, dial, y, true, text, fontCardinal.capHeight, INK_YELLOW, AlignLeft);
    besideDial(c, dial, y + height + 5, true, "LOCK", fontBody.capHeight, INK_YELLOW, AlignLeft);
  }
  formatTime(m, text, sizeof(text));
  height = besideDial(c, dial, top, true, text, fontMiddle.capHeight, timeInk(m), AlignRight);
  if (m.surfaced) besideDial(c, dial, top + height + 5, true, "SURF", fontBody.capHeight, INK_GREEN, AlignRight);

  if (showDpv) {
    c.fillRect(0, DPV_TOP - 2, Canvas::WIDTH, Canvas::HEIGHT - DPV_TOP + 2, INK_BLACK);
    dpvBattery(c, m);
  }
  const int bottom = showDpv ? DPV_TOP - 5 : 236;

  // The lower corners: the handset's battery and the temperature
  if (m.handsetPercent >= 0) {
    const int width = showDpv ? BATTERY_WIDTH : 69, height = showDpv ? ICON_HEIGHT : 27;
    c.roundRect(-5, bottom - height, width + 11, height + 3, 5, INK_BLACK);  // Over the ends of a few marks
    handsetBattery(c, 3, bottom - height, m.handsetPercent, width, height);
  }
  formatTemperature(m, s, text, sizeof(text));
  height = besideDial(c, dial, bottom, false, text, fontMiddle.capHeight, INK_WHITE, AlignRight);
  besideDial(c, dial, bottom - height - 5, false, s.imperial ? "\x7f" "F" : "\x7f" "C", fontBody.capHeight, INK_LABEL, AlignRight);
}

void DpvUi::renderAttitude(Canvas &c, const DpvModel &m, const DpvSettings &s) const {
  char text[24];
  const int top = m.banner ? BANNER_HEIGHT + 2 : 1;
  const int tape = s.compassOnly() ? 214 : 188;  // Without a DPV there is more room
  const int height = tape - 2 - top;
  // Wider than this, bottom time has to be smaller
  const float r = fminf(height / 2.0f, 97), cx = r + 1, cy = top + height / 2.0f, pixelsPerDegree = 2.4f;

  if (m.attitudeValid) {
    c.horizon(cx, cy, r, m.roll, m.pitch * pixelsPerDegree, INK_SKY, INK_GROUND);
    float a = -m.roll * 0.01745329f;
    float ux = cosf(a), uy = sinf(a);
    for (int degrees = -60; degrees <= 60; degrees += 10) {
      if (degrees == 0) continue;
      float offset = (m.pitch - degrees) * pixelsPerDegree;
      if (fabsf(offset) > r - 34) continue;
      float mx = cx - uy * offset, my = cy + ux * offset;
      float half = degrees % 20 == 0 ? 26 : 14;
      c.line(mx - ux * half, my - uy * half, mx + ux * half, my + uy * half, 2.5f, INK_WHITE);
      if (degrees % 20 == 0) {
        snprintf(text, sizeof(text), "%d", degrees < 0 ? -degrees : degrees);
        c.text((int)(mx + ux * 41), (int)(my + uy * 41) - 7, text, fontRose, INK_WHITE, AlignCentre);
      }
    }
    // Roll pointer moves against the fixed scale
    float p = (m.roll - 90) * 0.01745329f;
    c.line(cx + cosf(p) * (r - 26), cy + sinf(p) * (r - 26), cx + cosf(p) * (r - 15), cy + sinf(p) * (r - 15), 6,
           INK_AMBER);
  } else {
    c.text((int)cx, (int)cy + 39, "NO SENSOR", fontBody, INK_LABEL, AlignCentre);
  }
  // Inside the dial, which can then be larger
  static const int MARKS[] = {-60, -45, -30, -20, -10, 0, 10, 20, 30, 45, 60};
  for (int mark : MARKS) {
    float p = (mark - 90) * 0.01745329f;
    float inner = mark % 30 == 0 ? r - 13 : r - 9;
    c.line(cx + cosf(p) * (r - 2), cy + sinf(p) * (r - 2), cx + cosf(p) * inner, cy + sinf(p) * inner, 2.5f, INK_WHITE);
  }
  c.ring(cx, cy, r - 1, 2, INK_LABEL);
  // The DPV
  c.line(cx - 50, cy, cx - 20, cy, 6, INK_AMBER);
  c.line(cx + 20, cy, cx + 50, cy, 6, INK_AMBER);
  c.line(cx, cy, cx, cy, 8, INK_AMBER);

  // Three figures under their labels, each as large as fits beside the dial
  const Round dial = {cx, cy, r + 4};
  const int highest = height / 3 - 25;
  // The rest of the height goes between the groups, so a label is nearest its own figure
  const int step = (height - 1 - 14 - LABEL_GAP - highest) / 2;
  int y = top + 1;
  auto figure = [&](const char *label, Ink ink) {
    c.text(316, y, label, fontBody, ink == INK_WHITE ? INK_LABEL : ink, AlignRight);
    besideDial(c, dial, y + 14 + LABEL_GAP, true, text, highest, ink, AlignRight);
    y += step;
  };
  formatDepth(m, s, text, sizeof(text));
  figure(depthLabel(m, s), INK_WHITE);
  formatTime(m, text, sizeof(text));
  figure(timeLabel(m), timeInk(m));
  formatHeading(m, text, sizeof(text));
  figure("HEADING \x7f", INK_WHITE);

  compassTape(c, tape, m, _lockedHeading, _turnRight);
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
