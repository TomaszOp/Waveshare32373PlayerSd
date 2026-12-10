// Odtwarzacz audio z karty SD dla Waveshare ESP32-S3-Touch-LCD-3.49 (V2, SKU 32373)
// - ekran poziomy 640x172: lista katalogow/plikow po lewej, sterowanie po prawej
// - formaty: MP3 i AAC (dekoder Helix), FLAC i WAV (dr_flac / dr_wav)
// - pauza, stop, poprzedni/nastepny, glosnosc, czas odtwarzania
// - zapis ustawien (glosnosc, katalog) w NVS i przywracanie przy starcie
// - programowe wykrywanie wlozenia/wyjecia karty (plytka nie ma pinu detekcji)
// - tryb pendrive: karta SD udostepniona komputerowi przez USB (MSC), na wylacznosc
// - pelna obsluga przyciskami BOOT i PWR (nawigacja po liscie i panelu, glosnosc, wylaczanie)
//
// Moduly (src/):
//   app_config.h   piny i stale            app_events.*   kolejka zdarzen do UI
//   board/         I2C, TCA9554, zasilanie  settings/      ustawienia w NVS
//   player/        odtwarzacz (centralny): watek audio, dekodery, kodek
//   source/        karta SD, listowanie katalogow, tryb pendrive USB
//   io/            przyciski BOOT i PWR
//   ui/            ekran i dotyk (LVGL), nawigacja przyciskami
// Sterowniki ekranu, dotyku, TCA9554 i kodeka ES8311 pochodza z przykladow Waveshare.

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

void loop()
{
  vTaskDelay(pdMS_TO_TICKS(1000));
}
