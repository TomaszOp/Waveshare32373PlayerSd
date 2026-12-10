// Modul io - implementacja przyciskow (opis w buttons.h).
// io module - button implementation (see buttons.h).

#include <Arduino.h>
#include "io/buttons.h"
#include "app_config.h"
#include "app_events.h"

// Stan jednego przycisku: konfiguracja (pin, czasy, zdarzenia) i stan automatu rozpoznawania.
// State of one button: configuration (pin, times, events) and the recognition state machine.
struct BtnState {
  gpio_num_t pin;
  uint32_t longMs;          // przytrzymanie
  uint32_t veryLongMs;      // 0 = brak
  bool stable = false;      // stan po eliminacji drgan (true = wcisniety)
  bool raw = false;
  uint32_t rawSince = 0;
  uint32_t pressedAt = 0;
  bool longSent = false;
  uint8_t clicks = 0;
  uint32_t releasedAt = 0;
  BtnEvt evClick, evDouble, evLong, evVeryLong;
};

// Wysyla rozpoznane zdarzenie przycisku do kolejki (EV_BUTTON).
// Posts a recognized button event to the queue (EV_BUTTON).
static void btnSend(BtnEvt e) { events_post(EV_BUTTON, e); }

// Jeden krok automatu dla przycisku: eliminacja drgan, potem klik / dwuklik (po BTN_DOUBLE_MS
// bez drugiego kliku) / przytrzymanie. BOOT: dlugie od razu po czasie; PWR: dlugie przy puszczeniu,
// bardzo dlugie od razu po BTN_PWR_VERYLONG_MS.
// One state machine step for a button: debounce, then click / double click (after BTN_DOUBLE_MS
// without a second click) / long press. BOOT: long right after the time; PWR: long on release,
// very long right after BTN_PWR_VERYLONG_MS.
static void btnPoll(BtnState &b, uint32_t now)
{
  bool r = gpio_get_level(b.pin) == 0;
  if (r != b.raw) { b.raw = r; b.rawSince = now; }
  if (r != b.stable && now - b.rawSince >= BTN_DEBOUNCE_MS) {
    b.stable = r;
    if (r) {                              // wcisniecie
      b.pressedAt = now;
      b.longSent = false;
    } else {                              // puszczenie
      uint32_t d = now - b.pressedAt;
      if (b.longSent) {
        b.clicks = 0;
      } else if (b.veryLongMs && d >= b.longMs) {
        btnSend(b.evLong);                // PWR: dlugie (1-3 s) liczone przy puszczeniu
        b.clicks = 0;
      } else {
        b.clicks++;
        b.releasedAt = now;
        if (b.clicks >= 2) { btnSend(b.evDouble); b.clicks = 0; }
      }
    }
  }
  if (b.stable && !b.longSent) {
    uint32_t d = now - b.pressedAt;
    if (b.veryLongMs) {
      if (d >= b.veryLongMs) { btnSend(b.evVeryLong); b.longSent = true; b.clicks = 0; }
    } else if (d >= b.longMs) {
      btnSend(b.evLong); b.longSent = true; b.clicks = 0;   // BOOT: od razu po przekroczeniu czasu
    }
  }
  if (!b.stable && b.clicks == 1 && now - b.releasedAt > BTN_DOUBLE_MS) {
    btnSend(b.evClick);
    b.clicks = 0;
  }
}

// Watek przyciskow: konfiguruje oba automaty i co BTN_POLL_MS sprawdza oba przyciski.
// Button task: sets up both state machines and checks both buttons every BTN_POLL_MS.
static void btnTask(void *arg)
{
  static BtnState boot, pwr;
  boot.pin = BTN_BOOT_PIN; boot.longMs = BTN_BOOT_LONG_MS; boot.veryLongMs = 0;
  boot.evClick = BOOT_CLICK; boot.evDouble = BOOT_DOUBLE; boot.evLong = BOOT_LONG; boot.evVeryLong = BOOT_LONG;
  pwr.pin = BTN_PWR_PIN; pwr.longMs = BTN_PWR_LONG_MS; pwr.veryLongMs = BTN_PWR_VERYLONG_MS;
  pwr.evClick = PWR_CLICK; pwr.evDouble = PWR_DOUBLE; pwr.evLong = PWR_LONG; pwr.evVeryLong = PWR_VERYLONG;
  // przycisk trzymany przy starcie (np. PWR wlaczajacy zasilanie) nie generuje zdarzen
  boot.stable = boot.raw = gpio_get_level(boot.pin) == 0;
  pwr.stable = pwr.raw = gpio_get_level(pwr.pin) == 0;
  boot.longSent = boot.stable;
  pwr.longSent = pwr.stable;
  for (;;) {
    uint32_t now = millis();
    btnPoll(boot, now);
    btnPoll(pwr, now);
    vTaskDelay(pdMS_TO_TICKS(BTN_POLL_MS));
  }
}

// Piny jako wejscia z podciaganiem, start watku przyciskow.
// Pins as inputs with pull-up, starts the button task.
void buttons_init()
{
  gpio_config_t io = {};
  io.pin_bit_mask = (1ULL << BTN_BOOT_PIN) | (1ULL << BTN_PWR_PIN);
  io.mode = GPIO_MODE_INPUT;
  io.pull_up_en = GPIO_PULLUP_ENABLE;
  gpio_config(&io);
  xTaskCreatePinnedToCore(btnTask, "buttons", BTN_TASK_STACK, NULL, BTN_TASK_PRIO, NULL, APP_CORE);
}
