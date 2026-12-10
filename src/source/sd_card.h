// Zrodlo muzyki: karta SD (SD_MMC + FATFS).
// - montowanie i programowe wykrywanie wlozenia/wyjecia karty (watek co SD_DETECT_PERIOD_MS),
//   wynik jako zdarzenia EV_CARD_INSERTED / EV_CARD_REMOVED
// - blokada karty: kazdy dostep do karty (watek audio, UI, wykrywanie, tryb USB) idzie pod nia.
//   Kolejnosc blokad: najpierw lvgl_lock, potem source_lock. Watek audio nie bierze lvgl_lock wcale.
// - listowanie katalogow
#ifndef SD_CARD_H
#define SD_CARD_H

#include <Arduino.h>
#include <FS.h>
#include <vector>

void source_init();           // blokada, wyciszenie logow sdmmc, pierwsze montowanie
void source_startDetect();    // start watku wykrywania karty

bool source_present();        // karta zamontowana (FATFS dostepny)
bool source_waiting();        // watek wykrywania czeka na blokade -> watek audio powinien ustapic

void source_lock();
void source_unlock();

// Wolane pod source_lock tuz przed odmontowaniem karty (wyjecie, tryb USB), zeby wlasciciel
// otwartych plikow (player) zdazyl je zamknac. Modul source nie zna playera.
void source_setUnmountCallback(void (*cb)());

File source_openFile(const String &path);   // wolac pod source_lock

// same biora blokade
bool source_dirExists(const String &path);
// podkatalogi i pliki audio z katalogu, posortowane bez wielkosci liter (pomija ukryte)
bool source_listDir(const String &path, std::vector<String> &dirs, std::vector<String> &files);

// dla trybu USB (usb_disk.cpp), wolane pod source_lock
bool source_mountLocked();
void source_unmountLocked();

#endif
