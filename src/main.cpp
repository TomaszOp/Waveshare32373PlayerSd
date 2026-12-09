// Prosty odtwarzacz audio z karty SD dla Waveshare ESP32-S3-Touch-LCD-3.49 (V2, SKU 32373)
// - ekran poziomy 640x172: lista katalogow/plikow po lewej, sterowanie po prawej
// - formaty: MP3 i AAC (dekoder Helix), FLAC i WAV (dr_flac / dr_wav)
// - pauza, stop, poprzedni/nastepny, glosnosc, czas odtwarzania
// - zapis ustawien (glosnosc, katalog) w NVS i przywracanie przy starcie
// - programowe wykrywanie wlozenia/wyjecia karty (plytka nie ma pinu detekcji)
// - tryb pendrive: karta SD udostepniona komputerowi przez USB (MSC), na wylacznosc
// Sterowniki ekranu, dotyku, TCA9554 i kodeka ES8311 pochodza z przykladow Waveshare.

#include <Arduino.h>
#include <FS.h>
#include <SD_MMC.h>
#include <Preferences.h>
#include <USB.h>
#include <USBMSC.h>
#include "driver/sdmmc_host.h"
#include "sdmmc_cmd.h"
#include <vector>
#include <algorithm>
#include "MP3DecoderHelix.h"
#include "AACDecoderHelix.h"
#include "dr_flac.h"
#include "dr_wav.h"

#include "lvgl.h"
#include "user_config.h"
#include "lvgl_port.h"
#include "i2c_bsp.h"
#include "esp_io_expander_tca9554.h"
#include "codec_board.h"
#include "codec_init.h"

using namespace libhelix;

// ---- Piny karty SD (SDMMC 1-bit, wg schematu V2) ----
#define SD_CLK_PIN 41
#define SD_CMD_PIN 39
#define SD_D0_PIN  40

// ---- Sprzet ----
esp_io_expander_handle_t io_expander = NULL;   // uzywany tez w lvgl_port.c
static esp_codec_dev_handle_t playback = NULL;

// ---- Formaty ----
enum Fmt { FMT_NONE, FMT_MP3, FMT_AAC, FMT_FLAC, FMT_WAV };

static Fmt fileFormat(const String &name)
{
  String l = name; l.toLowerCase();
  if (l.endsWith(".mp3")) return FMT_MP3;
  if (l.endsWith(".aac")) return FMT_AAC;
  if (l.endsWith(".flac")) return FMT_FLAC;
  if (l.endsWith(".wav")) return FMT_WAV;
  return FMT_NONE;
}

static const char *fmtName(Fmt f)
{
  switch (f) {
    case FMT_MP3: return "MP3";
    case FMT_AAC: return "AAC";
    case FMT_FLAC: return "FLAC";
    case FMT_WAV: return "WAV";
    default: return "";
  }
}

// ---- Stan odtwarzacza ----
enum Cmd { CMD_NONE, CMD_PLAY, CMD_STOP, CMD_PAUSE, CMD_NEXT, CMD_PREV };
static volatile Cmd pendingCmd = CMD_NONE;
static volatile int pendingIndex = -1;
static volatile bool paused = false;
static volatile bool playing = false;
static volatile uint64_t playedFrames = 0;     // do wyswietlania czasu
static volatile uint32_t totalSec = 0;         // 0 = nieznany (MP3/AAC)

static String currentDir = "/";
static std::vector<String> dirEntries;    // podkatalogi w currentDir
static std::vector<String> fileEntries;   // pliki audio w currentDir
static std::vector<String> playlist;      // pelne sciezki plikow z katalogu, z ktorego gramy
static std::vector<String> newPlaylist;   // przygotowana przez UI, przejmowana przez watek audio
static SemaphoreHandle_t plMutex;
static int playIndex = -1;
static int volume = 70;

// ---- Karta SD ----
// sdMutex chroni kazdy dostep do karty (watek audio, LVGL, watek wykrywania karty).
// Kolejnosc blokad: najpierw lvgl_lock, potem sdMutex. Watek audio nie bierze lvgl_lock wcale.
static SemaphoreHandle_t sdMutex;
static volatile bool sdPresent = false;
static volatile bool sdWaiting = false;   // watek wykrywania czeka na karte -> audio ustepuje

static void sdLock() { xSemaphoreTake(sdMutex, portMAX_DELAY); }
static void sdUnlock() { xSemaphoreGive(sdMutex); }

// ---- Tryb pendrive (USB MSC) ----
// Karta jest wtedy tylko dla komputera: odtwarzacz, lista i wykrywanie karty nie dotykaja FATFS.
// Sterownik SD zostaje zamontowany (readRAW/writeRAW), a po wyjsciu karta jest montowana od nowa,
// bo komputer mogl zmienic pliki i pamiec podreczna FATFS po stronie ESP jest nieaktualna.
static USBMSC msc;                          // globalny obiekt -> interfejs MSC w deskryptorze USB od startu
static volatile bool usbMode = false;
static volatile bool usbExitReq = false;    // komputer wysunal dysk (wolane z watku TinyUSB)
static lv_obj_t *usbOverlay = NULL;
static lv_obj_t *usbStats = NULL;           // licznik przeslanych danych na nakladce

