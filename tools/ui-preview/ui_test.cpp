/*
  Runs the display's logic and interface on a PC: checks behaviour, then writes
  a screenshot of each page to the folder given as the first argument.
*/
#include <DpvApp.h>
#include <DpvDefaults.h>
#include <DpvAttitude.h>
#include <DpvLoraDisplay.h>
#include <DpvSendTimer.h>
#include <DpvUi.h>
#include <DpvFirmwareMark.h>
#include <SettingsForm.h>
#include <SurfacePressure.h>
#include <initializer_list>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <set>
#include <string>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static uint16_t pixels[Canvas::WIDTH * Canvas::HEIGHT];
static Canvas canvas(pixels, 0, Canvas::HEIGHT);
static std::string folder;

static void writeShot(const char *name) {
  FILE *f = fopen((folder + "/" + name + ".ppm").c_str(), "wb");
  if (!f) { printf("Can't write to %s\n", folder.c_str()); failures++; return; }
  fprintf(f, "P6 %d %d 255\n", Canvas::WIDTH, Canvas::HEIGHT);
  for (uint16_t c : pixels) {
    uint8_t rgb[3] = {(uint8_t)((c >> 11) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

static void shot(const char *name, const DpvUi &given, const DpvModel &m, const DpvSettings &s) {
  DpvUi ui = given;
  if (!ui.inMenu()) ui.tick(0, m);
  ui.render(canvas, m, s);

  // The handset draws in strips, which must give exactly the same picture
  static uint16_t strip[Canvas::WIDTH * 40];
  for (int top = 0; top < Canvas::HEIGHT; top += 40) {
    Canvas part(strip, top, 40);
    ui.render(part, m, s);
    CHECK(!memcmp(strip, pixels + top * Canvas::WIDTH, sizeof(strip)));
  }

  writeShot(name);
}

// Presses the buttons needed to select an item, in whichever menu it is. Returns how many.
static int select(DpvUi &u, DpvUi::Item item, DpvSettings &s, const DpvModel &m, uint32_t now = 0) {
  int presses = 0;
  auto find = [&](DpvUi::Item wanted) {
    DpvUi::Item from = u.item();
    while (u.item() != wanted) {
      u.handle(UiNext, s, m, now);
      presses++;
      if (u.item() == from) return false;
    }
    return true;
  };
  auto select = [&] { u.handle(UiSelect, s, m, now); presses++; };
  if (find(item)) return presses;
  if (!find(DpvUi::ItemHandsetMenu)) {  // Not in the first menu
    while (!find(DpvUi::ItemHandsetMenu)) {
      find(DpvUi::ItemBack);
      select();
    }
    if (find(item)) return presses;
  }
  for (DpvUi::Item menu : {DpvUi::ItemDpvMenu, DpvUi::ItemHandsetMenu}) {
    if (!find(menu)) continue;
    select();
    if (find(item)) return presses;
    for (DpvUi::Item inner : {DpvUi::ItemSingleMenu, DpvUi::ItemDoublesMenu}) {
      if (!find(inner)) continue;
      select();
      if (find(item)) return presses;
      find(DpvUi::ItemBack);
      select();
    }
    find(DpvUi::ItemBack);
    select();
  }
  CHECK(!"item found");
  return presses;
}

// What the sensor would read in a given attitude, worked out from the rotation
// matrix independently of the code under test. Field dips 60 degrees, as in
// southern Australia (negative dip, pointing up).
static Vec3 toBody(Vec3 world, float heading, float pitch, float roll) {
  const float d = 0.01745329f;
  float cy = cosf(heading * d), sy = sinf(heading * d), cp = cosf(pitch * d), sp = sinf(pitch * d);
  float cr = cosf(roll * d), sr = sinf(roll * d);
  Vec3 v = {cy * world.x + sy * world.y, -sy * world.x + cy * world.y, world.z};
  v = {cp * v.x - sp * v.z, v.y, sp * v.x + cp * v.z};
  return {v.x, cr * v.y + sr * v.z, -sr * v.y + cr * v.z};
}
static const Vec3 UP = {0, 0, -1};
static const Vec3 FIELD = {250, 0, -433};

static float angleBetween(float a, float b) { return fabsf(fmodf(a - b + 540, 360) - 180); }

static void testAttitude() {
  for (int h = 0; h < 360; h += 30) {
    for (int p = -60; p <= 60; p += 20) {
      for (int r = -160; r <= 160; r += 40) {
        DpvAttitude a;
        for (int i = 0; i < 3; i++) a.update(toBody(UP, h, p, r), Vec3(), toBody(FIELD, h, p, r), 0.02f);
        CHECK(angleBetween(a.heading(), h) < 0.2f);
        CHECK(fabsf(a.pitch() - p) < 0.2f && angleBetween(a.roll(), r) < 0.2f);
      }
    }
  }

  // Rolling and turning, with a gyro that counts either way and has an offset
  for (int sign = -1; sign <= 1; sign += 2) {
    DpvAttitude a;
    float worst = 0;
    const float dt = 0.02f;
    Vec3 bias = {0.02f, -0.03f, 0.01f};
    for (int i = 0; i < 3000; i++) {
      float t = i * dt;
      auto roll = [](float s) { return 30 * sinf(s * 2); };
      auto heading = [](float s) { return 90 + 40 * sinf(s * 0.7f); };
      // Body rates for zero pitch: roll rate forward, turn rate shared by right and down
      float rr = (roll(t + 0.001f) - roll(t - 0.001f)) / 0.002f * 0.01745329f;
      float hr = (heading(t + 0.001f) - heading(t - 0.001f)) / 0.002f * 0.01745329f;
      float rad = roll(t) * 0.01745329f;
      Vec3 rate = {rr, hr * sinf(rad), hr * cosf(rad)};
      Vec3 gyro = rate * (float)sign + bias;
      a.update(toBody(UP, heading(t), 0, roll(t)), gyro, toBody(FIELD, heading(t), 0, roll(t)), dt);
      if (i == 1000) CHECK(a.gyroSign() == sign);
      if (i > 1000) worst = fmaxf(worst, fmaxf(angleBetween(a.roll(), roll(t)), angleBetween(a.heading(), heading(t))));
    }
    printf("Attitude while moving, gyro %+d: within %.1f degrees\n", sign, worst);
    CHECK(worst < 6);
  }
}

// A sensor turned in its mounting reads what a handset turned that much would, tilted or not
static void testSensorDirection() {
  for (int y = 0; y < SensorDirectionCount; y++) {
    auto reads = [&](Vec3 handset) { return toBody(handset, y * 90, 0, 0); };
    for (int h = 0; h < 360; h += 30) {
      DpvAttitude a, flat;
      for (int i = 0; i < 3; i++) {
        a.update(turned(reads(toBody(UP, h, 25, -40)), (SensorDirection)y), Vec3(),
                 turned(reads(toBody(FIELD, h, 25, -40)), (SensorDirection)y), 0.02f);
        flat.update(reads(toBody(UP, h, 0, 0)), Vec3(), reads(toBody(FIELD, h, 0, 0)), 0.02f);
      }
      CHECK(angleBetween(a.heading(), h) < 0.2f && fabsf(a.pitch() - 25) < 0.2f && angleBetween(a.roll(), -40) < 0.2f);
      CHECK(angleBetween(flat.heading(), h + y * 90) < 0.2f);  // West for north with the arrow to the left
    }
  }
  static_assert(SENSOR_DIRECTIONS == SensorDirectionCount, "The setting has every direction");
}

static void testCalibration() {
  Vec3 magnet = {310, -220, 95}, stretch = {1.1f, 0.9f, 1.0f};
  auto disturbed = [&](Vec3 v) { return Vec3{v.x * stretch.x + magnet.x, v.y * stretch.y + magnet.y, v.z * stretch.z + magnet.z}; };
  CompassCalibrator c;
  CompassCalibration result;
  c.start(1000);
  CHECK(c.secondsLeft(1000) == 30 && !c.finish(20000, result));
  for (int h = 0; h < 360; h += 10)
    for (int p = -90; p <= 90; p += 10)
      for (int r = -180; r < 180; r += 20) c.add(disturbed(toBody(FIELD, h, p, r)));
  CHECK(c.finish(31000, result) && result.valid && !c.running());
  DpvAttitude a;
  float worst = 0;
  for (int h = 0; h < 360; h += 15) {
    a.reset();
    for (int i = 0; i < 3; i++) a.update(toBody(UP, h, 10, -15), Vec3(), result.apply(disturbed(toBody(FIELD, h, 10, -15))), 0.02f);
    worst = fmaxf(worst, angleBetween(a.heading(), h));
  }
  printf("Heading after calibration: within %.1f degrees\n", worst);
  CHECK(worst < 3);

  // Lying still, or only turned flat, is not enough
  c.start(0);
  for (int h = 0; h < 360; h += 10) c.add(disturbed(toBody(FIELD, h, 0, 0)));
  CHECK(c.finish(30000, result) && !result.valid);
}

static void testAttitudeZero() {
  auto near = [](float a, float b, float slack) { return fabsf(remainderf(a - b, 360)) < slack; };
  // What a sensor reads of a vector given in the DPV's frame. It is mounted at a tilt, and its
  // Y arrow points as y says when that tilt is taken away.
  struct Mount {
    float pitch, roll;
    int y;
    Vec3 reads(Vec3 v) const {
      v = toBody(v, 0, pitch, roll);
      for (int i = 0; i < (4 - y) % 4; i++) v = turned(v, SensorYRight);
      return v;
    }
  };
  // Holds the DPV level, then lifts its nose, a little crooked
  auto measure = [&](const Mount &mount, float lift, float lean) {
    ZeroCapture capture;
    AttitudeZero zero;
    uint32_t now = 1000;
    capture.start(now);
    bool ended = false;
    for (; !ended && now < 40000; now += 20) {
      const float up = now < 3500 ? 0 : fminf(lift, (now - 3500) * 0.02f);
      ended = capture.add(mount.reads(toBody({0, 0, 1}, 0, up, lift ? lean * up / lift : 0)) * -1, now, zero);
    }
    CHECK(ended && zero.valid && capture.step() == ZeroCapture::Off);
    CHECK(near(length(zero.down), 1, 0.01f));
    return zero;
  };
  // What the pages show for the DPV held like this, settled
  struct Shown { float heading, pitch, roll; };
  auto show = [](const Mount &mount, const AttitudeZero &zero, int setting, float heading, float pitch, float roll) {
    const SensorDirection y = (SensorDirection)setting;
    Levelling level(zero, y);
    DpvAttitude a;
    for (int i = 0; i < 3; i++) {
      a.update(level.apply(turned(mount.reads(toBody({0, 0, 1}, heading, pitch, roll) * -1), y)), Vec3(),
               level.apply(turned(mount.reads(toBody(FIELD, heading, pitch, roll)), y)), 0.01f);
    }
    return Shown{a.heading(), a.pitch(), a.roll()};
  };
  const struct { float heading, pitch, roll; } MOVES[] = {
      {0, 0, 0}, {0, 25, 0}, {0, -30, 0}, {0, 0, 20}, {0, 0, -40}, {90, 0, 0}, {135, 18, 25}, {270, -30, -40}};

  float worst = 0, leaning = 0;
  for (int y = 0; y < SENSOR_DIRECTIONS; y++) {
    // Flat, tilted, on its nose or tail, on its side, and chip down
    for (float pitch : {0.0f, -12.0f, 20.0f, 70.0f, -70.0f}) for (float roll : {0.0f, -8.0f, 15.0f, 70.0f, -90.0f, 180.0f}) {
      const Mount mount = {pitch, roll, y};
      const AttitudeZero flat = measure(mount, 0, 0), lifted = measure(mount, 30, 3);
      CHECK(!flat.knowsForward() && lifted.knowsForward());
      const bool square = !pitch || !roll || fabsf(roll) >= 90;
      for (auto move : MOVES) {
        // With the nose lifted, whatever the setting for the arrow says
        for (int setting = 0; setting < SENSOR_DIRECTIONS; setting++) {
          const Shown s = show(mount, lifted, setting, move.heading, move.pitch, move.roll);
          const float off = fmaxf(fabsf(remainderf(s.heading - move.heading, 360)), fmaxf(fabsf(s.pitch - move.pitch), fabsf(s.roll - move.roll)));
          float &most = square ? worst : leaning;
          most = fmaxf(most, off);
        }
        // Without, the setting has to be right, and the sensor chip up and square
        if (square && fabsf(roll) < 90) {
          const Shown s = show(mount, flat, y, move.heading, move.pitch, move.roll);
          CHECK(near(s.heading, move.heading, 0.5f) && near(s.pitch, move.pitch, 0.5f) && near(s.roll, move.roll, 0.5f));
        }
      }
    }
  }
  printf("Attitude zero with a nose lift 3 degrees crooked: within %.1f degrees, or %.1f if mounted both pitched and rolled\n", worst, leaning);
  CHECK(worst < 0.5f);

  {
    // Damien's prototype, 2026-12-26: a setting 90 degrees off swaps roll and pitch, and turns the
    // heading as far. So with a compass that was 90 degrees out, north then looked right.
    const Mount mount = {0, 0, SensorYForward};
    const AttitudeZero zero = measure(mount, 0, 0);
    Shown s = show(mount, zero, SensorYLeft, 0, 25, 0);
    CHECK(near(s.pitch, 0, 0.5f) && near(fabsf(s.roll), 25, 0.5f));
    s = show(mount, zero, SensorYLeft, 0, 0, 20);
    CHECK(near(s.roll, 0, 0.5f) && near(fabsf(s.pitch), 20, 0.5f) && near(s.heading, 90, 0.5f));
    s = show(mount, measure(mount, 30, 0), SensorYLeft, 0, 25, 0);
    CHECK(near(s.pitch, 25, 0.5f) && near(s.roll, 0, 0.5f) && near(s.heading, 0, 0.5f));
  }

  // Held badly, not lifted enough, or no zero
  auto end = [](std::initializer_list<Vec3> downs, int each) {
    ZeroCapture c;
    AttitudeZero zero;
    zero.valid = true;
    uint32_t now = 0xFFFFFFFF - 1000;  // millis() wraps
    c.start(now);
    for (Vec3 d : downs) for (int i = 0; i < each; i++) if (c.add(d * -1, now += 20, zero)) return std::make_pair(true, zero);
    return std::make_pair(false, zero);
  };
  auto at = [](float pitch, float roll) { return toBody({0, 0, 1}, 0, pitch, roll); };
  auto moved = end({at(0, 0), at(0, 15)}, 60);
  CHECK(moved.first && !moved.second.valid);
  auto shaken = end({at(0, 0) * 1.5f}, 150);
  CHECK(shaken.first && !shaken.second.valid);
  CHECK(!end({at(0, 0), at(15, 0)}, 110).first);  // Still waiting for more
  auto tooLittle = end({at(0, 0), at(15, 0)}, 1200);
  CHECK(tooLittle.first && tooLittle.second.valid && !tooLittle.second.knowsForward());
  auto passing = end({at(0, 0), at(0, 0), at(0, 0), at(0, 0), at(25, 0), at(50, 0), at(30, 0), at(60, 0), at(0, 0)}, 30);
  CHECK(!passing.first);  // Never held for a second
  AttitudeZero damaged;
  damaged.valid = true;
  damaged.down = {NAN, 0, 1};
  Vec3 same = Levelling(damaged, SensorYForward).apply({1, 2, 3});
  CHECK(same.x == 1 && same.y == 2 && same.z == 3);
  damaged = AttitudeZero();
  damaged.valid = true;
  damaged.forward = {NAN, 0, 0};
  CHECK(!damaged.knowsForward());
}

static void testDiveTimer() {
  uint32_t now;
  DiveTimer t;
  auto stay = [&](float depth, int seconds, uint32_t delay = 300, bool known = true) {
    for (int i = 0; i < seconds * 10; i++) t.update(known, depth, now += 100, delay);
  };
  auto start = [&](uint32_t at) { t.reset(); now = at; t.update(true, 0, now, 300); };

  for (uint32_t at : {5000000u, 0xFFFFFFFFu - 90000}) {  // Long after start up, and millis() wrapping
    start(at);
    stay(0.89f, 60);  // Not a dive yet
    CHECK(!t.submerged() && !t.surfaced() && t.seconds() == 0);
    t.update(true, 0.91f, now, 300);
    stay(10, 60);
    CHECK(t.submerged() && t.seconds() == 60);
    stay(0.51f, 5);  // Bottom time until 0.5 m
    CHECK(t.submerged() && t.seconds() == 65);
    t.update(true, 0.49f, now, 300);
    CHECK(t.surfaced() && t.surfaceSeconds() == 0);
    stay(0.3f, 100);
    stay(0.89f, 100);  // Waves between the two change nothing
    CHECK(t.surfaced() && t.surfaceSeconds() == 200 && t.seconds() == 65);
    stay(0, 99);
    t.update(true, 2, now += 900, 300);  // After 299.9 s: the same dive, without the time at the surface
    CHECK(t.submerged() && !t.surfaced() && t.seconds() == 65);
    stay(2, 10);
    CHECK(t.seconds() == 75);
    t.update(true, 0, now, 300);
    stay(0, 300);
    t.update(true, 2, now += 100, 300);  // After 300.1 s: a new one
    CHECK(t.submerged() && t.seconds() == 0);
  }
  for (uint16_t delay : END_DIVE_SECONDS) {
    for (int late : {0, 1}) {
      start(1000);
      stay(3, 20, delay);
      const uint32_t before = t.seconds();
      t.update(true, 0, now, delay);
      stay(0, delay - 1 + late, delay);
      t.update(true, 3, now += 500, delay);
      CHECK(t.seconds() == (late ? 0 : before) && before >= 19);
    }
  }
  // Several dips add up, each with an interval of its own
  start(1000);
  t.update(true, 3, now, 300);
  for (int i = 0; i < 4; i++) { stay(3, 60); t.update(true, 0.2f, now, 300); stay(0.2f, 200); t.update(true, 3, now, 300); }
  CHECK(t.seconds() == 240);
  // Losing the sensor neither ends a dive nor starts one
  stay(3, 30, 300, false);
  CHECK(t.submerged() && t.seconds() == 270);
  t.update(true, 0, now, 300);
  stay(NAN, 100, 300, false);
  CHECK(t.surfaced() && t.surfaceSeconds() == 100);
  t.update(true, 3, now, 300);
  CHECK(t.seconds() == 270);
}

static void testSignalBars() {
  SignalBars b;
  CHECK(b.update(false, 9) == 0);
  CHECK(b.update(true, -2) == 1);  // Heard, so never none
  CHECK(b.update(true, 1.1f) == 1 && b.update(true, 1.3f) == 2 && b.update(true, 0.9f) == 2 && b.update(true, 0.7f) == 1);
  CHECK(b.update(true, 9) == 4 && b.update(true, 2.9f) == 4 && b.update(true, 0) == 1);
  CHECK(b.update(false, 9) == 0 && b.update(true, 1.1f) == 2);  // No slack for a first reading

  DpvApp app; DpvSettings s; DpvInputs in;
  in.signalLevel = 2.5f;
  app.update(in, s); CHECK(app.model().signalBars == 0);
  in.linkFresh = true;
  app.update(in, s); CHECK(app.model().signalBars == 3);
  s.diveMode = DiveCompass;
  app.update(in, s); CHECK(app.model().signalBars == -1);
}

static void testSurfacePressure() {
  uint32_t now = 0xFFFFFFFF - 30000;  // millis() wraps during the test
  // Readings 8 times a second. swing is how far they move either way.
  auto feed = [&](SurfacePressure &s, float mbar, float seconds, float swing = 0.4f) {
    for (int i = 0; i < seconds * 8; i++) s.update(mbar + (i % 2 ? swing : -swing), now += 125);
  };
  auto near = [](const SurfacePressure &s, float mbar) { return fabsf(s.mbar() - mbar) < 1; };

  for (float air : {620.0f, 795.0f, 985.0f, 1013.0f, 1035.0f, 1070.0f}) {  // Altitude, weather, sensor error
    SurfacePressure s;
    CHECK(!s.decided());
    feed(s, air, 11);
    CHECK(s.decided() && s.measured() && near(s, air));
    feed(s, air + 1800, 600);  // A dive doesn't move it
    feed(s, air + 300, 180);   // Nor does a stop at 3 m
    CHECK(near(s, air));
    feed(s, air, 30);
    CHECK(near(s, air));
  }

  SurfacePressure restarted(1002);  // At 18 m: the saved one at once
  restarted.update(2800, now += 125);
  CHECK(restarted.decided() && !restarted.measured() && restarted.mbar() == 1002);
  feed(restarted, 2800, 60);
  CHECK(restarted.mbar() == 1002);

  SurfacePressure shallow(1002);  // At 0.4 m, moving
  feed(shallow, 1042, 11, 5);
  CHECK(shallow.decided() && !shallow.measured() && shallow.mbar() == 1002);

  SurfacePressure jumped;  // Straight in after starting, at altitude
  feed(jumped, 795, 3);
  feed(jumped, 1200, 1);
  CHECK(jumped.decided() && near(jumped, 795));

  SurfacePressure resting;  // Still at 0.5 m, which looks like air: right again once up
  feed(resting, 1063, 11);
  CHECK(near(resting, 1063));
  feed(resting, 1013, 21);
  CHECK(near(resting, 1013));

  SurfacePressure ledge;  // Resting at 0.4 m later on is not a new surface
  feed(ledge, 1013, 11);
  feed(ledge, 1053, 300);
  CHECK(near(ledge, 1013));
  for (int i = 0; i <= 100; i++) feed(ledge, 1013 + i * 0.09f, 60);  // Weather, over hours
  CHECK(near(ledge, 1022));
  for (int i = 0; i <= 100; i++) feed(ledge, 1022 - i * 0.3f, 60);
  CHECK(near(ledge, 992));

  // However slowly it goes down, a dive starts by 1 m
  for (float cmPerMinute : {0.5f, 2.0f, 5.0f, 10.0f, 17.0f, 19.0f, 60.0f, 600.0f}) {
    SurfacePressure s;
    DiveTimer timer;
    feed(s, 1013, 11);
    float depth = 0;
    while (!timer.submerged() && depth < 2) {
      depth += cmPerMinute / 100 / 60 / 8;
      float mbar = 1013 + depth * 100;
      s.update(mbar, now += 125);
      timer.update(true, (mbar - s.mbar()) / 100, now, 300);
    }
    CHECK(timer.submerged() && depth > 0.88f && depth < 1.02f);
    feed(s, 1013 + 300, 600);
    CHECK(s.mbar() < 1023.5f);
  }

  // A sensor that wanders in air, as seen on the bench, doesn't start one
  for (float minutes : {1.0f, 5.0f, 15.0f}) {
    for (int start = 0; start < 8; start++) {
      SurfacePressure s;
      DiveTimer timer;
      for (int i = 0; i < 2 * 3600 * 8; i++) {
        float mbar = 1013 + 11 * sinf(i / (minutes * 60 * 8) * 6.2831853f + start * 0.785398f) + (i % 2 ? 0.4f : -0.4f);
        s.update(mbar, now += 125);
        timer.update(s.decided(), (mbar - s.mbar()) / 100, now, 300);
        CHECK(!timer.submerged());
      }
    }
  }

  for (float wrong : {0.0f, -40.0f, 300.0f, 1500.0f, NAN}) {  // Never believed
    SurfacePressure saved(wrong);
    CHECK(saved.mbar() == SurfacePressure::SEA_LEVEL);
    feed(saved, 1013, 11);
    if (wrong == wrong) feed(saved, wrong, 60);
    CHECK(near(saved, 1013));
    SurfacePressure faulty(1005);
    if (wrong == wrong) feed(faulty, wrong, 60);
    CHECK(!faulty.measured() && faulty.mbar() == 1005);
  }

  PressureCheck check;
  CHECK(!check.believable(1013) && check.believable(1013.4f));  // The first needs another like it
  CHECK(!check.believable(9000) && !check.believable(1013) && check.believable(1013));  // A wild one
  CHECK(!check.believable(0) && !check.believable(1013) && check.believable(1010));
  for (float mbar = 1010; mbar < 5000; mbar += 60) CHECK(check.believable(mbar));  // Sinking at 5 m a second
  check.lost();
  CHECK(!check.believable(3000) && check.believable(3000));  // Found again under water

  SurfacePressure flapping;  // Readings that keep stopping don't count as steady
  feed(flapping, 1000, 8);
  flapping.lost();
  feed(flapping, 1000, 8);
  CHECK(!flapping.decided());
}

static void run(DpvApp &app, DpvInputs &in, const DpvSettings &s, int seconds) {
  for (int i = 0; i < seconds * 10; i++) { in.now += 100; app.update(in, s); }
}

static void testFullSimulator() {
  DpvSettings s;
  s.capacityWh = 500; s.maxWatts[0] = 1600; s.cells = 14; s.use[0] = 200;
  DpvInputs in;  // Real sensors, connected and lying still on a bench
  in.now = 1000;
  in.depthValid = in.attitudeValid = in.headingValid = true;
  in.pressure = 1009; in.waterTemperature = 40; in.handsetPercent = -1;
  DpvApp app;
  app.update(in, s);
  CHECK(app.setSimulator(SimulatorFull) && !app.senderShouldSimulate());

  struct { float low = 1e9f, high = -1e9f; void add(float v) { low = fminf(low, v); high = fmaxf(high, v); } }
      depth, pressure, temperature, heading, roll, pitch, charge, motor, volts, handset;
  bool surfaced = false, dived = false;
  for (int i = 0; i < 8900; i++) {
    in.now += 200;
    app.update(in, s);
    const DpvModel &m = app.model();
    CHECK(m.simulator == SimulatorFull && !m.banner && !m.dpvMessage);
    CHECK(m.depthValid && m.headingValid && m.attitudeValid && m.chargeValid && m.rangeValid && m.motorValid);
    CHECK(m.volts >= s.emptyVolts() && m.volts <= s.fullVolts() + 0.05f);
    depth.add(m.depth); pressure.add(m.pressure); temperature.add(m.waterTemperature); heading.add(m.heading);
    roll.add(m.roll); pitch.add(m.pitch); charge.add(m.chargePercent); motor.add(m.motorPercent);
    volts.add(m.volts); handset.add(m.handsetPercent);
    dived = dived || (m.diving && m.diveSeconds > 60);
    surfaced = surfaced || (dived && !m.diving);
  }
  CHECK(dived && surfaced && depth.low == 0 && depth.high > 18 && pressure.low < 1020 && pressure.high > 2800);
  CHECK(temperature.high - temperature.low > 5 && temperature.high < 30);
  CHECK(heading.high - heading.low > 350 && roll.low < -15 && roll.high > 15 && pitch.low < -10 && pitch.high > 10);
  CHECK(charge.low < 2 && charge.high > 98 && motor.low < 5 && motor.high > 50 && motor.high <= 100);
  CHECK(volts.high - volts.low > 5 && handset.low <= 1 && handset.high == 100);

  // Stops by itself after 30 minutes, back to the real readings
  run(app, in, s, 30);
  CHECK(app.simulator() == SimulatorOff && app.model().waterTemperature == 40 && app.model().depth == 0);
  CHECK(app.model().diveSeconds == 0 && app.model().handsetPercent == -1 && app.model().signalLost);

  // A real dive ends it, with the real depth and a new dive time
  app.setSimulator(SimulatorFull);
  run(app, in, s, 100);
  CHECK(app.model().depth > 10);
  in.depth = 1;
  app.update(in, s);
  CHECK(app.simulator() == SimulatorOff && app.model().depth == 1 && app.model().diving && app.model().diveSeconds == 0);
  CHECK(!app.setSimulator(SimulatorFull));
  in.depth = 0;
  app.update(in, s);

  // So does losing the real depth sensor, as it would no longer notice a dive
  CHECK(app.setSimulator(SimulatorFull));
  app.update(in, s);
  in.depthValid = false;
  app.update(in, s);
  CHECK(app.simulator() == SimulatorOff && !strcmp(app.model().banner, "NO DEPTH SENSOR"));

  // Works with nothing connected, and in Compass mode
  DpvInputs nothing;
  nothing.now = in.now;
  s = DpvSettings();
  CHECK(app.setSimulator(SimulatorFull));
  run(app, nothing, s, 100);
  CHECK(app.simulator() == SimulatorFull && app.model().depth > 10 && app.model().chargeValid);
  app.resetSimulatedCharge();
  app.update(nothing, s);
  CHECK(app.model().chargePercent > 99);
  s.diveMode = DiveCompass;
  run(app, nothing, s, 1);
  CHECK(app.simulator() == SimulatorFull && !app.model().dpvValid && !app.model().dpvMessage && app.model().headingValid);
}

// A simulator saved from before a restart must not hide a depth sensor that has failed
static void testExpectedDepthSensor() {
  DpvSettings s;
  for (SimulatorMode mode : {SimulatorHandset, SimulatorBoth, SimulatorFull}) {
    DpvInputs in;
    in.now = 0xFFFFFFFF - 700;  // The clock wraps
    DpvApp app;
    app.setSimulator(mode);
    app.expectDepthSensor();
    app.update(in, s);
    CHECK(!app.model().banner);  // Still starting
    run(app, in, s, 2);
    CHECK(!app.model().depthValid && !strcmp(app.model().banner, "NO DEPTH SENSOR"));
    run(app, in, s, 100);
    CHECK(!app.model().depthValid && !app.model().diving);

    // Choosing it again, now without a sensor, makes depth up
    CHECK(app.setSimulator(mode));
    run(app, in, s, 100);
    CHECK(app.simulator() == mode && app.model().depth > 10 && app.model().diving && !app.model().banner);

    // One that answers in time is used as before
    DpvApp works;
    in.now += 1000;
    works.setSimulator(mode);
    works.expectDepthSensor();
    works.update(in, s);
    in.now += 400; in.depthValid = true; in.pressure = 1009; in.waterTemperature = 40;
    run(works, in, s, 60);
    CHECK(works.simulator() == mode && !works.model().banner);
    CHECK(mode == SimulatorFull ? works.model().depth > 10 : works.model().depth == 0 && works.model().pressure == 1009);
    in.depth = 3;
    works.update(in, s);
    CHECK(works.simulator() == SimulatorOff && works.model().depth == 3);
  }
}

// Every DPV in the list, and what choosing one does to the figures
static void testDefaults() {
  auto near = [](float a, float b, float part) { return fabsf(a - b) <= b * part; };
  DpvSettings s;
  CHECK(dpvDefaultCount() >= 36 && dpvDefaultFind(0) == -1 && dpvDefaultFind(255) == -1);
  for (int i = 0; i < dpvDefaultCount(); i++) {
    const DpvDefault &d = dpvDefault(i);
    CHECK(dpvDefaultFind(d.id) == i);
    CHECK(Canvas::textWidth("Default", fontBody) + Canvas::textWidth(d.name, fontBody) < 280);  // Fits its row
    dpvDefaultApply(s, d);
    CHECK(s.defaultId == d.id && s.cells == d.cells && s.battery == d.battery && s.capacityWh == d.capacityWh);
    for (int doubles = 0; doubles < 2; doubles++) {
      CHECK(s.use[doubles] == d.use[doubles] && s.wattsAtMax(doubles) == d.maxWatts[doubles]);
      CHECK(near(dpvUseAtMax(s, doubles), d.maxUse[doubles] / 10.0f, 0.001f));  // Unchanged, it is the list's
      s.use[doubles] *= 2;
      CHECK(near(dpvUseAtMax(s, doubles), d.maxUse[doubles] / 5.0f, 0.001f));   // Twice the drag at cruise
    }
  }
  // By maker, then model: every one can be reached, and the makers end with no change
  std::set<int> reached;
  int makers = 0;
  for (int maker = dpvDefaultNextMaker(-1); maker >= 0; maker = dpvDefaultNextMaker(maker), makers++) {
    int i = maker;
    do {
      CHECK(reached.insert(i).second && !strcmp(dpvDefault(i).maker, dpvDefault(maker).maker));
      CHECK(dpvDefaultNextMaker(i) == dpvDefaultNextMaker(maker));
      i = dpvDefaultNextModel(i);
    } while (i != maker);
  }
  CHECK((int)reached.size() == dpvDefaultCount() && makers == 10);

  // The same as the Range Calculator sheet: Viper 30 at 80%, then the diver's own figures
  dpvDefaultApply(s, dpvDefault(dpvDefaultFind(21)));
  DpvApp app;
  DpvInputs in;
  in.now = 1000; in.linkFresh = true;
  in.telemetry.centivolts = 2786;  // 3.98 V a cell, 80%
  auto ranges = [&](DiveMode mode, float cruise, float max) {
    s.diveMode = mode;
    app.update(in, s);
    const DpvModel &m = app.model();
    CHECK(m.rangeValid && near(m.rangeMetres, cruise, 0.01f) && m.maxRangeValid && near(m.maxRangeMetres, max, 0.01f));
  };
  ranges(DiveSingle, 6010, 3827);
  ranges(DiveDoubles, 4612, 3347);
  s.use[0] = 140; s.use[1] = 200; s.cruiseWatts[0] = 384;
  ranges(DiveSingle, 4491, 3473);
  ranges(DiveDoubles, 3144, 2282);
  s.maxWatts[1] = 0; CHECK(s.wattsAtMax(true) == 673);
  // Without the cruise power, or a capacity, there is nothing to go by
  s.cruiseWatts[1] = 0; app.update(in, s); CHECK(app.model().rangeValid && !app.model().maxRangeValid);
  s.capacityWh = 0; app.update(in, s); CHECK(!app.model().rangeValid && !app.model().maxRangeValid);
  DpvProfile own;  // Not from the list
  own.use[0] = 100; own.cruiseWatts[0] = 200; own.maxWatts[0] = 1600;
  CHECK(near(dpvUseAtMax(own, false), 40, 0.001f));  // Twice the speed

  DpvProfile lead;
  lead.battery = BatteryLeadAcid; lead.cells = 12;
  CHECK(RestingCharge::percentAt(25.7f, lead) == 100 && near(RestingCharge::percentAt(24, lead), 35, 0.01f) && RestingCharge::percentAt(23, lead) == 0);
}

// Charge from the volts while no current flows
static void testRestingCharge() {
  DpvApp app;
  DpvSettings s;
  s.cells = 34; s.battery = BatteryNimh; s.pairedSender = 0x9054;
  DpvInputs in;
  in.now = 1000; in.linkFresh = true;
  auto pack = [&](float volts, float amps, float used, int seconds) {
    in.telemetry.centivolts = lroundf(volts * 100); in.telemetry.deciamps = lroundf(amps * 10);
    in.telemetry.deciWattHours = lroundf(used * 10);
    run(app, in, s, seconds);
    return app.model().chargePercent;
  };
  auto near = [](float a, float b) { return fabsf(a - b) < 1.1f; };
  // Motor already running: nothing to go by
  pack(33.9f, 16.3f, 0, 5); CHECK(app.model().dpvValid && !app.model().chargeValid);
  float rest = pack(40.15f, 0, 1, 1);  // 1.18 V a cell
  CHECK(app.model().chargeValid && near(rest, 11) && !app.model().leftValid && !app.model().rangeValid);
  // Volts sag under load and recover slowly after it. Neither moves the percentage.
  CHECK(pack(33.9f, 16.3f, 2, 30) == rest && pack(39.5f, 0, 2, 50) == rest);
  CHECK(near(pack(39.9f, 0, 2, 15), 10));
  CHECK(near(pack(42.5f, 0, 2, 70), 29) && near(pack(44.2f, 0, 2, 70), 83) && pack(48, 0, 2, 70) == 100 && pack(33, 0, 2, 70) == 0);
  // With the capacity, the watt hours used since the last rest come off
  s.capacityWh = 400; s.use[0] = 200;
  rest = pack(44.2f, 0, 10, 70);
  CHECK(near(pack(39, 16, 50, 60), rest - 10) && near(app.model().wattHoursLeft, (rest - 10) * 4) && app.model().rangeValid);
  // The sender's count is reset with the motor running
  float before = app.model().chargePercent;
  CHECK(pack(39, 16, 0, 1) >= before);
  // Signal lost during a run: volts need a full rest again
  rest = pack(44.2f, 0, 0, 70);
  in.linkFresh = false; run(app, in, s, 100); CHECK(!app.model().chargeValid);
  in.linkFresh = true; CHECK(near(pack(41, 0, 0, 30), rest) && near(pack(41, 0, 0, 40), 15));
  // A disconnected pack is not a flat one
  rest = pack(44.2f, 0, 0, 70);
  pack(0, 0, 0, 100); CHECK(!app.model().chargeValid && app.model().volts == 0);
  CHECK(pack(44.0f, 0, 0, 1) == rest && app.model().chargeValid && !app.model().dpvMessage);
  // Another DPV starts again, and lithium has its own table
  s.pairedSender = 0x4C54; s.cells = 7; s.battery = BatteryLithium; s.capacityWh = 0;
  CHECK(near(pack(26.74f, 0, 0, 1), 50) && near(pack(29.4f, 0, 0, 70), 100) && near(pack(25.76f, 0, 0, 70), 10));
  // Without cells it still counts down from the capacity
  s.cells = 0; s.capacityWh = 100;
  CHECK(near(pack(26, 0, 20, 1), 80));
  float last = -1;
  s.cells = 34; s.battery = BatteryNimh;
  for (float v = 30; v < 52; v += 0.01f) { float p = RestingCharge::percentAt(v, s); CHECK(p >= last && p <= 100); last = p; }
}

static void testApp() {
  DpvApp app;
  DpvSettings s;
  DpvInputs in;
  app.update(in, s);
  CHECK(app.model().signalLost && !app.model().dpvMessage && !app.model().dpvAlarm);  // Not an alarm yet
  CHECK(!app.model().depthValid && !app.model().banner);
  run(app, in, s, 5);
  CHECK(!app.model().dpvValid && !app.model().depthValid && app.model().banner && !strcmp(app.model().dpvMessage, "NO DPV SIGNAL"));
  CHECK(!app.model().chargeValid && !app.model().rangeValid);

  // Real data without settings: volts and amps, but no invented charge or range
  in.depthValid = in.linkFresh = true;
  in.telemetry.centivolts = 4980; in.telemetry.deciamps = 105; in.telemetry.deciWattHours = 1000;
  app.update(in, s);
  CHECK(app.model().dpvValid && !app.model().chargeValid && !app.model().rangeValid && !app.model().banner && !app.model().dpvMessage);
  s.capacityWh = 500; s.use[0] = 200; s.use[1] = 400;
  app.update(in, s);
  CHECK(app.model().chargePercent == 80 && app.model().rangeMetres == 2000);
  s.diveMode = DiveDoubles;
  app.update(in, s);
  CHECK(app.model().rangeMetres == 1000);

  CHECK(app.model().motorValid && fabsf(app.model().motorPercent - 21) < 0.1f);  // 10.5 A of 50 A
  in.telemetry.centivolts = 2400;  // The same on a lead acid pack
  app.update(in, s);
  CHECK(fabsf(app.model().motorPercent - 21) < 0.1f);
  in.telemetry.centivolts = 4980; in.telemetry.deciamps = -30;  // Charging
  app.update(in, s);
  CHECK(app.model().motorValid && app.model().motorPercent == 0);
  in.telemetry.deciamps = 105;
  s.maxWatts[0] = 1000;
  app.update(in, s);
  CHECK(app.model().motorValid && fabsf(app.model().motorPercent - 52.29f) < 0.1f);

  in.telemetry.deciWattHours = 4600;
  app.update(in, s);
  CHECK(!app.model().dpvMessage && batteryLow(app.model().chargePercent));  // 8% left, shown by its red percentage

  for (int used : {4445, 4455, 4499}) {  // 11.1%, 10.9% and 10.02% left. Shown as 11, 10 and 10.
    in.telemetry.deciWattHours = used;
    app.update(in, s);
    CHECK(batteryLow(app.model().chargePercent) == (used > 4445));
  }
  CHECK(!batteryLow(11) && batteryLow(10) && batteryLow(0));
  {
    // Getting low is an alarm during a dive, but only once
    DpvApp dive;
    DpvInputs i = in;
    i.depth = 5; i.telemetry.deciWattHours = 1000;
    dive.update(i, s); dive.update(i, s); CHECK(!dive.newAlarm());
    i.telemetry.deciWattHours = 4600;
    dive.update(i, s); CHECK(dive.newAlarm() && !dive.model().banner && !dive.model().dpvMessage);
    dive.update(i, s); CHECK(!dive.newAlarm());
    i.linkFresh = false; dive.update(i, s); CHECK(dive.newAlarm());
    i.linkFresh = true; dive.update(i, s); CHECK(!dive.newAlarm());
  }

  in.telemetry.flags = DPV_FLAG_NO_SENSOR;
  app.update(in, s);
  CHECK(!app.model().dpvValid && !app.model().rangeValid);

  // The handset simulator makes up the dive only: the DPV still needs its sender,
  // and heading and attitude are real
  DpvInputs none;
  none.now = in.now;
  CHECK(app.setSimulator(SimulatorHandset));
  run(app, none, s, 90);
  CHECK(app.model().depthValid && app.model().depth > 15 && app.model().diveSeconds > 60);
  CHECK(app.model().waterTemperature > 10 && !app.model().attitudeValid && !app.model().headingValid);
  CHECK(!app.model().dpvValid && app.model().signalLost && !app.model().banner);
  none.attitudeValid = none.headingValid = true; none.roll = 7; none.heading = 123;
  none.linkFresh = true; none.telemetry.centivolts = 5000; none.telemetry.flags = DPV_FLAG_SIMULATED;
  app.update(none, s);
  CHECK(app.model().roll == 7 && app.model().heading == 123 && app.model().volts == 50);
  CHECK(!app.model().banner && !app.model().dpvMessage);
  none.telemetry.flags = DPV_FLAG_NO_SENSOR;
  app.update(none, s);
  CHECK(!strcmp(app.model().dpvMessage, "DPV SENDER HAS NO SENSOR") && app.model().dpvAlarm);  // Alarms still work
  none.telemetry.flags = 0; none.telemetry.centivolts = 0;  // A working sensor with no pack
  app.update(none, s);
  CHECK(!strcmp(app.model().dpvMessage, "NO VOLTAGE DETECTED") && app.model().dpvAlarm);
  CHECK(app.model().dpvValid && app.model().volts == 0 && !app.model().chargeValid && !app.model().motorValid && !app.model().rangeValid);

  // A depth sensor that answers takes over for good, and restarts the time
  none.depthValid = true; none.depth = 0.2f; none.waterTemperature = 21;
  app.update(none, s);
  CHECK(app.model().depth == 0.2f && app.model().waterTemperature == 21 && app.model().diveSeconds == 0);
  none.depthValid = false;
  app.update(none, s);
  CHECK(!app.model().depthValid && !strcmp(app.model().banner, "NO DEPTH SENSOR") && app.model().dpvMessage);  // Both show
  none = DpvInputs();
  none.now = in.now + 200000;

  // Compass mode ignores the DPV, whether or not one is heard
  s.diveMode = DiveCompass;
  none.depthValid = true;
  for (bool fresh : {true, false}) {
    none.linkFresh = fresh;
    app.update(none, s);
    CHECK(!app.model().dpvValid && !app.model().chargeValid && !app.model().motorValid && !app.model().rangeValid);
    CHECK(!app.model().signalLost && !app.model().banner && !app.model().dpvMessage);
  }
  CHECK(app.setSimulator(SimulatorBoth));
  app.update(none, s);
  CHECK(app.model().simulator == SimulatorHandset && !app.senderShouldSimulate());
  s.diveMode = DiveSingle;
  app.update(none, s);
  CHECK(app.model().simulator == SimulatorBoth && app.senderShouldSimulate());  // Kept for when there is a DPV again
  CHECK(!app.model().dpvMessage);  // Only just started to listen
  s.diveMode = DiveCompass;
  CHECK(app.setSimulator(SimulatorSender));
  app.update(none, s);
  CHECK(app.model().simulator == SimulatorOff && !app.senderShouldSimulate());
  s.diveMode = DiveDoubles;
  none = DpvInputs();
  none.now = in.now + 200000;

  // Nor is a depth sensor that is still starting
  {
    DpvInputs i;
    i.now = 0xFFFFFFFF - 700;  // The clock wraps
    DpvApp missing;
    auto alarm = [&](DpvApp &a, uint32_t later) { i.now += later; a.update(i, s); return a.model().banner != nullptr; };
    CHECK(!alarm(missing, 0) && !alarm(missing, 1400) && alarm(missing, 100) && alarm(missing, 5000));
    DpvApp lost;  // Answered, so losing it is an alarm at once
    CHECK(!alarm(lost, 0));
    i.depthValid = true; CHECK(!alarm(lost, 300));
    i.depthValid = false; CHECK(alarm(lost, 100));
  }

  // Looking for a DPV is not an alarm for 5 seconds. Losing one is, at once.
  {
    DpvApp looking;
    DpvSettings p = s;
    DpvInputs i;
    i.now = 0xFFFFFFFF - 2000;  // The clock wraps
    i.telemetry.centivolts = 4000;
    auto alarm = [&] { looking.update(i, p); return looking.model().dpvMessage != nullptr; };
    CHECK(!alarm());
    i.now += 4900; CHECK(!alarm());
    i.now += 100; CHECK(alarm());
    p.pairedSender = 0xA41C; CHECK(!alarm());  // Paired with another
    i.linkFresh = true; CHECK(!alarm());
    i.now += 100; i.linkFresh = false; CHECK(alarm());
    i.now += 100; CHECK(alarm());
  }

  // Pressure in place of depth, until a dive starts and again once it ends
  {
    DpvApp surface;
    DpvInputs i;
    i.telemetry.centivolts = 4000;
    surface.update(i, s);
    CHECK(!surface.model().diving && !surface.newAlarm());
    i.depthValid = true; i.pressure = 1009;
    const struct { float depth; bool diving; } STEPS[] = {
        {-0.04f, false}, {0.85f, false}, {0.95f, true}, {0.85f, true}, {5, true}, {0.55f, true}, {0.45f, false}, {0.85f, false}};
    for (auto step : STEPS) {
      i.now += 1000; i.depth = step.depth;
      surface.update(i, s);
      CHECK(surface.model().diving == step.diving && surface.model().pressure == 1009);
    }
    i.depth = 5; surface.update(i, s);
    CHECK(!surface.newAlarm());
    run(surface, i, s, 6);  // Without a DPV for long enough to say so
    // Losing the sensor is an alarm, once, and the time keeps going
    uint32_t seconds = surface.model().diveSeconds;
    i.depthValid = false; i.now += 1000; surface.update(i, s);
    CHECK(!surface.model().depthValid && surface.model().diving && surface.newAlarm());
    run(surface, i, s, 60);
    CHECK(surface.model().diveSeconds == seconds + 61 && !surface.newAlarm());
    i.depthValid = true; surface.update(i, s);
    i.linkFresh = true; surface.update(i, s); CHECK(!surface.newAlarm());
    i.linkFresh = false; surface.update(i, s); CHECK(surface.newAlarm());
    surface.update(i, s); CHECK(!surface.newAlarm());
    i.linkFresh = true; i.depth = 0; surface.update(i, s);
    i.linkFresh = false; surface.update(i, s); CHECK(surface.model().signalLost && !surface.newAlarm());  // Surfaced
  }

  // Both: nothing real is shown while waiting for the sender to switch over
  app.update(none, s);
  CHECK(app.setSimulator(SimulatorBoth) && app.senderShouldSimulate());
  DpvInputs radio = none;
  radio.linkFresh = true; radio.telemetry.centivolts = 5000;
  app.update(radio, s);
  CHECK(!app.model().dpvValid && strstr(app.model().dpvMessage, "WAITING") && !app.model().dpvAlarm);
  radio.linkFresh = false;
  app.update(radio, s);
  CHECK(!strcmp(app.model().dpvMessage, "NO DPV SIGNAL"));  // Comes before the others
  radio.linkFresh = true;
  radio.telemetry.flags = DPV_FLAG_SIMULATED;
  app.update(radio, s);
  CHECK(app.model().dpvValid && !app.model().dpvMessage);

  // Going under water for real ends the simulator and prevents starting it
  radio.depthValid = true; radio.depth = 1.2f;
  app.update(radio, s);
  CHECK(app.simulator() == SimulatorOff && !app.senderShouldSimulate() && app.model().depth == 1.2f);
  CHECK(app.model().diveSeconds == 0);
  CHECK(!app.setSimulator(SimulatorHandset) && !app.model().simulatorAllowed);
  CHECK(!strcmp(app.model().dpvMessage, "SIMULATED DPV DATA") && !app.model().banner);  // On a real dive, until the sender stops
  radio.depthValid = false;
  app.update(radio, s);
  CHECK(!app.setSimulator(SimulatorFull) && !app.model().simulatorAllowed);  // Still, if the sensor fails there
}

static void testMovement() {
  MovementDetector d;
  Vec3 up = {0, 0, 1}, bias = {0.3f, -0.2f, 0.1f};  // A gyro is never exactly 0 at rest
  CHECK(d.moved(up, bias));
  for (int i = 0; i < 1000; i++) {
    float noise = 0.01f * ((i * 7) % 5 - 2) / 2;
    CHECK(!d.moved(up + Vec3{noise, -noise, noise}, bias + Vec3{noise, noise, -noise}));
  }
  Vec3 tilted = {0.087f, 0, 0.996f};  // 5 degrees
  CHECK(d.moved(tilted, bias) && !d.moved(tilted, bias));
  CHECK(d.moved(tilted, bias + Vec3{0, 0, 0.1f}));  // Turning while level, 6 degrees a second
  CHECK(d.moved(Vec3(), Vec3()) && d.moved(Vec3(), Vec3()));  // Not working is not "still"
}

// Seconds until it wants to sleep, or -1 if it doesn't within an hour
static int sleepsAfter(DpvAutoSleep &a, DpvInputs &in, uint8_t minutes) {
  for (int i = 0; i <= 3600; i++, in.now += 1000) if (a.due(in, minutes)) return i;
  return -1;
}

static void testAutoSleep() {
  CHECK(SLEEP_MINUTES[DpvSettings().sleepAfter] == 5);
  DpvInputs still;
  still.attitudeValid = true;
  { DpvAutoSleep a; DpvInputs in = still; CHECK(sleepsAfter(a, in, 5) == 300); }  // No depth sensor fitted
  { DpvAutoSleep a; DpvInputs in = still; CHECK(sleepsAfter(a, in, 0) == -1); }
  { DpvAutoSleep a; DpvInputs in; CHECK(sleepsAfter(a, in, 5) == -1); }           // No motion sensor
  {
    DpvAutoSleep a; DpvInputs in = still;
    for (int i = 0; i < 1000; i++, in.now += 1000) { in.movements++; CHECK(!a.due(in, 1)); }
    in.now += 30000; CHECK(!a.due(in, 1));
    a.pressed(in.now);
    CHECK(sleepsAfter(a, in, 1) == 60);
  }
  {
    DpvAutoSleep a; DpvInputs in = still;
    in.depthValid = true; in.depth = 5;
    CHECK(sleepsAfter(a, in, 1) == -1);   // Still, but diving
    in.depthValid = false;
    CHECK(sleepsAfter(a, in, 1) == -1);   // The depth sensor failed during the dive
    in.depthValid = true;
    a.due(in, 1);
    in.depth = 0;
    CHECK(sleepsAfter(a, in, 1) == 601);  // 10 minutes after surfacing
  }
  {
    DpvAutoSleep a; DpvInputs in = still;
    in.now = 0xFFFFFFFF - 20000;          // The clock wraps every 49 days
    a.pressed(in.now);
    CHECK(sleepsAfter(a, in, 1) == 60);
  }
}

// The same order of calls as updateApp() in src/main.cpp
static void testSleepAfterFullSimulator() {
  DpvApp app; DpvAutoSleep a; DpvSettings s;
  DpvInputs in;
  in.attitudeValid = true;
  app.setSimulator(SimulatorFull);
  int seconds = 0;
  for (; seconds < 7200; seconds++, in.now += 1000) {
    if (app.simulator() == SimulatorFull) a.pressed(in.now);
    if (a.due(in, 5)) break;
    app.update(in, s);
  }
  CHECK(app.simulator() == SimulatorOff && seconds >= 2100 && seconds <= 2102);  // 30 + 5 minutes
}

// Hears what it is given and remembers what was sent
class FakeRadio : public DpvPacketRadio {
  public:
    bool answers = true, asleep = true;
    int begins = 0, sends = 0;
    bool isLong = false;
    DpvCommand command = {};
    float snr = 9;
    void hear(uint16_t sender, uint16_t sequence, int rssi, uint8_t flags = 0, uint16_t energy = 50) {
      DpvTelemetry t = {sender, sequence, 4800, 100, energy, 20, flags};
      _frame = dpvEncode(t);
      _signal.rssi = rssi;
      _signal.snr = snr;
      _waiting = !asleep;
    }
    void damage() { _frame.bytes[7] ^= 4; }
    bool begin(const DpvLoraRange &range) override { isLong = range.spreading == DPV_RANGE_LONG.spreading; begins++; _waiting = false; asleep = !answers; return answers; }
    void sleep() override { asleep = true; }
    bool send(const uint8_t *data, size_t length) override {
      CHECK(!asleep && dpvDecodeCommand(data, length, command));
      sends++;
      return answers;
    }
    size_t receive(uint8_t *data, size_t size, DpvSignal &signal) override {
      if (!_waiting || size < DPV_FRAME_SIZE) return 0;
      _waiting = false;
      memcpy(data, _frame.bytes, DPV_FRAME_SIZE);
      signal = _signal;
      return DPV_FRAME_SIZE;
    }

  private:
    DpvFrame _frame = {};
    DpvSignal _signal;
    bool _waiting = false;
};

// Two senders, seen from a handset that hears both. A reading is lost if anything else
// is on the air during it. Each may also be answered straight after its reading.
static void testTwoSenders(const DpvLoraRange &range) {
  // The latest an answer can end. The timer runs from when the reading was heard.
  const int READING = range.readingMs, ANSWER_END = READING + 150 + range.commandMs;
  int longest = 0;
  for (uint32_t phase = 0; phase < range.intervalMs; phase += range.intervalMs / 40) {
    DpvSendTimer timers[2];
    uint32_t start[2] = {0, 0}, seed = 1 + phase, elapsed = 0;
    bool sending[2] = {false, false}, clean[2] = {true, true};
    int settled = 0;  // Seconds until the last loss
    timers[0].start(1000, range);
    timers[1].start(1000 + phase, range);
    for (uint32_t now = 1000; elapsed < 600u * range.intervalMs; now += 5, elapsed += 5) {
      for (int i = 0; i < 2; i++) {
        int other = 1 - i;
        if (sending[i] && now - start[i] >= (uint32_t)READING) {
          sending[i] = false;
          if (!clean[i]) settled = elapsed / 1000;
          // Not heard while sending, or if the two overlapped
          else if (!sending[other]) timers[other].heardOther(now - READING);
        }
        if (!sending[i] && timers[i].due(now)) {
          seed = seed * 1103515245 + 12345;
          timers[i].sent(now, seed >> 8);
          sending[i] = true;
          start[i] = now;
          clean[i] = !sending[other];
          if (sending[other]) clean[other] = false;
          else if (elapsed > 60u * range.intervalMs) CHECK(now - start[other] >= (uint32_t)ANSWER_END);
        }
      }
    }
    if (settled > longest) longest = settled;
  }
  printf("Two senders stop colliding within %d s\n", longest);
  CHECK(longest < 45 * range.intervalMs / 1000);
}

static void testLora() {
  FakeRadio r;
  DpvLoraDisplay link(r);
  DpvTelemetry t;
  uint32_t now = 0xFFFFF000;  // The clock wraps during the test
  uint16_t sequence = 0;
  uint8_t flags = 0;
  uint16_t energy = 50;
  auto wait = [&](uint32_t ms) { for (uint32_t i = 0; i < ms; i += 10) link.update(now += 10); };
  auto second = [&](uint16_t sender = 0xA001, int rssi = -90) {
    r.hear(sender, ++sequence, rssi, flags, energy);
    wait(1000);
  };

  CHECK(link.begin() && link.working() && !link.read(t, now) && !link.heard());
  link.update(now);
  CHECK(link.percentHeard(now) == -1);
  for (int i = 0; i < 25; i++) second();
  CHECK(link.read(t, now) && t.senderId == 0xA001 && t.sequence == 25 && link.signal().rssi == -90);
  CHECK(link.percentHeard(now) == 100 && link.silentMs(now) == 990 && r.sends == 0);
  CHECK(link.signalLevel() > 4);
  CHECK(link.signalPercent(now) == 100);
  second(0xA001, -121); CHECK(link.signalLevel() == 2 && link.signalPercent(now) == 47);
  second(0xA001, -140); CHECK(link.signalPercent(now) == 0);
  sequence--;
  r.snr = -7.5f; second(); CHECK(link.signalLevel() == 1);  // Strong, but so is the noise
  CHECK(link.signalPercent(now) == 23);  // Red, as readings get lost at this level
  CHECK(link.signalPercent(now + 5000) == -1);
  r.snr = 9; sequence = 24; second();
  CHECK(!link.several(now));
  second(0xB002, -30);  // Another DPV is left alone, but it can't tell which one is wanted
  CHECK(link.read(t, now) && t.senderId == 0xA001 && link.several(now));
  r.hear(0xA001, 99, -90); r.damage(); wait(1000);
  CHECK(link.read(t, now) && t.sequence == 25 && link.percentHeard(now) == 90);

  // One command for each reading, once the sender listens, until it has worked
  link.requestSimulator(true);
  wait(1000);
  CHECK(r.sends == 0);
  r.hear(0xA001, ++sequence, -90);
  wait(30); CHECK(r.sends == 0);
  wait(970); CHECK(r.sends == 1 && r.command.senderId == 0xA001 && r.command.type == DPV_COMMAND_SIMULATOR && r.command.value == 1);
  second(); CHECK(r.sends == 2);
  flags = DPV_FLAG_SIMULATED;
  second(); CHECK(r.sends == 2);
  link.requestSimulator(false);
  second(); CHECK(r.sends == 3 && r.command.value == 0);
  flags = 0;
  second(); CHECK(r.sends == 3);
  flags = DPV_FLAG_SIMULATED;  // Turned on at the sender itself
  second(); CHECK(r.sends == 3);

  link.requestEnergyReset(now);
  second(); CHECK(link.resetting() && r.command.type == DPV_COMMAND_RESET_ENERGY && r.command.value != 0);
  uint8_t token = r.command.value;
  energy = 0;
  second(); CHECK(!link.resetting() && !link.resetFailed());
  energy = 50;
  second();
  link.requestEnergyReset(now);
  second(); CHECK(r.command.value != token);
  for (int i = 0; i < 11; i++) second();
  CHECK(!link.resetting() && link.resetFailed());

  // Pairing takes the strongest, and then only listens to that one
  link.startPairing(now);
  for (int i = 0; i < 6; i++) second(i % 2 ? 0xA001 : 0xB002, i % 2 ? -90 : -60);
  CHECK(link.pairing() && r.isLong);  // Then the same on long range
  wait(11000);
  CHECK(!r.isLong);
  uint16_t paired = 0;
  CHECK(!link.pairing() && link.takePaired(paired) && paired == 0xB002 && !link.takePaired(paired));
  second(); CHECK(!link.read(t, now) && !link.several(now));
  second(0xB002, -60); CHECK(link.read(t, now) && t.senderId == 0xB002);
  for (int i = 0; i < 10; i++) {  // Both around: never the other one's data, or a command to it
    link.requestSimulator(i % 2);
    second(); second(0xB002, -60);
    CHECK(link.read(t, now) && t.senderId == 0xB002 && !link.several(now) && r.command.senderId == 0xB002);
  }
  link.requestSimulator(false);

  // Silence: lost after 5 s, and the radio is set up again after 10
  int begins = r.begins;
  wait(4500); CHECK(!link.read(t, now) && r.begins == begins);
  link.startPairing(now);
  wait(16100); CHECK(link.pairingFailed() && !link.takePaired(paired));
  begins = r.begins;
  wait(25000); CHECK(r.begins >= begins + 2 && r.begins <= begins + 3 && link.percentHeard(now) == 0);
  r.answers = false;
  wait(17000); CHECK(!link.working());
  r.answers = true;
  wait(17000); CHECK(link.working());

  // Off in Compass mode
  link.setListening(false);
  second(0xB002); CHECK(r.asleep && !link.heard());
  link.setListening(true);
  wait(10);
  second(0xB002); CHECK(!r.asleep && link.read(t, now));
}

// A sender that is on one range at a time, and changes when it is told to
struct FakeSender {
  FakeRadio &radio;
  DpvLoraDisplay &link;
  bool isLong = false, obeys = true, inReach = true;
  uint32_t now = 1000, nextAt = 1000, obeyAt = 0;
  uint16_t sequence = 0;
  int answered = 0;
  void run(uint32_t ms) {
    for (uint32_t end = now + ms; now < end; now += 10) {
      if (now >= nextAt) {
        nextAt += dpvLoraRange(isLong).intervalMs;
        if (inReach && radio.isLong == isLong) radio.hear(0xA001, ++sequence, -90);
      }
      link.update(now);
      if (radio.sends != answered) {
        answered = radio.sends;
        CHECK(radio.isLong == isLong);
        if (obeys && radio.command.type == DPV_COMMAND_LONG_RANGE) obeyAt = now + dpvLoraRange(isLong).commandMs;
      }
      if (obeyAt && now >= obeyAt) {
        CHECK(radio.isLong == isLong);  // The handset must not change over while still sending
        isLong = radio.command.value == 1;
        nextAt = now + 300 + dpvLoraRange(isLong).readingMs;
        obeyAt = 0;
      }
    }
  }
};

static void testLongRange() {
  FakeRadio r;
  DpvLoraDisplay link(r);
  FakeSender sender = {r, link};
  DpvTelemetry t;
  link.setPaired(0xA001);
  link.setLongRange(false);
  link.begin();
  sender.run(25000);
  CHECK(!link.longRange() && link.percentHeard(sender.now) == 100 && r.sends == 0);

  link.setLongRange(true);
  sender.run(4500);  // One reading to answer, then the first on long range. The signal is never lost.
  CHECK(sender.isLong && link.longRange() && link.read(t, sender.now) && r.sends == 1);
  sender.run(70000);
  CHECK(link.read(t, sender.now) && link.percentHeard(sender.now) == 100 && link.windowSeconds() == 60 && r.sends == 1);

  // Out of reach for a while. The other range is only tried at times, and what comes back is found.
  sender.inReach = false;
  sender.run(200000);
  CHECK(!link.read(t, sender.now) && link.percentHeard(sender.now) == 0 && link.longRange());
  sender.inReach = true;
  sender.run(30000);
  CHECK(link.read(t, sender.now));

  // The sender was changed by something else, or missed being told: the handset finds it and asks again
  sender.isLong = false;
  sender.run(75000);
  CHECK(sender.isLong && link.longRange() && link.read(t, sender.now));

  link.setLongRange(false);
  sender.run(12000);
  CHECK(!sender.isLong && !link.longRange() && link.read(t, sender.now) && !link.rangeRefused());

  // Older sender firmware ignores it. The handset gives up, and stays with the sender.
  sender.obeys = false;
  link.setLongRange(true);
  sender.run(120000);
  int sends = r.sends;
  sender.run(60000);
  CHECK(link.rangeRefused() && !link.longRange() && r.sends == sends && link.percentHeard(sender.now) == 100);

  // A new start with the wrong range
  FakeRadio r2;
  DpvLoraDisplay link2(r2);
  FakeSender sender2 = {r2, link2};
  sender2.isLong = true;
  link2.setPaired(0xA001);
  link2.setLongRange(false);
  link2.begin();
  sender2.run(30000);
  CHECK(!sender2.isLong && !link2.longRange() && link2.read(t, sender2.now));

  // Pairing finds a sender on either range. An unpaired handset never changes one.
  FakeRadio r3;
  DpvLoraDisplay link3(r3);
  FakeSender sender3 = {r3, link3};
  sender3.isLong = true;
  link3.begin();
  sender3.run(40000);
  CHECK(link3.longRange() && r3.sends == 0);
  link3.startPairing(sender3.now);
  sender3.run(16100);
  uint16_t paired = 0;
  CHECK(link3.takePaired(paired) && paired == 0xA001 && link3.longRange());
}

// The handset turns the sender's Wi-Fi on and off, and keeps asking until the sender reports it
static void testSenderWifi() {
  FakeRadio r;
  DpvLoraDisplay link(r);
  uint32_t now = 1000;
  uint16_t sequence = 0;
  auto second = [&](uint8_t flags) {
    r.hear(0xA001, ++sequence, -90, flags);
    for (int i = 0; i < 100; i++) link.update(now += 10);
  };
  link.setPaired(0xA001);
  link.begin();
  link.requestWifi(now);
  CHECK(link.wifiFailed() && !link.wifiAsking());  // Not heard yet
  second(0);
  link.requestWifi(now);
  CHECK(link.wifiAsking() && !link.wifiFailed());
  second(0);
  second(0);
  CHECK(r.sends == 2 && r.command.type == DPV_COMMAND_WIFI && r.command.value == 1 && r.command.senderId == 0xA001);
  second(DPV_FLAG_WIFI);
  CHECK(!link.wifiAsking() && !link.wifiFailed() && r.sends == 2);
  link.requestWifi(now);  // Now it is on, so off
  second(DPV_FLAG_WIFI);
  CHECK(r.sends == 3 && r.command.value == 0);
  second(0);
  CHECK(!link.wifiAsking() && !link.wifiFailed());
  link.requestWifi(now);  // Older firmware ignores it
  for (int i = 0; i < 12; i++) second(0);
  CHECK(!link.wifiAsking() && link.wifiFailed());
  int sends = r.sends;
  second(0);
  CHECK(r.sends == sends);
}

static void testFirmwareMark() {
  const char *own = "DPVFW|handset|adafruit_20_lora|1a2b3c4|";
  auto accepts = [&](std::string file, size_t piece) {
    DpvMarkFinder f;
    f.begin(own);
    for (size_t i = 0; i < file.size(); i += piece) f.add((const uint8_t *)file.data() + i, std::min(piece, file.size() - i));
    return f.found();
  };
  for (size_t piece : {1, 3, 7, 1436}) {
    CHECK(accepts(std::string("\xe9\0xxDPDPVFW|handset|adafruit_20|new|yy", 38), piece));  // Another build for the same board
    CHECK(accepts("DPVFW|handDPVFW|handset|x|y|", piece));
    CHECK(!accepts("xxDPVFW|handset-lite|lite_20|new|", piece));
    CHECK(!accepts("xxDPVFW|sender-lora32|cuda_12s|new|", piece));
    CHECK(!accepts("handset", piece) && !accepts("DPVFW|handset", piece) && !accepts("", piece));
  }
}

static void testSettingsForm() {
  DpvSettings s;
  SimulatorMode sim = SimulatorOff;
  ZeroAction zero = ZeroNothing;
  auto save = [&](DpvFormValues v) { return settingsFormSave(v, s, sim, zero); };
  CHECK(save({{"capacity", "900"}, {"battery", "134"}, {"use", "225"}, {"max2", "1200"}, {"mode", "1"}, {"range", "1"}}).empty());
  CHECK(s.capacityWh == 900 && s.battery == BatteryNimh && s.cells == 34 && s.use[0] == 225 && s.maxWatts[1] == 1200 && s.doubles() && s.longRange);
  CHECK(save({{"battery", "12"}, {"simulator", "4"}}).empty() && s.battery == BatteryLithium && s.cells == 12 && sim == SimulatorFull);
  // All or nothing, and nothing the handset's own menu can't set
  const DpvSettings before = s;
  for (DpvFormValues bad : std::initializer_list<DpvFormValues>{
           {{"water", "1"}, {"capacity", "4000"}}, {{"water", "1"}, {"bright", "0"}}, {{"water", "1"}, {"bright", "5"}},
           {{"water", "1"}, {"battery", "25"}}, {{"water", "1"}, {"battery", "135"}}, {{"water", "1"}, {"use", "1000"}},
           {{"water", "1"}, {"mode", "3"}}, {{"water", "1"}, {"capacity", "-1"}}, {{"water", "1"}, {"capacity", ""}},
           {{"water", "1"}, {"capacity", "99999999999"}}, {{"water", "1"}, {"default", "254"}}, {{"water", "1"}, {"sleep", "9"}},
           {{"water", "1"}, {"nothing", "1"}}, {{"water", "1"}, {"simulator", "5"}}, {{"water", "1"}, {"endDive", "6"}},
           {{"water", "1"}, {"zero", "3"}}, {{"water", "1"}, {"name", "Thirteen char"}}, {{"water", "1"}, {"name", " x"}}, {{"water", "1"}, {"name", "caf\xe9"}}}) {
    CHECK(!save(bad).empty() && !s.freshWater && s.capacityWh == before.capacityWh && s.cells == before.cells);
  }
  // The DPV list fills in, and a figure sent with it wins, in either order
  const DpvDefault &d = dpvDefault(3);
  CHECK(save({{"capacity", "500"}, {"default", std::to_string(d.id)}}).empty());
  CHECK(s.defaultId == d.id && s.capacityWh == 500 && s.cells == d.cells && s.use[1] == d.use[1]);
  for (int i = 0; i < dpvDefaultCount(); i++) {  // Every figure in the list can also be saved from the page
    const DpvDefault &e = dpvDefault(i);
    CHECK(save({{"default", std::to_string(e.id)}, {"battery", std::to_string(e.battery * 100 + e.cells)}, {"capacity", std::to_string(e.capacityWh)}}).empty());
  }
  CHECK(save({{"name", "Cuda-DS"}, {"zero", "1"}, {"endDive", "5"}}).empty() && !strcmp(s.name, "Cuda-DS") && zero == ZeroNow && s.endDiveAfter == 5);
  CHECK(save({{"name", ""}}).empty() && !s.name[0] && zero == ZeroNothing);
  // Everything a menu has is on the page
  std::string json = settingsForm(s, sim, true, true, false);
  for (const char *key : {"default", "battery", "capacity", "range", "use", "cruise", "max", "use2", "cruise2", "max2", "mode",
                          "water", "units", "bright", "timeout", "sleep", "flip", "sensor", "simulator", "name", "zero", "endDive"}) {
    CHECK(json.find(std::string("\"key\":\"") + key + "\"") != std::string::npos);
  }
  CHECK(settingsForm(s, sim, false, true, true).find("\"range\"") == std::string::npos);
  CHECK(dpvJsonText("a\"b\\c\nd\x01") == "\"a\\\"b\\\\c\\nd\"");
  FILE *f = fopen((folder + "/settings.json").c_str(), "w");  // To try the web page with
  if (f) { fputs(json.c_str(), f); fclose(f); }
}

static void wifiShot(const char *name, const DpvWifiStatus &w) {
  DpvUi::renderWifi(canvas, w, "1a2b3c4");
  writeShot(name);
}

static void testWifiUi() {
  DpvUi u;
  DpvSettings s;
  DpvModel m;
  m.wifiAllowed = true;
  u.handle(UiSelect, s, m, 0);
  select(u, DpvUi::ItemSenderWifi, s, m);
  CHECK(u.handle(UiSelect, s, m, 0).senderWifi);
  m.senderWifiAsking = true;
  shot("w-sender-asking", u, m, s);
  CHECK(!u.handle(UiSelect, s, m, 0).senderWifi);
  m.senderWifiAsking = false;
  m.senderWifi = true;
  shot("w-sender-on", u, m, s);
  m.signalLost = true;
  CHECK(!u.handle(UiSelect, s, m, 0).senderWifi);
  m.signalLost = false;
  select(u, DpvUi::ItemWifi, s, m);
  shot("w-menu", u, m, s);
  CHECK(u.handle(UiSelect, s, m, 0).wifi);
  m.wifiAllowed = false;  // Under water
  CHECK(!u.handle(UiSelect, s, m, 0).wifi);
  select(u, DpvUi::ItemSenderWifi, s, m);
  CHECK(!u.handle(UiSelect, s, m, 0).senderWifi);

  DpvWifiStatus w;
  w.phase = WifiJoining;
  strcpy(w.network, "HomeNetwork");
  strcpy(w.password, "abcd2345");
  wifiShot("w-joining", w);
  w.phase = WifiOn;
  w.rssi = -61;
  strcpy(w.address, "http://192.168.1.157");
  strcpy(w.message, "Settings saved");
  wifiShot("w-home", w);
  w.own = true;
  strcpy(w.network, "DPV-handset-1CED");
  strcpy(w.address, "http://192.168.4.1");
  strcpy(w.message, "Wrong password? HomeNetwork");
  wifiShot("w-own-password", w);
  strcpy(w.message, "Wrong password? WWWWWWWWWWWWWWWWWWWW");
  wifiShot("w-own", w);
  w.phase = WifiLoading;
  w.percent = 45;
  wifiShot("w-loading", w);
}

static void testUi() {
  DpvUi ui;
  DpvSettings s;
  DpvModel m;
  uint32_t now = 0;
  CHECK(!s.imperial);  // A new handset is metric
  ui.handle(UiNext, s, m, now); CHECK(ui.page() == DpvUi::PageCompass);
  {
    DpvModel h;
    ui.handle(UiSelect, s, h, now); CHECK(ui.lockedHeading() == -1 && !ui.inMenu());  // Nothing to lock
    h.headingValid = true; h.heading = 359.7f;
    ui.handle(UiSelect, s, h, now); CHECK(ui.lockedHeading() == 0);
    h.headingValid = false;
    ui.handle(UiSelect, s, h, now); CHECK(ui.lockedHeading() == -1);
  }
  {
    // Steady instructions while the heading wavers about a limit.
    DpvUi u = ui;
    DpvModel h;
    h.headingValid = true; h.heading = 100;
    u.handle(UiSelect, s, h, now);
    auto arrowSide = [&](float heading) {
      h.heading = heading;
      u.tick(now, h);
      u.render(canvas, h, s);
      int left = 0, right = 0;
      for (int y = 160; y < 180; y++) for (int x = 0; x < 60; x++) {
        left += pixels[y * Canvas::WIDTH + 100 + x] == INK_YELLOW;
        right += pixels[y * Canvas::WIDTH + 160 + x] == INK_YELLOW;
      }
      return left + right == 0 ? 0 : (right > left ? 1 : -1);
    };
    CHECK(arrowSide(100) == 0 && arrowSide(103) == 0 && arrowSide(97) == 0);
    CHECK(arrowSide(104) == -1 && arrowSide(103) == -1 && arrowSide(102) == 0 && arrowSide(103) == 0);
    CHECK(arrowSide(96) == 1 && arrowSide(290) == 1);
    CHECK(arrowSide(281) == 1 && arrowSide(279) == 1 && arrowSide(275) == 1 && arrowSide(260) == -1);
  }
  {
    // On the other pages, a lock out of view leaves an arrow at that end of the strip
    DpvUi u = ui;
    DpvModel h;
    h.headingValid = true; h.heading = 20;
    u.handle(UiSelect, s, h, now);
    const struct { float heading; int side; } LOOKING[] = {{20, 0}, {303, 0}, {301, 1}, {262, 1}, {90, 0}, {99, -1}, {140, -1}};
    for (int page = 0; page < 2; page++) {
      const int middle = page ? 88 + 12 : 188 + 12;
      do u.handle(UiNext, s, h, now); while (u.page() != (page ? DpvUi::PageMain : DpvUi::PageAttitude));
      for (auto look : LOOKING) {
        h.heading = look.heading;
        u.tick(now, h);
        u.render(canvas, h, s);
        const uint16_t *row = pixels + middle * Canvas::WIDTH;
        CHECK((row[4] == INK_YELLOW) == (look.side < 0) && (row[315] == INK_YELLOW && row[303] == INK_YELLOW) == (look.side > 0));
      }
    }
  }
  ui.handle(UiNext, s, m, now); CHECK(ui.page() == DpvUi::PageAttitude);
  ui.handle(UiNext, s, m, now); CHECK(ui.page() == DpvUi::PagePower);
  {
    DpvUi u = ui;
    DpvModel lora;
    lora.radioTest = true;
    u.handle(UiNext, s, lora, now); CHECK(u.page() == DpvUi::PageRadio);
    u.handle(UiNext, s, lora, now); CHECK(u.page() == DpvUi::PageSettings);
    // Radio range is only in the DPV menu of a LoRa handset
    for (bool has : {true, false}) {
      DpvUi v = u;
      DpvSettings saved = s;
      lora.radioTest = has;
      v.handle(UiSelect, saved, lora, now);
      while (v.item() != DpvUi::ItemDpvMenu) v.handle(UiNext, saved, lora, now);
      v.handle(UiSelect, saved, lora, now);
      while (v.item() != DpvUi::ItemRange && v.item() != DpvUi::ItemBack) v.handle(UiNext, saved, lora, now);
      CHECK((v.item() == DpvUi::ItemRange) == has);
      if (!has) continue;
      v.handle(UiSelect, saved, lora, now);
      v.handle(UiNext, saved, lora, now);
      CHECK(!saved.longRange && v.handle(UiSelect, saved, lora, now).saveSettings && saved.longRange);
      shot("zr-radio-setting", v, lora, saved);
    }
  }
  ui.handle(UiNext, s, m, now); CHECK(ui.page() == DpvUi::PageSettings && !ui.inMenu());
  ui.handle(UiNext, s, m, now); CHECK(ui.page() == DpvUi::PageMain);
  ui.handle(UiSelect, s, m, now); CHECK(ui.inMenu() && ui.item() == DpvUi::ItemDiveMode);

  ui.handle(UiSelect, s, m, now);
  ui.handle(UiNext, s, m, now); CHECK(!s.doubles());  // Not applied until saved
  UiActions a = ui.handle(UiSelect, s, m, now); CHECK(s.doubles() && a.saveSettings && !ui.editing());

  select(ui, DpvUi::ItemSimulator, s, m, now);
  ui.handle(UiSelect, s, m, now);
  for (int i = 0; i < 3; i++) { a = ui.handle(UiNext, s, m, now); CHECK(!a.setSimulator); }
  a = ui.handle(UiSelect, s, m, now); CHECK(a.setSimulator && a.simulator == SimulatorBoth);
  m.simulatorAllowed = false;
  ui.handle(UiSelect, s, m, now); CHECK(!ui.editing());

  select(ui, DpvUi::ItemPair, s, m, now); a = ui.handle(UiSelect, s, m, now); CHECK(a.pair);
  ui.handle(UiNext, s, m, now); a = ui.handle(UiSelect, s, m, now); CHECK(!a.resetCharge);
  a = ui.handle(UiSelect, s, m, now); CHECK(a.resetCharge);
  ui.handle(UiSelect, s, m, now); ui.handle(UiNext, s, m, now);  // Moving away cancels
  CHECK(ui.item() == DpvUi::ItemDefault);
  {
    DpvUi u;
    DpvModel lost; lost.signalLost = true;
    u.handle(UiSelect, s, lost, now);
    select(u, DpvUi::ItemResetCharge, s, lost, now);
    u.handle(UiSelect, s, lost, now);
    CHECK(!u.handle(UiSelect, s, lost, now).resetCharge);  // Nobody to hear it
    DpvModel busy; busy.resettingCharge = true;
    u.handle(UiSelect, s, busy, now);
    CHECK(!u.handle(UiSelect, s, busy, now).resetCharge);  // One at a time
  }
  {
    // A digit at a time, with single presses
    DpvUi u;
    DpvSettings d;
    int presses = 0;
    auto set = [&](DpvUi::Item item, std::initializer_list<int> digits) {
      select(u, item, d, m, now);
      u.handle(UiSelect, d, m, now); presses = 1;
      UiActions last;
      for (int n : digits) {
        CHECK(u.editing() && !last.saveSettings);
        for (int i = 0; i < n; i++, presses++) u.handle(UiNext, d, m, now);
        last = u.handle(UiSelect, d, m, now); presses++;
      }
      CHECK(!u.editing() && last.saveSettings);
    };
    u.handle(UiSelect, d, m, now);
    set(DpvUi::ItemCapacity, {0, 9, 2}); CHECK(d.capacityWh == 950 && presses == 15);
    set(DpvUi::ItemMaxSingle, {1, 2, 1}); CHECK(d.maxWatts[0] == 1250);
    set(DpvUi::ItemSingle, {1, 8, 5}); CHECK(d.use[0] == 185 && d.use[1] == 0);
    set(DpvUi::ItemSingle, {9, 3, 5}); CHECK(d.use[0] == 10);  // Each digit goes round by itself
    set(DpvUi::ItemCapacity, {4, 1, 3}); CHECK(d.capacityWh == 25);
    d.use[1] = 1000;  // The old limit
    set(DpvUi::ItemDoubles, {2, 5, 0}); CHECK(d.use[1] == 250);
    set(DpvUi::ItemCruiseDoubles, {0, 3, 7}); CHECK(d.cruiseWatts[1] == 370 && d.cruiseWatts[0] == 0);
    set(DpvUi::ItemMaxDoubles, {0, 6, 1}); CHECK(d.maxWatts[1] == 650 && d.maxWatts[0] == 1250);
  }

  DpvModel compass; compass.compass = CompassNotCalibrated;
  {
    DpvUi u;
    u.handle(UiSelect, s, compass, now);
    select(u, DpvUi::ItemCompass, s, compass, now);
    CHECK(u.handle(UiSelect, s, compass, now).calibrateCompass);
    compass.compass = CompassCalibrating;
    CHECK(!u.handle(UiSelect, s, compass, now).calibrateCompass);
  }

  // Every value can be stepped all the way round without leaving its limits
  m.simulatorAllowed = m.radioTest = true;
  for (int i = 0; i < DpvUi::ItemBack; i++) {
    DpvUi::Item item = (DpvUi::Item)i;
    if (item == DpvUi::ItemDpvMenu || item == DpvUi::ItemHandsetMenu || item == DpvUi::ItemDiveMode ||
        item == DpvUi::ItemSingleMenu || item == DpvUi::ItemDoublesMenu) continue;
    select(ui, item, s, m, now);
    ui.handle(UiSelect, s, m, now);
    if (!ui.editing()) { CHECK(item == DpvUi::ItemCompass || item == DpvUi::ItemPair || item == DpvUi::ItemResetCharge ||
                                    item == DpvUi::ItemWifi || item == DpvUi::ItemSenderWifi || item == DpvUi::ItemZero); continue; }
    for (int i = 0; i < 300; i++) {
      ui.handle(UiNextHeld, s, m, now);
      ui.render(canvas, m, s);
    }
    while (ui.editing()) {
      ui.handle(UiSelect, s, m, now);
      for (int i = 0; ui.editing() && i < 13; i++) ui.handle(UiNext, s, m, now);
    }
    CHECK((s.cells <= MOST_CELLS || s.battery == BatteryNimh) && s.battery < BatteryTypeCount);
    for (int i = 0; i < 2; i++) CHECK(s.maxWatts[i] < 4000 && s.cruiseWatts[i] < 4000 && s.use[i] < 1000);
    CHECK(s.capacityWh < 4000);
    CHECK(s.brightness >= 1 && s.brightness <= 4 && s.screenTimeout < SCREEN_TIMEOUT_COUNT);
    CHECK(s.sleepAfter < SLEEP_COUNT && s.endDiveAfter < END_DIVE_COUNT);
  }
  {
    // From a DPV's own figures, the last digit still lands on whole steps
    DpvUi u;
    DpvSettings d;
    d.capacityWh = 1154; d.maxWatts[0] = 733; d.cruiseWatts[0] = 345;
    auto set = [&](DpvUi::Item item, int hundreds, int last) {
      select(u, item, d, m, now);
      u.handle(UiSelect, d, m, now);
      if (item == DpvUi::ItemCapacity) { for (int i = 0; i < 3; i++) u.handle(UiNext, d, m, now); }  // 1 to 0 thousands
      u.handle(UiSelect, d, m, now);
      for (int i = 0; i < hundreds; i++) u.handle(UiNext, d, m, now);
      u.handle(UiSelect, d, m, now);
      for (int i = 0; i < last; i++) u.handle(UiNext, d, m, now);
      u.handle(UiSelect, d, m, now);
      CHECK(!u.editing());
    };
    u.handle(UiSelect, d, m, now);
    set(DpvUi::ItemCapacity, 8, 2); CHECK(d.capacityWh == 900);
    set(DpvUi::ItemMaxSingle, 0, 1); CHECK(d.maxWatts[0] == 750);
    set(DpvUi::ItemCruiseSingle, 0, 1); CHECK(d.cruiseWatts[0] == 350);
  }
  {
    // Attitude zero: from the menu, with a way out, and it can be taken away again
    DpvUi u;
    DpvSettings d;
    DpvModel z = m;
    z.compass = CompassReady;
    u.handle(UiSelect, d, z, now);
    select(u, DpvUi::ItemZero, d, z, now);
    auto press = [&](UiEvent e) { UiActions a = u.handle(e, d, z, now); u.render(canvas, z, d); return a.zero; };
    CHECK(press(UiSelect) == ZeroNothing && u.editing() && press(UiSelect) == ZeroNow && !u.editing());
    z.zeroing = true; CHECK(press(UiSelect) == ZeroNothing && !u.editing());
    z.zeroing = false;
    press(UiSelect); press(UiNext); CHECK(press(UiSelect) == ZeroNothing && !u.editing());  // Cancel
    z.attitudeZeroed = true;
    press(UiSelect); press(UiNext); CHECK(press(UiSelect) == ZeroRemove);
    press(UiSelect); press(UiNext); press(UiNext); CHECK(press(UiSelect) == ZeroNothing);
    z.compass = CompassNoSensor; press(UiSelect); CHECK(!u.editing());
    // Once the zero knows where forward is, the arrow's setting is not used
    select(u, DpvUi::ItemSensor, d, z, now);
    z.attitudeForward = true; press(UiSelect); CHECK(!u.editing());
    z.attitudeForward = false; press(UiSelect); CHECK(u.editing());
  }
  m.radioTest = s.longRange = false;
  {
    // Battery cells: NiMH first, then lead acid, then lithium, then back to not set
    DpvUi u;
    DpvSettings d;
    u.handle(UiSelect, d, m, now);
    select(u, DpvUi::ItemCells, d, m, now);
    u.handle(UiSelect, d, m, now); u.handle(UiNext, d, m, now); u.render(canvas, m, d); u.handle(UiSelect, d, m, now);
    CHECK(!u.editing() && d.battery == BatteryNimh && d.emptyVolts() == 34 && d.fullVolts() == 51);
    struct { BatteryType type; int cells; float empty; } next[] = {
        {BatteryNimh, 22, 22}, {BatteryNimh, 20, 20}, {BatteryLeadAcid, 12, 18}, {BatteryLeadAcid, 6, 9}, {BatteryLithium, 6, 18}};
    for (auto &n : next) {
      u.handle(UiSelect, d, m, now); u.handle(UiNext, d, m, now); u.render(canvas, m, d); u.handle(UiSelect, d, m, now);
      CHECK(d.battery == n.type && d.cells == n.cells && d.emptyVolts() == n.empty);
    }
    d.cells = 24;
    u.handle(UiSelect, d, m, now); u.handle(UiNext, d, m, now); u.handle(UiSelect, d, m, now);
    CHECK(d.cells == 0);
  }
  {
    // Choosing a DPV: its maker, then the model. Nothing changes until the model is chosen.
    DpvUi u;
    DpvSettings d;
    d.capacityWh = 500; d.pairedSender = 0x9054; d.imperial = true;
    u.handle(UiSelect, d, m, now);
    select(u, DpvUi::ItemDefault, d, m, now);
    auto press = [&](UiEvent e, int times = 1) { UiActions a; while (times--) a = u.handle(e, d, m, now); u.render(canvas, m, d); return a; };
    press(UiSelect); press(UiNext, 8);  // Submerge
    CHECK(!press(UiSelect).saveSettings && u.editing() && d.capacityWh == 500);
    press(UiNext, 5);
    CHECK(press(UiSelect).saveSettings && !u.editing() && d.defaultId == 21 && d.capacityWh == 786 && d.cells == 7);
    CHECK(d.pairedSender == 0x9054 && d.imperial);
    // Starts at the present one. The last maker is followed by no change.
    d.use[0] = 140;
    press(UiSelect); press(UiNext, 2);
    CHECK(!press(UiSelect).saveSettings && !u.editing() && d.defaultId == 21 && d.use[0] == 140);
    press(UiSelect); press(UiSelect); CHECK(press(UiSelect).saveSettings && d.use[0] == 105);  // Chosen again
    // Left alone half way
    press(UiSelect); press(UiSelect); press(UiNext);
    u.tick(now + 61000, m); CHECK(!u.inMenu() && d.defaultId == 21);
    // Another DPV is paired half way: the choice was for the old one
    u.handle(UiSelect, d, m, now); select(u, DpvUi::ItemDefault, d, m, now);
    press(UiSelect); press(UiNext); press(UiSelect);
    d = DpvSettings(); d.pairedSender = 0xB007; d.capacityWh = 700;
    press(UiSelect); CHECK(!u.editing() && d.capacityWh == 700 && d.defaultId == 0);
    // Back goes up one menu at a time
    select(u, DpvUi::ItemCruiseDoubles, d, m, now); select(u, DpvUi::ItemMaxDoubles, d, m, now);
    press(UiNext); CHECK(u.item() == DpvUi::ItemBack);
    press(UiSelect); press(UiNext); CHECK(u.item() == DpvUi::ItemPair);
  }
  // Back to the first menu, then out with a second press
  select(ui, DpvUi::ItemPair, s, m, now); select(ui, DpvUi::ItemBack, s, m, now);
  ui.handle(UiSelect, s, m, now); CHECK(ui.inMenu() && ui.item() == DpvUi::ItemBack);
  ui.handle(UiSelect, s, m, now); CHECK(!ui.inMenu() && ui.page() == DpvUi::PageMain);
  {
    // Common tasks stay short
    DpvUi u;
    DpvSettings d;
    u.handle(UiSelect, d, m, now);
    CHECK(select(u, DpvUi::ItemCompass, d, m, now) == 1);
    CHECK(select(u, DpvUi::ItemBack, d, m, now) == 3);
    u.handle(UiSelect, d, m, now); u.handle(UiSelect, d, m, now); CHECK(u.inMenu() && u.item() == DpvUi::ItemDiveMode);
    // Left alone inside a menu, it opens at the first one again
    select(u, DpvUi::ItemUnits, d, m, now);
    u.tick(now + 61000, m); CHECK(!u.inMenu());
    u.handle(UiSelect, d, m, now); CHECK(u.item() == DpvUi::ItemDiveMode);
    u.handle(UiNext, d, m, now); CHECK(u.item() == DpvUi::ItemCompass);
  }

  // Pairing finishes in the background, possibly while something else is being edited
  {
    DpvUi u;
    DpvSettings p;
    u.handle(UiSelect, p, m, now);
    u.handle(UiSelect, p, m, now);
    CHECK(u.editing());
    p.pairedSender = 0xA41C;
    u.handle(UiNext, p, m, now);
    u.handle(UiSelect, p, m, now);
    CHECK(p.doubles() && p.pairedSender == 0xA41C);

    // Another DPV's settings arrive while the old one's are being edited
    select(u, DpvUi::ItemCapacity, p, m, now);
    u.handle(UiSelect, p, m, now);
    u.handle(UiNext, p, m, now);
    p.pairedSender = 0xB007; p.capacityWh = 700; p.cells = 14; p.maxWatts[0] = 1200;
    while (u.editing()) u.handle(UiSelect, p, m, now);
    CHECK(p.capacityWh == 700 && p.cells == 14 && p.maxWatts[0] == 1200 && p.pairedSender == 0xB007);
  }

  {
    DpvUi u;
    DpvSettings c;
    c.diveMode = DiveCompass; c.capacityWh = 950;
    while (u.page() != DpvUi::PageSettings) { u.handle(UiNext, c, m, now); CHECK(u.page() != DpvUi::PagePower); }
    u.handle(UiSelect, c, m, now); CHECK(u.item() == DpvUi::ItemDiveMode);
    for (auto item : {DpvUi::ItemCompass, DpvUi::ItemHandsetMenu, DpvUi::ItemBack, DpvUi::ItemDiveMode}) {
      u.handle(UiNext, c, m, now); CHECK(u.item() == item);  // No DPV menu
    }
    select(u, DpvUi::ItemSimulator, c, m, now);
    DpvModel free;
    u.handle(UiSelect, c, free, now);
    u.handle(UiNext, c, free, now); u.handle(UiNext, c, free, now); u.handle(UiNext, c, free, now);
    CHECK(u.handle(UiSelect, c, free, now).simulator == SimulatorOff);  // The sender's modes are skipped
    select(u, DpvUi::ItemBack, c, m, now); u.handle(UiSelect, c, m, now);
    select(u, DpvUi::ItemDiveMode, c, m, now);
    u.handle(UiSelect, c, m, now); u.handle(UiNext, c, m, now); u.handle(UiSelect, c, m, now);
    CHECK(c.diveMode == DiveSingle && c.capacityWh == 950);
    select(u, DpvUi::ItemDpvMenu, c, m, now); u.handle(UiSelect, c, m, now); CHECK(u.item() == DpvUi::ItemPair);
  }

  ui.handle(UiSelect, s, m, 1000);
  ui.handle(UiSelect, s, m, 1000);
  DiveMode before = s.diveMode;
  ui.handle(UiNext, s, m, 1000);
  ui.tick(60000, m); CHECK(ui.inMenu());
  {
    DpvUi u = ui;
    DpvModel dive; dive.diving = true;
    u.tick(15000, dive); CHECK(u.inMenu());
    u.tick(17000, dive); CHECK(!u.inMenu() && u.page() == DpvUi::PageMain);  // Depth comes back sooner
    u = ui;
    dive.compass = CompassCalibrating;
    u.tick(17000, dive); CHECK(u.inMenu());
  }
  ui.tick(62000, m); CHECK(!ui.inMenu() && ui.page() == DpvUi::PageMain && s.diveMode == before);
}

static void screenshots() {
  DpvUi ui;
  DpvSettings s;
  DpvApp app;
  DpvInputs in;
  run(app, in, s, 6);
  shot("0-nothing-connected", ui, app.model(), s);

  DpvModel m;
  m.depthValid = m.dpvValid = m.chargeValid = m.leftValid = m.rangeValid = m.attitudeValid = m.headingValid = true;
  m.diving = true;
  m.waterTemperature = 19.4f; m.depth = 18.4f; m.diveSeconds = 2537; m.volts = 48.6f; m.amps = 12.3f;
  m.chargePercent = 68; m.wattHoursLeft = 680; m.wattHoursUsed = 320; m.rangeMetres = 3400;
  m.maxRangeValid = true; m.maxRangeMetres = 2130;
  m.motorValid = true; m.motorPercent = 60;
  m.heading = 262; m.roll = 12; m.pitch = 6; m.handsetPercent = 87; m.signalBars = 4;
  shot("1-main", ui, m, s);
  {
    // The roll and pitch bar: its colour, and never outside its own area
    DpvUi u;
    DpvModel a = m;
    Ink colour = INK_WHITE;
    auto look = [&](float roll, float pitch) {
      a.roll = roll; a.pitch = pitch; a.motorPercent = 888;  // As wide as it gets
      u.tick(0, a); u.render(canvas, a, s);
      int count[3] = {};
      for (int y = 134; y < 213; y++) for (int x = 110; x < 205; x++) {
        if (y < 148 && x < 126) continue;  // The motor's label
        const Ink ink = pixels[y * Canvas::WIDTH + x];
        count[0] += ink == INK_WHITE; count[1] += ink == INK_RED; count[2] += ink == INK_GREEN;
        if (x < 112 || x > 190 || y < 147 || y > 211) CHECK(ink == INK_BLACK);
      }
      colour = count[1] ? INK_RED : count[2] ? INK_GREEN : INK_WHITE;
      const int most = count[0] + count[1] + count[2];
      CHECK(most > 150 && (count[0] == most || count[1] == most || count[2] == most));
      return colour;
    };
    CHECK(look(4.9f, 0) == INK_WHITE && look(5.1f, 0) == INK_GREEN && look(4.1f, 0) == INK_GREEN && look(3.9f, 0) == INK_WHITE);
    CHECK(look(-4.9f, 0) == INK_WHITE && look(-5.1f, 0) == INK_RED && look(-4.1f, 0) == INK_RED && look(-3.9f, 0) == INK_WHITE);
    CHECK(look(-20, 0) == INK_RED && look(20, 0) == INK_GREEN && look(179, 0) == INK_GREEN && look(-179, 0) == INK_GREEN);
    // It leans with the DPV: rolled right, the right half is lower than the left
    auto lower = [&](float roll) {
      const Ink ink = look(roll, 0);
      long y[2] = {}, n[2] = {};
      for (int py = 147; py <= 211; py++) for (int px = 112; px <= 190; px++) {
        if (pixels[py * Canvas::WIDTH + px] != ink) continue;
        y[px > 151] += py; n[px > 151]++;
      }
      return (float)y[1] / n[1] - (float)y[0] / n[0];
    };
    CHECK(lower(20) > 5 && lower(-20) < -5);
    for (int roll = -180; roll <= 180; roll += 5) for (int pitch = -90; pitch <= 90; pitch += 10) look(roll, pitch);
    const struct { const char *name; float roll, pitch; } LOOKS[] = {
        {"zw-level", 1, 0}, {"zw-left", -20, 0}, {"zw-right", 20, 0}, {"zw-up", 2, 18}, {"zw-down", 0, -18}, {"zw-extreme", -65, 70}, {"zw-steep", 10, 40}};
    a.motorPercent = 60;
    for (auto l : LOOKS) { a.roll = l.roll; a.pitch = l.pitch; shot(l.name, DpvUi(), a, s); }
  }
  for (int bars = 0; bars < 4; bars++) {
    DpvModel weak = m;
    weak.signalBars = bars;
    if (!bars) {
      weak.dpvValid = weak.chargeValid = weak.motorValid = false;
      weak.signalLost = weak.dpvAlarm = true; weak.dpvMessage = "NO DPV SIGNAL";
    }
    shot(("zs-signal-" + std::to_string(bars)).c_str(), ui, weak, s);
  }
  {
    DpvUi u = ui;
    DpvModel r = m;
    r.radioTest = r.radioWorking = r.radioHeard = true;
    r.radioStrength = 100; r.radioRssi = -87; r.radioSnr = 9.5f; r.radioPercent = 95; r.radioSilentSeconds = 0;
    while (u.page() != DpvUi::PageRadio) u.handle(UiNext, s, r, 0);
    shot("zr-radio", u, r, s);
    DpvModel fair = r;
    fair.radioStrength = 57; fair.radioRssi = -99; fair.radioSnr = -0.5f;
    shot("zr-radio-amber", u, fair, s);
    fair.radioStrength = 19; fair.radioRssi = -110; fair.radioSnr = -8.5f; fair.radioPercent = 55; fair.radioSilentSeconds = 2;
    shot("zr-radio-red", u, fair, s);
    fair.radioStrength = -1; fair.radioPercent = 15; fair.radioSilentSeconds = 9;
    fair.signalLost = fair.dpvAlarm = true; fair.dpvMessage = "NO DPV SIGNAL"; fair.dpvValid = fair.chargeValid = false;
    shot("zr-radio-lost", u, fair, s);
    DpvSettings l = s;
    l.longRange = true;
    r.radioRefused = true;
    shot("zr-radio-refused", u, r, l);
    r.radioRefused = false; r.radioLong = true; r.radioWindowSeconds = 60;
    r.radioStrength = 28; r.radioRssi = -128; r.radioSnr = -11.5f; r.radioPercent = 40; r.radioSilentSeconds = 3; r.banner = "NO DEPTH SENSOR";
    shot("zr-radio-weak", u, r, l);
    r.radioWorking = false; r.radioHeard = false;
    shot("zr-radio-none", u, r, s);
  }
  ui.handle(UiNext, s, m, 0);
  shot("e-compass", ui, m, s);
  {
    DpvUi u = ui;
    DpvModel h = m;
    h.heading = 285; u.handle(UiSelect, s, h, 0);
    u.tick(0, m);
    shot("f-compass-turn-right", u, m, s);
    DpvUi dash = u;
    while (dash.page() != DpvUi::PageMain) dash.handle(UiNext, s, m, 0);
    dash.tick(0, m);
    shot("p-main-turn-right", dash, m, s);
    h.heading = 286;
    dash.tick(0, h);
    shot("q-main-on-course", dash, h, s);
    h.heading = 88; h.dpvMessage = "SIM: WAITING FOR SENDER";
    dash.tick(0, h);
    shot("r-main-turn-left", dash, h, s);
    while (dash.page() != DpvUi::PageAttitude) dash.handle(UiNext, s, m, 0);
    h.dpvMessage = nullptr;
    shot("zh-attitude-turn-left", dash, h, s);
    {
      DpvUi strip;  // N is red, and so is the centre line
      DpvModel n = m;
      const float HEADINGS[] = {0, 3, 356, 20, 315};
      for (int i = 0; i < 5; i++) {
        n.heading = HEADINGS[i];
        char name[] = "zn-north-0";
        name[9] += i;
        shot(name, strip, n, s);
      }
      n.heading = 0;
      while (strip.page() != DpvUi::PageCompass) strip.handle(UiNext, s, n, 0);
      strip.handle(UiSelect, s, n, 0);
      while (strip.page() != DpvUi::PageMain) strip.handle(UiNext, s, n, 0);
      n.heading = 2;
      strip.tick(0, n);
      shot("zn-north-locked", strip, n, s);
      while (strip.page() != DpvUi::PageAttitude) strip.handle(UiNext, s, n, 0);
      shot("zn-north-attitude", strip, n, s);
    }
    h.heading = 180; dash.tick(0, h);
    shot("zh-attitude-turn-right", dash, h, s);
    while (dash.page() != DpvUi::PageMain) dash.handle(UiNext, s, m, 0);
    shot("zh-main-turn-right", dash, h, s);
    h.headingValid = false;
    shot("s-main-lock-no-heading", dash, h, s);
    h = m; h.heading = 286;
    u.tick(0, h);
    shot("g-compass-on-course", u, h, s);
    h.heading = 88; h.depth = 123.4f; h.diveSeconds = 7384;
    h.banner = "NO DEPTH SENSOR"; h.chargePercent = 8;
    u.tick(0, h);
    shot("h-compass-alarm", u, h, s);
    h.heading = 330;
    u.tick(0, h);
    shot("i-compass-turn-left", u, h, s);
    h = m; h.headingValid = false; h.compass = CompassNotCalibrated;
    shot("j-compass-not-calibrated", ui, h, s);
  }
  ui.handle(UiNext, s, m, 0);
  shot("2-attitude", ui, m, s);
  DpvModel no = m; no.attitudeValid = no.headingValid = false;
  shot("3-attitude-no-sensor", ui, no, s);

  DpvModel wide = m;
  wide.depth = 123.4f; wide.diveSeconds = 7384; wide.chargePercent = 100; wide.wattHoursLeft = 3000;
  wide.rangeMetres = wide.maxRangeMetres = 60000; wide.volts = 50.4f; wide.amps = 105.6f; wide.roll = -48; wide.pitch = -22; wide.motorPercent = 112;
  shot("4-attitude-extreme", ui, wide, s);
  ui = DpvUi();
  shot("5-main-extreme", ui, wide, s);
  for (const char *message : {"SIM: WAITING FOR SENDER", "SIMULATED DPV DATA", "DPV SENDER HAS NO SENSOR", "NO VOLTAGE DETECTED"}) {
    CHECK(Canvas::textWidth(message, fontBody) <= Canvas::WIDTH - 20);
    DpvModel d = m;
    d.dpvMessage = message; d.dpvAlarm = message[0] != 'S';
    if (message[0] == 'N') { d.dpvValid = true; d.volts = d.amps = 0; d.chargeValid = d.leftValid = d.rangeValid = d.maxRangeValid = d.motorValid = false; }
    else if (message[5] != 'A') d.dpvValid = d.chargeValid = d.leftValid = d.rangeValid = d.maxRangeValid = d.motorValid = false;
    shot((std::string("zf-") + message[5]).c_str(), ui, d, s);
    if (message[0] == 'N') {
      DpvUi power;
      for (int i = 0; i < 3; i++) power.handle(UiNext, s, d, 0);
      shot("zf-power-no-voltage", power, d, s);
    }
    d.banner = "NO DEPTH SENSOR"; d.depthValid = false;
    shot((std::string("zf-both-") + message[5]).c_str(), ui, d, s);
  }
  DpvModel low = m; low.chargePercent = 8; low.wattHoursLeft = 80; low.rangeMetres = 400;
  low.depth = 102.8f; low.diveSeconds = 5999;
  shot("6-main-low-battery", ui, low, s);
  DpvModel lost = m; lost.dpvValid = lost.chargeValid = lost.leftValid = lost.rangeValid = lost.maxRangeValid = lost.motorValid = false; lost.handsetPercent = 15; lost.signalBars = 0;
  lost.signalLost = lost.dpvAlarm = true; lost.dpvMessage = "NO DPV SIGNAL";
  shot("b-main-no-signal", ui, lost, s);
  DpvUi second;
  second.handle(UiNext, s, m, 0);
  second.handle(UiNext, s, m, 0);
  shot("c-attitude-no-signal", second, lost, s);
  shot("c-attitude-low-battery", second, low, s);

  for (int i = 0; i < 3; i++) {
    DpvModel third = m;
    third.chargePercent = 90 - 30 * i; third.handsetPercent = 85 - 30 * i; third.motorPercent = 25 + 25 * i;
    shot(("z-thirds-" + std::to_string(i)).c_str(), ui, third, s);
  }

  {
    DpvModel unknown = m;
    unknown.chargeValid = unknown.leftValid = unknown.rangeValid = unknown.maxRangeValid = false;
    shot("z-charge-unknown", ui, unknown, s);
  }
  app.setSimulator(SimulatorHandset);
  in.linkFresh = in.attitudeValid = in.headingValid = true;
  in.heading = 48; in.roll = -8; in.pitch = 3;
  DpvBatterySim battery;
  battery.step(600000);
  battery.fill(in.telemetry);
  run(app, in, s, 130);
  shot("7-simulator", ui, app.model(), s);
  {
    DpvApp full;
    DpvInputs none;
    DpvSettings d;
    d.capacityWh = 950; d.maxWatts[0] = 1000; d.use[0] = 180;
    full.setSimulator(SimulatorFull);
    int at = 0;
    for (int seconds : {5, 50, 150, 280, 345, 580}) {
      run(full, none, d, seconds - at);
      at = seconds;
      shot(("zg-full-" + std::to_string(100 + seconds)).c_str(), DpvUi(), full.model(), d);
    }
    DpvUi u;
    select(u, DpvUi::ItemSimulator, (u.handle(UiSelect, d, full.model(), 0), d), full.model());
    shot("zg-full-setting", u, full.model(), d);
  }
  s.capacityWh = 950; s.use[0] = 180; s.pairedSender = 0xA41C;
  ui.handle(UiSelect, s, m, 0);
  shot("8-settings", ui, m, s);
  {
    DpvUi u = ui;
    DpvSettings d = s;
    d.cells = 13; d.maxWatts[0] = 1000;
    select(u, DpvUi::ItemMaxSingle, d, m, 0);
    shot("y-settings-dpv", u, m, d);
  }
  {
    DpvUi u = ui;
    DpvSettings d = s;
    {
      DpvSettings nimh = d;
      nimh.cells = 34; nimh.battery = BatteryNimh; nimh.maxWatts[0] = 900;
      DpvUi menu = u;
      select(menu, DpvUi::ItemCells, nimh, m); shot("zs-nimh", menu, m, nimh);
    }
    {
      DpvSettings chosen = d;
      DpvUi menu = u;
      auto next = [&](int times) { while (times--) menu.handle(UiNext, chosen, m, 0); };
      select(menu, DpvUi::ItemDefault, chosen, m); shot("zt-default-0", menu, m, chosen);
      menu.handle(UiSelect, chosen, m, 0); next(8); shot("zt-default-1", menu, m, chosen);
      menu.handle(UiSelect, chosen, m, 0); next(5); shot("zt-default-2", menu, m, chosen);
      menu.handle(UiSelect, chosen, m, 0); shot("zt-default-3", menu, m, chosen);
      select(menu, DpvUi::ItemCruiseSingle, chosen, m); shot("zt-default-4", menu, m, chosen);
      select(menu, DpvUi::ItemSingle, chosen, m); menu.handle(UiSelect, chosen, m, 0);
      menu.handle(UiSelect, chosen, m, 0); menu.handle(UiSelect, chosen, m, 0); shot("zt-default-5", menu, m, chosen);
      dpvDefaultApply(chosen, dpvDefault(dpvDefaultFind(31)));  // The longest name
      menu = u; select(menu, DpvUi::ItemDefault, chosen, m); shot("zt-default-6", menu, m, chosen);
      dpvDefaultApply(chosen, dpvDefault(dpvDefaultFind(19)));
      menu = u; select(menu, DpvUi::ItemCells, chosen, m); shot("zt-default-7", menu, m, chosen);
    }
    {
      DpvUi z = u;
      DpvSettings named = d;
      DpvModel h = m;
      h.compass = CompassReady; h.simulatorAllowed = true;
      snprintf(named.name, sizeof(named.name), "Cuda-DS"); named.pairedSender = 0x9054;
      select(z, DpvUi::ItemPair, named, m); shot("zv-name", z, m, named);
      select(z, DpvUi::ItemZero, named, m); shot("zv-zero", z, h, named);
      z.handle(UiSelect, named, h, 0); shot("zv-zero-choose", z, h, named);
      z.handle(UiSelect, named, h, 0); h.zeroing = h.bannerGuides = true; h.banner = "HOLD DPV LEVEL"; shot("zv-zero-hold", z, h, named);
      h.zeroLift = true; h.banner = "LIFT NOSE AND HOLD"; shot("zv-zero-lift", z, h, named);
      { DpvUi page; shot("zv-zero-lift-main", page, h, named); h.banner = "ZERO: NOSE NOT LIFTED"; shot("zv-zero-no-lift", page, h, named); }
      h.banner = nullptr; h.bannerGuides = false;
      h.zeroing = h.zeroLift = false; h.attitudeZeroed = h.attitudeForward = true; shot("zv-zero-done", z, h, named);
      h.attitudeForward = false;
      h.zeroing = false; h.zeroFailed = true; shot("zv-zero-failed", z, h, named);
    }
    select(u, DpvUi::ItemPair, d, m); shot("ze-dpv-menu", u, m, d);
    select(u, DpvUi::ItemSingle, d, m); shot("ze-dpv-menu-end", u, m, d);
    select(u, DpvUi::ItemResetCharge, d, m);
    u.handle(UiSelect, d, m, 0); shot("ze-reset-0", u, m, d);
    CHECK(u.handle(UiSelect, d, m, 0).resetCharge);
    DpvModel reset = m;
    reset.resettingCharge = true; shot("ze-reset-1", u, reset, d);
    reset.resettingCharge = false; shot("ze-reset-2", u, reset, d);
    reset.chargeResetFailed = true; shot("ze-reset-3", u, reset, d);
    select(u, DpvUi::ItemWater, d, m); shot("ze-handset-menu", u, m, d);
    for (int percent : {33, 11, 10, 5}) {
      DpvModel low = m;
      low.handsetPercent = percent;
      shot(("ze-low-main-" + std::to_string(percent)).c_str(), DpvUi(), low, s);
      u = DpvUi(); u.handle(UiNext, d, m, 0);
      shot(("ze-low-compass-" + std::to_string(percent)).c_str(), u, low, s);
    }
  }
  select(ui, DpvUi::ItemSimulator, s, m); ui.handle(UiSelect, s, m, 0); ui.handle(UiNext, s, m, 0);
  shot("9-settings-editing", ui, m, s);
  ui.handle(UiSelect, s, m, 0);
  m.compass = CompassCalibrating; m.calibrationSeconds = 24;
  select(ui, DpvUi::ItemCompass, s, m, 0);
  shot("a-settings-calibrating", ui, m, s);
  for (bool imperial : {false, true}) {
    DpvUi u;
    DpvSettings d;
    d.imperial = imperial;
    d.capacityWh = 950; d.use[1] = 250; d.maxWatts[0] = 1250;
    u.handle(UiSelect, d, m, 0);
    for (auto item : {DpvUi::ItemCapacity, DpvUi::ItemDoubles}) {
      select(u, item, d, m, 0);
      u.handle(UiSelect, d, m, 0);
      for (int digit = 0; u.editing(); digit++) {
        shot(("zd-" + std::to_string(imperial) + "-" + std::to_string(item) + "-" + std::to_string(digit)).c_str(), u, m, d);
        u.handle(UiSelect, d, m, 0);
      }
    }
  }
  {
    DpvModel l = m;
    l.depthValid = false; l.banner = "NO DEPTH SENSOR"; l.signalLost = l.dpvAlarm = true; l.dpvMessage = "NO DPV SIGNAL";
    l.dpvValid = l.chargeValid = l.leftValid = l.motorValid = l.rangeValid = l.maxRangeValid = false;
    shot("zd-lost-in-dive", DpvUi(), l, s);
  }
  m.banner = "NO DEPTH SENSOR"; m.handsetPercent = 100;
  shot("d-settings-banner", ui, m, s);
  select(ui, DpvUi::ItemUnits, s, m, 0);
  ui.handle(UiSelect, s, m, 0); ui.handle(UiNext, s, m, 0);
  CHECK(!s.imperial);
  UiActions a = ui.handle(UiSelect, s, m, 0);
  CHECK(s.imperial && a.saveSettings);
  m.banner = nullptr;
  while (ui.item() != DpvUi::ItemSleep) ui.handle(UiNext, s, m, 0);
  shot("x-settings-sleep", ui, m, s);
  while (ui.item() != DpvUi::ItemUnits) ui.handle(UiNext, s, m, 0);
  shot("k-settings-imperial", ui, m, s);
  ui = DpvUi();
  shot("l-main-imperial", ui, m, s);
  shot("m-main-imperial-extreme", ui, wide, s);
  ui.handle(UiNext, s, m, 0);
  shot("n-compass-imperial", ui, wide, s);
  ui.handle(UiNext, s, m, 0);
  shot("o-attitude-imperial", ui, m, s);
  ui.handle(UiNext, s, m, 0);
  shot("t-power-imperial", ui, m, s);
  s.imperial = false;
  shot("u-power", ui, m, s);
  s.diveMode = DiveDoubles; wide.wattHoursUsed = 2999;
  shot("v-power-extreme", ui, wide, s);
  {
    DpvModel most = wide;  // 14 cells full, and every figure at its widest
    most.volts = 58.8f; most.amps = 50; most.wattHoursLeft = 3999; most.wattHoursUsed = 6553;
    shot("v-power-most", ui, most, s);
    most.banner = "NO DEPTH SENSOR"; most.depthValid = false; most.amps = -50.5f;
    shot("v-power-most-alarm", ui, most, s);
  }
  shot("w-power-no-signal", ui, lost, s);

  {
    DpvSettings p;
    DpvModel top = m;
    top.diving = false; top.pressure = 1012.6f; top.depth = 0; top.diveSeconds = 0;
    DpvModel after = top;
    after.diveSeconds = 2537; after.surfaced = true; after.surfaceSeconds = 134; after.chargePercent = 8;
    DpvUi u;
    shot("zs-main", u, top, p);
    shot("zs-main-after", u, after, p);
    p.diveMode = DiveCompass;
    int bars = top.signalBars;
    top.signalBars = -1;
    shot("zs-main-compass-mode", u, top, p);
    p.diveMode = DiveSingle; top.signalBars = bars;
    u.handle(UiNext, p, top, 0);
    shot("zs-compass", u, top, p);
    shot("zs-compass-after", u, after, p);
    u.handle(UiNext, p, top, 0);
    shot("zs-attitude", u, top, p);
    shot("zs-attitude-after", u, after, p);
    // The compass page shows the DPV only for a fault or a low charge
    after.diving = true; after.surfaced = false; after.depth = 18.4f; after.chargePercent = 68;
    u = DpvUi();
    u.handle(UiNext, p, after, 0);
    shot("zu-compass-fine", u, after, p);
    after.dpvMessage = "NO DPV SIGNAL"; after.dpvAlarm = true; after.chargeValid = after.motorValid = false;
    shot("zu-compass-no-signal", u, after, p);
    {
      DpvModel hot = after;
      DpvSettings f = p;
      f.imperial = true;
      hot.waterTemperature = 40;  // 104.0
      shot("zx-hot-alarm", u, hot, f);
      hot.dpvMessage = nullptr;
      shot("zx-hot", u, hot, f);
      hot.waterTemperature = -2.5f;
      shot("zx-cold", u, hot, p);
      f.diveMode = DiveCompass; hot.waterTemperature = 40; hot.signalBars = -1;
      shot("zx-hot-main", DpvUi(), hot, f);
      hot.waterTemperature = -0.04f; f.imperial = false;
      shot("zx-zero-main", DpvUi(), hot, f);
    }
    after.dpvMessage = "DPV SENDER HAS NO SENSOR"; after.dpvAlarm = false;
    shot("zu-compass-no-sensor", u, after, p);
  }

  s.diveMode = DiveCompass;
  m.compass = CompassReady;
  m.signalBars = wide.signalBars = -1;
  DpvModel alarm = wide;
  alarm.banner = "NO DEPTH SENSOR";
  ui = DpvUi();
  shot("zc-main", ui, m, s);
  shot("zc-main-extreme", ui, wide, s);
  shot("zc-main-alarm", ui, alarm, s);
  ui.handle(UiNext, s, m, 0);
  ui.handle(UiSelect, s, wide, 0);
  shot("zc-compass", ui, m, s);
  shot("zc-compass-alarm", ui, alarm, s);
  ui.handle(UiNext, s, m, 0);
  shot("zc-attitude", ui, m, s);
  shot("zc-attitude-alarm", ui, alarm, s);
  ui.handle(UiSelect, s, m, 0);
  shot("zc-settings", ui, m, s);
  shot("zc-settings-alarm", ui, alarm, s);
}

int main(int argc, char **argv) {
  folder = argc > 1 ? argv[1] : ".";
  testAttitudeZero();
  testDiveTimer();
  testSurfacePressure();
  testAttitude();
  testSensorDirection();
  testCalibration();
  testSignalBars();
  testFullSimulator();
  testExpectedDepthSensor();
  testApp();
  testDefaults();
  testRestingCharge();
  testMovement();
  testAutoSleep();
  testSleepAfterFullSimulator();
  testTwoSenders(DPV_RANGE_NORMAL);
  testTwoSenders(DPV_RANGE_LONG);
  testLongRange();
  testSenderWifi();
  testFirmwareMark();
  testSettingsForm();
  testWifiUi();
  testLora();
  {
    DpvApp app; DpvSettings s; DpvInputs in;
    in.linkFresh = in.severalDpvs = true;
    in.telemetry.centivolts = 5000;
    s.capacityWh = 900;
    run(app, in, s, 6);
    CHECK(!app.model().dpvValid && !app.model().chargeValid && app.model().dpvMessage && !app.model().dpvAlarm);
    shot("zr-two-dpvs", DpvUi(), app.model(), s);
    in.severalDpvs = false;
    run(app, in, s, 1);
    CHECK(app.model().dpvValid && app.model().chargeValid);
  }
  testUi();
  screenshots();
  printf(failures ? "%d FAILED\n" : "All checks passed\n", failures);
  return failures ? 1 : 0;
}
