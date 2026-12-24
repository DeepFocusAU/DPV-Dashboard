// Runs the sender's INA228 code against a pretend sensor. Build and run with run.sh
#include "../../sender/src/Ina228Source.h"
#include <Preferences.h>

FakeSerial Serial;
uint32_t fakeMillis = 0;
TwoWire Wire1;
std::map<std::string, float> savedValues;
int saves = 0;
static int failures = 0;

static void check(bool ok, const char *what) {
  if (!ok) failures++;
  printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}
static bool near(double a, double b, double within) { return fabs(a - b) <= within; }

// What the chip would measure, including the loss in R1 and F1
static void setPack(double volts, double amps, double busOhms = 1e6, double celsius = 25) {
  double shuntVolts = amps * 0.00075 - volts / busOhms * 10.5;
  int32_t s = (int32_t)lround(shuntVolts / 312.5e-9);
  if (s > 524287) s = 524287;
  if (s < -524288) s = -524288;
  Wire1.regs[0x04] = ((uint32_t)s & 0xFFFFF) << 4;
  Wire1.regs[0x05] = (uint32_t)lround(volts / 195.3125e-6) << 4;
  Wire1.regs[0x06] = (uint16_t)(int16_t)lround(celsius / 0.0078125);
}

int main() {
  DpvTelemetry t = {};
  {
    Ina228Source s;
    s.start();
    check(s.connected(), "sensor found");
    s.read(t, 1000);
    check((t.flags & DPV_FLAG_NO_SENSOR) && s.connected(), "nothing is reported before the first result");
    fakeMillis += 1000;
    check(Wire1.regs[0x01] == 0xFBE4, "ADC settings: continuous, 1052/4120/540 us, 128 averages");
    for (double v : {18.0, 24.0, 50.4, 58.8})
      for (double a : {-20.0, 0.0, 0.5, 15.0, 50.0, 79.0}) {
        setPack(v, a, 1e6, -3);
        s.read(t, 0);
        if (!near(t.centivolts, v * 100, 1) || !near(t.deciamps, a * 10, 1) || t.temperatureC != -3 ||
            (t.flags & DPV_FLAG_FAULT)) {
          printf("at %.1f V %.1f A got %u %d\n", v, a, t.centivolts, t.deciamps);
          failures++;
        }
      }
    check(!failures, "volts, amps and temperature across the whole range");
    setPack(58.8, 90); s.read(t, 0);
    check(t.flags & DPV_FLAG_FAULT, "fault above the current limit");
    setPack(58.8, 300); s.read(t, 0);
    check((t.flags & DPV_FLAG_FAULT) && t.deciamps > 2100, "fault when the shunt reading clips");
    setPack(61, 0); s.read(t, 0);
    check(t.flags & DPV_FLAG_FAULT, "fault above the voltage limit");
    setPack(50, 5); s.read(t, 0);
    check(t.flags == DPV_FLAG_MOTOR_ON, "motor on, no fault");
    setPack(50, 0.7); s.read(t, 0);
    check(t.flags & DPV_FLAG_MOTOR_ON, "motor flag doesn't flicker near its limit");
    setPack(50, 0.1); s.read(t, 0);
    check(t.flags == 0, "motor off");

    s.resetEnergy();
    saves = 0;
    setPack(50, 20);
    for (int i = 0; i < 3600; i++) s.read(t, 1000);
    check(near(t.deciWattHours, 10000, 10), "50 V at 20 A for an hour is 1000 Wh");
    check(saves >= 900 && saves <= 1000, "saved about once per Wh");
    setPack(50, -10);
    for (int i = 0; i < 3600; i++) s.read(t, 1000);
    check(near(t.deciWattHours, 5000, 10), "charging gives energy back");
  }
  {
    Ina228Source s;
    s.start();
    fakeMillis += 1000;
    setPack(50, 0); s.read(t, 0);
    check(near(t.deciWattHours, 5000, 12), "energy count survives a restart");

    Wire1.present = false; s.read(t, 1000);
    check((t.flags & DPV_FLAG_NO_SENSOR) && !s.connected(), "unplugged sensor is reported");
    check(near(t.deciWattHours, 5000, 12), "energy count is kept while unplugged");
    Wire1.present = true; s.read(t, 1000); fakeMillis += 1000; s.read(t, 1000);
    check(!(t.flags & DPV_FLAG_NO_SENSOR) && t.centivolts == 5000, "recovers when plugged back in");
    Wire1.powerCycle(); s.read(t, 1000);
    check(t.flags & DPV_FLAG_NO_SENSOR, "a sensor that restarted is not trusted");
    fakeMillis += 1000;
    s.read(t, 1000);
    check(Wire1.regs[0x01] == 0xFBE4 && t.centivolts == 5000, "and is set up again");

    // A chip at the edge of its range, so the built in correction is out
    setPack(58.8, 0, 0.8e6); s.read(t, 0);
    check(near(t.deciamps, -2, 1), "about 0.2 A off before calibration");
    s.startZeroCalibration();
    for (int i = 0; i < 10; i++) s.read(t, 0);
    s.read(t, 0);
    check(t.deciamps == 0, "zero after calibration");
    setPack(24, 0, 0.8e6); s.read(t, 0);
    check(t.deciamps == 0, "and still zero at another voltage");
    float good = savedValues["zero"];
    setPack(50, 3, 0.8e6);
    s.startZeroCalibration();
    for (int i = 0; i < 10; i++) s.read(t, 0);
    check(savedValues["zero"] == good, "calibration refused with the motor running");
  }
  {
    Ina228Source s;
    s.start();
    fakeMillis += 1000;
    setPack(58.8, 0, 0.8e6); s.read(t, 0);
    check(t.deciamps == 0, "calibration survives a restart");
    s.resetEnergy(); s.read(t, 0);
    check(t.deciWattHours == 0 && savedValues["wh"] == 0, "reset clears the saved count");
    Wire1.regs[0x3F] = 0x2381;
    s.start();
    check(!s.connected(), "a different chip is rejected");
  }
  printf(failures ? "%d FAILED\n" : "All passed\n", failures);
  return failures != 0;
}
