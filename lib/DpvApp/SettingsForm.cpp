#include "SettingsForm.h"
#include "DpvDefaults.h"

typedef std::vector<DpvOption> Options;

static const char *const HANDSET = "Handset", *const DPV = "DPV", *const SINGLE = "Single", *const DOUBLES = "Doubles";

struct Choice {
  const char *group, *key, *name;
  Options (*options)();
  int (*get)(const DpvSettings &);
  void (*set)(DpvSettings &, int);
};

// 0 is not set. Uses are in tenths. The highest are what the handset's menu can show.
struct Number {
  const char *group, *key, *name, *unit;
  int most, decimals;
  uint16_t &(*at)(DpvSettings &);
};

static Options named(std::initializer_list<const char *> names) {
  Options o;
  for (const char *name : names) o.push_back({(int)o.size(), name});
  return o;
}

static Options minutes(const uint8_t *values, int count) {
  Options o;
  for (int i = 0; i < count; i++) o.push_back({i, values[i] ? std::to_string(values[i]) + " min" : "Never"});
  return o;
}

static Options defaults() {
  Options o = {{0, "Not chosen"}};
  for (int i = 0; i < dpvDefaultCount(); i++) {
    const DpvDefault &d = dpvDefault(i);
    o.push_back({d.id, std::string(d.maker) + " - " + d.name});
  }
  return o;
}

// The type and its cells as one number
static int batteryValue(BatteryType type, int cells) { return cells ? type * 100 + cells : 0; }

static Options batteries() {
  Options o = {{0, "Not set"}};
  for (const BatteryChoice &b : BATTERIES) {
    o.push_back({batteryValue(b.type, b.cells), b.type == BatteryNimh ? "NiMH " + std::to_string(b.cells) + "S"
                                                                     : "Lead acid " + std::to_string(b.cells * 2) + " V"});
  }
  for (int cells = FEWEST_CELLS; cells <= MOST_CELLS; cells++) {
    o.push_back({batteryValue(BatteryLithium, cells), "Lithium " + std::to_string(cells) + "S"});
  }
  return o;
}

static void setDefault(DpvSettings &s, int id) {
  int found = dpvDefaultFind((uint8_t)id);
  if (found >= 0) dpvDefaultApply(s, dpvDefault(found));
  else s.defaultId = 0;  // Its figures stay
}

static void setBattery(DpvSettings &s, int value) {
  s.battery = (BatteryType)(value / 100);
  s.cells = value % 100;
}

// The DPV list is first, so that figures sent with it win over the list's
static const Choice CHOICES[] = {
    {DPV, "default", "Fill in from the DPV list", defaults, [](const DpvSettings &s) { return dpvDefaultFind(s.defaultId) < 0 ? 0 : (int)s.defaultId; }, setDefault},
    {DPV, "battery", "Battery cells", batteries, [](const DpvSettings &s) { return batteryValue(s.battery, s.cells); }, setBattery},
    {HANDSET, "mode", "Dive mode", [] { return named({"Single", "Doubles", "Compass, no DPV"}); },
     [](const DpvSettings &s) { return (int)s.diveMode; }, [](DpvSettings &s, int v) { s.diveMode = (DiveMode)v; }},
    {HANDSET, "water", "Water", [] { return named({"Salt", "Fresh"}); },
     [](const DpvSettings &s) { return (int)s.freshWater; }, [](DpvSettings &s, int v) { s.freshWater = v; }},
    {HANDSET, "endDive", "End dive delay, at the surface", [] { return named({"20 s", "1 min", "2 min", "3 min", "5 min", "10 min"}); },
     [](const DpvSettings &s) { return (int)s.endDiveAfter; }, [](DpvSettings &s, int v) { s.endDiveAfter = v; }},
    {HANDSET, "units", "Units", [] { return named({"Metric", "Stupid"}); },
     [](const DpvSettings &s) { return (int)s.imperial; }, [](DpvSettings &s, int v) { s.imperial = v; }},
    {HANDSET, "bright", "Brightness", [] { return Options{{1, "25%"}, {2, "50%"}, {3, "75%"}, {4, "100%"}}; },
     [](const DpvSettings &s) { return (int)s.brightness; }, [](DpvSettings &s, int v) { s.brightness = v; }},
    {HANDSET, "timeout", "Screen off after", [] { return minutes(SCREEN_TIMEOUT_MINUTES, SCREEN_TIMEOUT_COUNT); },
     [](const DpvSettings &s) { return (int)s.screenTimeout; }, [](DpvSettings &s, int v) { s.screenTimeout = v; }},
    {HANDSET, "sleep", "Sleep when still", [] { return minutes(SLEEP_MINUTES, SLEEP_COUNT); },
     [](const DpvSettings &s) { return (int)s.sleepAfter; }, [](DpvSettings &s, int v) { s.sleepAfter = v; }},
    {HANDSET, "flip", "Flip screen", [] { return named({"No", "Yes"}); },
     [](const DpvSettings &s) { return (int)s.flipScreen; }, [](DpvSettings &s, int v) { s.flipScreen = v; }},
    {HANDSET, "sensor", "Motion sensor Y arrow, if zeroed without a nose lift", [] { return named({"Forward", "Right", "Back", "Left"}); },
     [](const DpvSettings &s) { return (int)s.sensorDirection; }, [](DpvSettings &s, int v) { s.sensorDirection = v; }},
};

