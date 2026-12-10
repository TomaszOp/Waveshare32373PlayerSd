// Kolejka zdarzen do UI.
// Moduly (player, source, io) wysylaja zdarzenia bez czekania; UI odbiera je w watku LVGL
// i przerysowuje tylko to, czego zdarzenie dotyczy. Dzieki temu zaden watek poza LVGL
// nie dotyka ekranu, a watek audio nigdy nie czeka na renderowanie.
#ifndef APP_EVENTS_H
#define APP_EVENTS_H

#include <stdint.h>

enum EventType : uint8_t {
  EV_BUTTON,          // arg = BtnEvt (io/buttons.h)
  EV_PLAYER_TRACK,    // zmienil sie odtwarzany plik (sciezka: player_getStatus)
  EV_PLAYER_STATE,    // gra / pauza / stop
  EV_PLAYER_TIME,     // uplynela kolejna sekunda utworu
  EV_PLAYER_MSG,      // nowy tekst "teraz grane"
  EV_CARD_INSERTED,   // karta SD wlozona i zamontowana
  EV_CARD_REMOVED,    // karta SD wyjeta
  EV_USB_EJECT,       // tryb USB: komputer wysunal dysk
};

struct AppEvent {
  EventType type;
  int32_t arg;
};

void events_init();
// nie blokuje; false = kolejka pelna (zdarzenia playera niosa tylko "cos sie zmienilo",
// stan i tak jest czytany z player_getStatus, wiec zgubione zdarzenie nie psuje ekranu)
bool events_post(EventType type, int32_t arg = 0);
bool events_receive(AppEvent &e);   // nie blokuje

#endif
