// Przyciski fizyczne BOOT (GPIO0) i PWR (GPIO16).
// Watek co BTN_POLL_MS eliminuje drgania i rozpoznaje klik / dwuklik / przytrzymanie,
// a wynik wysyla jako zdarzenie EV_BUTTON. Modul nie wie, co przyciski robia - to decyduje UI.
#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdint.h>

enum BtnEvt : uint8_t { BOOT_CLICK, BOOT_DOUBLE, BOOT_LONG, PWR_CLICK, PWR_DOUBLE, PWR_LONG, PWR_VERYLONG };

void buttons_init();   // konfiguracja GPIO i start watku

#endif