static const Choice RANGE = {DPV, "range", "Radio range", [] { return named({"Normal", "Long"}); },
                             [](const DpvSettings &s) { return (int)s.longRange; }, [](DpvSettings &s, int v) { s.longRange = v; }};

static const Number NUMBERS[] = {
    {DPV, "capacity", "Battery capacity", "Wh", 3999, 0, [](DpvSettings &s) -> uint16_t & { return s.capacityWh; }},
    {SINGLE, "use", "Use at cruise", "Wh/100 m", 999, 1, [](DpvSettings &s) -> uint16_t & { return s.use[0]; }},
    {SINGLE, "cruise", "Cruise power", "W", 3999, 0, [](DpvSettings &s) -> uint16_t & { return s.cruiseWatts[0]; }},
    {SINGLE, "max", "Max power", "W", 3999, 0, [](DpvSettings &s) -> uint16_t & { return s.maxWatts[0]; }},
    {DOUBLES, "use2", "Use at cruise", "Wh/100 m", 999, 1, [](DpvSettings &s) -> uint16_t & { return s.use[1]; }},
    {DOUBLES, "cruise2", "Cruise power", "W", 3999, 0, [](DpvSettings &s) -> uint16_t & { return s.cruiseWatts[1]; }},
    {DOUBLES, "max2", "Max power", "W", 3999, 0, [](DpvSettings &s) -> uint16_t & { return s.maxWatts[1]; }},
};

// The first is how it is now
static Options zeroes(bool zeroed, bool forward) {
  Options o = {{ZeroNothing, !zeroed ? "Not set" : forward ? "Set" : "Set, without a nose lift"}, {ZeroNow, "Zero now: hold level 2 s, then lift the nose 30 degrees"}};
  if (zeroed) o.push_back({ZeroRemove, "Remove"});
  return o;
}

static bool nameFits(const std::string &text) {
  if (text.size() > (size_t)NAME_LENGTH || (!text.empty() && (text.front() == ' ' || text.back() == ' '))) return false;
  for (char c : text) if (c < 32 || c > 126) return false;  // What the handset can show
  return true;
}

static Options simulators() { return named({"Off", "Handset only", "Sender only", "Both", "Full"}); }

std::string settingsForm(const DpvSettings &settings, SimulatorMode simulator, bool lora, bool attitudeZeroed, bool attitudeForward) {
  DpvForm form;
  DpvSettings s = settings;
  form.text(DPV, "name", "Name, instead of its id", s.name, NAME_LENGTH);
  for (const Choice &c : CHOICES) form.choice(c.group, c.key, c.name, c.get(s), c.options());
  if (lora) form.choice(RANGE.group, RANGE.key, RANGE.name, RANGE.get(s), RANGE.options());
  for (const Number &n : NUMBERS) form.number(n.group, n.key, n.name, n.unit, n.at(s), n.most, n.decimals);
  form.choice(HANDSET, "zero", "Attitude zero", ZeroNothing, zeroes(attitudeZeroed, attitudeForward));
  form.choice(HANDSET, "simulator", "Simulator", simulator, simulators());  // Last, as it is only for testing
  return form.json();
}

static bool possible(const Options &options, const std::string &text, int &value) {
  if (!dpvWholeNumber(text, 65535, value)) return false;
  for (const DpvOption &o : options) if (o.value == value) return true;
  return false;
}

std::string settingsFormSave(const DpvFormValues &values, DpvSettings &settings, SimulatorMode &simulator,
                             ZeroAction &zero) {
  DpvSettings s = settings;
  SimulatorMode sim = simulator;
  size_t used = 0;
  std::string wrong;
  // In the order of the lists above, whatever order they were sent in
  auto each = [&](const char *key, const char *name, auto apply) {
    for (const auto &v : values) {
      if (v.first != key) continue;
      used++;
      if (!apply(v.second)) wrong = std::string(name) + " can't be " + v.second;
    }
  };
  int n;
  auto choose = [&](const Choice &c) {
    each(c.key, c.name, [&](const std::string &text) {
      if (!possible(c.options(), text, n)) return false;
      c.set(s, n);
      return true;
    });
  };
  for (const Choice &c : CHOICES) choose(c);
  choose(RANGE);
  for (const Number &number : NUMBERS) {
    each(number.key, number.name, [&](const std::string &text) {
      if (!dpvWholeNumber(text, number.most, n)) return false;
      number.at(s) = (uint16_t)n;
      return true;
    });
  }
  each("name", "Name", [&](const std::string &text) {
    if (!nameFits(text)) return false;
    snprintf(s.name, sizeof(s.name), "%s", text.c_str());
    return true;
  });
  ZeroAction zeroWanted = ZeroNothing;
  each("zero", "Attitude zero", [&](const std::string &text) {
    if (!possible(zeroes(true, true), text, n)) return false;
    zeroWanted = (ZeroAction)n;
    return true;
  });
  each("simulator", "Simulator", [&](const std::string &text) {
    if (!possible(simulators(), text, n)) return false;
    sim = (SimulatorMode)n;
    return true;
  });
  if (wrong.empty() && used != values.size()) wrong = "There is a setting this firmware doesn't have";
  if (!wrong.empty()) return wrong;
  settings = s;
  simulator = sim;
  zero = zeroWanted;
  return "";
}
