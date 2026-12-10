// Interfejs uzytkownika (LVGL): ekran 640x172 - lista katalogow/plikow po lewej, sterowanie po prawej.
// UI jest jedynym miejscem, ktore rysuje na ekranie. Odbiera zdarzenia (przyciski, player, karta, USB)
// w timerze LVGL i przerysowuje tylko to, czego dotycza.
#ifndef UI_H
#define UI_H

void ui_init();   // wolac pod lvgl_lock, po player_init i source_init

#endif
