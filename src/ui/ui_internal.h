// Wspolne elementy ui.cpp i ui_nav.cpp (nie uzywac poza modulem ui).
#ifndef UI_INTERNAL_H
#define UI_INTERNAL_H

#include "lvgl.h"
#include "io/buttons.h"

// ---- ui.cpp ----
extern lv_obj_t *ui_list;          // lista plikow
extern lv_obj_t *ui_volSlider;     // suwak glosnosci
void ui_toast(const char *txt);    // krotki komunikat na srodku ekranu
bool ui_usbScreen();               // nakladka trybu USB jest na ekranie
lv_obj_t *ui_usbExitButton();      // "Zakoncz" na nakladce USB

// ---- ui_nav.cpp: nawigacja przyciskami BOOT/PWR ----
// Wlasna nawigacja (bez lv_group): dwie strefy - LISTA i PANEL - z wlasnym podswietleniem,
// dotyk dziala rownolegle bez zmian.
void nav_initStyles();
void nav_style(lv_obj_t *o);             // style podswietlenia dla kontrolki panelu
void nav_addPanel(lv_obj_t *o);          // kolejna kontrolka panelu (kolejnosc = kolejnosc nawigacji)
void nav_styleListItem(lv_obj_t *o);     // styl zaznaczenia dla pozycji listy
void nav_listReset();                    // po kazdej przebudowie listy
void nav_highlight();
void nav_usbEntered();                   // nakladka USB pokazana
void nav_usbLeft();                      // nakladka USB usunieta
void nav_handleButton(BtnEvt e);

#endif
