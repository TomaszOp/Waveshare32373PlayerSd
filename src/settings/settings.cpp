// Modul settings - implementacja (opis w settings.h).
// Settings module - implementation (see settings.h).

#include "settings/settings.h"
#include "app_config.h"
#include <Preferences.h>
#include "lang/strings.h"

static Preferences prefs;
static int volume = AUDIO_DEFAULT_VOLUME;
static String dir;

// Otwiera przestrzen NVS_NAMESPACE i wczytuje glosnosc (ograniczona do 0..100) i katalog.
// Opens the NVS_NAMESPACE space and loads the volume (clamped to 0..100) and the folder.
void settings_init()
{
  prefs.begin(NVS_NAMESPACE, false);
  volume = constrain(prefs.getInt(NVS_KEY_VOLUME, AUDIO_DEFAULT_VOLUME), 0, 100);
  dir = prefs.getString(NVS_KEY_DIR, "");
  Serial.printf(LOG_SETTINGS, volume, dir.c_str());
}

// Zwraca zapamietana glosnosc.
// Returns the stored volume.
int settings_volume() { return volume; }
// Zwraca zapamietany katalog.
// Returns the stored folder.
String settings_dir() { return dir; }

// Zapisuje glosnosc w RAM i NVS.
// Saves the volume in RAM and NVS.
void settings_saveVolume(int v)
{
  volume = v;
  prefs.putInt(NVS_KEY_VOLUME, v);
}

// Zapisuje katalog w RAM i NVS.
// Saves the folder in RAM and NVS.
void settings_saveDir(const String &d)
{
  dir = d;
  prefs.putString(NVS_KEY_DIR, d);
}
