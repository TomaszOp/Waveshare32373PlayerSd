#include "player/player.h"
#include "player/decoder.h"
#include "player/audio_out.h"
#include "source/sd_card.h"
#include "source/usb_disk.h"
#include "source/media_files.h"
#include "app_config.h"
#include "app_events.h"

static volatile PlayerCmd pendingCmd = PCMD_NONE;
static volatile int pendingIndex = -1;
static volatile bool playing = false;
static volatile bool paused = false;

static std::vector<String> playlist;      // pelne sciezki plikow z katalogu, z ktorego gramy
static std::vector<String> newPlaylist;   // przygotowana przez UI, przejmowana przez watek audio
static SemaphoreHandle_t plMutex;
static int playIndex = -1;

// tekst i sciezka - zapisywane w watku audio, czytane w UI
static portMUX_TYPE stMux = portMUX_INITIALIZER_UNLOCKED;
static char message[160] = "Wybierz plik";
static uint32_t messageGen = 1;
static char trackPath[256] = "";
static uint32_t trackGen = 0;
static uint32_t lastSec = UINT32_MAX;

// ---- zmiany stanu + zdarzenia ----
static void setMessage(const String &txt)
{
  portENTER_CRITICAL(&stMux);
  strlcpy(message, txt.c_str(), sizeof(message));
  messageGen++;
  portEXIT_CRITICAL(&stMux);
  events_post(EV_PLAYER_MSG);
}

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

static void setState(bool pl, bool pa)
{
  if (pl == playing && pa == paused) return;
  playing = pl;
  paused = pa;
  events_post(EV_PLAYER_STATE);
}

static void postTime()
{
  uint32_t s = audio_out_seconds();
  if (s != lastSec) {
    lastSec = s;
    events_post(EV_PLAYER_TIME);
  }
}

static String trackName(int i) { return media_displayName(media_baseName(playlist[i])); }

static void closeTrack()
{
  decoder_close();
  setTrack("");
}

// wolane przez source pod blokada karty, tuz przed odmontowaniem (wyjecie karty, tryb USB)
static void onCardUnmount()
{
  closeTrack();
  setState(false, false);
}

// ---- watek audio ----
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
    if (c == PCMD_STOP) setMessage("Zatrzymano");
  }
  if (target >= 0 && target < (int)playlist.size()) {
    playIndex = target;
    if (decoder_open(playlist[playIndex])) {
      lastSec = UINT32_MAX;
      setState(true, false);
      setTrack(playlist[playIndex].c_str());
      Serial.printf("Odtwarzam: %s\n", playlist[playIndex].c_str());
      setMessage(trackName(playIndex));
    } else {
      Serial.printf("Blad otwarcia: %s\n", playlist[playIndex].c_str());
      setMessage("Błąd pliku: " + trackName(playIndex));
    }
  }
}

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
      setMessage("Brak karty SD");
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
        else setMessage("Koniec");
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
void player_init(int volume)
{
  plMutex = xSemaphoreCreateMutex();
  audio_out_init(volume);
  source_setUnmountCallback(onCardUnmount);
}

void player_start()
{
  xTaskCreatePinnedToCore(audioTask, "audio", AUDIO_TASK_STACK, NULL, AUDIO_TASK_PRIO, NULL, APP_CORE);
}

void player_play(std::vector<String> list, int index)
{
  xSemaphoreTake(plMutex, portMAX_DELAY);
  newPlaylist = std::move(list);
  xSemaphoreGive(plMutex);
  pendingIndex = index;
  pendingCmd = PCMD_PLAY;
}

void player_command(PlayerCmd cmd) { pendingCmd = cmd; }
void player_setVolume(int v) { audio_out_setVolume(constrain(v, 0, 100)); }
int player_volume() { return audio_out_volume(); }
bool player_isPlaying() { return playing; }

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
