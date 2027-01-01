#include "Buttons.h"
#include <Arduino.h>
#include <esp_timer.h>
#include "Pins.h"

static const uint32_t POLL_US = 5000;
static const int DEBOUNCE_POLLS = 4;     // 20 ms
static const int HOLD_POLLS = 100;       // 500 ms until repeating
static const int REPEAT_POLLS = 16;      // Then every 80 ms

struct Button {
  int pin;
  bool pressed;
  int changing;
  int held;
};

static Button nextButton = {PIN_BUTTON_NEXT, false, 0, 0};
static Button selectButton = {PIN_BUTTON_SELECT, false, 0, 0};
static QueueHandle_t queue;

static void send(UiEvent event) { xQueueSend(queue, &event, 0); }

// True at the moment of a press
static bool poll(Button &b) {
  bool level = digitalRead(b.pin) == HIGH;
  b.held = b.pressed ? b.held + 1 : 0;
  if (level == b.pressed) {
    b.changing = 0;
    return false;
  }
  if (++b.changing < DEBOUNCE_POLLS) return false;
  b.changing = 0;
  b.pressed = level;
  return level;
}

static void pollAll(void *) {
  if (poll(nextButton)) send(UiNext);
  if (nextButton.held >= HOLD_POLLS && (nextButton.held - HOLD_POLLS) % REPEAT_POLLS == 0) send(UiNextHeld);
  if (poll(selectButton)) send(UiSelect);
}

void buttonsBegin() {
  for (int pin : {PIN_NEXT_SUPPLY, PIN_SELECT_SUPPLY}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  pinMode(PIN_BUTTON_NEXT, INPUT_PULLDOWN);
  pinMode(PIN_BUTTON_SELECT, INPUT_PULLDOWN);
  queue = xQueueCreate(8, sizeof(UiEvent));
  // One still held from waking the handset isn't a new press
  delay(1);
  nextButton.pressed = digitalRead(PIN_BUTTON_NEXT) == HIGH;
  selectButton.pressed = digitalRead(PIN_BUTTON_SELECT) == HIGH;
  esp_timer_create_args_t args = {};
  args.callback = pollAll;
  args.name = "buttons";
  esp_timer_handle_t timer;
  ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
  ESP_ERROR_CHECK(esp_timer_start_periodic(timer, POLL_US));
}

bool buttonsTake(UiEvent &event) { return xQueueReceive(queue, &event, 0) == pdTRUE; }
