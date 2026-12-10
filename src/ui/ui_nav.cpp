// Modul ui / ui_nav - nawigacja przyciskami fizycznymi. Dwa okna: LISTA plikow i KONTROLKI (panel).
// Przypisanie przyciskow:
//   BOOT klik     - nastepna pozycja / kontrolka (w edycji glosnosci: +VOLUME_STEP)
//   PWR  klik     - poprzednia pozycja / kontrolka (w edycji glosnosci: -VOLUME_STEP)
//   BOOT dwuklik  - przelaczenie okna LISTA <-> KONTROLKI
//   PWR  dwuklik  - skok na gore listy (w oknie kontrolek: pierwsza kontrolka)
//   BOOT dlugie   - LISTA: gra -> stop, nie gra -> odtworz plik / wejdz do katalogu
//                   KONTROLKI: nacisniecie kontrolki; na suwaku wejscie/wyjscie z edycji
//   PWR  dlugie   - gra -> stop, nie gra -> odtworz plik / wejdz do katalogu (pozycja z listy)
//   PWR  > 3 s    - wylaczenie (przy zasilaniu z akumulatora)
//
// ui module / ui_nav - navigation with the physical buttons. Two zones: file LIST and CONTROLS (panel).
// Button mapping:
//   BOOT click    - next item / control (when editing volume: +VOLUME_STEP)
//   PWR  click    - previous item / control (when editing volume: -VOLUME_STEP)
//   BOOT double   - switch zone LIST <-> CONTROLS
//   PWR  double   - jump to the top of the list (in CONTROLS: first control)
//   BOOT long     - LIST: playing -> stop, not playing -> play file / enter folder
//                   CONTROLS: press the control; on the slider start/end editing
//   PWR  long     - playing -> stop, not playing -> play file / enter folder (list selection)
//   PWR  > 3 s    - power off (on battery power)
#include <Arduino.h>
#include <vector>
#include "ui/ui_internal.h"
#include "player/player.h"
#include "board/board.h"
#include "app_config.h"
#include "lang/strings.h"

enum Zone { ZONE_LIST, ZONE_PANEL };
static Zone zone = ZONE_LIST;
static int listIdx = 0;                     // indeks wsrod klikalnych elementow listy
static int panelIdx = 1;                    // domyslnie play/pauza
static std::vector<lv_obj_t *> panelObjs;   // prev, play, stop, next, zapisz, suwak, USB
static lv_obj_t *hlObj = NULL;              // element podswietlony
static bool volEdit = false;                // edycja glosnosci przyciskami
static lv_style_t stFocus, stEdit, stListFocus;

// Style: obrys (kontrolka), przyciemnienie (pozycja listy), zielony obrys (edycja glosnosci).
// Styles: outline (control), darkening (list item), green outline (volume editing).
void nav_initStyles()
{
  lv_style_init(&stFocus);
  lv_style_set_outline_width(&stFocus, 3);
  lv_style_set_outline_color(&stFocus, lv_color_hex(0xFFD000));
  lv_style_set_outline_pad(&stFocus, 1);
  lv_style_set_bg_color(&stFocus, lv_color_hex(0x3A4A5E));
  lv_style_set_bg_opa(&stFocus, LV_OPA_COVER);
  // pozycja listy: ten sam wyglad co wiersz nacisniety dotykiem w motywie domyslnym LVGL
  // (lv_theme_default: styles->pressed = filtr przyciemniajacy 35/255 + list_item_grow = PAD_DEF)
  static lv_color_filter_dsc_t darkFilter;
  lv_color_filter_dsc_init(&darkFilter, [](const lv_color_filter_dsc_t *f, lv_color_t c, lv_opa_t opa) {
    return lv_color_darken(c, opa);
  });
  lv_style_init(&stListFocus);
  lv_style_set_color_filter_dsc(&stListFocus, &darkFilter);
  lv_style_set_color_filter_opa(&stListFocus, 35);
  lv_style_set_transform_width(&stListFocus, lv_disp_dpx(NULL, 20));   // PAD_DEF dla ekranu 640 px
  lv_style_init(&stEdit);
  lv_style_set_outline_width(&stEdit, 3);
  lv_style_set_outline_color(&stEdit, lv_color_hex(0x40E040));
  lv_style_set_outline_pad(&stEdit, 2);
}

