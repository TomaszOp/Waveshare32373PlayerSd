// Modul player - implementacja watku audio i API (opis w player.h).
// player module - audio task and API implementation (see player.h).

#include "player/player.h"
#include "player/decoder.h"
#include "player/audio_out.h"
#include "source/sd_card.h"
#include "source/usb_disk.h"
#include "source/media_files.h"
#include "app_config.h"
#include "app_events.h"
#include "lang/strings.h"

static volatile PlayerCmd pendingCmd = PCMD_NONE;
static volatile int pendingIndex = -1;
static volatile bool playing = false;
static volatile bool paused = false;

static std::vector<String> playlist;      // pelne sciezki plikow z katalogu, z ktorego gramy
static std::vector<String> newPlaylist;   // przygotowana przez UI, przejmowana przez watek audio
static SemaphoreHandle_t plMutex;
static int playIndex = -1;

// tekst i sciezka - zapisywane w watku audio, czytane w UI
// text and path - written in the audio task, read in the UI
static portMUX_TYPE stMux = portMUX_INITIALIZER_UNLOCKED;
static char message[160] = TXT_SELECT_FILE;
static uint32_t messageGen = 1;
static char trackPath[256] = "";
static uint32_t trackGen = 0;
static uint32_t lastSec = UINT32_MAX;

// ---- zmiany stanu + zdarzenia / state changes + events ----
// Ustawia tekst "teraz grane", zwieksza messageGen i wysyla EV_PLAYER_MSG.
// Sets the "now playing" text, increments messageGen and posts EV_PLAYER_MSG.
static void setMessage(const String &txt)
{
  portENTER_CRITICAL(&stMux);
  strlcpy(message, txt.c_str(), sizeof(message));
  messageGen++;
  portEXIT_CRITICAL(&stMux);
  events_post(EV_PLAYER_MSG);
}

// Ustawia sciezke odtwarzanego pliku; przy zmianie zwieksza trackGen i wysyla EV_PLAYER_TRACK.
// Sets the path of the playing file; on change increments trackGen and posts EV_PLAYER_TRACK.
static void setTrack(const char *p)
{
  portENTER_CRITICAL(&stMux);
  bool changed = strcmp(trackPath, p) != 0;
  if (changed) {
    strlcpy(trackPath, p, sizeof(trackPath));
    trackGen++;
  }
  portEXIT_CRITICAL(&stMux);
  if (changed) events_post(EV_PLAYER_TRACK);
}

// Ustawia gra/pauza; przy zmianie wysyla EV_PLAYER_STATE.
// Sets playing/paused; on change posts EV_PLAYER_STATE.
static void setState(bool pl, bool pa)
{
  if (pl == playing && pa == paused) return;
  playing = pl;
  paused = pa;
  events_post(EV_PLAYER_STATE);
}

// Wysyla EV_PLAYER_TIME, gdy zmienila sie pelna sekunda utworu.
// Posts EV_PLAYER_TIME when the full second of the track changed.
static void postTime()
{
  uint32_t s = audio_out_seconds();
  if (s != lastSec) {
    lastSec = s;
    events_post(EV_PLAYER_TIME);
  }
}

// Nazwa pozycji playlisty do wyswietlenia.
// Display name of a playlist item.
static String trackName(int i) { return media_displayName(media_baseName(playlist[i])); }

// Zamyka dekoder i czysci sciezke odtwarzanego pliku.
// Closes the decoder and clears the playing file path.
static void closeTrack()
{
  decoder_close();
  setTrack("");
}

// Callback z source: wolany pod blokada karty tuz przed odmontowaniem (wyjecie karty, tryb USB).
// Zamyka plik i zatrzymuje odtwarzanie.
// Callback from source: called under the card lock right before unmounting (card removal, USB mode).
// Closes the file and stops playback.
static void onCardUnmount()
{
  closeTrack();
  setState(false, false);
}

// ---- watek audio / audio task ----
// Wykonuje komende w watku audio: PLAY przejmuje nowa playliste, NEXT/PREV licza pozycje (z zawijaniem),
// TOGGLE przelacza pauze albo startuje ostatni utwor, STOP zatrzymuje. Potem otwiera wybrany plik.
// Runs a command in the audio task: PLAY takes the new playlist, NEXT/PREV compute the position (wrapping),
// TOGGLE switches pause or starts the last track, STOP stops. Then opens the chosen file.
static void handleCommand(PlayerCmd c)
{
  int target = -1;
  if (c == PCMD_PLAY) {
    xSemaphoreTake(plMutex, portMAX_DELAY);
    playlist.swap(newPlaylist);
    newPlaylist.clear();
    xSemaphoreGive(plMutex);
    target = pendingIndex;
  }
  else if (c == PCMD_NEXT && !playlist.empty()) target = (playIndex + 1) % playlist.size();
  else if (c == PCMD_PREV && !playlist.empty()) target = (playIndex - 1 + playlist.size()) % playlist.size();
  else if (c == PCMD_TOGGLE) {
    if (playing) {
      setState(true, !paused);
      setMessage(trackName(playIndex));
    }
    else if (!playlist.empty()) target = max(playIndex, 0);
  }
  if (c == PCMD_STOP || target >= 0) {
    closeTrack();
    setState(false, false);
    if (c == PCMD_STOP) setMessage(TXT_STOPPED);
  }
  if (target >= 0 && target < (int)playlist.size()) {
    playIndex = target;
    if (decoder_open(playlist[playIndex])) {
      lastSec = UINT32_MAX;
      setState(true, false);
      setTrack(playlist[playIndex].c_str());
      Serial.printf(LOG_PLAYING, playlist[playIndex].c_str());
      setMessage(trackName(playIndex));
    } else {
      Serial.printf(LOG_OPEN_ERROR, playlist[playIndex].c_str());
      setMessage(String(TXT_FILE_ERROR) + trackName(playIndex));
    }
  }
}

