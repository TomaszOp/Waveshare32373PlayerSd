// Modul settings - zapisywane ustawienia w NVS (biblioteka Preferences): glosnosc i katalog startowy.
// Wartosci sa wczytywane raz przy starcie i trzymane w pamieci; zapis idzie od razu do NVS.
//
// Settings module - settings saved in NVS (Preferences library): volume and start folder.
// Values are loaded once at start and kept in RAM; saving writes to NVS immediately.
#ifndef SETTINGS_H
#define SETTINGS_H

#include <Arduino.h>

// Otwiera NVS i wczytuje zapisane wartosci (albo domyslne). Wolac na poczatku setup().
// Opens NVS and loads saved values (or defaults). Call early in setup().
void settings_init();

// Zapisana glosnosc 0..100. / Saved volume 0..100.
int settings_volume();

// Zapisany katalog startowy; pusty = brak. / Saved start folder; empty = none.
String settings_dir();

// Zapisuje glosnosc w NVS. / Saves the volume to NVS.
void settings_saveVolume(int volume);

// Zapisuje katalog startowy w NVS. / Saves the start folder to NVS.
void settings_saveDir(const String &dir);

#endif
