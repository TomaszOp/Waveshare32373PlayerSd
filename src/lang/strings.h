// Napisy programu (ekran i konsola) w dwoch jezykach.
// Program strings (screen and console) in two languages.
//
// Jezyk wybiera sie przy kompilacji: srodowisko w platformio.ini definiuje APP_LANG_PL albo APP_LANG_EN.
// The language is chosen at build time: the platformio.ini environment defines APP_LANG_PL or APP_LANG_EN.
//
// Kazdy napis: L("polski", "english"). Brak jednego tlumaczenia = blad kompilacji.
// Every string: L("polish", "english"). A missing translation = compile error.
// Napisy sa literalami, wiec mozna je laczyc z LV_SYMBOL_* i uzywac jako formatow printf
// (oba jezyki musza miec te same %d / %s w tej samej kolejnosci).
// Strings are literals, so they can be joined with LV_SYMBOL_* and used as printf formats
// (both languages must have the same %d / %s in the same order).
//
// Ekran: polskie znaki (czcionki font_pl_*). Konsola: bez ogonkow, zeby kazdy terminal pokazal je poprawnie.
// Screen: Polish characters (font_pl_* fonts). Console: plain ASCII so every terminal shows it correctly.
#ifndef LANG_STRINGS_H
#define LANG_STRINGS_H

#if defined(APP_LANG_PL) && defined(APP_LANG_EN)
#error "Zdefiniuj tylko jeden jezyk: APP_LANG_PL albo APP_LANG_EN / Define only one language"
#elif defined(APP_LANG_EN)
#define L(pl, en) en
#elif defined(APP_LANG_PL)
#define L(pl, en) pl
#else
#error "Brak jezyka: dodaj -DAPP_LANG_PL albo -DAPP_LANG_EN w platformio.ini / No language defined"
#endif

// ---------------------------------------------------------------------------
// Ekran / Screen
// ---------------------------------------------------------------------------
#define TXT_SELECT_FILE        L("Wybierz plik",                     "Select a file")
#define TXT_NO_SD_CARD         L("Brak karty SD",                    "No SD card")
#define TXT_INSERT_SD_CARD     L("Włóż kartę SD (FAT32)",            "Insert an SD card (FAT32)")
#define TXT_DIR_UP             L(".. (w górę)",                      ".. (up)")
#define TXT_DIR_EMPTY          L("Brak katalogów i plików audio",    "No folders or audio files")
#define TXT_STOPPED            L("Zatrzymano",                       "Stopped")
#define TXT_END                L("Koniec",                           "End")
#define TXT_FILE_ERROR         L("Błąd pliku: ",                     "File error: ")
#define TXT_SAVED_VOL_DIR      L("Zapisano głośność i katalog",      "Volume and folder saved")
#define TXT_SAVED_VOL_NO_CARD  L("Zapisano głośność (brak karty SD)", "Volume saved (no SD card)")
#define TXT_CARD_INIT_ERROR    L("Błąd inicjalizacji karty",         "Card initialization error")
#define TXT_USB_MODE           L("Tryb USB",                         "USB mode")
#define TXT_USB_OVERLAY        L("Tryb USB – nie wyjmuj karty\n" \
                                 "Karta SD jest widoczna w komputerze jako dysk.\n" \
                                 "Przed zakończeniem wysuń dysk w komputerze.", \
                                 "USB mode – do not remove the card\n" \
                                 "The SD card is visible on the computer as a drive.\n" \
                                 "Eject the drive on the computer before finishing.")
#define TXT_USB_FINISH         L("Zakończ",                          "Finish")
#define TXT_USB_STATS          L("Odczyt %u MB, zapis %u MB, %u KB/s", "Read %u MB, write %u MB, %u KB/s")
#define TXT_ZONE_LIST          L("Lista",                            "List")
#define TXT_ZONE_PANEL         L("Kontrolki",                        "Controls")
#define TXT_POWER_OFF          L("Wyłączanie...",                    "Powering off...")
#define TXT_USB_POWERED        L("Zasilanie z USB - nie można wyłączyć", "USB powered - cannot power off")

// ---------------------------------------------------------------------------
// Konsola (Serial) / Console (Serial)
// ---------------------------------------------------------------------------
#define LOG_SETTINGS           L("Ustawienia: glosnosc %d, katalog '%s'\n", "Settings: volume %d, folder '%s'\n")
#define LOG_SD_STATUS          L("Karta SD: %s\n",                   "SD card: %s\n")
#define LOG_OK                 L("OK",                               "OK")
#define LOG_MISSING            L("BRAK",                             "MISSING")
#define LOG_SD_REMOVED         L("Karta SD wyjeta",                  "SD card removed")
#define LOG_SD_INSERTED        L("Karta SD wlozona",                 "SD card inserted")
#define LOG_FLAC_INFO          L("FLAC: %u Hz, %u kan., %u bit\n",   "FLAC: %u Hz, %u ch., %u bit\n")
#define LOG_WAV_INFO           L("WAV: %u Hz, %u kan., %u bit\n",    "WAV: %u Hz, %u ch., %u bit\n")
#define LOG_PLAYING            L("Odtwarzam: %s\n",                  "Playing: %s\n")
#define LOG_OPEN_ERROR         L("Blad otwarcia: %s\n",              "Open error: %s\n")
#define LOG_USB_CARD           L("USB: karta %u sektorow, zegar %d kHz\n", "USB: card %u sectors, clock %d kHz\n")
#define LOG_USB_END            L("Koniec trybu USB, karta %s\n",     "USB mode finished, card %s\n")
#define LOG_USB_STATS          L("USB: odczyt %u KB, zapis %u KB, %u KB/s\n", "USB: read %u KB, write %u KB, %u KB/s\n")
#define LOG_SAVED_VOL_DIR      L("Zapisano: glosnosc %d, katalog %s\n", "Saved: volume %d, folder %s\n")
#define LOG_SAVED_VOL_NO_CARD  L("Zapisano: glosnosc %d (bez katalogu - brak karty)\n", "Saved: volume %d (no folder - no card)\n")
#define LOG_POWER_OFF          L("Wylaczanie (SYS_EN = 0)",          "Powering off (SYS_EN = 0)")

#endif