// W trybie USB karta jest obslugiwana bezposrednio sterownikiem sdmmc (bez FATFS): wiele sektorow
// jednym poleceniem (CMD18/CMD25) i zegar 40 MHz. Pojedyncze sektory przez readRAW/writeRAW
// byly bardzo wolne (~15-20 KB/s), bo karta przy kazdym zapisie 512 B robi pelny cykl programowania.
static sdmmc_card_t usbCard;
static bool usbCardOk = false;
static const uint32_t USB_BUF = 4096;       // = CONFIG_TINYUSB_MSC_BUFSIZE w Arduino-ESP32 3.3
static DMA_ATTR uint8_t usbDmaBuf[USB_BUF] __attribute__((aligned(4)));
static volatile uint32_t usbBytesRd = 0, usbBytesWr = 0;

// ---- Ustawienia (NVS) ----
static Preferences prefs;
static String savedDir;   // katalog zapisany przyciskiem "Zapisz" (pusty = brak)

// ---- UI ----
static lv_obj_t *lblPath, *list, *lblNow, *lblInfo, *lblPlayIcon, *lblVol, *volSlider;

// tekst "teraz grane" ustawiany z watku audio, przepisywany na ekran przez timer LVGL
static portMUX_TYPE statusMux = portMUX_INITIALIZER_UNLOCKED;
static char statusText[160] = "Wybierz plik";
static volatile bool statusDirty = true;

// =====================================================================
// Wyjscie audio
// =====================================================================
static int curRate = 0;
static int16_t outBuf[2 * 2048];

static void codecOpen(int rate)
{
  if (rate == curRate) return;
  esp_codec_dev_close(playback);
  esp_codec_dev_sample_info_t fs = {};
  fs.sample_rate = rate;
  fs.channel = 2;
  fs.bits_per_sample = 16;
  esp_codec_dev_open(playback, &fs);
  esp_codec_dev_set_out_vol(playback, volume);
  curRate = rate;
}

// pcm: probki przeplatane, frames ramek po ch kanalow -> zawsze stereo na kodek
static void writePcm(const int16_t *pcm, size_t frames, int ch, int rate)
{
  if (rate <= 0 || ch <= 0) return;
  codecOpen(rate);
  playedFrames += frames;
  if (ch == 2) {
    esp_codec_dev_write(playback, (void *)pcm, frames * 4);
  } else {
    while (frames) {
      size_t n = min(frames, sizeof(outBuf) / 4);
      for (size_t i = 0; i < n; i++) {
        outBuf[2 * i] = pcm[i * ch];
        outBuf[2 * i + 1] = pcm[i * ch + (ch > 1 ? 1 : 0)];
      }
      esp_codec_dev_write(playback, outBuf, n * 4);
      pcm += n * ch;
      frames -= n;
    }
  }
}

static void mp3Callback(MP3FrameInfo &info, int16_t *pcm, size_t len, void *ref)
{
  size_t frames = len / info.nChans;
  writePcm(pcm, frames, info.nChans, info.samprate);
}

static void aacCallback(AACFrameInfo &info, int16_t *pcm, size_t len, void *ref)
{
  size_t frames = len / info.nChans;
  writePcm(pcm, frames, info.nChans, info.sampRateOut);
}

static MP3DecoderHelix mp3(mp3Callback);
static AACDecoderHelix aac(aacCallback);

// ---- dr_flac / dr_wav czytaja z File przez callbacki ----
static File audioFile;

static size_t fileRead(void *ud, void *buf, size_t n) { return ((File *)ud)->read((uint8_t *)buf, n); }
static drflac_bool32 flacSeek(void *ud, int off, drflac_seek_origin o)
{
  File *f = (File *)ud;
  SeekMode m = o == DRFLAC_SEEK_SET ? SeekSet : o == DRFLAC_SEEK_CUR ? SeekCur : SeekEnd;
  return f->seek(off, m);
}
static drflac_bool32 flacTell(void *ud, drflac_int64 *pos) { *pos = ((File *)ud)->position(); return DRFLAC_TRUE; }
static drwav_bool32 wavSeek(void *ud, int off, drwav_seek_origin o)
{
  File *f = (File *)ud;
  SeekMode m = o == DRWAV_SEEK_SET ? SeekSet : o == DRWAV_SEEK_CUR ? SeekCur : SeekEnd;
  return f->seek(off, m);
}
static drwav_bool32 wavTell(void *ud, drwav_int64 *pos) { *pos = ((File *)ud)->position(); return DRWAV_TRUE; }

static Fmt curFmt = FMT_NONE;
static drflac *flac = NULL;
static drwav wav;
static bool wavOpen = false;

static void decoderClose()
{
  if (curFmt == FMT_MP3) mp3.end();
  if (curFmt == FMT_AAC) aac.end();
  if (flac) { drflac_close(flac); flac = NULL; }
  if (wavOpen) { drwav_uninit(&wav); wavOpen = false; }
  if (audioFile) audioFile.close();
  curFmt = FMT_NONE;
}

static bool decoderOpen(const String &path)
{
  decoderClose();
  audioFile = SD_MMC.open(path);
  if (!audioFile) return false;
  Fmt f = fileFormat(path);
  playedFrames = 0;
  totalSec = 0;
  switch (f) {
    case FMT_MP3: mp3.begin(); break;
    case FMT_AAC: aac.begin(); break;
    case FMT_FLAC:
      flac = drflac_open(fileRead, flacSeek, flacTell, &audioFile, NULL);
      if (!flac) { audioFile.close(); return false; }
      if (flac->sampleRate) totalSec = flac->totalPCMFrameCount / flac->sampleRate;
      Serial.printf("FLAC: %u Hz, %u kan., %u bit\n", (unsigned)flac->sampleRate, flac->channels, flac->bitsPerSample);
      break;
    case FMT_WAV:
      wavOpen = drwav_init(&wav, fileRead, wavSeek, wavTell, &audioFile, NULL);
      if (!wavOpen) { audioFile.close(); return false; }
      if (wav.sampleRate) totalSec = wav.totalPCMFrameCount / wav.sampleRate;
      Serial.printf("WAV: %u Hz, %u kan., %u bit\n", (unsigned)wav.sampleRate, wav.channels, wav.bitsPerSample);
      break;
    default: audioFile.close(); return false;
  }
  curFmt = f;
  return true;
}

