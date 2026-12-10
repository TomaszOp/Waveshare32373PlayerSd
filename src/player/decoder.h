// Dekodery: MP3 i AAC (Helix), FLAC i WAV (dr_flac / dr_wav). Wynik idzie do audio_out.
// Wszystkie funkcje wolac pod source_lock (czytaja z karty).
#ifndef DECODER_H
#define DECODER_H

#include <Arduino.h>
#include "source/media_files.h"

bool decoder_open(const String &path);
void decoder_close();
bool decoder_step();              // dekoduje kolejny kawalek; false = koniec pliku albo blad
MediaFormat decoder_format();
uint32_t decoder_totalSec();      // 0 = nieznany (MP3/AAC)

#endif
