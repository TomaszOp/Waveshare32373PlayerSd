// Wyjscie audio: kodek ES8311 (esp_codec_dev). Zawsze stereo 16 bit, zmiana czestotliwosci w locie.
#ifndef AUDIO_OUT_H
#define AUDIO_OUT_H

#include <stddef.h>
#include <stdint.h>

void audio_out_init(int volume);
// pcm: probki przeplatane, frames ramek po ch kanalow (mono/wielokanal -> stereo)
void audio_out_write(const int16_t *pcm, size_t frames, int ch, int rate);
void audio_out_silence();                  // krotki kawalek ciszy (pauza)
void audio_out_setVolume(int volume);      // 0..100
int audio_out_volume();
// licznik odtworzonych ramek - do wyswietlania czasu
void audio_out_resetPosition();
uint32_t audio_out_seconds();
int audio_out_rate();

#endif