// dekoduje kolejny kawalek; false = koniec pliku
static bool decoderStep()
{
  static uint8_t buf[2048];
  static int16_t pcm[1024 * 2];
  switch (curFmt) {
    case FMT_MP3:
    case FMT_AAC: {
      int n = audioFile.read(buf, sizeof(buf));
      if (n <= 0) return false;
      if (curFmt == FMT_MP3) mp3.write(buf, n); else aac.write(buf, n);
      return true;
    }
    case FMT_FLAC: {
      // wielokanalowe pliki czytamy mniejszymi porcjami, zeby zmiescic sie w buforze
      size_t want = (sizeof(pcm) / sizeof(int16_t)) / max<int>(flac->channels, 1);
      drflac_uint64 n = drflac_read_pcm_frames_s16(flac, want, pcm);
      if (n == 0) return false;
      writePcm(pcm, n, flac->channels, flac->sampleRate);
      return true;
    }
    case FMT_WAV: {
      size_t want = (sizeof(pcm) / sizeof(int16_t)) / max<int>(wav.channels, 1);
      drwav_uint64 n = drwav_read_pcm_frames_s16(&wav, want, pcm);
      if (n == 0) return false;
      writePcm(pcm, n, wav.channels, wav.sampleRate);
      return true;
    }
    default: return false;
  }
}

// =====================================================================
// Watek audio
// =====================================================================
static String baseName(const String &p)
{
  int i = p.lastIndexOf('/');
  return i >= 0 ? p.substring(i + 1) : p;
}

// FATFS w Arduino-ESP32 zwraca nazwy w UTF-8 (CONFIG_FATFS_API_ENCODING_UTF_8), wiec zwykle nic nie trzeba robic.
// Gdyby nazwa nie byla poprawnym UTF-8 (np. krotka nazwa 8.3 w stronie kodowej CP850), przeliczamy ja do UTF-8,
// zeby na ekranie nie bylo "krzaczkow". Uzywane tylko do wyswietlania - sciezki zostaja oryginalne.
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

static String displayName(const String &s)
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

// bez lvgl_lock: tekst trafia na ekran w infoTimer (watek LVGL)
static void uiSetNowPlaying(const String &txt)
{
  portENTER_CRITICAL(&statusMux);
  strlcpy(statusText, txt.c_str(), sizeof(statusText));
  statusDirty = true;
  portEXIT_CRITICAL(&statusMux);
}

static void audioTask(void *arg)
{
  static int16_t silence[512] = {0};

  for (;;) {
    if (usbMode) {
      pendingCmd = CMD_NONE;
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }
    sdLock();
    if (usbMode) { sdUnlock(); continue; }   // tryb USB wlaczony, gdy czekalismy na blokade
    Cmd c = pendingCmd;
    if (c != CMD_NONE && !sdPresent && c != CMD_STOP) {
      pendingCmd = CMD_NONE;
      c = CMD_NONE;
      uiSetNowPlaying("Brak karty SD");
    }
    if (c != CMD_NONE) {
      pendingCmd = CMD_NONE;
      int target = -1;
      if (c == CMD_PLAY) {
        xSemaphoreTake(plMutex, portMAX_DELAY);
        playlist.swap(newPlaylist);
        newPlaylist.clear();
        xSemaphoreGive(plMutex);
        target = pendingIndex;
      }
      else if (c == CMD_NEXT && !playlist.empty()) target = (playIndex + 1) % playlist.size();
      else if (c == CMD_PREV && !playlist.empty()) target = (playIndex - 1 + playlist.size()) % playlist.size();
      else if (c == CMD_PAUSE) {
        if (playing) paused = !paused;
        else if (!playlist.empty()) target = max(playIndex, 0);
        if (playing) uiSetNowPlaying(displayName(baseName(playlist[playIndex])));
      }
      if (c == CMD_STOP || target >= 0) {
        decoderClose();
        playing = false; paused = false;
        if (c == CMD_STOP) uiSetNowPlaying("Zatrzymano");
      }
      if (target >= 0 && target < (int)playlist.size()) {
        playIndex = target;
        if (decoderOpen(playlist[playIndex])) {
          playing = true; paused = false;
          Serial.printf("Odtwarzam: %s\n", playlist[playIndex].c_str());
          uiSetNowPlaying(displayName(baseName(playlist[playIndex])));
        } else {
          Serial.printf("Blad otwarcia: %s\n", playlist[playIndex].c_str());
          uiSetNowPlaying("Błąd pliku: " + displayName(baseName(playlist[playIndex])));
        }
      }
    }

    bool idle = false;
    if (playing && !paused) {
      if (!decoderStep()) {
        // koniec utworu (albo blad odczytu) -> nastepny z katalogu
        decoderClose();
        playing = false;
        if (playlist.size() > 1 && sdPresent) pendingCmd = CMD_NEXT;
        else uiSetNowPlaying("Koniec");
      }
      sdUnlock();
    } else {
      sdUnlock();
      if (playing && paused) esp_codec_dev_write(playback, silence, sizeof(silence));
      else idle = true;
    }
    if (idle) vTaskDelay(pdMS_TO_TICKS(20));
    else if (sdWaiting) vTaskDelay(1);   // watek audio ma wyzszy priorytet - wpuszczamy sprawdzanie karty
    else taskYIELD();
  }
}

