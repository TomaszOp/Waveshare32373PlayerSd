// Konfiguracja odtwarzacza: piny, czasy, rozmiary buforow, watki, klucze ustawien.
// Piny ekranu, dotyku i ekspandera TCA9554 sa w user_config.h (plik z przykladow Waveshare).
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include "driver/gpio.h"
#include "user_config.h"

// ---- Karta SD (SDMMC 1-bit, wg schematu V2) ----
#define SD_CLK_PIN 41
#define SD_CMD_PIN 39
#define SD_D0_PIN  40
#define SD_MOUNT_POINT        "/sdcard"
#define SD_DETECT_PERIOD_MS   1000      // plytka nie ma pinu CD -> sprawdzanie programowe
#define DIR_MAX_ENTRIES       400       // maks. liczba pozycji wczytywanych z katalogu

// ---- Tryb pendrive (USB MSC) ----
#define USB_MSC_BUF           4096      // = CONFIG_TINYUSB_MSC_BUFSIZE w Arduino-ESP32 3.3
#define USB_MSC_VENDOR        "ESP32"
#define USB_MSC_PRODUCT       "SD Player"
#define USB_MSC_REVISION      "1.0"
#define USB_STATS_PERIOD_MS   2000      // odswiezanie licznika transferu

// ---- Przyciski (oba aktywne stanem niskim) ----
#define BTN_BOOT_PIN          GPIO_NUM_0
#define BTN_PWR_PIN           EXAMPLE_PIN_NUM_SYS_OUT   // GPIO16
#define BTN_POLL_MS           5
#define BTN_DEBOUNCE_MS       20
#define BTN_DOUBLE_MS         300       // odstep miedzy klikami dwukliku
#define BTN_BOOT_LONG_MS      700       // BOOT: przytrzymanie
#define BTN_PWR_LONG_MS       1000      // PWR: dlugie (1-3 s, liczone przy puszczeniu)
#define BTN_PWR_VERYLONG_MS   3000      // PWR: wylaczenie

// ---- Audio ----
#define AUDIO_DEFAULT_VOLUME  70
#define AUDIO_DEFAULT_RATE    44100
#define VOLUME_STEP           5         // krok glosnosci przyciskami

// ---- Watki FreeRTOS (wszystkie na rdzeniu 1) ----
#define APP_CORE              1
#define AUDIO_TASK_STACK      (24 * 1024)   // FLAC potrzebuje wiecej stosu niz MP3
#define AUDIO_TASK_PRIO       5
#define SD_TASK_STACK         (6 * 1024)
#define SD_TASK_PRIO          2
#define BTN_TASK_STACK        (3 * 1024)
#define BTN_TASK_PRIO         3

// ---- Zdarzenia ----
#define EVENT_QUEUE_LEN       32
#define UI_EVENT_PERIOD_MS    20        // co ile UI odbiera zdarzenia
#define UI_TOAST_MS           1500

// ---- Ustawienia (NVS) ----
#define NVS_NAMESPACE         "player"
#define NVS_KEY_VOLUME        "vol"
#define NVS_KEY_DIR           "dir"

#endif
