// Modul source / media_files - pliki audio: rozpoznawanie formatu po rozszerzeniu, sciezki,
// nazwy do wyswietlania. Same funkcje pomocnicze - nie dotykaja karty i nie wymagaja blokady.
//
// source module / media_files - audio files: format detection by extension, paths,
// names for display. Helper functions only - they do not touch the card and need no lock.
#ifndef MEDIA_FILES_H
#define MEDIA_FILES_H

#include <Arduino.h>

// Obslugiwane formaty plikow. / Supported file formats.
enum MediaFormat { MEDIA_NONE, MEDIA_MP3, MEDIA_AAC, MEDIA_FLAC, MEDIA_WAV };

// Format pliku po rozszerzeniu (.mp3 .aac .flac .wav, bez wielkosci liter); MEDIA_NONE = nieobslugiwany.
// File format by extension (.mp3 .aac .flac .wav, case-insensitive); MEDIA_NONE = unsupported.
MediaFormat media_formatOf(const String &name);

// Nazwa formatu do wyswietlenia: "MP3", "AAC", "FLAC", "WAV" albo "" dla MEDIA_NONE.
// Format name for display: "MP3", "AAC", "FLAC", "WAV" or "" for MEDIA_NONE.
const char *media_formatName(MediaFormat f);

// Nazwa pliku bez katalogu: "/a/b.mp3" -> "b.mp3".
// File name without the folder: "/a/b.mp3" -> "b.mp3".
String media_baseName(const String &path);

// Laczy katalog i nazwe: ("/", "a") -> "/a", ("/x", "a") -> "/x/a".
// Joins a folder and a name: ("/", "a") -> "/a", ("/x", "a") -> "/x/a".
String media_joinPath(const String &dir, const String &name);

// Katalog nadrzedny: "/a/b" -> "/a", "/a" -> "/".
// Parent folder: "/a/b" -> "/a", "/a" -> "/".
String media_parentDir(const String &path);

// Nazwa do wyswietlenia. FATFS zwraca nazwy w UTF-8; nazwa niepoprawna w UTF-8 (np. krotka 8.3
// w stronie kodowej CP850) jest przeliczana z CP850, zeby na ekranie nie bylo "krzaczkow".
// Tylko do wyswietlania - sciezki do otwierania plikow zostaja oryginalne.
// Name for display. FATFS returns UTF-8 names; a name that is not valid UTF-8 (e.g. a short 8.3 name
// in code page CP850) is converted from CP850 so the screen shows no garbage characters.
// For display only - paths used to open files stay unchanged.
String media_displayName(const String &s);

#endif
