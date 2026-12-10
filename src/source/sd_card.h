// Modul source / sd_card - zrodlo muzyki: karta SD (SD_MMC + FATFS).
// - montowanie i programowe wykrywanie wlozenia/wyjecia karty (wlasny watek co SD_DETECT_PERIOD_MS),
//   wynik wysylany jako zdarzenia EV_CARD_INSERTED / EV_CARD_REMOVED
// - blokada karty: kazdy dostep do karty (watek audio, UI, wykrywanie, tryb USB) idzie pod nia.
//   Kolejnosc blokad: najpierw lvgl_lock, potem source_lock. Watek audio nie bierze lvgl_lock wcale.
// - listowanie katalogow i otwieranie plikow
//
// source module / sd_card - music source: the SD card (SD_MMC + FATFS).
// - mounting and software detection of card insert/remove (own task every SD_DETECT_PERIOD_MS),
//   the result is posted as EV_CARD_INSERTED / EV_CARD_REMOVED events
// - card lock: every card access (audio task, UI, detection, USB mode) goes under it.
//   Lock order: lvgl_lock first, then source_lock. The audio task never takes lvgl_lock.
// - directory listing and opening files
#ifndef SD_CARD_H
#define SD_CARD_H

#include <Arduino.h>
#include <FS.h>
#include <vector>

// Tworzy blokade, wycisza logi sterownika sdmmc (proby montowania co 1 s) i probuje zamontowac karte.
// Creates the lock, silences sdmmc driver logs (mount attempts every 1 s) and tries to mount the card.
void source_init();

// Uruchamia watek wykrywania karty. Wolac na koncu setup(), gdy UI juz odbiera zdarzenia.
// Starts the card detection task. Call at the end of setup(), when the UI already receives events.
void source_startDetect();

// true = karta zamontowana (FATFS dostepny). / true = card mounted (FATFS available).
bool source_present();

// true = watek wykrywania czeka na blokade - watek audio (wyzszy priorytet) powinien ustapic.
// true = the detection task waits for the lock - the audio task (higher priority) should yield.
bool source_waiting();

// Blokada karty: bierze / oddaje mutex. Czeka bez limitu czasu.
// Card lock: takes / gives the mutex. Waits without a timeout.
void source_lock();
void source_unlock();

// Rejestruje funkcje wolana pod source_lock tuz przed odmontowaniem karty (wyjecie, tryb USB),
// zeby wlasciciel otwartych plikow (player) zdazyl je zamknac. Modul source nie zna playera.
// Registers a function called under source_lock right before the card is unmounted (removal, USB mode),
// so the owner of open files (player) can close them. The source module does not know the player.
void source_setUnmountCallback(void (*cb)());

// Otwiera plik z karty. Wolac pod source_lock.
// Opens a file on the card. Call under source_lock.
File source_openFile(const String &path);

// true = katalog istnieje. Sama bierze blokade.
// true = the folder exists. Takes the lock itself.
bool source_dirExists(const String &path);

// Wczytuje podkatalogi i pliki audio z katalogu (maks. DIR_MAX_ENTRIES), posortowane bez wielkosci liter,
// bez ukrytych (zaczynajacych sie od kropki). Sama bierze blokade. false = brak karty albo katalogu.
// Reads subfolders and audio files of a folder (max DIR_MAX_ENTRIES), sorted case-insensitively,
// without hidden ones (starting with a dot). Takes the lock itself. false = no card or no folder.
bool source_listDir(const String &path, std::vector<String> &dirs, std::vector<String> &files);

// Dla trybu USB (usb_disk.cpp), wolac pod source_lock.
// Montuje karte (SD_MMC, 1-bit). true = sukces.
// For USB mode (usb_disk.cpp), call under source_lock.
// Mounts the card (SD_MMC, 1-bit). true = success.
bool source_mountLocked();

// Wola callback odmontowania (player zamyka pliki), potem odmontowuje FATFS.
// Calls the unmount callback (player closes files), then unmounts FATFS.
void source_unmountLocked();

#endif
