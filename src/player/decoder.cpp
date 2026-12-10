// Modul player / decoder - implementacja (opis w decoder.h).
// player module / decoder - implementation (see decoder.h).

#include "player/decoder.h"
#include "player/audio_out.h"
#include "source/sd_card.h"
#include "lang/strings.h"
#include "MP3DecoderHelix.h"
#include "AACDecoderHelix.h"
#include "dr_flac.h"
#include "dr_wav.h"

using namespace libhelix;

// Callback Helix MP3: zdekodowana ramka -> audio_out.
// Helix MP3 callback: decoded frame -> audio_out.
static void mp3Callback(MP3FrameInfo &info, int16_t *pcm, size_t len, void *ref)
{
  size_t frames = len / info.nChans;
  audio_out_write(pcm, frames, info.nChans, info.samprate);
}

// Callback Helix AAC: zdekodowana ramka -> audio_out.
// Helix AAC callback: decoded frame -> audio_out.
static void aacCallback(AACFrameInfo &info, int16_t *pcm, size_t len, void *ref)
{
  size_t frames = len / info.nChans;
  audio_out_write(pcm, frames, info.nChans, info.sampRateOut);
}

static MP3DecoderHelix mp3(mp3Callback);
static AACDecoderHelix aac(aacCallback);

static File audioFile;

// Callbacki dr_flac / dr_wav: odczyt, przesuniecie i pozycja w pliku (File z karty).
// dr_flac / dr_wav callbacks: read, seek and position in the file (File on the card).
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

static volatile MediaFormat curFmt = MEDIA_NONE;
static volatile uint32_t totalSec = 0;
static drflac *flac = NULL;
static drwav wav;
static bool wavOpen = false;

// Format i dlugosc otwartego pliku.
// Format and length of the open file.
MediaFormat decoder_format() { return curFmt; }
uint32_t decoder_totalSec() { return totalSec; }

// Konczy dekoder aktywnego formatu i zamyka plik.
// Ends the decoder of the active format and closes the file.
void decoder_close()
{
  if (curFmt == MEDIA_MP3) mp3.end();
  if (curFmt == MEDIA_AAC) aac.end();
  if (flac) { drflac_close(flac); flac = NULL; }
  if (wavOpen) { drwav_uninit(&wav); wavOpen = false; }
  if (audioFile) audioFile.close();
  curFmt = MEDIA_NONE;
}

// Otwiera plik, startuje dekoder wg formatu; dla FLAC/WAV czyta naglowek i dlugosc.
// Opens the file, starts the decoder by format; for FLAC/WAV reads the header and the length.
bool decoder_open(const String &path)
{
  decoder_close();
  audioFile = source_openFile(path);
  if (!audioFile) return false;
  MediaFormat f = media_formatOf(path);
  audio_out_resetPosition();
  totalSec = 0;
  switch (f) {
    case MEDIA_MP3: mp3.begin(); break;
    case MEDIA_AAC: aac.begin(); break;
    case MEDIA_FLAC:
      flac = drflac_open(fileRead, flacSeek, flacTell, &audioFile, NULL);
      if (!flac) { audioFile.close(); return false; }
      if (flac->sampleRate) totalSec = flac->totalPCMFrameCount / flac->sampleRate;
      Serial.printf(LOG_FLAC_INFO, (unsigned)flac->sampleRate, flac->channels, flac->bitsPerSample);
      break;
    case MEDIA_WAV:
      wavOpen = drwav_init(&wav, fileRead, wavSeek, wavTell, &audioFile, NULL);
      if (!wavOpen) { audioFile.close(); return false; }
      if (wav.sampleRate) totalSec = wav.totalPCMFrameCount / wav.sampleRate;
      Serial.printf(LOG_WAV_INFO, (unsigned)wav.sampleRate, wav.channels, wav.bitsPerSample);
      break;
    default: audioFile.close(); return false;
  }
  curFmt = f;
  return true;
}

// MP3/AAC: 2 KB pliku do dekodera Helix (wynik idzie przez callback).
// FLAC/WAV: porcja ramek PCM 16 bit wprost do audio_out.
// MP3/AAC: 2 KB of the file into the Helix decoder (output goes through the callback).
// FLAC/WAV: a chunk of 16-bit PCM frames straight to audio_out.
bool decoder_step()
{
  static uint8_t buf[2048];
  static int16_t pcm[1024 * 2];
  switch (curFmt) {
    case MEDIA_MP3:
    case MEDIA_AAC: {
      int n = audioFile.read(buf, sizeof(buf));
      if (n <= 0) return false;
      if (curFmt == MEDIA_MP3) mp3.write(buf, n); else aac.write(buf, n);
      return true;
    }
    case MEDIA_FLAC: {
      // wielokanalowe pliki czytamy mniejszymi porcjami, zeby zmiescic sie w buforze
      size_t want = (sizeof(pcm) / sizeof(int16_t)) / max<int>(flac->channels, 1);
      drflac_uint64 n = drflac_read_pcm_frames_s16(flac, want, pcm);
      if (n == 0) return false;
      audio_out_write(pcm, n, flac->channels, flac->sampleRate);
      return true;
    }
    case MEDIA_WAV: {
      size_t want = (sizeof(pcm) / sizeof(int16_t)) / max<int>(wav.channels, 1);
      drwav_uint64 n = drwav_read_pcm_frames_s16(&wav, want, pcm);
      if (n == 0) return false;
      audio_out_write(pcm, n, wav.channels, wav.sampleRate);
      return true;
    }
    default: return false;
  }
}
