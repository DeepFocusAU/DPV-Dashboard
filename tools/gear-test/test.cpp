// See run.sh
#include <GearDecoder.h>
#include <cstdio>
#include <initializer_list>

static int failures = 0;
#define CHECK(what) \
  do { if (!(what)) { printf("FAILED line %d: %s\n", __LINE__, #what); failures++; } } while (0)

static const uint32_t PULSES[] = {1500, 1650, 1750, 1825, 1885, 2000};  // From DPV.trigger
static uint32_t now = 0xFFFFF000;  // The clock wraps during the test

static int send(GearDecoder &d, uint32_t us, int count = 5) {
  while (count--) d.pulse(us, now += 20);
  return d.gear(now);
}

int main() {
  GearDecoder d;
  CHECK(d.gear(0) == GearDecoder::UNKNOWN && d.gear(now) == GearDecoder::UNKNOWN);
  for (int from = 0; from <= 5; from++) {
    for (int to = 0; to <= 5; to++) {
      for (float clock : {0.99f, 1.0f, 1.01f}) {
        CHECK(send(d, PULSES[from] * clock) == from);
        CHECK(send(d, PULSES[to] * clock) == to);
      }
    }
  }

  CHECK(send(d, 1885) == 4);
  CHECK(send(d, 1750, 2) == 4);  // Too short to be a change of gear
  CHECK(send(d, 1500) == 0);
  for (int i = 0; i < 100; i++) {  // Noise among good pulses
    CHECK(send(d, 1885, 3) == 4);
    CHECK(send(d, 0, 1) == 4);
    CHECK(send(d, 700, 1) == 4);
  }

  CHECK(send(d, 1700, 50) == GearDecoder::UNKNOWN);  // Not a gear
  CHECK(send(d, 1000, 50) == GearDecoder::UNKNOWN);
  CHECK(send(d, 1650) == 1);
  CHECK(d.gear(now + 250) == 1 && d.gear(now + 350) == GearDecoder::UNKNOWN);  // Wire off
  now += 1000;
  CHECK(send(d, 1650) == 1);

  if (!failures) puts("All gear tests passed");
  return failures != 0;
}
