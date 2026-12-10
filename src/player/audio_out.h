// Modul player / audio_out - wyjscie audio: kodek ES8311 (esp_codec_dev).
// Kodek pracuje zawsze w stereo 16 bit; czestotliwosc probkowania zmienia sie w locie wg pliku.
// Liczy tez odtworzone ramki, z ktorych wynika czas utworu.
//
// player module / audio_out - audio output: ES8311 codec (esp_codec_dev).
// The codec always runs 16-bit stereo; the sample rate follows the file on the fly.
// It also counts played frames, which give the track time.
#ifndef AUDIO_OUT_H
#define AUDIO_OUT_H

#include <stddef.h>
#include <stdint.h>

// Inicjalizuje kodek plytki (I2S, ES8311), otwiera go z AUDIO_DEFAULT_RATE i ustawia glosnosc 0..100.
// Initializes the board codec (I2S, ES8311), opens it at AUDIO_DEFAULT_RATE and sets the volume 0..100.
void audio_out_init(int volume);

// Wysyla probki do kodeka (blokuje, az zmieszcza sie w buforze I2S). pcm: probki przeplatane,
// frames ramek po ch kanalow; mono i wielokanal sa zamieniane na stereo. Zmiana rate otwiera kodek od nowa.
// Sends samples to the codec (blocks until they fit in the I2S buffer). pcm: interleaved samples,
// frames frames of ch channels; mono and multichannel are converted to stereo. A new rate reopens the codec.
void audio_out_write(const int16_t *pcm, size_t frames, int ch, int rate);

// Wysyla krotki kawalek ciszy (podczas pauzy, zeby kodek nie powtarzal resztek bufora).
// Sends a short piece of silence (during pause, so the codec does not repeat buffer leftovers).
void audio_out_silence();

// Ustawia glosnosc 0..100 i zwraca aktualna.
// Sets the volume 0..100 and returns the current one.
void audio_out_setVolume(int volume);
int audio_out_volume();

// Licznik odtworzonych ramek: zerowanie (nowy utwor), czas w sekundach, aktualna czestotliwosc kodeka.
// Played-frames counter: reset (new track), time in seconds, current codec sample rate.
void audio_out_resetPosition();
uint32_t audio_out_seconds();
int audio_out_rate();

#endif
