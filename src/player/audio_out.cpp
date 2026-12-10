// Modul player / audio_out - implementacja (opis w audio_out.h).
// player module / audio_out - implementation (see audio_out.h).

#include <Arduino.h>
#include "player/audio_out.h"
#include "app_config.h"
#include "codec_board.h"
#include "codec_init.h"

static esp_codec_dev_handle_t playback = NULL;
static volatile int curRate = 0;
static volatile int volume = AUDIO_DEFAULT_VOLUME;
static volatile uint64_t playedFrames = 0;
static int16_t outBuf[2 * 2048];

// Otwiera kodek z nowa czestotliwoscia (stereo, 16 bit) i ustawia glosnosc; nic nie robi, gdy sie nie zmienila.
// Opens the codec at a new sample rate (stereo, 16-bit) and sets the volume; does nothing when it is unchanged.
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

// Konfiguracja kodeka plytki "S3_LCD_3_49" (TDM), uchwyt wyjscia, otwarcie z AUDIO_DEFAULT_RATE.
// Board codec setup "S3_LCD_3_49" (TDM), output handle, open at AUDIO_DEFAULT_RATE.
void audio_out_init(int vol)
{
  volume = vol;
  set_codec_board_type("S3_LCD_3_49");
  codec_init_cfg_t cfg = {};
  cfg.in_mode = CODEC_I2S_MODE_TDM;
  cfg.out_mode = CODEC_I2S_MODE_TDM;
  cfg.in_use_tdm = false;
  cfg.reuse_dev = false;
  ESP_ERROR_CHECK(init_codec(&cfg));
  playback = get_playback_handle();
  codecOpen(AUDIO_DEFAULT_RATE);   // ustawia tez zapisana glosnosc
}

// Stereo idzie wprost do kodeka; inne liczby kanalow sa przepisywane do outBuf jako stereo.
// Stereo goes straight to the codec; other channel counts are copied into outBuf as stereo.
void audio_out_write(const int16_t *pcm, size_t frames, int ch, int rate)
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

// 512 probek ciszy do kodeka.
// 512 samples of silence to the codec.
void audio_out_silence()
{
  static int16_t silence[512] = {0};
  esp_codec_dev_write(playback, silence, sizeof(silence));
}

// Zapamietuje glosnosc i ustawia ja w kodeku.
// Stores the volume and sets it on the codec.
void audio_out_setVolume(int v)
{
  volume = v;
  esp_codec_dev_set_out_vol(playback, volume);
}

// Proste odczyty: glosnosc, zerowanie licznika, czas, czestotliwosc.
// Simple getters: volume, counter reset, time, sample rate.
int audio_out_volume() { return volume; }
void audio_out_resetPosition() { playedFrames = 0; }
uint32_t audio_out_seconds() { return curRate ? (uint32_t)(playedFrames / curRate) : 0; }
int audio_out_rate() { return curRate; }