// Style podswietlenia w stanach USER_1 (zaznaczenie) i USER_2 (edycja).
// Highlight styles in states USER_1 (selected) and USER_2 (editing).
void nav_style(lv_obj_t *o)
{
  lv_obj_add_style(o, &stFocus, LV_STATE_USER_1);
  lv_obj_add_style(o, &stEdit, LV_STATE_USER_2);
}

// Dodaje kontrolke na koniec listy panelu.
// Adds a control at the end of the panel list.
void nav_addPanel(lv_obj_t *o)
{
  nav_style(o);
  panelObjs.push_back(o);
}

// Styl zaznaczenia pozycji listy (stan USER_1).
// Selection style of a list item (state USER_1).
void nav_styleListItem(lv_obj_t *o)
{
  lv_obj_add_style(o, &stListFocus, LV_STATE_USER_1);
}

// Klikalne pozycje listy (pomija napisy typu "Brak karty").
// Clickable list items (skips texts like "No card").
static std::vector<lv_obj_t *> listItems()
{
  std::vector<lv_obj_t *> v;
  uint32_t cnt = lv_obj_get_child_cnt(ui_list);
  for (uint32_t i = 0; i < cnt; i++) {
    lv_obj_t *c = lv_obj_get_child(ui_list, i);
    if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE)) v.push_back(c);
  }
  return v;
}

// Aktualnie wybrany element: "Zakoncz" w trybie USB, kontrolka panelu albo pozycja listy.
// Currently selected item: "Finish" in USB mode, a panel control or a list item.
static lv_obj_t *navCurrent()
{
  if (ui_usbScreen()) return ui_usbExitButton();
  if (zone == ZONE_PANEL) return panelObjs.empty() ? NULL : panelObjs[panelIdx];
  auto v = listItems();
  if (v.empty()) return NULL;
  listIdx = constrain(listIdx, 0, (int)v.size() - 1);
  return v[listIdx];
}

// Zdejmuje podswietlenie ze starego elementu i nadaje nowemu (zielone w edycji glosnosci).
// Removes the highlight from the old item and sets it on the new one (green when editing volume).
void nav_highlight()
{
  if (hlObj && lv_obj_is_valid(hlObj)) lv_obj_clear_state(hlObj, LV_STATE_USER_1 | LV_STATE_USER_2);
  hlObj = navCurrent();
  if (!hlObj) return;
  lv_obj_add_state(hlObj, volEdit ? LV_STATE_USER_2 : LV_STATE_USER_1);
  if (zone == ZONE_LIST && !ui_usbScreen()) lv_obj_scroll_to_view(hlObj, LV_ANIM_ON);
}

// Stare elementy listy juz nie istnieja - kursor na poczatek.
// The old list items no longer exist - cursor to the top.
void nav_listReset()
{
  hlObj = NULL;                 // stare elementy listy juz nie istnieja
  listIdx = 0;
  if (zone == ZONE_LIST) nav_highlight();
}

// Konczy edycje glosnosci i podswietla "Zakoncz".
// Ends volume editing and highlights "Finish".
void nav_usbEntered()
{
  volEdit = false;
  nav_highlight();
}

// Zapomina podswietlony obiekt (przycisk "Zakoncz" zostal usuniety).
// Forgets the highlighted object (the "Finish" button was deleted).
void nav_usbLeft()
{
  hlObj = NULL;                 // przycisk "Zakoncz" juz nie istnieje
}

// Przesuwa kursor o d pozycji w aktywnej strefie (z zawijaniem).
// Moves the cursor by d items in the active zone (wrapping).
static void navMove(int d)
{
  if (ui_usbScreen()) return;
  if (zone == ZONE_PANEL) {
    int n = panelObjs.size();
    panelIdx = (panelIdx + d + n) % n;
  } else {
    int n = listItems().size();
    if (n) listIdx = (listIdx + d + n) % n;
  }
  nav_highlight();
}

// Zmienia glosnosc o d przez suwak (jak przesuniecie dotykiem).
// Changes the volume by d through the slider (like a touch drag).
static void volStep(int d)
{
  int v = constrain(lv_slider_get_value(ui_volSlider) + d, 0, 100);
  lv_slider_set_value(ui_volSlider, v, LV_ANIM_OFF);
  lv_event_send(ui_volSlider, LV_EVENT_VALUE_CHANGED, NULL);   // ui: kodek + opis
}

