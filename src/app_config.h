// Konfiguracja programu: piny, czasy, rozmiary buforow, watki FreeRTOS, klucze ustawien.
// Wszystkie stale odtwarzacza sa w tym jednym pliku - zmiana pinu albo czasu nie wymaga szukania w kodzie.
// Piny ekranu, dotyku i ekspandera TCA9554 sa w user_config.h (plik z przykladow Waveshare).
//
// Program configuration: pins, timings, buffer sizes, FreeRTOS tasks, settings keys.
// All player constants live in this one file - changing a pin or a timing needs no searching in the code.
// Display, touch and TCA9554 expander pins are in user_config.h (file from the Waveshare examples).
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include "driver/gpio.h"
#include "user_config.h"

// ---- Karta SD (SDMMC 1-bit, wg schematu V2) / SD card (SDMMC 1-bit, per V2 schematic) ----
#define SD_CLK_PIN 41
#define SD_CMD_PIN 39
#define SD_D0_PIN  40
#define SD_MOUNT_POINT        "/sdcard"
#define SD_DETECT_PERIOD_MS   1000      // brak pinu CD -> sprawdzanie programowe / no CD pin -> polled in software
#define DIR_MAX_ENTRIES       400       // maks. pozycji z katalogu / max entries read from a folder

// ---- Tryb pendrive (USB MSC) / USB flash-drive mode (USB MSC) ----
#define USB_MSC_BUF           4096      // = CONFIG_TINYUSB_MSC_BUFSIZE (Arduino-ESP32 3.3)
#define USB_MSC_VENDOR        "ESP32"
#define USB_MSC_PRODUCT       "SD Player"
#define USB_MSC_REVISION      "1.0"
#define USB_STATS_PERIOD_MS   2000      // odswiezanie licznika transferu / transfer counter refresh

// ---- Przyciski (aktywne stanem niskim) / Buttons (active low) ----
#define BTN_BOOT_PIN          GPIO_NUM_0
#define BTN_PWR_PIN           EXAMPLE_PIN_NUM_SYS_OUT   // GPIO16
#define BTN_POLL_MS           5         // okres odczytu / polling period
#define BTN_DEBOUNCE_MS       20        // eliminacja drgan / debounce time
#define BTN_DOUBLE_MS         300       // maks. odstep klikow dwukliku / max gap of a double click
#define BTN_BOOT_LONG_MS      700       // BOOT: przytrzymanie / BOOT: long press
#define BTN_PWR_LONG_MS       1000      // PWR: dlugie 1-3 s (przy puszczeniu) / PWR: long 1-3 s (on release)
#define BTN_PWR_VERYLONG_MS   3000      // PWR: wylaczenie / PWR: power off

// ---- Audio ----
#define AUDIO_DEFAULT_VOLUME  70        // glosnosc bez zapisanych ustawien / volume without saved settings
#define AUDIO_DEFAULT_RATE    44100     // czestotliwosc kodeka po starcie / codec sample rate at start
#define VOLUME_STEP           5         // krok glosnosci przyciskami / volume step with buttons

// ---- Watki FreeRTOS (rdzen 1) / FreeRTOS tasks (core 1) ----
#define APP_CORE              1
#define AUDIO_TASK_STACK      (24 * 1024)   // FLAC potrzebuje wiecej stosu / FLAC needs a bigger stack
#define AUDIO_TASK_PRIO       5
#define SD_TASK_STACK         (6 * 1024)
#define SD_TASK_PRIO          2
#define BTN_TASK_STACK        (3 * 1024)
#define BTN_TASK_PRIO         3

// ---- Zdarzenia i UI / Events and UI ----
#define EVENT_QUEUE_LEN       32        // dlugosc kolejki zdarzen / event queue length
#define UI_EVENT_PERIOD_MS    20        // co ile UI odbiera zdarzenia / how often the UI reads events
#define UI_TOAST_MS           1500      // czas komunikatu na ekranie / on-screen message time

// ---- Ustawienia (NVS) / Settings (NVS) ----
#define NVS_NAMESPACE         "player"
#define NVS_KEY_VOLUME        "vol"
#define NVS_KEY_DIR           "dir"

#endif
