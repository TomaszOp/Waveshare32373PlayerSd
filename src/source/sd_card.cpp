// Modul source / sd_card - implementacja (opis w sd_card.h).
// source module / sd_card - implementation (see sd_card.h).

#include "source/sd_card.h"
#include "source/usb_disk.h"
#include "source/media_files.h"
#include "app_config.h"
#include "app_events.h"
#include "lang/strings.h"
#include <SD_MMC.h>
#include <algorithm>

static SemaphoreHandle_t sdMutex;
static volatile bool sdPresent = false;
static volatile bool sdWaiting = false;
static void (*unmountCb)() = NULL;

// Blokada karty i proste odczyty stanu.
// Card lock and simple state getters.
void source_lock() { xSemaphoreTake(sdMutex, portMAX_DELAY); }
void source_unlock() { xSemaphoreGive(sdMutex); }
bool source_present() { return sdPresent; }
bool source_waiting() { return sdWaiting; }
void source_setUnmountCallback(void (*cb)()) { unmountCb = cb; }

// Ustawia piny SD_MMC i montuje FATFS w trybie 1-bit; zapamietuje wynik w sdPresent.
// Sets the SD_MMC pins and mounts FATFS in 1-bit mode; stores the result in sdPresent.
bool source_mountLocked()
{
  SD_MMC.setPins(SD_CLK_PIN, SD_CMD_PIN, SD_D0_PIN);
  sdPresent = SD_MMC.begin(SD_MOUNT_POINT, true);   // tryb 1-bit
  return sdPresent;
}

// Callback (player zamyka pliki), odmontowanie, sdPresent = false.
// Callback (player closes files), unmount, sdPresent = false.
void source_unmountLocked()
{
  if (unmountCb) unmountCb();
  SD_MMC.end();
  sdPresent = false;
}

// Otwiera plik przez SD_MMC.
// Opens a file through SD_MMC.
File source_openFile(const String &path)
{
  return SD_MMC.open(path);
}

// Sprawdza katalog bez brania blokady (wolajacy juz ja ma).
// Checks a folder without taking the lock (the caller already has it).
static bool dirExistsLocked(const String &path)
{
  File d = SD_MMC.open(path);
  bool ok = d && d.isDirectory();
  if (d) d.close();
  return ok;
}

// Bierze blokade i sprawdza katalog; w trybie USB albo bez karty zwraca false.
// Takes the lock and checks the folder; returns false in USB mode or without a card.
bool source_dirExists(const String &path)
{
  if (!sdPresent || usb_disk_active()) return false;
  source_lock();
  bool ok = sdPresent && dirExistsLocked(path);
  source_unlock();
  return ok;
}

// Czyta katalog pod blokada, potem sortuje (juz bez blokady).
// Reads the folder under the lock, then sorts (without the lock).
bool source_listDir(const String &path, std::vector<String> &dirs, std::vector<String> &files)
{
  dirs.clear();
  files.clear();
  if (!sdPresent || usb_disk_active()) return false;
  source_lock();
  File dir = SD_MMC.open(path);
  bool ok = dir && dir.isDirectory();
  if (ok) {
    File e;
    while ((e = dir.openNextFile()) && (dirs.size() + files.size()) < DIR_MAX_ENTRIES) {
      String n = media_baseName(String(e.name()));
      if (!n.startsWith(".")) {
        if (e.isDirectory()) dirs.push_back(n);
        else if (media_formatOf(n) != MEDIA_NONE) files.push_back(n);
      }
      e.close();
    }
  }
  if (dir) dir.close();
  source_unlock();
  auto ci = [](const String &a, const String &b) { return strcasecmp(a.c_str(), b.c_str()) < 0; };
  std::sort(dirs.begin(), dirs.end(), ci);
  std::sort(files.begin(), files.end(), ci);
  return ok;
}

// Mutex, wyciszenie logow sdmmc, pierwsze montowanie.
// Mutex, silencing sdmmc logs, first mount.
void source_init()
{
  sdMutex = xSemaphoreCreateMutex();
  // proby montowania co 1 s przy braku karty nie powinny zasmiecac konsoli
  esp_log_level_set("vfs_fat_sdmmc", ESP_LOG_NONE);
  esp_log_level_set("sdmmc_common", ESP_LOG_NONE);
  esp_log_level_set("sdmmc_sd", ESP_LOG_NONE);
  esp_log_level_set("sdmmc_req", ESP_LOG_NONE);
  esp_log_level_set("sdmmc_cmd", ESP_LOG_NONE);
  esp_log_level_set("sdmmc_init", ESP_LOG_NONE);

  source_lock();
  source_mountLocked();
  source_unlock();
  Serial.printf(LOG_SD_STATUS, sdPresent ? LOG_OK : LOG_MISSING);
}

// Watek wykrywania karty (brak pinu CD). Co SD_DETECT_PERIOD_MS: przy karcie odczyt sektora 0
// (cardType() nie zauwaza wyjecia), przy bledzie odmontowanie i EV_CARD_REMOVED; bez karty proba
// montowania i EV_CARD_INSERTED. W trybie USB nic nie robi.
// Card detection task (no CD pin). Every SD_DETECT_PERIOD_MS: with a card, reads sector 0
// (cardType() does not notice removal), on error unmounts and posts EV_CARD_REMOVED; without a card
// tries to mount and posts EV_CARD_INSERTED. Does nothing in USB mode.
static void sdTask(void *arg)
{
  static uint8_t sector[512];
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(SD_DETECT_PERIOD_MS));
    if (usb_disk_active()) continue;   // karta nalezy teraz do komputera
    if (sdPresent) {
      // prawdziwy odczyt sektora 0 - cardType() nie zauwaza wyjecia karty
      sdWaiting = true;
      source_lock();
      sdWaiting = false;
      if (usb_disk_active()) { source_unlock(); continue; }
      bool ok = SD_MMC.readRAW(sector, 0);
      if (!ok) source_unmountLocked();
      source_unlock();
      if (!ok) {
        Serial.println(LOG_SD_REMOVED);
        events_post(EV_CARD_REMOVED);
      }
    } else {
      source_lock();
      if (usb_disk_active()) { source_unlock(); continue; }
      bool ok = source_mountLocked();
      source_unlock();
      if (ok) {
        Serial.println(LOG_SD_INSERTED);
        events_post(EV_CARD_INSERTED);
      }
    }
  }
}

// Uruchamia watek sdTask.
// Starts the sdTask task.
void source_startDetect()
{
  xTaskCreatePinnedToCore(sdTask, "sd_detect", SD_TASK_STACK, NULL, SD_TASK_PRIO, NULL, APP_CORE);
}
