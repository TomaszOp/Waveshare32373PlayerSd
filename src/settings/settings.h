// Zapisywane ustawienia (NVS / Preferences): glosnosc i katalog startowy.
#ifndef SETTINGS_H
#define SETTINGS_H

#include <Arduino.h>

void settings_init();                       // otwiera NVS i wczytuje wartosci
int settings_volume();
String settings_dir();                      // pusty = brak zapisanego katalogu
void settings_saveVolume(int volume);
void settings_saveDir(const String &dir);

#endif
