// Runs the sender's battery code against a pretend ACS758 and divider. Build and run with run.sh
#include "../../sender/src/BatterySource.h"
#include "../../sender/src/Console.h"
#include <Preferences.h>

FakeSerial Serial;
Console console;
std::map<std::string, float> savedValues;
int saves = 0;
static int failures = 0;

// The pretend hardware
static const double SUPPLY = DPV_ZERO_MV * 2 / DPV_AMPS_SHARE;  // Of the sensor
static double packVolts = 0, packAmps = 0, sensorGain = 1, supply = SUPPLY, adcError = 1, offsetMv = 0, noise = 0, ripple = 0;
static bool batteryOnMinus = true;
static double bottomOhms = DPV_DIVIDER_BOTTOM;

static double pinMillivolts(bool ampsPin) {
  static uint32_t n = 0;
  n = n * 1664525 + 1013904223;
  double wobble = ((n >> 8) % 2001 / 1000.0 - 1) * noise, mv;
  if (ampsPin) {
    double amps = packAmps + ((n >> 20) & 1 ? ripple : -ripple);  // Motor controller pulses
    mv = supply / 2 + (batteryOnMinus ? -1 : 1) * amps * sensorGain * supply / 2 / DPV_AMPS_PER_ZERO + offsetMv * SUPPLY / 3300 * 62.5 / DPV_AMPS_PER_ZERO;
    mv = fmin(fmax(mv, 100), supply - 100);  // The sensor can't reach its supply or ground
    mv *= DPV_AMPS_SHARE;
  } else {
    mv = packVolts * 1000 * bottomOhms / (100000 + bottomOhms);
  }
  return mv * adcError + wobble;
}
uint32_t analogReadMilliVolts(uint8_t pin) {
  return (uint32_t)lround(fmin(fmax(pinMillivolts(pin == 36), 142), 3150));  // The ESP32 reads 142 at the bottom
}

#ifdef DPV_ADS1115
#include <Wire.h>
FakeWire Wire;
static int ampsInput = 0;
double inputMillivolts(int input) {
  if (input > 1) return 570;  // Nothing connected
  return pinMillivolts(input == ampsInput);
}
uint8_t FakeWire::endTransmission() {
  if (!connected || address != 0x48) return 2;
  if (count) pointer = bytes[0];
  if (count == 3 && pointer == 1) {
    config = bytes[1] << 8 | bytes[2];
  } else if (pointer == 0) {
    // Only with the right settings: one conversion, against ground, 4.096 V range
    bool right = (config & 0xCFFF) == 0xC3E3;
    result = right ? (int16_t)lround(inputMillivolts(config >> 12 & 3) / 0.125) : 0;
  }
  return 0;
}
#endif

static void check(bool ok, const char *what) {
  if (!ok) failures++;
  printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}
static bool near(double a, double b, double within) { return fabs(a - b) <= within; }

