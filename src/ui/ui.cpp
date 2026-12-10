#include <Arduino.h>
#include <vector>
#include "ui/ui.h"
#include "ui/ui_internal.h"
#include "player/player.h"
#include "source/sd_card.h"
#include "source/usb_disk.h"
#include "source/media_files.h"
#include "settings/settings.h"
#include "app_config.h"
#include "app_events.h"

lv_obj_t *ui_list = NULL;
lv_obj_t *ui_volSlider = NULL;

static lv_obj_t *lblPath, *lblNow, *lblInfo, *lblPlayIcon, *lblVol;
static lv_style_t stPlaying;                // odtwarzany plik na liscie

static String currentDir = "/";
static std::vector<String> dirEntries;      // podkatalogi w currentDir
static std::vector<String> fileEntries;     // pliki audio w currentDir

static uint32_t seenMessageGen = 0;         // ostatnio pokazany stan playera
static uint32_t seenTrackGen = 0;

static lv_obj_t *usbOverlay = NULL;
static lv_obj_t *usbExitBtn = NULL;
static lv_obj_t *usbStats = NULL;
static lv_timer_t *usbStatsTimer = NULL;

bool ui_usbScreen() { return usbOverlay != NULL; }
lv_obj_t *ui_usbExitButton() { return usbExitBtn; }

// =====================================================================
// Komunikat (toast)
// =====================================================================
static void toastDone(lv_timer_t *t)
{
  lv_obj_del((lv_obj_t *)t->user_data);
  lv_timer_del(t);
}

void ui_toast(const char *txt)
{
  lv_obj_t *l = lv_label_create(lv_layer_top());
  lv_label_set_text(l, txt);
  lv_obj_set_style_bg_color(l, lv_color_hex(0x2E7D32), 0);
  lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
  lv_obj_set_style_text_color(l, lv_color_white(), 0);
  lv_obj_set_style_text_font(l, &font_pl_16, 0);
  lv_obj_set_style_pad_all(l, 10, 0);
  lv_obj_set_style_radius(l, 8, 0);
  lv_obj_center(l);
  lv_timer_create(toastDone, UI_TOAST_MS, l);
}

// =====================================================================
// Lista katalogow i plikow
// =====================================================================
static void listClicked(lv_event_t *e);

static const char *fileSymbol(const String &n)
{
  MediaFormat f = media_formatOf(n);
  return f == MEDIA_MP3 || f == MEDIA_AAC ? LV_SYMBOL_AUDIO : LV_SYMBOL_FILE;
}

// katalog zapisany w ustawieniach albo "/"
static String startDir()
{
  String d = settings_dir();
  if (d.length() && source_dirExists(d)) return d;
  return "/";
}

// zaznacz na liscie odtwarzany plik
static void markPlaying()
{
  PlayerStatus s;
  player_getStatus(s);
  seenTrackGen = s.trackGen;
  // kolejnosc dzieci listy: [".."], katalogi, pliki
  int off = (currentDir != "/" && source_present() ? 1 : 0) + dirEntries.size();
  uint32_t cnt = lv_obj_get_child_cnt(ui_list);
  for (size_t k = 0; k < fileEntries.size(); k++) {
    if (off + k >= cnt) break;
    lv_obj_t *c = lv_obj_get_child(ui_list, off + k);
    if (s.path[0] && media_joinPath(currentDir, fileEntries[k]) == s.path) lv_obj_add_state(c, LV_STATE_USER_3);
    else lv_obj_clear_state(c, LV_STATE_USER_3);
  }
}

static void showNoCard()
{
  dirEntries.clear();
  fileEntries.clear();
  lv_label_set_text(lblPath, "Brak karty SD");
  lv_obj_clean(ui_list);
  lv_list_add_text(ui_list, "Włóż kartę SD (FAT32)");
  nav_listReset();
}

