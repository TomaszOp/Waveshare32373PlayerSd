# SD Card Audio Player – Waveshare ESP32-S3-Touch-LCD-3.49 V2

[English](#english) | [Polski](#polski)

<a id="english"></a>

## English

A simple microSD music player with a touch UI (LVGL 8) for the
**Waveshare ESP32-S3-Touch-LCD-3.49 V2** board (SKU 32373): 640×172 landscape screen,
folder browsing, MP3/AAC/FLAC/WAV, saved settings and a USB flash-drive mode.

### Features

- **SD card browser** – list of folders and audio files (sorted alphabetically, case-insensitive),
  tap a folder to open it, `..` goes one level up.
- **Formats**: MP3, AAC (`.aac`, ADTS) – Helix decoder; FLAC, WAV – `dr_flac` / `dr_wav`.
  24-bit FLAC/WAV and any sample rate are converted to 16-bit, the codec follows the file's
  sample rate, mono is played on both channels.
- **Controls**: previous / play-pause / stop / next, volume slider. When a track ends,
  the next one from the same folder plays.
- **Info line**: track name, format, elapsed / total time (FLAC, WAV), sample rate.
- **Save settings** (green floppy button) – volume always, current folder only when a card is
  inserted. Stored in NVS (Preferences, namespace `player`). On boot the volume is restored and
  the list opens in the saved folder if the card is present and the folder exists.
- **SD card detection** – the board has no card-detect pin, so every 1 s the program reads
  sector 0. On removal: playback stops, "Brak karty SD" (no SD card) is shown. On insertion:
  the card is mounted automatically and the list appears.
- **Polish (and other European, Cyrillic) characters** in file names and the whole UI –
  custom fonts `src/fonts/font_pl_14.c` / `font_pl_16.c`.
- **Physical buttons** – full control with BOOT and PWR (navigation, volume, power off).
- **USB flash-drive mode** (purple USB button) – the SD card appears on the computer as a
  removable drive "ESP32 SD Player" (read/write), exclusively owned by the computer.

### Hardware

| Part | Connection |
|---|---|
| AXS15231B display 172×640, QSPI (used as 640×172, software rotation) | CS 9, CLK 10, D0–D3 11–14, TE 21, backlight GPIO42 (**active low**) + BL_EN on the expander |
| Touch | I2C SDA 17, SCL 18 (address 0x3B) |
| TCA9554 I/O expander | I2C SDA 47, SCL 48 – LCD reset, BL_EN, SYS_EN (battery power hold), NS_MODE (amplifier) |
| ES8311 codec (output) / ES7210 (microphones) | I2S MCLK 7, BCLK 15, WS 46, DOUT 45, DIN 6 |
| microSD card | SDMMC 1-bit: CLK 41, CMD 39, D0 40 (no D1/D2, no card-detect pin) |
| USB-C | ESP32-S3 native USB (TinyUSB: CDC + MSC) |

Format the SD card as **FAT32**.

### Build and upload

PlatformIO project, pioarduino platform 55.03.30 (Arduino-ESP32 3.3.0, ESP-IDF 5.5).

```bash
pio run                 # build
pio run -t upload       # upload
pio device monitor      # serial console, 115200
```

USB runs in TinyUSB mode (`ARDUINO_USB_MODE=0`); the `/dev/ttyACM*` port (ACM0 or ACM1) is
provided by the program. PlatformIO resets the board into the bootloader by opening the port at
1200 baud (`board_upload.use_1200bps_touch`). If upload fails (e.g. the program hung):
hold **BOOT**, press and release **RESET**, release BOOT, then `pio run -t upload`.
After a manual upload press RESET.

### Usage

Landscape screen: path and list on the left, control panel on the right.

| Element | Action |
|---|---|
| Folder in the list | open folder |
| `.. (w górę)` | one level up |
| File | play; playlist = all audio files in the current folder |
| ⏮ / ⏭ | previous / next track (wraps around) |
| ▶ / ⏸ | pause / resume (when stopped – last track) |
| ⏹ | stop |
| Slider | volume 0–100 |
| 💾 (green) | save volume and folder |
| USB (purple) | flash-drive mode |

#### Physical buttons

Everything available by touch can also be done with the two side buttons, **BOOT** (GPIO0) and
**PWR** (GPIO16). There are two windows (focus zones): **LIST** (folders and files) and
**CONTROLS** (⏮ ▶/⏸ ⏹ ⏭ 💾, volume slider, USB). The selected list item looks like a row pressed by touch
(darker, slightly wider); the selected control has a yellow frame. The file being played is shown in green. The list scrolls
to the selection automatically. Touch keeps working at the same time.

| Button | LIST | CONTROLS |
|---|---|---|
| BOOT click | next item (down) | next control |
| PWR click | previous item (up) | previous control |
| BOOT double click | switch to CONTROLS ("Kontrolki") | switch to LIST ("Lista") |
| PWR double click | jump to the top of the list | jump to the first control |
| BOOT hold (~0.7 s) | playing → stop; otherwise play file / enter folder | press the control; on the volume slider: enter / leave editing |
| PWR hold (1–3 s, on release) | playing → stop; otherwise play file / enter folder (list selection) | same |
| PWR hold > 3 s | power off on battery (SYS_EN off, as in the Waveshare firmware); on USB power a message is shown | same |

Volume editing (green frame on the slider): BOOT click = +5, PWR click = −5, BOOT hold = end of
editing (a double click also ends it). In USB mode only "Zakończ" is selectable; BOOT hold or
PWR hold presses it.

#### USB flash-drive mode

1. Press the USB button – playback stops, the card is released by the ESP and exposed to the
   computer. The screen shows "Tryb USB – nie wyjmuj karty" (USB mode – do not remove the card)
   with a data/speed counter (also printed to the console every 2 s).
2. Copy files on the computer.
3. **Eject the drive on the computer** – the mode ends automatically (or use "Zakończ"
   after ejecting). The card is remounted and the list refreshed.

Sectors are transferred directly with the `sdmmc` driver (multi-sector commands, 40 MHz clock).
The limit is USB Full-Speed (12 Mbit/s) – about 0.8–1 MB/s in practice.
In USB mode the card belongs to the computer only – simultaneous access by the ESP and the
computer would corrupt the FAT file system.

### Project structure

```
platformio.ini            configuration (board, PSRAM, TinyUSB, 1200bps touch)
include/lv_conf.h         LVGL 8 configuration (default font font_pl_14)
src/main.cpp              player: UI, decoders, SD card, settings, USB mode
src/lvgl_port.c/.h        AXS15231B display + touch + LVGL (from Waveshare examples, 90° rotation)
src/i2c_bsp.c/.h          I2C buses (Waveshare)
src/user_config.h         pins and resolution (Waveshare)
src/fonts/font_pl_*.c     fonts with Polish characters (generated)
lib/axs15231b, touch,     drivers from the Waveshare ESP32-S3-Touch-LCD-3.49-V2 repository
    tca9554, codec_board,
    esp_codec_dev, lvgl
lib/dr_libs               dr_flac.h, dr_wav.h
tools/gen_font.py         LVGL font generator (Pillow, no lv_font_conv needed)
```

The `arduino-libhelix` library (MP3/AAC) is fetched by PlatformIO (`lib_deps`).
Folders `_old_*` are backups made during development (an earlier project for a different board
and a firmware dump) – they are not used by the build and can be deleted.

### Configuration

- `src/user_config.h`: `Rotated` – `USER_DISP_ROT_90` (landscape, default) or
  `USER_DISP_ROT_NONO` (portrait, the UI layout is designed for landscape).
- `src/main.cpp`: `SD_CLK_PIN` / `SD_CMD_PIN` / `SD_D0_PIN`, default `volume` (70),
  card check period in `sdTask` (1 s), `USB_BUF` (= TinyUSB MSC buffer, 4096).
- `include/lv_conf.h`: `LV_FONT_DEFAULT`, `LV_FONT_CUSTOM_DECLARE`.

#### Fonts

The fonts contain ASCII, Latin-1, Latin Extended-A (Polish letters), Cyrillic, typography,
€ and the LVGL icons (`LV_SYMBOL_*`). Another size or extra characters:

```bash
python3 tools/gen_font.py 20 src/fonts/font_pl_20.c
```

Character ranges are set in `TEXT_RANGES` in `tools/gen_font.py`. Add a new font to
`LV_FONT_CUSTOM_DECLARE` in `include/lv_conf.h`.

### Architecture (short)

- **Audio task** (core 1, priority 5) – handles commands (play/stop/next…) and decoding;
  it never calls LVGL, the "now playing" text goes through a buffer read by a UI timer.
- **LVGL task** (core 0) – user interface; a 250 ms timer refreshes status and time.
- **Card detection task** (core 1, priority 2) – checks / mounts the card every 1 s.
- **Button task** (core 1, priority 3) – polls BOOT/PWR every 5 ms, sends click / double /
  long events to a queue processed by an LVGL timer (all UI changes happen in the LVGL task).
- Every card access is guarded by `sdMutex`. Lock order: `lvgl_lock` first, then `sdMutex`.
- In USB mode the audio and detection tasks do not touch the card.

### Known limitations

- No `.m4a` (MP4 container) or `.ogg` support.
- The card works in 1-bit mode only (that is how it is wired on the V2 board).
- No seeking within a track.
- The USB device name shown by the OS comes from the PlatformIO board definition
  ("ESP32-S3-DevKitC-1-N8").

### Sources and licenses

- Display/touch/codec/expander drivers and LVGL port: Waveshare examples,
  `waveshareteam/ESP32-S3-Touch-LCD-3.49-V2`.
- LVGL 8 – MIT.
- `arduino-libhelix` (Helix MP3/AAC decoders) – pschatzmann, RPSL/RCSL (Helix) licenses.
- `dr_flac`, `dr_wav` – mackron/dr_libs, public domain / MIT-0.
- Montserrat font – SIL Open Font License 1.1; Font Awesome 5 icons – SIL OFL 1.1
  (both taken from the LVGL repository).

---

<a id="polski"></a>

## Polski

Prosty odtwarzacz muzyki z karty microSD z dotykowym interfejsem (LVGL 8) dla płytki
**Waveshare ESP32-S3-Touch-LCD-3.49 V2** (SKU 32373): ekran 640×172 w poziomie, przeglądanie
katalogów, MP3/AAC/FLAC/WAV, zapis ustawień i tryb pendrive USB.

### Funkcje

- **Przeglądanie karty SD** – lista katalogów i plików audio (posortowana alfabetycznie, bez
  rozróżniania wielkości liter), wejście do katalogu dotknięciem, `..` – katalog wyżej.
- **Formaty**: MP3, AAC (`.aac`, ADTS) – dekoder Helix; FLAC, WAV – `dr_flac` / `dr_wav`.
  FLAC/WAV 24-bit i dowolne częstotliwości próbkowania są przeliczane do 16 bit, kodek
  przełącza się na częstotliwość pliku; mono gra na oba kanały.
- **Sterowanie**: poprzedni / play-pauza / stop / następny, suwak głośności. Po zakończeniu
  utworu odtwarzany jest następny z tego samego katalogu.
- **Informacje**: nazwa utworu, format, czas odtwarzania / długość (FLAC, WAV), częstotliwość.
- **Zapis ustawień** (zielony przycisk z dyskietką) – głośność zawsze, bieżący katalog tylko
  przy włożonej karcie. Zapis w NVS (Preferences, przestrzeń `player`). Przy starcie
  przywracana jest głośność, a lista otwiera się w zapisanym katalogu, jeśli karta jest
  włożona i katalog istnieje.
- **Wykrywanie karty SD** – płytka nie ma pinu detekcji, więc co 1 s program czyta sektor 0
  karty. Po wyjęciu: zatrzymanie odtwarzania, „Brak karty SD”. Po włożeniu: automatyczne
  zamontowanie i pokazanie listy.
- **Polskie znaki** (i inne europejskie, cyrylica) w nazwach plików i w całym interfejsie –
  własne czcionki `src/fonts/font_pl_14.c` / `font_pl_16.c`.
- **Przyciski fizyczne** – pełna obsługa przyciskami BOOT i PWR (nawigacja, głośność, wyłączanie).
- **Tryb pendrive USB** (fioletowy przycisk USB) – karta SD widoczna w komputerze jako dysk
  wymienny „ESP32 SD Player” (odczyt i zapis), na wyłączność komputera.

### Sprzęt

| Element | Podłączenie |
|---|---|
| Ekran AXS15231B 172×640, QSPI (używany jako 640×172, obrót programowy) | CS 9, CLK 10, D0–D3 11–14, TE 21, podświetlenie GPIO42 (**aktywne stanem niskim**) + BL_EN na ekspanderze |
| Dotyk | I2C SDA 17, SCL 18 (adres 0x3B) |
| Ekspander TCA9554 | I2C SDA 47, SCL 48 – reset LCD, BL_EN, SYS_EN (podtrzymanie zasilania), NS_MODE (wzmacniacz) |
| Kodek ES8311 (wyjście) / ES7210 (mikrofony) | I2S MCLK 7, BCLK 15, WS 46, DOUT 45, DIN 6 |
| Karta microSD | SDMMC 1-bit: CLK 41, CMD 39, D0 40 (brak D1/D2 i pinu detekcji) |
| USB-C | natywny USB ESP32-S3 (TinyUSB: CDC + MSC) |

Kartę SD należy sformatować jako **FAT32**.

### Kompilacja i wgrywanie

Projekt PlatformIO, platforma pioarduino 55.03.30 (Arduino-ESP32 3.3.0, ESP-IDF 5.5).

```bash
pio run                 # kompilacja
pio run -t upload       # wgranie
pio device monitor      # konsola, 115200
```

USB działa w trybie TinyUSB (`ARDUINO_USB_MODE=0`), port `/dev/ttyACM*` (ACM0 lub ACM1) jest
realizowany przez program. PlatformIO resetuje płytkę do bootloadera, otwierając port z
prędkością 1200 bodów (`board_upload.use_1200bps_touch`). Jeśli wgrywanie się nie uda (np.
program się zawiesił): trzymaj **BOOT**, naciśnij i puść **RESET**, puść BOOT, a potem
`pio run -t upload`. Po wgraniu w trybie ręcznym naciśnij RESET.

### Obsługa

Ekran poziomy: po lewej ścieżka i lista, po prawej panel sterowania.

| Element | Działanie |
|---|---|
| Katalog na liście | wejście do katalogu |
| `.. (w górę)` | katalog wyżej |
| Plik | odtwarzanie; playlista = wszystkie pliki audio z bieżącego katalogu |
| ⏮ / ⏭ | poprzedni / następny utwór (z zawijaniem) |
| ▶ / ⏸ | pauza / wznowienie (gdy nic nie gra – ostatni utwór) |
| ⏹ | stop |
| Suwak | głośność 0–100 |
| 💾 (zielony) | zapis głośności i katalogu |
| USB (fioletowy) | tryb pendrive |

#### Przyciski fizyczne

Wszystko, co da się zrobić dotykiem, można też zrobić dwoma przyciskami na obudowie: **BOOT**
(GPIO0) i **PWR** (GPIO16). Są dwa okna (strefy fokusu): **LISTA** (katalogi i pliki) i
**KONTROLKI** (⏮ ▶/⏸ ⏹ ⏭ 💾, suwak głośności, USB). Zaznaczona pozycja listy wygląda jak wiersz
naciśnięty dotykiem (przyciemniona, lekko poszerzona), zaznaczona kontrolka ma żółtą ramkę. Odtwarzany plik jest wyświetlany na zielono. Lista sama
przewija się do zaznaczenia. Dotyk działa równolegle.

| Przycisk | LISTA | KONTROLKI |
|---|---|---|
| BOOT kliknięcie | następna pozycja (w dół) | następna kontrolka |
| PWR kliknięcie | poprzednia pozycja (w górę) | poprzednia kontrolka |
| BOOT dwuklik | przejście do KONTROLEK („Kontrolki”) | przejście do LISTY („Lista”) |
| PWR dwuklik | skok na górę listy | pierwsza kontrolka |
| BOOT przytrzymanie (~0,7 s) | gra → stop; nie gra → odtwórz plik / wejdź do katalogu | naciśnięcie kontrolki; na suwaku: wejście / wyjście z edycji |
| PWR przytrzymanie (1–3 s, przy puszczeniu) | gra → stop; nie gra → odtwórz plik / wejdź do katalogu (zaznaczenie z listy) | tak samo |
| PWR przytrzymanie > 3 s | wyłączenie przy zasilaniu z akumulatora (SYS_EN, jak w firmware Waveshare); przy zasilaniu z USB tylko komunikat | tak samo |

Edycja głośności (zielona ramka na suwaku): BOOT kliknięcie = +5, PWR kliknięcie = −5, BOOT
przytrzymanie = koniec edycji (dwuklik też ją kończy). W trybie USB jedynym elementem do wyboru
jest „Zakończ” – naciska go przytrzymanie BOOT albo PWR.

#### Tryb pendrive USB

1. Naciśnij przycisk USB – odtwarzanie się zatrzymuje, karta jest zwolniona po stronie ESP
   i udostępniona komputerowi. Na ekranie: „Tryb USB – nie wyjmuj karty” oraz licznik
   przesłanych danych i prędkości (także w konsoli co 2 s).
2. Kopiuj pliki w komputerze.
3. **Wysuń dysk w komputerze** – tryb kończy się automatycznie (albo przyciskiem „Zakończ”
   po wysunięciu). Karta jest montowana od nowa i lista się odświeża.

Sektory są przesyłane bezpośrednio sterownikiem `sdmmc` (polecenia wielosektorowe, zegar
40 MHz). Limitem jest USB Full-Speed (12 Mbit/s) – realnie ok. 0,8–1 MB/s.
W trybie USB karta należy wyłącznie do komputera – jednoczesny dostęp ESP i komputera
uszkodziłby system plików FAT.

### Struktura projektu

```
platformio.ini            konfiguracja (płytka, PSRAM, TinyUSB, 1200bps touch)
include/lv_conf.h         konfiguracja LVGL 8 (domyślna czcionka font_pl_14)
src/main.cpp              odtwarzacz: UI, dekodery, karta SD, ustawienia, tryb USB
src/lvgl_port.c/.h        ekran AXS15231B + dotyk + LVGL (z przykładów Waveshare, obrót 90°)
src/i2c_bsp.c/.h          magistrale I2C (Waveshare)
src/user_config.h         piny i rozdzielczość (Waveshare)
src/fonts/font_pl_*.c     czcionki z polskimi znakami (generowane)
lib/axs15231b, touch,     sterowniki z repozytorium Waveshare ESP32-S3-Touch-LCD-3.49-V2
    tca9554, codec_board,
    esp_codec_dev, lvgl
lib/dr_libs               dr_flac.h, dr_wav.h
tools/gen_font.py         generator czcionek LVGL (Pillow, bez lv_font_conv)
```

Biblioteka `arduino-libhelix` (MP3/AAC) jest pobierana przez PlatformIO (`lib_deps`).
Katalogi `_old_*` to kopie zapasowe z czasu tworzenia projektu (wcześniejszy projekt dla innej
płytki i zrzut firmware) – nie biorą udziału w kompilacji i można je usunąć.

### Konfiguracja

- `src/user_config.h`: `Rotated` – `USER_DISP_ROT_90` (poziomo, domyślnie) albo
  `USER_DISP_ROT_NONO` (pionowo; układ interfejsu jest zaprojektowany na poziom).
- `src/main.cpp`: `SD_CLK_PIN` / `SD_CMD_PIN` / `SD_D0_PIN`, domyślna `volume` (70),
  okres sprawdzania karty w `sdTask` (1 s), `USB_BUF` (= bufor TinyUSB MSC, 4096).
- `include/lv_conf.h`: `LV_FONT_DEFAULT`, `LV_FONT_CUSTOM_DECLARE`.

#### Czcionki

Czcionki zawierają ASCII, Latin-1, Latin Extended-A (polskie litery), cyrylicę, typografię,
€ oraz ikony LVGL (`LV_SYMBOL_*`). Inny rozmiar lub dodatkowe znaki:

```bash
python3 tools/gen_font.py 20 src/fonts/font_pl_20.c
```

Zakresy znaków ustawia się w `TEXT_RANGES` w `tools/gen_font.py`. Nową czcionkę trzeba dodać
do `LV_FONT_CUSTOM_DECLARE` w `include/lv_conf.h`.

### Architektura (skrót)

- **Wątek audio** (rdzeń 1, priorytet 5) – obsługa poleceń (play/stop/next…) i dekodowanie;
  nie wywołuje LVGL, tekst „teraz grane” przekazuje przez bufor odczytywany przez timer UI.
- **Wątek LVGL** (rdzeń 0) – interfejs; timer co 250 ms odświeża status i czas.
- **Wątek wykrywania karty** (rdzeń 1, priorytet 2) – co 1 s sprawdza / montuje kartę.
- **Wątek przycisków** (rdzeń 1, priorytet 3) – co 5 ms odczytuje BOOT/PWR i wysyła zdarzenia
  (klik / dwuklik / przytrzymanie) do kolejki obsługiwanej przez timer LVGL (wszystkie zmiany
  UI w wątku LVGL).
- Każdy dostęp do karty jest chroniony blokadą `sdMutex`. Kolejność blokad: najpierw
  `lvgl_lock`, potem `sdMutex`.
- W trybie USB wątki audio i wykrywania karty nie dotykają karty.

### Znane ograniczenia

- Brak obsługi `.m4a` (kontener MP4) i `.ogg`.
- Karta działa tylko w trybie 1-bit (tak jest poprowadzona na płytce V2).
- Brak przewijania w obrębie utworu.
- Nazwa urządzenia USB w systemie pochodzi z definicji płytki w PlatformIO
  („ESP32-S3-DevKitC-1-N8”).

### Źródła i licencje

- Sterowniki ekranu/dotyku/kodeka/ekspandera i port LVGL: przykłady Waveshare,
  `waveshareteam/ESP32-S3-Touch-LCD-3.49-V2`.
- LVGL 8 – MIT.
- `arduino-libhelix` (dekodery Helix MP3/AAC) – pschatzmann, licencje RPSL/RCSL (Helix).
- `dr_flac`, `dr_wav` – mackron/dr_libs, public domain / MIT-0.
- Czcionka Montserrat – SIL Open Font License 1.1; ikony Font Awesome 5 – SIL OFL 1.1
  (obie z repozytorium LVGL).