static DpvTelemetry t;
static void second(BatterySource &s, uint32_t ms = 1000) {
#ifdef DPV_ADS1115
  const int samples = 150;  // One input at a time, as many as in a real second
#else
  const int samples = 25;
#endif
  for (int i = 0; i < samples; i++) s.sample();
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
    pack(25, 1.2 * DPV_AMPS_PER_ZERO); second(s, 0);
    check((t.flags & DPV_FLAG_FAULT) && t.deciamps > 550, "fault when current is past what can be read");
    pack(DPV_MAX_VOLTS + 2, 0); second(s, 0); check(t.flags & DPV_FLAG_FAULT, "fault above the highest pack");
#ifdef DPV_RING_SENSOR
    pack(67.2, 50); second(s, 0);
    check(near(t.centivolts, 6720, 20) && near(t.deciamps, 500, 5) && !(t.flags & DPV_FLAG_FAULT), "16S full at 50 A");
    good = true;
    for (double v : {10.5, 18.0, 90.0}) {
      pack(v, 20); second(s, 0); second(s, 0);  // An ADS1115 finishes a conversion from before
      good = good && near(t.centivolts, v * 100, 30) && near(t.deciamps, 200, 4) && t.flags == DPV_FLAG_MOTOR_ON;
    }
    check(good, "10.5 to 90 V");
#endif
    pack(0, 0); second(s, 0); check(t.flags == 0 && t.centivolts == 0 && dpvNoVoltage(t), "no pack is 0 V from a working sensor");
    {
      BatteryMeter meter{BatteryMeterConfig()};
      DpvTelemetry low;
      meter.update(1650, -0.2f, false, 1000); meter.fill(low);
      check(low.centivolts == 0 && low.flags == 0, "slightly below ground reads as 0 V");
    }
    pack(25, 0.8); second(s, 0); check(t.deciamps == 0 && !(t.flags & DPV_FLAG_MOTOR_ON), "under 1 A counts as none");
    pack(25, 5); second(s, 0); check(t.flags == DPV_FLAG_MOTOR_ON, "motor on, no fault");
    // Different supply without calibrating again: zero and scale move, so calibrate then compare
    for (double mv : {SUPPLY * 0.97, SUPPLY * 1.03}) {
      supply = mv; adcError = mv > SUPPLY ? 1.06 : 0.94;
      pack(25, 0); zero(s);
      pack(25, 30); second(s, 0);
      check(near(t.deciamps, 300, 4), "amps right after zeroing, whatever the supply and ESP32 error");
    }
    s.calibrateVolts(25); second(s, 0);
    check(near(t.centivolts, 2500, 270000 / bottomOhms / 5), "volts right after calibrating");  // Noise grows with the divider
    pack(58.8, 0); second(s, 0); check(near(t.centivolts, 5880, 20), "and at another voltage");
    float good2 = savedValues["volts"];
    s.calibrateVolts(12); check(savedValues["volts"] == good2, "a mistyped voltage is refused");
    supply = SUPPLY; adcError = 1; s.clearCalibration();
    sensorGain = 0.9;
    pack(40, 2); second(s, 0); s.calibrateAmps(2); check(!savedValues.count("amps") || savedValues["amps"] == 1, "amps not calibrated on a small current");
    pack(40, 10); second(s, 0); check(near(t.deciamps, 90, 2), "a sensor 10% low");
    s.calibrateAmps(-10); check(savedValues["amps"] == 1, "wrong direction is refused");
    s.calibrateAmps(20); check(savedValues["amps"] == 1, "a mistyped current is refused");
    s.calibrateAmps(10); second(s, 0); check(near(t.deciamps, 100, 2), "amps right after calibrating");
    pack(40, 40); second(s, 0); check(near(t.deciamps, 400, 6), "and at another current");
    BatterySource again;
    again.start(); second(again, 0); check(near(t.deciamps, 400, 6), "and after a restart");
    pack(40, 0); second(s, 0); check(t.deciamps == 0, "and zero stays zero");
    sensorGain = 1; s.clearCalibration();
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
    supply = SUPPLY > 4000 ? 3300 : 5000; pack(25, 0);
    zero(s);
    check(savedValues["zero"] == DPV_ZERO_MV && Serial.log.find("Zero NOT saved") != std::string::npos,
          "zero refused when the sensor is on the wrong supply");
  }
#ifdef DPV_ADS1115
  {
    batteryOnMinus = true; offsetMv = 0; supply = SUPPLY;
    BatterySource s;
    s.start();
    s.clearCalibration();
    pack(50.4, 20); second(s, 0);
    check(near(t.centivolts, 5040, 20) && near(t.deciamps, 200, 3), "12S full through the ADS1115");
    Wire.connected = false; second(s);
    check(t.flags == DPV_FLAG_NO_SENSOR && t.deciamps == 0 && !dpvNoVoltage(t), "a loose wire shows as no sensor, not old readings");
    Wire.connected = true; second(s); second(s, 0);
    check(near(t.centivolts, 5040, 20) && !(t.flags & DPV_FLAG_NO_SENSOR), "and it comes back by itself");
    ampsInput = 1; s.setInputs(1, 0); second(s, 0);
    check(near(t.centivolts, 5040, 20) && near(t.deciamps, 200, 3), "inputs can be swapped");
    BatterySource again;
    again.start(); second(again, 0);
    check(near(t.centivolts, 5040, 20), "and stay swapped after a restart");
    Serial.log.clear(); again.setInputs(2, 2);
    check(Serial.log.find("two different") != std::string::npos, "the same input twice is refused");
    Serial.log.clear(); again.printInputs();
    printf("%s", Serial.log.c_str());
  }
#endif
  printf(failures ? "%d FAILED\n" : "All passed\n", failures);
  return failures != 0;
}
