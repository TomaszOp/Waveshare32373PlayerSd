// Modul player / decoder - dekodery: MP3 i AAC (Helix), FLAC i WAV (dr_flac / dr_wav).
// Czyta plik z karty kawalkami i przekazuje zdekodowane probki do audio_out.
// Wszystkie funkcje wolac pod source_lock (czytaja z karty). Otwarty moze byc tylko jeden plik.
//
// player module / decoder - decoders: MP3 and AAC (Helix), FLAC and WAV (dr_flac / dr_wav).
// Reads the file from the card in chunks and passes decoded samples to audio_out.
// Call all functions under source_lock (they read the card). Only one file can be open.
#ifndef DECODER_H
#define DECODER_H

#include <Arduino.h>
#include "source/media_files.h"

// Zamyka poprzedni plik i otwiera nowy; format wg rozszerzenia. Zeruje licznik czasu.
// false = nie da sie otworzyc pliku albo naglowka FLAC/WAV.
// Closes the previous file and opens a new one; format by extension. Resets the time counter.
// false = the file or its FLAC/WAV header cannot be opened.
bool decoder_open(const String &path);

// Zamyka plik i zwalnia dekoder. Bezpieczne, gdy nic nie jest otwarte.
// Closes the file and frees the decoder. Safe when nothing is open.
void decoder_close();

// Dekoduje kolejny kawalek i wysyla go do audio_out. false = koniec pliku albo blad odczytu.
// Decodes the next chunk and sends it to audio_out. false = end of file or read error.
bool decoder_step();

// Format otwartego pliku (MEDIA_NONE = nic nie jest otwarte).
// Format of the open file (MEDIA_NONE = nothing open).
MediaFormat decoder_format();

// Dlugosc utworu w sekundach; 0 = nieznana (MP3/AAC).
// Track length in seconds; 0 = unknown (MP3/AAC).
uint32_t decoder_totalSec();

#endif
