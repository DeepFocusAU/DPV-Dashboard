// Listens to the wire from the Arduino Nano to the motor controller. Used by builds with
// DPV_NANO_GEAR. It only listens: the pin is never an output. Wiring: docs/nano-gear.md
#ifndef GearInput_h
#define GearInput_h
#ifdef DPV_NANO_GEAR

#ifndef DPV_GEAR_PIN
#if CONFIG_IDF_TARGET_ESP32S3
#define DPV_GEAR_PIN 7  // Heltec V3
#else
#define DPV_GEAR_PIN 39  // Heltec V1 and V2 style. The chip can't use this pin as an output.
#endif
#endif

bool gearInputBegin();
// Call often. 0 is stopped, and GearDecoder::UNKNOWN is no signal.
int gearInputRead();

#endif
#endif