// =====================================================================
// Wykrywanie karty SD (brak pinu CD -> sprawdzanie programowe co 1 s)
// =====================================================================
static void showDir(const String &path);
static void showNoCard();

static bool dirExists(const String &path)
{
  File d = SD_MMC.open(path);
  bool ok = d && d.isDirectory();
  if (d) d.close();
  return ok;
}

// wolane przy wlozonej karcie (pod sdMutex): katalog zapisany albo "/"
static String startDir()
{
  if (savedDir.length() && dirExists(savedDir)) return savedDir;
  return "/";
}

static bool sdMount()
{
  SD_MMC.setPins(SD_CLK_PIN, SD_CMD_PIN, SD_D0_PIN);
  return SD_MMC.begin("/sdcard", true);   // tryb 1-bit
}

static void sdTask(void *arg)
{
  static uint8_t sector[512];
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(1000));
    if (usbMode) continue;   // karta nalezy teraz do komputera
    if (sdPresent) {
      // prawdziwy odczyt sektora 0 - cardType() nie zauwaza wyjecia karty
      sdWaiting = true;
      sdLock();
      sdWaiting = false;
      if (usbMode) { sdUnlock(); continue; }
      bool ok = SD_MMC.readRAW(sector, 0);
      if (!ok) {
        decoderClose();
        playing = false; paused = false;
        SD_MMC.end();
        sdPresent = false;
      }
      sdUnlock();
      if (!ok) {
        Serial.println("Karta SD wyjeta");
        uiSetNowPlaying("Brak karty SD");
        if (lvgl_lock(-1)) { showNoCard(); lvgl_unlock(); }
      }
    } else {
      sdLock();
      if (usbMode) { sdUnlock(); continue; }
      bool ok = sdMount();
      if (ok) sdPresent = true;
      String dir = ok ? startDir() : String();
      sdUnlock();
      if (ok) {
        Serial.printf("Karta SD wlozona, katalog %s\n", dir.c_str());
        uiSetNowPlaying("Wybierz plik");
        if (lvgl_lock(-1)) { showDir(dir); lvgl_unlock(); }
      }
    }
  }
}

// =====================================================================
// Przegladanie katalogow (wywolywane z watku LVGL, pod blokada)
// =====================================================================
static void listClicked(lv_event_t *e);

static const char *fileSymbol(const String &n)
{
  return fileFormat(n) == FMT_MP3 || fileFormat(n) == FMT_AAC ? LV_SYMBOL_AUDIO : LV_SYMBOL_FILE;
}

