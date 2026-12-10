// Modul player - odtwarzacz, modul centralny programu.
// Wlasny watek audio przyjmuje komendy (z UI), prowadzi playliste, steruje dekoderem i wyjsciem audio.
// O kazdej zmianie informuje zdarzeniami EV_PLAYER_*; szczegoly stanu UI czyta z player_getStatus().
// Modul nie wie nic o ekranie. Komendy sa przekazywane przez zmienne volatile - funkcje API nie czekaja
// na ich wykonanie i mozna je wolac z dowolnego watku.
//
// player module - the player, the central module of the program.
// Its own audio task takes commands (from the UI), keeps the playlist, drives the decoder and audio output.
// It reports every change with EV_PLAYER_* events; the UI reads the details with player_getStatus().
// The module knows nothing about the screen. Commands are passed through volatile variables - API functions
// do not wait for them to run and can be called from any task.
#ifndef PLAYER_H
#define PLAYER_H

#include <Arduino.h>
#include <vector>

// Komendy dla watku audio. / Commands for the audio task.
enum PlayerCmd : uint8_t {
  PCMD_NONE,
  PCMD_PLAY,      // nowa playlista (player_play) / new playlist (player_play)
  PCMD_STOP,      // stop
  PCMD_TOGGLE,    // pauza / wznowienie; gdy stoi - ostatni utwor / pause / resume; when stopped - last track
  PCMD_NEXT,      // nastepny (zawija) / next (wraps around)
  PCMD_PREV,      // poprzedni (zawija) / previous (wraps around)
};

// Stan odtwarzacza (kopia - bezpieczna do czytania w UI).
// Player state (a copy - safe to read in the UI).
struct PlayerStatus {
  bool playing;              // gra (takze w pauzie) / playing (also when paused)
  bool paused;               // pauza / paused
  uint32_t posSec;           // czas odtwarzania / elapsed time
  uint32_t totalSec;         // dlugosc, 0 = nieznana (MP3/AAC) / length, 0 = unknown (MP3/AAC)
  int sampleRate;            // czestotliwosc w Hz / sample rate in Hz
  const char *format;        // "MP3", "AAC", "FLAC", "WAV" albo/or ""
  char message[160];         // tekst "teraz grane" / komunikat - "now playing" text / message
  uint32_t messageGen;       // rosnie przy kazdej zmianie message / grows with every message change
  char path[256];            // sciezka odtwarzanego pliku ("" = nic) / path of the playing file ("" = none)
  uint32_t trackGen;         // rosnie przy kazdej zmianie path / grows with every path change
};

// Inicjalizuje kodek z podana glosnoscia i rejestruje sie w source (zamykanie plikow przy odmontowaniu).
// Wolac przed source_init().
// Initializes the codec with the given volume and registers with source (closing files on unmount).
// Call before source_init().
void player_init(int volume);

// Uruchamia watek audio. Wolac po ui_init().
// Starts the audio task. Call after ui_init().
void player_start();

// Ustawia nowa playliste (pelne sciezki plikow) i zaczyna od pozycji index.
// Sets a new playlist (full file paths) and starts at position index.
void player_play(std::vector<String> playlist, int index);

// Przekazuje komende do watku audio (STOP, TOGGLE, NEXT, PREV).
// Passes a command to the audio task (STOP, TOGGLE, NEXT, PREV).
void player_command(PlayerCmd cmd);

// Ustawia glosnosc 0..100 (od razu na kodeku) i zwraca aktualna.
// Sets the volume 0..100 (immediately on the codec) and returns the current one.
void player_setVolume(int volume);
int player_volume();

// true = utwor jest otwarty (gra albo pauza).
// true = a track is open (playing or paused).
bool player_isPlaying();

// Kopiuje aktualny stan do s.
// Copies the current state into s.
void player_getStatus(PlayerStatus &s);

#endif
