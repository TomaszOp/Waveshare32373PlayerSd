// Odtwarzacz audio z karty SD dla Waveshare ESP32-S3-Touch-LCD-3.49 (V2, SKU 32373)
// - ekran poziomy 640x172: lista katalogow/plikow po lewej, sterowanie po prawej
// - formaty: MP3 i AAC (dekoder Helix), FLAC i WAV (dr_flac / dr_wav)
// - pauza, stop, poprzedni/nastepny, glosnosc, czas odtwarzania
// - zapis ustawien (glosnosc, katalog) w NVS i przywracanie przy starcie
// - programowe wykrywanie wlozenia/wyjecia karty (plytka nie ma pinu detekcji)
// - tryb pendrive: karta SD udostepniona komputerowi przez USB (MSC), na wylacznosc
// - pelna obsluga przyciskami BOOT i PWR (nawigacja po liscie i panelu, glosnosc, wylaczanie)
// - wersja jezykowa PL / EN wybierana przy kompilacji (lang/strings.h)
// Ten plik zawiera tylko kolejnosc inicjalizacji modulow. Opis modulow: ARCHITEKTURA.md.
//
// SD card audio player for the Waveshare ESP32-S3-Touch-LCD-3.49 (V2, SKU 32373)
// - landscape 640x172 screen: folder/file list on the left, controls on the right
// - formats: MP3 and AAC (Helix decoder), FLAC and WAV (dr_flac / dr_wav)
// - pause, stop, previous/next, volume, playback time
// - settings (volume, folder) saved in NVS and restored at start
// - software detection of card insert/remove (the board has no detect pin)
// - flash-drive mode: the SD card shared with a computer over USB (MSC), exclusively
// - full control with the BOOT and PWR buttons (list and panel navigation, volume, power off)
// - PL / EN language chosen at build time (lang/strings.h)
// This file only holds the module init order. Module description: ARCHITEKTURA.md.
//
// Moduly / Modules (src/):
//   app_config.h   piny i stale / pins and constants
//   app_events.*   kolejka zdarzen do UI / event queue to the UI
//   lang/          napisy PL/EN / PL/EN texts
//   board/         I2C, TCA9554, zasilanie / power
//   settings/      ustawienia w NVS / settings in NVS
//   player/        odtwarzacz (centralny) / player (central): audio task, decoders, codec
//   source/        karta SD, katalogi, tryb USB / SD card, folders, USB mode
//   io/            przyciski BOOT i PWR / BOOT and PWR buttons
//   ui/            ekran i dotyk (LVGL), nawigacja / display and touch (LVGL), navigation
// Sterowniki ekranu, dotyku, TCA9554 i kodeka ES8311 pochodza z przykladow Waveshare.
// Display, touch, TCA9554 and ES8311 codec drivers come from the Waveshare examples.

#include <Arduino.h>
#include "app_events.h"
#include "board/board.h"
#include "settings/settings.h"
#include "source/sd_card.h"
#include "source/usb_disk.h"
#include "player/player.h"
#include "io/buttons.h"
#include "ui/ui.h"
#include "lvgl_port.h"

// Start programu: inicjalizacja modulow w kolejnosci zaleznosci, na koncu start watkow.
// Program start: module init in dependency order, the tasks are started last.
void setup()
{
  Serial.begin(115200);
  events_init();      // kolejka musi istniec, zanim ktokolwiek wysle zdarzenie
  usb_disk_init();    // interfejs MSC w deskryptorze od startu, bez nosnika
  settings_init();

  board_init();
  lvgl_port_init();
  player_init(settings_volume());   // kodek z zapisana glosnoscia
  source_init();                    // pierwsze montowanie karty

  if (lvgl_lock(-1)) {
    ui_init();
    lvgl_unlock();
  }
  buttons_init();
  player_start();
  source_startDetect();
}

// Petla Arduino nie jest uzywana - cala praca dzieje sie w watkach FreeRTOS i LVGL.
// The Arduino loop is not used - all work happens in FreeRTOS and LVGL tasks.
void loop()
{
  vTaskDelay(pdMS_TO_TICKS(1000));
}
