// Runs the sender's battery code against a pretend ACS758 and divider. Build and run with run.sh
#include "../../sender/src/BatterySource.h"
#include <Preferences.h>

FakeSerial Serial;
std::map<std::string, float> savedValues;
int saves = 0;
static int failures = 0;

// The pretend hardware
static double packVolts = 0, packAmps = 0, supply = 3300, adcError = 1, offsetMv = 0, noise = 0, ripple = 0;
static bool batteryOnMinus = true;
static double bottomOhms = 3900;

uint32_t analogReadMilliVolts(uint8_t pin) {
  static uint32_t n = 0;
  n = n * 1664525 + 1013904223;
  double wobble = ((n >> 8) % 2001 / 1000.0 - 1) * noise, mv;
  if (pin == 36) {
    double amps = packAmps + ((n >> 20) & 1 ? ripple : -ripple);  // Motor controller pulses
    mv = supply / 2 + (batteryOnMinus ? -1 : 1) * amps * 0.04 * supply / 5 + offsetMv;
    mv = fmin(fmax(mv, 100), supply - 100);  // The sensor can't reach its supply or ground
  } else {
    mv = packVolts * 1000 * bottomOhms / (100000 + bottomOhms);
  }
  mv = mv * adcError + wobble;
  return (uint32_t)lround(fmin(fmax(mv, 142), 3150));  // The ESP32 reads 142 at the bottom
}

static void check(bool ok, const char *what) {
  if (!ok) failures++;
  printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}
static bool near(double a, double b, double within) { return fabs(a - b) <= within; }

static DpvTelemetry t;
static void second(BatterySource &s, uint32_t ms = 1000) {
  for (int i = 0; i < 25; i++) s.sample();
  s.read(t, ms);
}
static void pack(double volts, double amps) { packVolts = volts; packAmps = amps; }
static void zero(BatterySource &s) {
  s.startZeroCalibration();
  for (int i = 0; i < 10; i++) second(s);
}

int main() {
  noise = 15;
  {
    BatterySource s;
    s.start();
    bool good = true;
    for (double v : {18.0, 21.0, 29.4, 42.0, 58.8})
      for (double a : {-20.0, 0.0, 1.5, 10.0, 30.0, 50.0}) {
        pack(v, a);
        second(s, 0);
        if (!near(t.centivolts, v * 100, 20) || !near(t.deciamps, a * 10, 2) || (t.flags & (DPV_FLAG_FAULT | DPV_FLAG_NO_SENSOR))) {
          printf("at %.1f V %.1f A got %u %d flags %u\n", v, a, t.centivolts, t.deciamps, t.flags);
          good = false;
        }
      }
    check(good, "volts and amps from 24 V lead acid to 14S, and 7S");
    pack(25, 45); ripple = 5; for (int i = 0; i < 175; i++) s.sample();  // As many as in a real second
    second(s, 0); check(near(t.deciamps, 450, 8), "controller pulses are averaged"); ripple = 0;
    pack(25, 75); second(s, 0);
    check((t.flags & DPV_FLAG_FAULT) && t.deciamps > 550, "fault when current is past what can be read");
    pack(62, 0); second(s, 0); check(t.flags & DPV_FLAG_FAULT, "fault above 60 V");
    pack(0, 0); second(s, 0); check(t.flags & DPV_FLAG_NO_SENSOR, "no pack is reported as no sensor");
    pack(25, 0.8); second(s, 0); check(t.deciamps == 0 && !(t.flags & DPV_FLAG_MOTOR_ON), "under 1 A counts as none");
    pack(25, 5); second(s, 0); check(t.flags == DPV_FLAG_MOTOR_ON, "motor on, no fault");
    // Different supply without calibrating again: zero and scale move, so calibrate then compare
    for (double mv : {3200.0, 3400.0}) {
      supply = mv; adcError = mv > 3300 ? 1.06 : 0.94;
      pack(25, 0); zero(s);
      pack(25, 30); second(s, 0);
      check(near(t.deciamps, 300, 4), "amps right after zeroing, whatever the supply and ESP32 error");
    }
    s.calibrateVolts(25); second(s, 0);
    check(near(t.centivolts, 2500, 10), "volts right after calibrating");
    pack(58.8, 0); second(s, 0); check(near(t.centivolts, 5880, 20), "and at another voltage");
    float good2 = savedValues["volts"];
    s.calibrateVolts(12); check(savedValues["volts"] == good2, "a mistyped voltage is refused");
    supply = 3300; adcError = 1; s.clearCalibration(); 
  }
  {
    BatterySource s;
    s.start();
    s.resetEnergy(); saves = 0;
    pack(25, 20);
    for (int i = 0; i < 3600; i++) second(s);
    check(near(t.deciWattHours, 5000, 50), "25 V at 20 A for an hour is 500 Wh");
    check(saves >= 450 && saves <= 520, "saved about once per Wh");
    pack(25, -10);
    for (int i = 0; i < 1800; i++) second(s);
    check(near(t.deciWattHours, 3750, 50), "charging gives energy back");
    double before = t.deciWattHours;
    pack(25, 0);
    for (int i = 0; i <= 7200; i++) { offsetMv = 40.0 * i / 7200; second(s); }  // 1.5 A of slow drift
    check(t.deciWattHours == before && t.deciamps == 0, "slow drift is not counted while the motor is off");
    pack(25, 20); second(s, 0); check(near(t.deciamps, 200, 6), "and is taken off when it runs");
    pack(25, 0);
    for (int i = 0; i <= 7200; i++) { offsetMv = 40 + 200.0 * i / 7200; second(s); }
    check(t.deciamps != 0, "but it doesn't follow a large change");
    offsetMv = 0;
  }
  {
    BatterySource s;
    float before = savedValues["wh"];
    s.start();
    pack(25, 0); second(s, 0);
    check(before > 100 && near(t.deciWattHours, before * 10, 1), "energy count survives a restart");
    s.resetEnergy(); second(s, 0);
    check(t.deciWattHours == 0 && savedValues["wh"] == 0, "reset clears the saved count");
    batteryOnMinus = false; pack(25, 10); second(s, 0);
    check(t.deciamps < -95, "cable the other way round shows negative");
    s.flipDirection(); second(s, 0);
    check(near(t.deciamps, 100, 3), "and flip puts it right");
  }
  {
    BatterySource s;
    s.start();
    second(s, 0); check(near(t.deciamps, 100, 3), "flip survives a restart");
    offsetMv = 850; pack(25, 0);  // Sensor on 5 V
    zero(s);
    check(savedValues["zero"] == BatteryMeter::DEFAULT_ZERO_MV && Serial.log.find("Zero NOT saved") != std::string::npos,
          "zero refused when the sensor is on 5 V");
  }
  printf(failures ? "%d FAILED\n" : "All passed\n", failures);
  return failures != 0;
}
