/*
  Runs the handset's Full simulator through a dive on a PC and writes the frames for docs/info/simulated-dive.gif.
  The pages are drawn by the firmware's own code. For each frame it writes the 320x240 picture as RGB, and prints
  the scene and the button that was just pressed.
*/
#include <DpvApp.h>
#include <DpvDefaults.h>
#include <DpvUi.h>
#include <stdio.h>
#include <string.h>

static uint16_t pixels[Canvas::WIDTH * Canvas::HEIGHT];
static Canvas canvas(pixels, 0, Canvas::HEIGHT);

static DpvApp app;
static DpvInputs in;
static DpvSettings settings;
static DpvUi ui;
static FILE *file;
static uint32_t startedAt;

static const uint32_t FRAME_MS = 125;  // In the GIF

static float seconds() { return (in.now - startedAt) / 1000.0f; }

static void step(uint32_t ms) {
  in.now += ms;
  app.update(in, settings);
  ui.tick(in.now, app.model());
}

static void runUntil(float until) {
  while (seconds() < until) step(100);
}

static void frame(const char *scene, const char *button) {
  ui.render(canvas, app.model(), settings);
  for (uint16_t c : pixels) {
    const uint8_t rgb[3] = {(uint8_t)((c >> 11) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, file);
  }
  printf("%s %s\n", scene, button);
}

// Shows the dive from here, for this many seconds of the GIF, at a number of times its real speed
static void play(const char *scene, float gifSeconds, int speed, const char *button = "-") {
  const int frames = (int)(gifSeconds * 1000 / FRAME_MS);
  for (int i = 0; i < frames; i++) {
    frame(scene, i < 6 ? button : "-");
    for (int s = 0; s < speed; s++) step(FRAME_MS);
  }
}

static void press(UiEvent event) { ui.handle(event, settings, app.model(), in.now); }

int main(int argc, char **argv) {
  file = argc > 1 ? fopen(argv[1], "wb") : nullptr;
  if (!file) return 1;

  dpvDefaultApply(settings, dpvDefault(dpvDefaultFind(21)));  // Viper 30, from the DPV list
  in.now = startedAt = 1000;
  app.setSimulator(SimulatorFull);
  app.update(in, settings);

  runUntil(5);
  play("surface", 4, 1);
  play("descent", 6, 5);
  runUntil(95);
  press(UiNext);
  play("compass", 3, 1, "NEXT");
  press(UiSelect);
  play("lock", 5, 4, "SELECT");
  press(UiNext);
  play("attitude", 5, 3, "NEXT");
  press(UiNext);
  play("power", 5, 4, "NEXT");
  while (ui.page() != DpvUi::PageMain) press(UiNext);
  press(UiNext);     // Clear the locked heading, on the compass page
  press(UiSelect);
  while (ui.page() != DpvUi::PageMain) press(UiNext);
  runUntil(326);
  play("surfacing", 5, 5);
  // The simulated battery is low some minutes later, on the next dive
  while (app.model().chargePercent > 11.4f || !app.model().diving) step(100);
  play("low", 5, 6);
  fclose(file);
  return 0;
}
