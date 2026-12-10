#include "settings/settings.h"
#include "app_config.h"
#include <Preferences.h>

static Preferences prefs;
static int volume = AUDIO_DEFAULT_VOLUME;
static String dir;

void settings_init()
{
  prefs.begin(NVS_NAMESPACE, false);
  volume = constrain(prefs.getInt(NVS_KEY_VOLUME, AUDIO_DEFAULT_VOLUME), 0, 100);
  dir = prefs.getString(NVS_KEY_DIR, "");
  Serial.printf("Ustawienia: glosnosc %d, katalog '%s'\n", volume, dir.c_str());
}

int settings_volume() { return volume; }
String settings_dir() { return dir; }

void settings_saveVolume(int v)
{
  volume = v;
  prefs.putInt(NVS_KEY_VOLUME, v);
}

void settings_saveDir(const String &d)
{
  dir = d;
  prefs.putString(NVS_KEY_DIR, d);
}