static void showDir(const String &path)
{
  if (usbMode) return;
  if (!sdPresent) {
    showNoCard();
    return;
  }
  currentDir = path;
  dirEntries.clear();
  fileEntries.clear();

  sdLock();
  File dir = SD_MMC.open(path);
  if (dir && dir.isDirectory()) {
    File e;
    while ((e = dir.openNextFile()) && (dirEntries.size() + fileEntries.size()) < 400) {
      String n = baseName(String(e.name()));
      if (!n.startsWith(".")) {
        if (e.isDirectory()) dirEntries.push_back(n);
        else if (fileFormat(n) != FMT_NONE) fileEntries.push_back(n);
      }
      e.close();
    }
  }
  if (dir) dir.close();
  sdUnlock();
  auto ci = [](const String &a, const String &b) { return strcasecmp(a.c_str(), b.c_str()) < 0; };
  std::sort(dirEntries.begin(), dirEntries.end(), ci);
  std::sort(fileEntries.begin(), fileEntries.end(), ci);

  lv_label_set_text(lblPath, displayName(path).c_str());
  lv_obj_clean(list);
  lv_obj_t *b;
  if (path != "/") {
    b = lv_list_add_btn(list, LV_SYMBOL_UP, ".. (w górę)");
    lv_obj_add_event_cb(b, listClicked, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
  }
  for (size_t i = 0; i < dirEntries.size(); i++) {
    b = lv_list_add_btn(list, LV_SYMBOL_DIRECTORY, displayName(dirEntries[i]).c_str());
    lv_obj_add_event_cb(b, listClicked, LV_EVENT_CLICKED, (void *)(intptr_t)i);
  }
  for (size_t i = 0; i < fileEntries.size(); i++) {
    b = lv_list_add_btn(list, fileSymbol(fileEntries[i]), displayName(fileEntries[i]).c_str());
    lv_obj_add_event_cb(b, listClicked, LV_EVENT_CLICKED, (void *)(intptr_t)(10000 + i));
  }
  if (dirEntries.empty() && fileEntries.empty()) {
    lv_list_add_text(list, "Brak katalogów i plików audio");
  }
  // etykiety w liscie: przewijanie dlugich nazw
  uint32_t cnt = lv_obj_get_child_cnt(list);
  for (uint32_t i = 0; i < cnt; i++) {
    lv_obj_t *child = lv_obj_get_child(list, i);
    lv_obj_t *lbl = lv_obj_get_child(child, 1);
    if (lbl && lv_obj_check_type(lbl, &lv_label_class)) lv_label_set_long_mode(lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
  }
}

static void showNoCard()
{
  dirEntries.clear();
  fileEntries.clear();
  lv_label_set_text(lblPath, "Brak karty SD");
  lv_obj_clean(list);
  lv_list_add_text(list, "Włóż kartę SD (FAT32)");
}

static String joinPath(const String &dir, const String &name)
{
  return dir == "/" ? "/" + name : dir + "/" + name;
}

static void listClicked(lv_event_t *e)
{
  int idx = (int)(intptr_t)lv_event_get_user_data(e);
  if (idx == -1) {
    int i = currentDir.lastIndexOf('/');
    showDir(i <= 0 ? String("/") : currentDir.substring(0, i));
  } else if (idx < 10000) {
    showDir(joinPath(currentDir, dirEntries[idx]));
  } else {
    int fi = idx - 10000;
    // nowa playlista = wszystkie pliki audio z biezacego katalogu
    xSemaphoreTake(plMutex, portMAX_DELAY);
    newPlaylist.clear();
    for (auto &n : fileEntries) newPlaylist.push_back(joinPath(currentDir, n));
    xSemaphoreGive(plMutex);
    pendingIndex = fi;
    pendingCmd = CMD_PLAY;
  }
}

static void ctrlClicked(lv_event_t *e)
{
  pendingCmd = (Cmd)(intptr_t)lv_event_get_user_data(e);
}

static void volChanged(lv_event_t *e)
{
  volume = lv_slider_get_value(lv_event_get_target(e));
  esp_codec_dev_set_out_vol(playback, volume);
  lv_label_set_text_fmt(lblVol, LV_SYMBOL_VOLUME_MAX " %d", volume);
}

// krotki komunikat na srodku ekranu, znika po 1,5 s
static void toastDone(lv_timer_t *t)
{
  lv_obj_del((lv_obj_t *)t->user_data);
  lv_timer_del(t);
}

static void showToast(const char *txt)
{
  lv_obj_t *l = lv_label_create(lv_layer_top());
  lv_label_set_text(l, txt);
  lv_obj_set_style_bg_color(l, lv_color_hex(0x2E7D32), 0);
  lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
  lv_obj_set_style_text_color(l, lv_color_white(), 0);
  lv_obj_set_style_text_font(l, &font_pl_16, 0);
  lv_obj_set_style_pad_all(l, 10, 0);
  lv_obj_set_style_radius(l, 8, 0);
  lv_obj_center(l);
  lv_timer_create(toastDone, 1500, l);
}

// przycisk "Zapisz": glosnosc zawsze, katalog tylko przy wlozonej karcie
static void saveClicked(lv_event_t *e)
{
  prefs.putInt("vol", volume);
  if (sdPresent) {
    prefs.putString("dir", currentDir);
    savedDir = currentDir;
    Serial.printf("Zapisano: glosnosc %d, katalog %s\n", volume, currentDir.c_str());
    showToast(LV_SYMBOL_OK " Zapisano głośność i katalog");
  } else {
    Serial.printf("Zapisano: glosnosc %d (bez katalogu - brak karty)\n", volume);
    showToast(LV_SYMBOL_OK " Zapisano głośność (brak karty SD)");
  }
}

// ---- tryb pendrive ----
static int32_t mscRead(uint32_t lba, uint32_t offset, void *buffer, uint32_t bufsize)
{
  if (!usbMode || !usbCardOk) return -1;
  uint8_t *dst = (uint8_t *)buffer;
  uint32_t left = bufsize;
  while (left) {
    uint32_t n = min(left, USB_BUF);
    if (sdmmc_read_sectors(&usbCard, usbDmaBuf, lba, n / 512) != ESP_OK) return -1;
    memcpy(dst, usbDmaBuf, n);
    dst += n; lba += n / 512; left -= n;
  }
  usbBytesRd += bufsize;
  return bufsize;
}

static int32_t mscWrite(uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t bufsize)
{
  if (!usbMode || !usbCardOk) return -1;
  uint8_t *src = buffer;
  uint32_t left = bufsize;
  while (left) {
    uint32_t n = min(left, USB_BUF);
    memcpy(usbDmaBuf, src, n);
    if (sdmmc_write_sectors(&usbCard, usbDmaBuf, lba, n / 512) != ESP_OK) return -1;
    src += n; lba += n / 512; left -= n;
  }
  usbBytesWr += bufsize;
  return bufsize;
}

// karta przez sterownik sdmmc: 1-bit na pinach plytki, 40 MHz (jesli karta obsluguje high speed)
static bool usbCardInit()
{
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  host.flags = SDMMC_HOST_FLAG_1BIT;
  host.max_freq_khz = SDMMC_FREQ_HIGHSPEED;
  sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
  slot.clk = (gpio_num_t)SD_CLK_PIN;
  slot.cmd = (gpio_num_t)SD_CMD_PIN;
  slot.d0 = (gpio_num_t)SD_D0_PIN;
  slot.width = 1;
  slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
  if (sdmmc_host_init() != ESP_OK) return false;
  if (sdmmc_host_init_slot(host.slot, &slot) != ESP_OK || sdmmc_card_init(&host, &usbCard) != ESP_OK) {
    sdmmc_host_deinit();
    return false;
  }
  Serial.printf("USB: karta %u sektorow, zegar %d kHz\n", (unsigned)usbCard.csd.capacity, usbCard.real_freq_khz);
  return true;
}

// "Wysun" w komputerze: start=0, load_eject=1. Tu tylko flaga - reszta w watku LVGL (infoTimer).
static bool mscStartStop(uint8_t power_condition, bool start, bool load_eject)
{
  if (usbMode && load_eject && !start) usbExitReq = true;
  return true;
}

static void usbExit();

static void usbExitClicked(lv_event_t *e) { usbExit(); }

static void usbEnter()
{
  if (usbMode) return;
  if (!sdPresent) {
    showToast(LV_SYMBOL_WARNING " Brak karty SD");
    return;
  }
  // zatrzymaj odtwarzanie i zamknij pliki - od teraz karta jest tylko dla komputera
  sdLock();
  decoderClose();
  playing = false; paused = false;
  usbExitReq = false;
  SD_MMC.end();                     // FATFS po stronie ESP wylaczony - karta tylko dla komputera
  usbCardOk = usbCardInit();
  if (!usbCardOk) {
    sdPresent = sdMount();          // nie udalo sie - wracamy do odtwarzacza
    sdUnlock();
    showToast(LV_SYMBOL_WARNING " Błąd inicjalizacji karty");
    return;
  }
  usbBytesRd = usbBytesWr = 0;
  usbMode = true;
  sdUnlock();
  msc.begin(usbCard.csd.capacity, 512);
  msc.mediaPresent(true);
  uiSetNowPlaying("Tryb USB");

  // ukryj glowny ekran: przewijane etykiety pod nakladka wymuszalyby ciagle odswiezanie
  lv_obj_add_flag(lv_scr_act(), LV_OBJ_FLAG_HIDDEN);

  usbOverlay = lv_obj_create(lv_layer_top());
  lv_obj_set_size(usbOverlay, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_color(usbOverlay, lv_color_hex(0x0D2538), 0);
  lv_obj_set_style_bg_opa(usbOverlay, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(usbOverlay, 0, 0);
  lv_obj_set_style_radius(usbOverlay, 0, 0);
  lv_obj_add_flag(usbOverlay, LV_OBJ_FLAG_CLICKABLE);   // blokuje dotyk elementow pod spodem
  lv_obj_clear_flag(usbOverlay, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *l = lv_label_create(usbOverlay);
  lv_obj_set_style_text_font(l, &font_pl_16, 0);
  lv_obj_set_style_text_color(l, lv_color_white(), 0);
  lv_label_set_text(l, LV_SYMBOL_USB "  Tryb USB – nie wyjmuj karty\n"
                       "Karta SD jest widoczna w komputerze jako dysk.\n"
                       "Przed zakończeniem wysuń dysk w komputerze.");
  lv_obj_align(l, LV_ALIGN_LEFT_MID, 10, -14);

  usbStats = lv_label_create(usbOverlay);
  lv_obj_set_style_text_color(usbStats, lv_color_hex(0x80C0FF), 0);
  lv_label_set_text(usbStats, "");
  lv_obj_align(usbStats, LV_ALIGN_BOTTOM_LEFT, 10, -6);

  lv_obj_t *b = lv_btn_create(usbOverlay);
  lv_obj_set_size(b, 130, 50);
  lv_obj_align(b, LV_ALIGN_RIGHT_MID, -10, 0);
  lv_obj_t *bl = lv_label_create(b);
  lv_obj_set_style_text_font(bl, &font_pl_16, 0);
  lv_label_set_text(bl, LV_SYMBOL_CLOSE " Zakończ");
  lv_obj_center(bl);
  lv_obj_add_event_cb(b, usbExitClicked, LV_EVENT_CLICKED, NULL);
}

static void usbExit()
{
  if (!usbMode) return;
  msc.mediaPresent(false);
  vTaskDelay(pdMS_TO_TICKS(50));   // niech trwajace polecenie USB sie zakonczy
  sdLock();
  usbMode = false;
  usbExitReq = false;
  if (usbCardOk) sdmmc_host_deinit();
  usbCardOk = false;
  sdPresent = sdMount();           // montujemy od nowa - komputer mogl zmienic pliki
  String dir = "/";
  if (sdPresent) dir = dirExists(currentDir) ? currentDir : startDir();
  sdUnlock();
  Serial.printf("Koniec trybu USB, karta %s\n", sdPresent ? "OK" : "BRAK");
  if (usbOverlay) { lv_obj_del(usbOverlay); usbOverlay = NULL; usbStats = NULL; }
  lv_obj_clear_flag(lv_scr_act(), LV_OBJ_FLAG_HIDDEN);
  uiSetNowPlaying(sdPresent ? "Wybierz plik" : "Brak karty SD");
  showDir(dir);
}

static void usbClicked(lv_event_t *e) { usbEnter(); }

// odswiezanie czasu, formatu i tekstu "teraz grane" (timer LVGL, dziala pod blokada)
static void infoTimer(lv_timer_t *t)
{
  if (usbExitReq) usbExit();
  if (usbMode) {
    // co 2 s: ilosc danych i predkosc (Serial + ekran)
    static uint32_t lastMs = 0, lastBytes = 0;
    uint32_t now = millis();
    if (now - lastMs >= 2000) {
      uint32_t total = usbBytesRd + usbBytesWr;
      uint32_t kbs = lastMs ? (uint32_t)((uint64_t)(total - lastBytes) * 1000 / 1024 / (now - lastMs)) : 0;
      lastMs = now;
      lastBytes = total;
      Serial.printf("USB: odczyt %u KB, zapis %u KB, %u KB/s\n", (unsigned)(usbBytesRd / 1024), (unsigned)(usbBytesWr / 1024), (unsigned)kbs);
      if (usbStats)
        lv_label_set_text_fmt(usbStats, "Odczyt %u MB, zapis %u MB, %u KB/s", (unsigned)(usbBytesRd >> 20), (unsigned)(usbBytesWr >> 20), (unsigned)kbs);
    }
    return;
  }
  if (statusDirty) {
    char buf[sizeof(statusText)];
    portENTER_CRITICAL(&statusMux);
    strlcpy(buf, statusText, sizeof(buf));
    statusDirty = false;
    portEXIT_CRITICAL(&statusMux);
    lv_label_set_text(lblNow, buf);
  }
  static int lastIcon = -1;
  int icon = (playing && !paused) ? 1 : 0;
  if (icon != lastIcon) {
    lv_label_set_text(lblPlayIcon, icon ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    lastIcon = icon;
  }
  if (!playing) {
    lv_label_set_text(lblInfo, "");
    return;
  }
  uint32_t s = curRate ? (uint32_t)(playedFrames / curRate) : 0;
  if (totalSec)
    lv_label_set_text_fmt(lblInfo, "%s  %u:%02u / %u:%02u  %u Hz", fmtName(curFmt), (unsigned)(s / 60), (unsigned)(s % 60),
                          (unsigned)(totalSec / 60), (unsigned)(totalSec % 60), (unsigned)curRate);
  else
    lv_label_set_text_fmt(lblInfo, "%s  %u:%02u  %u Hz", fmtName(curFmt), (unsigned)(s / 60), (unsigned)(s % 60), (unsigned)curRate);
}

static lv_obj_t *makeBtn(lv_obj_t *parent, const char *sym, Cmd cmd, lv_obj_t **lblOut = nullptr)
{
  lv_obj_t *b = lv_btn_create(parent);
  lv_obj_set_size(b, 40, 44);
  lv_obj_set_style_pad_all(b, 0, 0);
  lv_obj_t *l = lv_label_create(b);
  lv_label_set_text(l, sym);
  lv_obj_center(l);
  lv_obj_add_event_cb(b, ctrlClicked, LV_EVENT_CLICKED, (void *)(intptr_t)cmd);
  if (lblOut) *lblOut = l;
  return b;
}

static lv_obj_t *makeColumn(lv_obj_t *parent)
{
  lv_obj_t *c = lv_obj_create(parent);
  lv_obj_remove_style_all(c);
  lv_obj_set_height(c, lv_pct(100));
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(c, 4, 0);
  return c;
}

static void buildUi()
{
  lv_obj_t *scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x101418), 0);
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_all(scr, 4, 0);
  lv_obj_set_style_pad_column(scr, 6, 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  // ---- lewa kolumna: sciezka + lista ----
  lv_obj_t *left = makeColumn(scr);
  lv_obj_set_flex_grow(left, 1);

  lblPath = lv_label_create(left);
  lv_obj_set_width(lblPath, lv_pct(100));
  lv_label_set_long_mode(lblPath, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_style_text_color(lblPath, lv_color_hex(0xFFC040), 0);
  lv_label_set_text(lblPath, "/");

  list = lv_list_create(left);
  lv_obj_set_width(list, lv_pct(100));
  lv_obj_set_flex_grow(list, 1);
  lv_obj_set_style_text_font(list, &font_pl_16, 0);

  // ---- prawa kolumna: utwor, info, przyciski, glosnosc ----
  lv_obj_t *right = makeColumn(scr);
  lv_obj_set_width(right, 230);
  lv_obj_set_flex_align(right, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

  lblNow = lv_label_create(right);
  lv_obj_set_width(lblNow, lv_pct(100));
  lv_label_set_long_mode(lblNow, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_style_text_color(lblNow, lv_color_white(), 0);
  lv_obj_set_style_text_font(lblNow, &font_pl_16, 0);
  lv_label_set_text(lblNow, "Wybierz plik");

  lblInfo = lv_label_create(right);
  lv_obj_set_width(lblInfo, lv_pct(100));
  lv_obj_set_style_text_color(lblInfo, lv_color_hex(0x80C0FF), 0);
  lv_label_set_text(lblInfo, "");

  lv_obj_t *row = lv_obj_create(right);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, lv_pct(100), 46);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  makeBtn(row, LV_SYMBOL_PREV, CMD_PREV);
  makeBtn(row, LV_SYMBOL_PLAY, CMD_PAUSE, &lblPlayIcon);
  makeBtn(row, LV_SYMBOL_STOP, CMD_STOP);
  makeBtn(row, LV_SYMBOL_NEXT, CMD_NEXT);

  lv_obj_t *bs = lv_btn_create(row);   // zapis ustawien
  lv_obj_set_size(bs, 40, 44);
  lv_obj_set_style_pad_all(bs, 0, 0);
  lv_obj_set_style_bg_color(bs, lv_color_hex(0x2E7D32), 0);
  lv_obj_t *ls = lv_label_create(bs);
  lv_label_set_text(ls, LV_SYMBOL_SAVE);
  lv_obj_center(ls);
  lv_obj_add_event_cb(bs, saveClicked, LV_EVENT_CLICKED, NULL);

  lv_obj_t *volRow = lv_obj_create(right);
  lv_obj_remove_style_all(volRow);
  lv_obj_set_size(volRow, lv_pct(100), 24);
  lv_obj_set_flex_flow(volRow, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(volRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(volRow, 8, 0);
  lv_obj_set_style_pad_hor(volRow, 6, 0);

  lblVol = lv_label_create(volRow);
  lv_obj_set_width(lblVol, 50);
  lv_obj_set_style_text_color(lblVol, lv_color_white(), 0);
  lv_label_set_text_fmt(lblVol, LV_SYMBOL_VOLUME_MAX " %d", volume);

  volSlider = lv_slider_create(volRow);
  // stala szerokosc (~90% wolnego miejsca): galka suwaka na 100% nie nachodzi na przycisk USB
  lv_obj_set_width(volSlider, 96);
  lv_slider_set_range(volSlider, 0, 100);
  lv_slider_set_value(volSlider, volume, LV_ANIM_OFF);
  lv_obj_add_event_cb(volSlider, volChanged, LV_EVENT_VALUE_CHANGED, NULL);

  // pusty element rozpychajacy: przycisk USB zostaje przy prawej krawedzi
  lv_obj_t *spacer = lv_obj_create(volRow);
  lv_obj_remove_style_all(spacer);
  lv_obj_set_height(spacer, 1);
  lv_obj_set_flex_grow(spacer, 1);

  lv_obj_t *bu = lv_btn_create(volRow);   // tryb pendrive
  lv_obj_set_size(bu, 44, 24);
  lv_obj_set_style_pad_all(bu, 0, 0);
  lv_obj_set_style_bg_color(bu, lv_color_hex(0x6A1B9A), 0);
  lv_obj_t *lu = lv_label_create(bu);
  lv_label_set_text(lu, LV_SYMBOL_USB);
  lv_obj_center(lu);
  lv_obj_add_event_cb(bu, usbClicked, LV_EVENT_CLICKED, NULL);

  lv_timer_create(infoTimer, 250, NULL);
}

// =====================================================================
static void hwInit()
{
  i2c_master_Init();
  i2c_master_bus_handle_t bus = NULL;
  ESP_ERROR_CHECK(i2c_master_get_bus_handle(0, &bus));
  ESP_ERROR_CHECK(esp_io_expander_new_i2c_tca9554(bus, ESP_IO_EXPANDER_I2C_TCA9554_ADDRESS_000, &io_expander));
  // NS_MODE: tryb wzmacniacza glosnika, SYS_EN: podtrzymanie zasilania z akumulatora
  esp_io_expander_set_dir(io_expander, EXAMPLE_EXIO_PIN_NS_MODE | EXAMPLE_EXIO_PIN_SYS_EN, IO_EXPANDER_OUTPUT);
  esp_io_expander_set_level(io_expander, EXAMPLE_EXIO_PIN_NS_MODE | EXAMPLE_EXIO_PIN_SYS_EN, 1);
}

static void audioInit()
{
  set_codec_board_type("S3_LCD_3_49");
  codec_init_cfg_t cfg = {};
  cfg.in_mode = CODEC_I2S_MODE_TDM;
  cfg.out_mode = CODEC_I2S_MODE_TDM;
  cfg.in_use_tdm = false;
  cfg.reuse_dev = false;
  ESP_ERROR_CHECK(init_codec(&cfg));
  playback = get_playback_handle();
  codecOpen(44100);
}

void setup()
{
  Serial.begin(115200);
  plMutex = xSemaphoreCreateMutex();
  sdMutex = xSemaphoreCreateMutex();

  // pendrive: interfejs MSC jest w deskryptorze od startu, ale bez nosnika, dopoki nie wlaczymy trybu USB
  msc.vendorID("ESP32");
  msc.productID("SD Player");
  msc.productRevision("1.0");
  msc.onRead(mscRead);
  msc.onWrite(mscWrite);
  msc.onStartStop(mscStartStop);
  msc.isWritable(true);
  msc.mediaPresent(false);

  // zapisane ustawienia
  prefs.begin("player", false);
  volume = constrain(prefs.getInt("vol", volume), 0, 100);
  savedDir = prefs.getString("dir", "");
  Serial.printf("Ustawienia: glosnosc %d, katalog '%s'\n", volume, savedDir.c_str());

  hwInit();
  lvgl_port_init();
  audioInit();   // codecOpen ustawia zapisana glosnosc

  // proby montowania co 1 s przy braku karty nie powinny zasmiecac konsoli
  esp_log_level_set("vfs_fat_sdmmc", ESP_LOG_NONE);
  esp_log_level_set("sdmmc_common", ESP_LOG_NONE);
  esp_log_level_set("sdmmc_sd", ESP_LOG_NONE);
  esp_log_level_set("sdmmc_req", ESP_LOG_NONE);
  esp_log_level_set("sdmmc_cmd", ESP_LOG_NONE);
  esp_log_level_set("sdmmc_init", ESP_LOG_NONE);

  sdPresent = sdMount();
  String dir = sdPresent ? startDir() : String("/");
  Serial.printf("Karta SD: %s\n", sdPresent ? "OK" : "BRAK");

  if (lvgl_lock(-1)) {
    buildUi();
    showDir(dir);   // przy braku karty pokazuje "Brak karty SD"
    lvgl_unlock();
  }

  // FLAC potrzebuje wiecej stosu niz MP3
  xTaskCreatePinnedToCore(audioTask, "audio", 24 * 1024, NULL, 5, NULL, 1);
  xTaskCreatePinnedToCore(sdTask, "sd_detect", 6 * 1024, NULL, 2, NULL, 1);
}

void loop()
{
  vTaskDelay(pdMS_TO_TICKS(1000));
}
