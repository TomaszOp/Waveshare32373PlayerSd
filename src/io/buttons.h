// Modul io - przyciski fizyczne BOOT (GPIO0) i PWR (GPIO16), oba aktywne stanem niskim.
// Wlasny watek co BTN_POLL_MS eliminuje drgania i rozpoznaje klik, dwuklik i przytrzymanie,
// a wynik wysyla jako zdarzenie EV_BUTTON. Modul nie wie, co przyciski robia - decyduje o tym UI (ui_nav.cpp).
//
// io module - physical buttons BOOT (GPIO0) and PWR (GPIO16), both active low.
// Its own task polls every BTN_POLL_MS, debounces and recognizes click, double click and long press,
// and posts the result as an EV_BUTTON event. The module does not know what the buttons do - the UI decides (ui_nav.cpp).
#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdint.h>

// Rozpoznane zdarzenia przyciskow (argument EV_BUTTON).
// Recognized button events (EV_BUTTON argument).
enum BtnEvt : uint8_t {
  BOOT_CLICK,     // BOOT klik / BOOT click
  BOOT_DOUBLE,    // BOOT dwuklik / BOOT double click
  BOOT_LONG,      // BOOT przytrzymanie (od razu po BTN_BOOT_LONG_MS) / BOOT long press (right after BTN_BOOT_LONG_MS)
  PWR_CLICK,      // PWR klik / PWR click
  PWR_DOUBLE,     // PWR dwuklik / PWR double click
  PWR_LONG,       // PWR dlugie 1-3 s, przy puszczeniu / PWR long 1-3 s, on release
  PWR_VERYLONG,   // PWR ponad 3 s (wylaczenie) / PWR over 3 s (power off)
};

// Konfiguruje piny jako wejscia z podciaganiem i uruchamia watek przyciskow.
// Przycisk trzymany w chwili startu (np. PWR, ktory wlaczyl zasilanie) nie generuje zdarzen.
// Configures the pins as inputs with pull-up and starts the button task.
// A button held at start (e.g. PWR that turned the power on) generates no events.
void buttons_init();

#endif
