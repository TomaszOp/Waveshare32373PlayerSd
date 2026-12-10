// Odtwarzacz - modul centralny.
// Watek audio przyjmuje komendy (z UI), prowadzi playliste, steruje dekoderem i wyjsciem audio.
// O kazdej zmianie informuje zdarzeniami (EV_PLAYER_*); szczegoly stanu UI czyta z player_getStatus().
// Modul nie wie nic o ekranie.
#ifndef PLAYER_H
#define PLAYER_H

#include <Arduino.h>
#include <vector>

enum PlayerCmd : uint8_t { PCMD_NONE, PCMD_PLAY, PCMD_STOP, PCMD_TOGGLE, PCMD_NEXT, PCMD_PREV };

struct PlayerStatus {
  bool playing;
  bool paused;
  uint32_t posSec;
  uint32_t totalSec;         // 0 = nieznany (MP3/AAC)
  int sampleRate;
  const char *format;        // "MP3", "AAC", "FLAC", "WAV" albo ""
  char message[160];         // tekst "teraz grane" / komunikat
  uint32_t messageGen;       // rosnie przy kazdej zmianie message
  char path[256];            // pelna sciezka odtwarzanego pliku ("" = nic nie gra)
  uint32_t trackGen;         // rosnie przy kazdej zmianie path
};

void player_init(int volume);    // kodek audio + rejestracja w source (zamykanie plikow przy odmontowaniu)
void player_start();             // start watku audio

// playlista = pelne sciezki plikow; zaczyna od pozycji index
void player_play(std::vector<String> playlist, int index);
void player_command(PlayerCmd cmd);   // STOP, TOGGLE (pauza/wznow/start), NEXT, PREV
void player_setVolume(int volume);    // 0..100
int player_volume();
bool player_isPlaying();
void player_getStatus(PlayerStatus &s);

#endif
