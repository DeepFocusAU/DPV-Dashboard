// Compile time checks of the data format and simulators. The build fails if any are wrong.
#include <DpvSim.h>

constexpr uint8_t CRC_INPUT[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
static_assert(dpvCrc16(CRC_INPUT, 9) == 0x29B1, "CRC-16/CCITT-FALSE check value");

constexpr DpvTelemetry SAMPLE = {0xBEEF, 0xFFFE, 5040, -123, 6543, -2, 0x05};

constexpr bool roundTrips() {
  DpvFrame f = dpvEncode(SAMPLE);
  DpvTelemetry t = {};
  return dpvDecode(f.bytes, DPV_FRAME_SIZE, t) && t.senderId == SAMPLE.senderId &&
         t.sequence == SAMPLE.sequence && t.centivolts == SAMPLE.centivolts &&
         t.deciamps == SAMPLE.deciamps && t.deciWattHours == SAMPLE.deciWattHours &&
         t.temperatureC == SAMPLE.temperatureC && t.flags == SAMPLE.flags;
}
static_assert(roundTrips(), "encode then decode returns the same reading");

constexpr bool gearRoundTrips() {
  for (int gear = -1; gear <= 5; gear++) {
    uint8_t flags = dpvWithGear(0xFF, gear);
    if (dpvGear(flags) != gear || (flags | DPV_FLAG_GEAR) != 0xFF) return false;
  }
  return dpvGear(0x0F) == -1 && dpvGear(dpvWithGear(0, 6)) == -1;
}
static_assert(gearRoundTrips(), "gear is kept, without changing the other flags");

constexpr bool rejectsEveryBitFlip() {
  for (size_t bit = 0; bit < DPV_FRAME_SIZE * 8; bit++) {
    DpvFrame f = dpvEncode(SAMPLE);
    f.bytes[bit / 8] = (uint8_t)(f.bytes[bit / 8] ^ (1 << (bit % 8)));
    DpvTelemetry t = {};
    if (dpvDecode(f.bytes, DPV_FRAME_SIZE, t)) return false;
  }
  return true;
}
static_assert(rejectsEveryBitFlip(), "any single corrupted bit is rejected");

constexpr bool rejectsWrongLength() {
  DpvFrame f = dpvEncode(SAMPLE);
  DpvTelemetry t = {};
  return !dpvDecode(f.bytes, DPV_FRAME_SIZE - 1, t) && !dpvDecode(f.bytes, 0, t);
}
static_assert(rejectsWrongLength(), "short frames are rejected");

constexpr bool commandRoundTrips() {
  DpvCommand in = {0xBEEF, DPV_COMMAND_SIMULATOR, 1};
  DpvCommandFrame f = dpvEncodeCommand(in);
  DpvCommand out = {};
  if (!dpvDecodeCommand(f.bytes, DPV_COMMAND_SIZE, out)) return false;
  if (out.senderId != in.senderId || out.type != in.type || out.value != in.value) return false;
  f.bytes[5] ^= 1;
  return !dpvDecodeCommand(f.bytes, DPV_COMMAND_SIZE, out);
}
static_assert(commandRoundTrips(), "commands survive the trip and corrupted ones are rejected");

// Runs the battery until empty, one step a second
constexpr bool batterySimIsSane() {
  DpvBatterySim sim;
  float previous = 0;
  uint32_t seconds = 0;
  for (; seconds < 20000 && sim.wattHours < DpvBatterySim::CAPACITY_WH; seconds++) {
    sim.step(1000);
    if (sim.volts < 40 || sim.volts > 50.4f || sim.amps < 0 || sim.amps > 14.01f) return false;
    if (sim.wattHours < previous) return false;
    previous = sim.wattHours;
  }
  if (seconds < 3600 || seconds >= 20000) return false;  // Lasts between 1 and 5.5 hours
  for (uint32_t ms = 0; ms < DpvBatterySim::EMPTY_MS; ms += 1000) {
    sim.step(1000);
    if (sim.motorOn || sim.amps != 0) return false;
  }
  sim.step(1000);  // Full again
  if (!sim.motorOn || sim.volts < 49 || sim.wattHours > 1) return false;
  sim.reset();
  return sim.wattHours == 0;
}
static_assert(batterySimIsSane(), "battery drains smoothly to empty, stops, then starts again full");

constexpr bool diveSimIsSane() {
  DpvDiveSim sim;
  float previous = 0, deepest = 0;
  uint32_t under = 0;
  for (int i = 0; i < 1800; i++) {  // One 6 minute cycle at 5 steps a second
    sim.step(200);
    float change = sim.depth - previous;
    if (sim.depth < 0 || change > 0.2f || change < -0.2f) return false;
    if (sim.heading < 0 || sim.heading >= 360) return false;
    if (sim.depth > deepest) deepest = sim.depth;
    if (sim.depth > 0.5f) under++;
    previous = sim.depth;
  }
  return sim.depth == 0 && deepest > 19 && deepest < 20 && under > 1500;
}
static_assert(diveSimIsSane(), "dive has no depth jumps and ends at the surface");
