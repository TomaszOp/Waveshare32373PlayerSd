// Modul ui - interfejs uzytkownika (LVGL), ekran 640x172 z dotykiem:
// lista katalogow/plikow po lewej, sterowanie po prawej, nakladka trybu USB, komunikaty.
// UI jest jedynym miejscem, ktore rysuje na ekranie. Odbiera zdarzenia (przyciski, player, karta, USB)
// w timerze LVGL i przerysowuje tylko to, czego dotycza. Sterownik ekranu i dotyku: lvgl_port.c.
//
// ui module - user interface (LVGL), 640x172 touch screen:
// folder/file list on the left, controls on the right, USB mode overlay, messages.
// The UI is the only place that draws on the screen. It receives events (buttons, player, card, USB)
// in an LVGL timer and redraws only what they are about. Display and touch driver: lvgl_port.c.
#ifndef UI_H
#define UI_H

// Buduje ekran, pokazuje katalog startowy i uruchamia timer zdarzen.
// Wolac pod lvgl_lock, po player_init() i source_init().
// Builds the screen, shows the start folder and starts the event timer.
// Call under lvgl_lock, after player_init() and source_init().
void ui_init();

#endif
