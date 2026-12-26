/*
  DpvTelemetry.h - Data format sent from the DPV sender unit to the display.

  Independent of the radio: the same 16 byte frame is used for the Bluetooth
  range test and is small enough for a slow 125 kHz magnetic link.

  Frame layout (little endian):
    0      magic 0xD7
    1      format version
    2-3    sender id
    4-5    sequence number, +1 per new reading, wraps
    6-7    battery voltage, 0.01 V
    8-9    battery current, 0.1 A, signed
    10-11  energy used since last charge reset, 0.1 Wh
    12     temperature, degrees C, signed
    13     flags, see DpvFlags
    14-15  CRC-16/CCITT-FALSE of bytes 0-13
*/
#ifndef DpvTelemetry_h
#define DpvTelemetry_h

#include <stddef.h>
#include <stdint.h>

// constexpr on C++14 and later so the format can be checked at compile time
#if __cplusplus >= 201402L
#define DPV_FN constexpr inline
#else
#define DPV_FN inline
#endif

static const uint8_t DPV_MAGIC = 0xD7;
static const uint8_t DPV_VERSION = 1;
static const size_t DPV_FRAME_SIZE = 16;

enum DpvFlags : uint8_t {
  DPV_FLAG_SIMULATED = 0x01,  // Not real sensor data
  DPV_FLAG_MOTOR_ON = 0x02,
  DPV_FLAG_FAULT = 0x04,
  DPV_FLAG_NO_SENSOR = 0x08,  // Nothing is measuring the battery, values are not valid
  DPV_FLAG_WIFI = 0x10        // The sender's Wi-Fi is on
};

struct DpvTelemetry {
  uint16_t senderId;
  uint16_t sequence;
  uint16_t centivolts;
  int16_t deciamps;
  uint16_t deciWattHours;
  int8_t temperatureC;
  uint8_t flags;
};

// Below this the pack is not connected, or its volts wire is loose
static const uint16_t DPV_LEAST_CENTIVOLTS = 1000;

// The sensor works, but there is no pack on it
DPV_FN bool dpvNoVoltage(const DpvTelemetry &t) {
  return !(t.flags & DPV_FLAG_NO_SENSOR) && t.centivolts < DPV_LEAST_CENTIVOLTS;
}

struct DpvFrame {
  uint8_t bytes[DPV_FRAME_SIZE];
};

DPV_FN uint16_t dpvCrc16(const uint8_t *data, size_t length) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < length; i++) {
    crc = (uint16_t)(crc ^ (uint16_t)(data[i] << 8));
    for (int bit = 0; bit < 8; bit++) {
      crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
    }
  }
  return crc;
}

DPV_FN uint16_t dpvReadU16(const uint8_t *p) {
  return (uint16_t)(p[0] | (p[1] << 8));
}

DPV_FN void dpvWriteU16(uint8_t *p, uint16_t v) {
  p[0] = (uint8_t)(v & 0xFF);
  p[1] = (uint8_t)(v >> 8);
}

DPV_FN DpvFrame dpvEncode(const DpvTelemetry &t) {
  DpvFrame f = {};
  f.bytes[0] = DPV_MAGIC;
  f.bytes[1] = DPV_VERSION;
  dpvWriteU16(f.bytes + 2, t.senderId);
  dpvWriteU16(f.bytes + 4, t.sequence);
  dpvWriteU16(f.bytes + 6, t.centivolts);
  dpvWriteU16(f.bytes + 8, (uint16_t)t.deciamps);
  dpvWriteU16(f.bytes + 10, t.deciWattHours);
  f.bytes[12] = (uint8_t)t.temperatureC;
  f.bytes[13] = t.flags;
  dpvWriteU16(f.bytes + 14, dpvCrc16(f.bytes, 14));
  return f;
}

// Returns false, leaving out untouched, if this is not a valid frame
DPV_FN bool dpvDecode(const uint8_t *data, size_t length, DpvTelemetry &out) {
  if (length != DPV_FRAME_SIZE || data[0] != DPV_MAGIC || data[1] != DPV_VERSION) return false;
  if (dpvReadU16(data + 14) != dpvCrc16(data, 14)) return false;
  out.senderId = dpvReadU16(data + 2);
  out.sequence = dpvReadU16(data + 4);
  out.centivolts = dpvReadU16(data + 6);
  out.deciamps = (int16_t)dpvReadU16(data + 8);
  out.deciWattHours = dpvReadU16(data + 10);
  out.temperatureC = (int8_t)data[12];
  out.flags = data[13];
  return true;
}

/*
  Command from the display to one sender, 8 bytes:
    0 magic 0xD8 | 1 version | 2-3 sender id | 4 command | 5 value | 6-7 CRC-16
  The display repeats a command until the sender's telemetry shows it worked, so
  repeats must be harmless: a command sets a state, or carries a token that
  changes for each new request.
*/
static const uint8_t DPV_COMMAND_MAGIC = 0xD8;
static const size_t DPV_COMMAND_SIZE = 8;

enum DpvCommandType : uint8_t {
  DPV_COMMAND_SIMULATOR = 1,    // value 1 = on, 0 = off
  DPV_COMMAND_RESET_ENERGY = 2,  // value = token, 1-255
  DPV_COMMAND_LONG_RANGE = 3,    // value 1 = on, 0 = off. The sender changes its radio at once. LoRa only.
  DPV_COMMAND_WIFI = 4           // value 1 = on, 0 = off
};

struct DpvCommand {
  uint16_t senderId;
  uint8_t type;
  uint8_t value;
};

struct DpvCommandFrame {
  uint8_t bytes[DPV_COMMAND_SIZE];
};

DPV_FN DpvCommandFrame dpvEncodeCommand(const DpvCommand &c) {
  DpvCommandFrame f = {};
  f.bytes[0] = DPV_COMMAND_MAGIC;
  f.bytes[1] = DPV_VERSION;
  dpvWriteU16(f.bytes + 2, c.senderId);
  f.bytes[4] = c.type;
  f.bytes[5] = c.value;
  dpvWriteU16(f.bytes + 6, dpvCrc16(f.bytes, 6));
  return f;
}

DPV_FN bool dpvDecodeCommand(const uint8_t *data, size_t length, DpvCommand &out) {
  if (length != DPV_COMMAND_SIZE || data[0] != DPV_COMMAND_MAGIC || data[1] != DPV_VERSION) return false;
  if (dpvReadU16(data + 6) != dpvCrc16(data, 6)) return false;
  out.senderId = dpvReadU16(data + 2);
  out.type = data[4];
  out.value = data[5];
  return true;
}

#endif