static void showDir(const String &path)
{
  if (usb_disk_active()) return;
  if (!source_present()) {
    showNoCard();
    return;
  }
  currentDir = path;
  source_listDir(path, dirEntries, fileEntries);

  lv_label_set_text(lblPath, media_displayName(path).c_str());
  lv_obj_clean(ui_list);
  lv_obj_t *b;
  if (path != "/") {
    b = lv_list_add_btn(ui_list, LV_SYMBOL_UP, ".. (w górę)");
    lv_obj_add_event_cb(b, listClicked, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
  }
  for (size_t i = 0; i < dirEntries.size(); i++) {
    b = lv_list_add_btn(ui_list, LV_SYMBOL_DIRECTORY, media_displayName(dirEntries[i]).c_str());
    lv_obj_add_event_cb(b, listClicked, LV_EVENT_CLICKED, (void *)(intptr_t)i);
  }
  for (size_t i = 0; i < fileEntries.size(); i++) {
    b = lv_list_add_btn(ui_list, fileSymbol(fileEntries[i]), media_displayName(fileEntries[i]).c_str());
    lv_obj_add_event_cb(b, listClicked, LV_EVENT_CLICKED, (void *)(intptr_t)(10000 + i));
  }
  if (dirEntries.empty() && fileEntries.empty()) {
    lv_list_add_text(ui_list, "Brak katalogów i plików audio");
  }
  // etykiety w liscie: przewijanie dlugich nazw
  uint32_t cnt = lv_obj_get_child_cnt(ui_list);
  for (uint32_t i = 0; i < cnt; i++) {
    lv_obj_t *child = lv_obj_get_child(ui_list, i);
    lv_obj_t *lbl = lv_obj_get_child(child, 1);
    if (lbl && lv_obj_check_type(lbl, &lv_label_class)) lv_label_set_long_mode(lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
    if (lv_obj_has_flag(child, LV_OBJ_FLAG_CLICKABLE)) {
      lv_obj_add_style(child, &stPlaying, LV_STATE_USER_3);
      nav_styleListItem(child);   // zaznaczenie ma pierwszenstwo
    }
  }
  markPlaying();
  nav_listReset();
}

static void listClicked(lv_event_t *e)
{
  int idx = (int)(intptr_t)lv_event_get_user_data(e);
  if (idx == -1) {
    showDir(media_parentDir(currentDir));
  } else if (idx < 10000) {
    showDir(media_joinPath(currentDir, dirEntries[idx]));
  } else {
    // nowa playlista = wszystkie pliki audio z biezacego katalogu
    std::vector<String> pl;
    for (auto &n : fileEntries) pl.push_back(media_joinPath(currentDir, n));
    player_play(std::move(pl), idx - 10000);
  }
}

// =====================================================================
// Panel sterowania
// =====================================================================
static void ctrlClicked(lv_event_t *e)
{
  player_command((PlayerCmd)(intptr_t)lv_event_get_user_data(e));
}

static void volChanged(lv_event_t *e)
{
  int v = lv_slider_get_value(lv_event_get_target(e));
  player_setVolume(v);
  lv_label_set_text_fmt(lblVol, LV_SYMBOL_VOLUME_MAX " %d", v);
}

// przycisk "Zapisz": glosnosc zawsze, katalog tylko przy wlozonej karcie
static void saveClicked(lv_event_t *e)
{
  int vol = player_volume();
  settings_saveVolume(vol);
  if (source_present()) {
    settings_saveDir(currentDir);
    Serial.printf("Zapisano: glosnosc %d, katalog %s\n", vol, currentDir.c_str());
    ui_toast(LV_SYMBOL_OK " Zapisano głośność i katalog");
  } else {
    Serial.printf("Zapisano: glosnosc %d (bez katalogu - brak karty)\n", vol);
    ui_toast(LV_SYMBOL_OK " Zapisano głośność (brak karty SD)");
  }
}

// =====================================================================
// Tryb pendrive (nakladka)
// =====================================================================
static void usbLeave();
static void usbExitClicked(lv_event_t *e) { usbLeave(); }

// co USB_STATS_PERIOD_MS: ilosc danych i predkosc (Serial + ekran)
static void usbStatsTick(lv_timer_t *t)
{
  static uint32_t lastMs = 0, lastBytes = 0;
  if (!t->user_data) {                   // pierwsze wywolanie po wejsciu w tryb USB
    t->user_data = (void *)1;
    lastMs = 0;
    lastBytes = 0;
  }
  uint32_t rd, wr;
  usb_disk_stats(rd, wr);
  uint32_t now = millis();
  uint32_t total = rd + wr;
  uint32_t kbs = lastMs ? (uint32_t)((uint64_t)(total - lastBytes) * 1000 / 1024 / (now - lastMs)) : 0;
  lastMs = now;
  lastBytes = total;
  Serial.printf("USB: odczyt %u KB, zapis %u KB, %u KB/s\n", (unsigned)(rd / 1024), (unsigned)(wr / 1024), (unsigned)kbs);
  if (usbStats)
    lv_label_set_text_fmt(usbStats, "Odczyt %u MB, zapis %u MB, %u KB/s", (unsigned)(rd >> 20), (unsigned)(wr >> 20), (unsigned)kbs);
}

static void usbEnter()
{
  switch (usb_disk_enter()) {
    case USB_ENTER_NO_CARD:    ui_toast(LV_SYMBOL_WARNING " Brak karty SD"); return;
    case USB_ENTER_CARD_ERROR: ui_toast(LV_SYMBOL_WARNING " Błąd inicjalizacji karty"); return;
    case USB_ENTER_OK: break;
  }
  if (usbOverlay) return;
  lv_label_set_text(lblNow, "Tryb USB");

  // ukryj glowny ekran: przewijane etykiety pod nakladka wymuszalyby ciagle odswiezanie
  lv_obj_add_flag(lv_scr_act(), LV_OBJ_FLAG_HIDDEN);

  usbOverlay = lv_obj_create(lv_layer_top());
  lv_obj_set_size(usbOverlay, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_color(usbOverlay, lv_color_hex(0x0D2538), 0);
  lv_obj_set_style_bg_opa(usbOverlay, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(usbOverlay, 0, 0);
  lv_obj_set_style_radius(usbOverlay, 0, 0);
  lv_obj_add_flag(usbOverlay, LV_OBJ_FLAG_CLICKABLE);   // blokuje dotyk elementow pod spodem
  lv_obj_clear_flag(usbOverlay, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *l = lv_label_create(usbOverlay);
  lv_obj_set_style_text_font(l, &font_pl_16, 0);
  lv_obj_set_style_text_color(l, lv_color_white(), 0);
  lv_label_set_text(l, LV_SYMBOL_USB "  Tryb USB – nie wyjmuj karty\n"
                       "Karta SD jest widoczna w komputerze jako dysk.\n"
                       "Przed zakończeniem wysuń dysk w komputerze.");
  lv_obj_align(l, LV_ALIGN_LEFT_MID, 10, -14);

  usbStats = lv_label_create(usbOverlay);
  lv_obj_set_style_text_color(usbStats, lv_color_hex(0x80C0FF), 0);
  lv_label_set_text(usbStats, "");
  lv_obj_align(usbStats, LV_ALIGN_BOTTOM_LEFT, 10, -6);

  lv_obj_t *b = lv_btn_create(usbOverlay);
  lv_obj_set_size(b, 130, 50);
  lv_obj_align(b, LV_ALIGN_RIGHT_MID, -10, 0);
  lv_obj_t *bl = lv_label_create(b);
  lv_obj_set_style_text_font(bl, &font_pl_16, 0);
  lv_label_set_text(bl, LV_SYMBOL_CLOSE " Zakończ");
  lv_obj_center(bl);
  lv_obj_add_event_cb(b, usbExitClicked, LV_EVENT_CLICKED, NULL);
  nav_style(b);
  usbExitBtn = b;
  usbStatsTimer = lv_timer_create(usbStatsTick, USB_STATS_PERIOD_MS, NULL);
  nav_usbEntered();
}

static void usbLeave()
{
  if (!usb_disk_active()) return;
  bool ok = usb_disk_exit();
  String dir = "/";
  if (ok) dir = source_dirExists(currentDir) ? currentDir : startDir();
  if (usbStatsTimer) { lv_timer_del(usbStatsTimer); usbStatsTimer = NULL; }
  if (usbOverlay) { lv_obj_del(usbOverlay); usbOverlay = NULL; usbStats = NULL; }
  usbExitBtn = NULL;
  nav_usbLeft();
  lv_obj_clear_flag(lv_scr_act(), LV_OBJ_FLAG_HIDDEN);
  lv_label_set_text(lblNow, ok ? "Wybierz plik" : "Brak karty SD");
  showDir(dir);
  nav_highlight();   // przywroc podswietlenie w aktywnej strefie (lista albo panel)
}

static void usbClicked(lv_event_t *e) { usbEnter(); }

// =====================================================================
// Obsluga zdarzen (timer LVGL - wszystkie zmiany ekranu w watku LVGL)
// =====================================================================
static void onPlayerEvent(EventType type)
{
  PlayerStatus s;
  player_getStatus(s);
  if (s.messageGen != seenMessageGen) {
    seenMessageGen = s.messageGen;
    lv_label_set_text(lblNow, s.message);
  }
  if (s.trackGen != seenTrackGen) markPlaying();

  static int lastIcon = -1;
  int icon = (s.playing && !s.paused) ? 1 : 0;
  if (icon != lastIcon) {
    lv_label_set_text(lblPlayIcon, icon ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    lastIcon = icon;
  }
  if (!s.playing) {
    lv_label_set_text(lblInfo, "");
    return;
  }
  uint32_t t = s.posSec;
  if (s.totalSec)
    lv_label_set_text_fmt(lblInfo, "%s  %u:%02u / %u:%02u  %u Hz", s.format, (unsigned)(t / 60), (unsigned)(t % 60),
                          (unsigned)(s.totalSec / 60), (unsigned)(s.totalSec % 60), (unsigned)s.sampleRate);
  else
    lv_label_set_text_fmt(lblInfo, "%s  %u:%02u  %u Hz", s.format, (unsigned)(t / 60), (unsigned)(t % 60), (unsigned)s.sampleRate);
}

static void eventTimer(lv_timer_t *t)
{
  AppEvent e;
  while (events_receive(e)) {
    switch (e.type) {
      case EV_BUTTON:
        nav_handleButton((BtnEvt)e.arg);
        break;
      case EV_PLAYER_TRACK:
      case EV_PLAYER_STATE:
      case EV_PLAYER_TIME:
      case EV_PLAYER_MSG:
        onPlayerEvent(e.type);
        break;
      case EV_CARD_INSERTED:
        if (ui_usbScreen()) break;
        lv_label_set_text(lblNow, "Wybierz plik");
        showDir(startDir());
        break;
      case EV_CARD_REMOVED:
        if (ui_usbScreen()) break;
        lv_label_set_text(lblNow, "Brak karty SD");
        showNoCard();
        break;
      case EV_USB_EJECT:
        usbLeave();
        break;
    }
  }
}

// =====================================================================
// Budowa ekranu
// =====================================================================
static lv_obj_t *makeBtn(lv_obj_t *parent, const char *sym, lv_obj_t **lblOut = nullptr)
{
  lv_obj_t *b = lv_btn_create(parent);
  lv_obj_set_size(b, 40, 44);
  lv_obj_set_style_pad_all(b, 0, 0);
  lv_obj_t *l = lv_label_create(b);
  lv_label_set_text(l, sym);
  lv_obj_center(l);
  if (lblOut) *lblOut = l;
  nav_addPanel(b);
  return b;
}

static lv_obj_t *makeCtrlBtn(lv_obj_t *parent, const char *sym, PlayerCmd cmd, lv_obj_t **lblOut = nullptr)
{
  lv_obj_t *b = makeBtn(parent, sym, lblOut);
  lv_obj_add_event_cb(b, ctrlClicked, LV_EVENT_CLICKED, (void *)(intptr_t)cmd);
  return b;
}

static lv_obj_t *makeColumn(lv_obj_t *parent)
{
  lv_obj_t *c = lv_obj_create(parent);
  lv_obj_remove_style_all(c);
  lv_obj_set_height(c, lv_pct(100));
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(c, 4, 0);
  return c;
}

static void buildUi()
{
  lv_obj_t *scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x101418), 0);
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_all(scr, 4, 0);
  lv_obj_set_style_pad_column(scr, 6, 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  // ---- lewa kolumna: sciezka + lista ----
  lv_obj_t *left = makeColumn(scr);
  lv_obj_set_flex_grow(left, 1);

  lblPath = lv_label_create(left);
  lv_obj_set_width(lblPath, lv_pct(100));
  lv_label_set_long_mode(lblPath, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_style_text_color(lblPath, lv_color_hex(0xFFC040), 0);
  lv_label_set_text(lblPath, "/");

  ui_list = lv_list_create(left);
  lv_obj_set_width(ui_list, lv_pct(100));
  lv_obj_set_flex_grow(ui_list, 1);
  lv_obj_set_style_text_font(ui_list, &font_pl_16, 0);

  // ---- prawa kolumna: utwor, info, przyciski, glosnosc ----
  lv_obj_t *right = makeColumn(scr);
  lv_obj_set_width(right, 230);
  lv_obj_set_flex_align(right, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

  lblNow = lv_label_create(right);
  lv_obj_set_width(lblNow, lv_pct(100));
  lv_label_set_long_mode(lblNow, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_style_text_color(lblNow, lv_color_white(), 0);
  lv_obj_set_style_text_font(lblNow, &font_pl_16, 0);
  lv_label_set_text(lblNow, "Wybierz plik");

  lblInfo = lv_label_create(right);
  lv_obj_set_width(lblInfo, lv_pct(100));
  lv_obj_set_style_text_color(lblInfo, lv_color_hex(0x80C0FF), 0);
  lv_label_set_text(lblInfo, "");

  lv_obj_t *row = lv_obj_create(right);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, lv_pct(100), 46);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  makeCtrlBtn(row, LV_SYMBOL_PREV, PCMD_PREV);
  makeCtrlBtn(row, LV_SYMBOL_PLAY, PCMD_TOGGLE, &lblPlayIcon);
  makeCtrlBtn(row, LV_SYMBOL_STOP, PCMD_STOP);
  makeCtrlBtn(row, LV_SYMBOL_NEXT, PCMD_NEXT);

  lv_obj_t *bs = makeBtn(row, LV_SYMBOL_SAVE);   // zapis ustawien
  lv_obj_set_style_bg_color(bs, lv_color_hex(0x2E7D32), 0);
  lv_obj_add_event_cb(bs, saveClicked, LV_EVENT_CLICKED, NULL);

  lv_obj_t *volRow = lv_obj_create(right);
  lv_obj_remove_style_all(volRow);
  lv_obj_set_size(volRow, lv_pct(100), 24);
  lv_obj_set_flex_flow(volRow, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(volRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(volRow, 8, 0);
  lv_obj_set_style_pad_hor(volRow, 6, 0);

  int volume = player_volume();
  lblVol = lv_label_create(volRow);
  lv_obj_set_width(lblVol, 50);
  lv_obj_set_style_text_color(lblVol, lv_color_white(), 0);
  lv_label_set_text_fmt(lblVol, LV_SYMBOL_VOLUME_MAX " %d", volume);

  ui_volSlider = lv_slider_create(volRow);
  // stala szerokosc (~90% wolnego miejsca): galka suwaka na 100% nie nachodzi na przycisk USB
  lv_obj_set_width(ui_volSlider, 96);
  lv_slider_set_range(ui_volSlider, 0, 100);
  lv_slider_set_value(ui_volSlider, volume, LV_ANIM_OFF);
  lv_obj_add_event_cb(ui_volSlider, volChanged, LV_EVENT_VALUE_CHANGED, NULL);
  nav_addPanel(ui_volSlider);

  // pusty element rozpychajacy: przycisk USB zostaje przy prawej krawedzi
  lv_obj_t *spacer = lv_obj_create(volRow);
  lv_obj_remove_style_all(spacer);
  lv_obj_set_height(spacer, 1);
  lv_obj_set_flex_grow(spacer, 1);

  lv_obj_t *bu = lv_btn_create(volRow);   // tryb pendrive
  lv_obj_set_size(bu, 44, 24);
  lv_obj_set_style_pad_all(bu, 0, 0);
  lv_obj_set_style_bg_color(bu, lv_color_hex(0x6A1B9A), 0);
  lv_obj_t *lu = lv_label_create(bu);
  lv_label_set_text(lu, LV_SYMBOL_USB);
  lv_obj_center(lu);
  lv_obj_add_event_cb(bu, usbClicked, LV_EVENT_CLICKED, NULL);
  nav_addPanel(bu);
}

void ui_init()
{
  nav_initStyles();
  lv_style_init(&stPlaying);
  lv_style_set_text_color(&stPlaying, lv_color_hex(0x00A040));   // zielony tekst (inny niz zaznaczenie)
  buildUi();
  showDir(source_present() ? startDir() : String("/"));   // przy braku karty pokazuje "Brak karty SD"
  lv_timer_create(eventTimer, UI_EVENT_PERIOD_MS, NULL);
}