// "Enter": na suwaku wlacza/konczy edycje, na innym elemencie wysyla klikniecie (jak dotkniecie).
// "Enter": on the slider starts/ends editing, on another item sends a click (like a touch).
static void navEnter()
{
  lv_obj_t *o = navCurrent();
  if (!o) return;
  if (o == ui_volSlider) {
    volEdit = !volEdit;         // ENTER na suwaku wlacza / konczy edycje
    nav_highlight();
    return;
  }
  lv_event_send(o, LV_EVENT_CLICKED, NULL);   // jak dotkniecie (moze przebudowac liste)
}

// Gra -> stop; nie gra -> klikniecie zaznaczonej pozycji listy (katalog: wejscie, plik: odtwarzanie).
// Playing -> stop; not playing -> click the selected list item (folder: enter, file: play).
static void navStartOrStop()
{
  if (player_isPlaying()) { player_command(PCMD_STOP); return; }
  // pozycja zaznaczona na liscie - niezaleznie od aktywnego okna
  auto v = listItems();
  if (v.empty()) return;
  listIdx = constrain(listIdx, 0, (int)v.size() - 1);
  lv_event_send(v[listIdx], LV_EVENT_CLICKED, NULL);   // katalog: wejscie, plik: odtwarzanie
}

// Kursor na pierwsza pozycje aktywnej strefy.
// Cursor to the first item of the active zone.
static void navTop()
{
  if (zone == ZONE_PANEL) panelIdx = 0;
  else listIdx = 0;
  nav_highlight();
}

// Wylaczenie: komunikat, stop, zdjecie SYS_EN. Jesli plytka dalej dziala (zasilanie z USB),
// przywraca SYS_EN i pokazuje komunikat.
// Power off: message, stop, SYS_EN low. If the board keeps running (USB power),
// restores SYS_EN and shows a message.
static void powerOff()
{
  ui_toast(LV_SYMBOL_POWER " " TXT_POWER_OFF);
  lv_refr_now(NULL);
  player_command(PCMD_STOP);
  vTaskDelay(pdMS_TO_TICKS(800));
  Serial.println(LOG_POWER_OFF);
  board_setPowerHold(false);
  vTaskDelay(pdMS_TO_TICKS(1500));
  // nadal dzialamy -> zasilanie z USB, wylaczenie niemozliwe
  board_setPowerHold(true);
  ui_toast(LV_SYMBOL_USB " " TXT_USB_POWERED);
}

// Zamienia zdarzenie przycisku na akcje wg przypisania z poczatku pliku.
// W trybie USB tylko "Zakoncz", w edycji glosnosci klik = +/- VOLUME_STEP.
// Turns a button event into an action per the mapping at the top of the file.
// In USB mode only "Finish", when editing volume a click = +/- VOLUME_STEP.
void nav_handleButton(BtnEvt e)
{
  if (ui_usbScreen()) {                       // w trybie USB tylko "Zakoncz"
    if (e == BOOT_LONG || e == PWR_LONG) navEnter();
    else nav_highlight();
    return;
  }
  if (volEdit) {
    switch (e) {
      case BOOT_CLICK: volStep(+VOLUME_STEP); return;
      case PWR_CLICK:  volStep(-VOLUME_STEP); return;
      case BOOT_LONG:  volEdit = false; nav_highlight(); return;   // wyjscie z edycji
      default: volEdit = false; nav_highlight(); break;             // inne: koniec edycji i normalna akcja
    }
  }
  switch (e) {
    case BOOT_CLICK:  navMove(+1); break;
    case PWR_CLICK:   navMove(-1); break;
    case BOOT_DOUBLE:
      zone = zone == ZONE_LIST ? ZONE_PANEL : ZONE_LIST;
      ui_toast(zone == ZONE_LIST ? LV_SYMBOL_LIST " " TXT_ZONE_LIST : LV_SYMBOL_SETTINGS " " TXT_ZONE_PANEL);
      nav_highlight();
      break;
    case PWR_DOUBLE:  navTop(); break;
    case BOOT_LONG:
      if (zone == ZONE_LIST) navStartOrStop();
      else navEnter();                        // kontrolka albo edycja suwaka
      break;
    case PWR_LONG:    navStartOrStop(); break;
    case PWR_VERYLONG: powerOff(); break;
  }
}
