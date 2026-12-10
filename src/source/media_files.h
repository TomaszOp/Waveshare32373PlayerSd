// Pliki audio: rozpoznawanie formatu po rozszerzeniu, sciezki, nazwy do wyswietlania.
#ifndef MEDIA_FILES_H
#define MEDIA_FILES_H

#include <Arduino.h>

enum MediaFormat { MEDIA_NONE, MEDIA_MP3, MEDIA_AAC, MEDIA_FLAC, MEDIA_WAV };

MediaFormat media_formatOf(const String &name);
const char *media_formatName(MediaFormat f);           // "MP3", ... ("" dla MEDIA_NONE)

String media_baseName(const String &path);              // "/a/b.mp3" -> "b.mp3"
String media_joinPath(const String &dir, const String &name);
String media_parentDir(const String &path);             // "/a/b" -> "/a", "/a" -> "/"

// FATFS zwraca nazwy w UTF-8; nazwy niepoprawne w UTF-8 (np. krotkie 8.3 w CP850)
// sa przeliczane z CP850, zeby na ekranie nie bylo "krzaczkow". Tylko do wyswietlania.
String media_displayName(const String &s);

#endif