// Watek audio: pod blokada karty wykonuje komendy i dekoduje kolejny kawalek; po koncu utworu
// przechodzi do nastepnego. W pauzie wysyla cisze, bez zajec czeka 20 ms. W trybie USB nic nie robi.
// Audio task: under the card lock runs commands and decodes the next chunk; at the end of a track
// moves to the next one. When paused sends silence, when idle waits 20 ms. Does nothing in USB mode.
static void audioTask(void *arg)
{
  for (;;) {
    if (usb_disk_active()) {         // karta nalezy do komputera
      pendingCmd = PCMD_NONE;
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }
    source_lock();
    if (usb_disk_active()) { source_unlock(); continue; }   // tryb USB wlaczony, gdy czekalismy na blokade
    PlayerCmd c = pendingCmd;
    if (c != PCMD_NONE && !source_present() && c != PCMD_STOP) {
      pendingCmd = PCMD_NONE;
      c = PCMD_NONE;
      setMessage(TXT_NO_SD_CARD);
    }
    if (c != PCMD_NONE) {
      pendingCmd = PCMD_NONE;
      handleCommand(c);
    }

    bool idle = false;
    if (playing && !paused) {
      if (decoder_step()) {
        postTime();
      } else {
        // koniec utworu (albo blad odczytu) -> nastepny z katalogu
        closeTrack();
        setState(false, false);
        if (playlist.size() > 1 && source_present()) pendingCmd = PCMD_NEXT;
        else setMessage(TXT_END);
      }
      source_unlock();
    } else {
      source_unlock();
      if (playing && paused) audio_out_silence();
      else idle = true;
    }
    if (idle) vTaskDelay(pdMS_TO_TICKS(20));
    else if (source_waiting()) vTaskDelay(1);   // watek audio ma wyzszy priorytet - wpuszczamy sprawdzanie karty
    else taskYIELD();
  }
}

// ---- API ----
// Mutex playlisty, kodek, rejestracja callbacku odmontowania.
// Playlist mutex, codec, registering the unmount callback.
void player_init(int volume)
{
  plMutex = xSemaphoreCreateMutex();
  audio_out_init(volume);
  source_setUnmountCallback(onCardUnmount);
}

// Uruchamia watek audio.
// Starts the audio task.
void player_start()
{
  xTaskCreatePinnedToCore(audioTask, "audio", AUDIO_TASK_STACK, NULL, AUDIO_TASK_PRIO, NULL, APP_CORE);
}

// Przekazuje playliste pod mutexem i ustawia komende PLAY.
// Passes the playlist under the mutex and sets the PLAY command.
void player_play(std::vector<String> list, int index)
{
  xSemaphoreTake(plMutex, portMAX_DELAY);
  newPlaylist = std::move(list);
  xSemaphoreGive(plMutex);
  pendingIndex = index;
  pendingCmd = PCMD_PLAY;
}

// Proste funkcje API: komenda, glosnosc, stan.
// Simple API functions: command, volume, state.
void player_command(PlayerCmd cmd) { pendingCmd = cmd; }
void player_setVolume(int v) { audio_out_setVolume(constrain(v, 0, 100)); }
int player_volume() { return audio_out_volume(); }
bool player_isPlaying() { return playing; }

// Kopiuje stan; tekst i sciezka pod sekcja krytyczna.
// Copies the state; text and path inside a critical section.
void player_getStatus(PlayerStatus &s)
{
  s.playing = playing;
  s.paused = paused;
  s.posSec = audio_out_seconds();
  s.totalSec = decoder_totalSec();
  s.sampleRate = audio_out_rate();
  s.format = media_formatName(decoder_format());
  portENTER_CRITICAL(&stMux);
  strlcpy(s.message, message, sizeof(s.message));
  s.messageGen = messageGen;
  strlcpy(s.path, trackPath, sizeof(s.path));
  s.trackGen = trackGen;
  portEXIT_CRITICAL(&stMux);
}
