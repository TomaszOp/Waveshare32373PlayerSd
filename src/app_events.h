// Kolejka zdarzen do UI.
// Moduly (player, source, io) wysylaja zdarzenia bez czekania, a UI odbiera je w watku LVGL
// i przerysowuje tylko to, czego zdarzenie dotyczy. Dzieki temu zaden watek poza LVGL
// nie dotyka ekranu, a watek audio nigdy nie czeka na renderowanie.
//
// Event queue to the UI.
// Modules (player, source, io) post events without waiting, and the UI receives them in the LVGL task
// and redraws only what the event is about. This way no task other than LVGL touches the screen,
// and the audio task never waits for rendering.
#ifndef APP_EVENTS_H
#define APP_EVENTS_H

#include <stdint.h>

// Rodzaje zdarzen. / Event types.
enum EventType : uint8_t {
  EV_BUTTON,          // przycisk, arg = BtnEvt (io/buttons.h) / button, arg = BtnEvt
  EV_PLAYER_TRACK,    // zmienil sie odtwarzany plik / the playing file changed
  EV_PLAYER_STATE,    // gra / pauza / stop - play / pause / stop
  EV_PLAYER_TIME,     // uplynela sekunda utworu / one more second of the track
  EV_PLAYER_MSG,      // nowy tekst "teraz grane" / new "now playing" text
  EV_CARD_INSERTED,   // karta wlozona i zamontowana / card inserted and mounted
  EV_CARD_REMOVED,    // karta wyjeta / card removed
  EV_USB_EJECT,       // tryb USB: komputer wysunal dysk / USB mode: the computer ejected the drive
};

// Jedno zdarzenie: rodzaj i opcjonalny parametr.
// One event: type and an optional argument.
struct AppEvent {
  EventType type;
  int32_t arg;
};

// Tworzy kolejke. Wolac na poczatku setup(), zanim ktorykolwiek modul wysle zdarzenie.
// Creates the queue. Call at the start of setup(), before any module posts an event.
void events_init();

// Wysyla zdarzenie bez czekania (mozna wolac z dowolnego watku). false = kolejka pelna.
// Zdarzenia playera niosa tylko "cos sie zmienilo" - stan i tak jest czytany z player_getStatus(),
// wiec zgubione zdarzenie nie zostawi na ekranie blednego stanu.
// Posts an event without waiting (callable from any task). false = queue full.
// Player events only say "something changed" - the state is read with player_getStatus() anyway,
// so a lost event does not leave a wrong state on the screen.
bool events_post(EventType type, int32_t arg = 0);

// Pobiera jedno zdarzenie bez czekania. false = kolejka pusta. Wola tylko UI (watek LVGL).
// Takes one event without waiting. false = queue empty. Called only by the UI (LVGL task).
bool events_receive(AppEvent &e);

#endif
