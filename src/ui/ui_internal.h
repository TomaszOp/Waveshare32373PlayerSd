// Modul ui - elementy wspolne dla ui.cpp i ui_nav.cpp. Nie uzywac poza katalogiem ui/.
// Wszystkie funkcje wolac w watku LVGL (pod lvgl_lock).
//
// ui module - items shared by ui.cpp and ui_nav.cpp. Do not use outside the ui/ folder.
// Call all functions in the LVGL task (under lvgl_lock).
#ifndef UI_INTERNAL_H
#define UI_INTERNAL_H

#include "lvgl.h"
#include "io/buttons.h"

// ---- ui.cpp ----

// Lista plikow i suwak glosnosci (potrzebne nawigacji).
// File list and volume slider (needed by the navigation).
extern lv_obj_t *ui_list;
extern lv_obj_t *ui_volSlider;

// Krotki komunikat na srodku ekranu, znika po UI_TOAST_MS.
// Short message in the middle of the screen, disappears after UI_TOAST_MS.
void ui_toast(const char *txt);

// true = nakladka trybu USB jest na ekranie. / true = the USB mode overlay is on the screen.
bool ui_usbScreen();

// Przycisk "Zakoncz" na nakladce USB (NULL, gdy nakladki nie ma).
// The "Finish" button on the USB overlay (NULL when there is no overlay).
lv_obj_t *ui_usbExitButton();

// ---- ui_nav.cpp: nawigacja przyciskami BOOT/PWR / button navigation BOOT/PWR ----
// Wlasna nawigacja (bez lv_group): dwie strefy - LISTA i PANEL - z wlasnym podswietleniem; dotyk dziala rownolegle.
// Own navigation (no lv_group): two zones - LIST and PANEL - with their own highlight; touch works in parallel.

// Tworzy style podswietlenia. Wolac raz, przed budowa ekranu.
// Creates the highlight styles. Call once, before building the screen.
void nav_initStyles();

// Dodaje do obiektu style podswietlenia (zaznaczenie, edycja).
// Adds the highlight styles (selected, editing) to an object.
void nav_style(lv_obj_t *o);

// Dodaje kontrolke do panelu; kolejnosc dodawania = kolejnosc nawigacji.
// Adds a control to the panel; order of adding = navigation order.
void nav_addPanel(lv_obj_t *o);

// Dodaje styl zaznaczenia do pozycji listy (wyglad jak wiersz nacisniety dotykiem).
// Adds the selection style to a list item (looks like a row pressed by touch).
void nav_styleListItem(lv_obj_t *o);

// Wolac po kazdej przebudowie listy: kursor wraca na pierwsza pozycje.
// Call after every list rebuild: the cursor goes back to the first item.
void nav_listReset();

// Przenosi podswietlenie na aktualny element (i przewija liste do niego).
// Moves the highlight to the current item (and scrolls the list to it).
void nav_highlight();

// Nakladka USB pokazana / usunieta - nawigacja obejmuje wtedy tylko "Zakoncz".
// USB overlay shown / removed - navigation then covers only "Finish".
void nav_usbEntered();
void nav_usbLeft();

// Obsluguje zdarzenie przycisku (przypisanie przyciskow: opis na gorze ui_nav.cpp).
// Handles a button event (button mapping: see the top of ui_nav.cpp).
void nav_handleButton(BtnEvt e);

#endif
