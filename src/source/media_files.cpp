// Modul source / media_files - implementacja (opis w media_files.h).
// source module / media_files - implementation (see media_files.h).

#include "source/media_files.h"

// Porownuje rozszerzenie (male litery) z obslugiwanymi formatami.
// Compares the extension (lower case) with the supported formats.
MediaFormat media_formatOf(const String &name)
{
  String l = name; l.toLowerCase();
  if (l.endsWith(".mp3")) return MEDIA_MP3;
  if (l.endsWith(".aac")) return MEDIA_AAC;
  if (l.endsWith(".flac")) return MEDIA_FLAC;
  if (l.endsWith(".wav")) return MEDIA_WAV;
  return MEDIA_NONE;
}

// Zamienia format na nazwe.
// Turns a format into its name.
const char *media_formatName(MediaFormat f)
{
  switch (f) {
    case MEDIA_MP3: return "MP3";
    case MEDIA_AAC: return "AAC";
    case MEDIA_FLAC: return "FLAC";
    case MEDIA_WAV: return "WAV";
    default: return "";
  }
}

// Zwraca czesc po ostatnim "/".
// Returns the part after the last "/".
String media_baseName(const String &p)
{
  int i = p.lastIndexOf('/');
  return i >= 0 ? p.substring(i + 1) : p;
}

// Laczy katalog i nazwe bez podwojnego "/".
// Joins a folder and a name without a double "/".
String media_joinPath(const String &dir, const String &name)
{
  return dir == "/" ? "/" + name : dir + "/" + name;
}

// Obcina ostatni element sciezki.
// Cuts off the last path element.
String media_parentDir(const String &path)
{
  int i = path.lastIndexOf('/');
  return i <= 0 ? String("/") : path.substring(0, i);
}

// Tablica CP850 -> Unicode dla bajtow 0x80..0xFF.
// CP850 -> Unicode table for bytes 0x80..0xFF.
static const uint16_t cp850[128] = {
  0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7,
  0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
  0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9,
  0x00FF, 0x00D6, 0x00DC, 0x00F8, 0x00A3, 0x00D8, 0x00D7, 0x0192,
  0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA,
  0x00BF, 0x00AE, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
  0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x00C1, 0x00C2, 0x00C0,
  0x00A9, 0x2563, 0x2551, 0x2557, 0x255D, 0x00A2, 0x00A5, 0x2510,
  0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x00E3, 0x00C3,
  0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x00A4,
  0x00F0, 0x00D0, 0x00CA, 0x00CB, 0x00C8, 0x0131, 0x00CD, 0x00CE,
  0x00CF, 0x2518, 0x250C, 0x2588, 0x2584, 0x00A6, 0x00CC, 0x2580,
  0x00D3, 0x00DF, 0x00D4, 0x00D2, 0x00F5, 0x00D5, 0x00B5, 0x00FE,
  0x00DE, 0x00DA, 0x00DB, 0x00D9, 0x00FD, 0x00DD, 0x00AF, 0x00B4,
  0x00AD, 0x00B1, 0x2017, 0x00BE, 0x00B6, 0x00A7, 0x00F7, 0x00B8,
  0x00B0, 0x00A8, 0x00B7, 0x00B9, 0x00B3, 0x00B2, 0x25A0, 0x00A0
};

// true = tekst jest poprawnym UTF-8.
// true = the text is valid UTF-8.
static bool isUtf8(const String &s)
{
  const uint8_t *p = (const uint8_t *)s.c_str();
  while (*p) {
    int n = *p < 0x80 ? 0 : (*p & 0xE0) == 0xC0 ? 1 : (*p & 0xF0) == 0xE0 ? 2 : (*p & 0xF8) == 0xF0 ? 3 : -1;
    if (n < 0) return false;
    p++;
    while (n--) {
      if ((*p & 0xC0) != 0x80) return false;
      p++;
    }
  }
  return true;
}

// Zwraca nazwe bez zmian (UTF-8) albo przeliczona z CP850 do UTF-8.
// Returns the name unchanged (UTF-8) or converted from CP850 to UTF-8.
String media_displayName(const String &s)
{
  if (isUtf8(s)) return s;
  String out;
  for (const uint8_t *p = (const uint8_t *)s.c_str(); *p; p++) {
    uint16_t c = *p < 0x80 ? *p : cp850[*p - 0x80];
    if (c < 0x80) out += (char)c;
    else if (c < 0x800) { out += (char)(0xC0 | (c >> 6)); out += (char)(0x80 | (c & 0x3F)); }
    else { out += (char)(0xE0 | (c >> 12)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
  }
  return out;
}
