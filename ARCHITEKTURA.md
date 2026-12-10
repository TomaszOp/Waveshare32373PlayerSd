# Program architecture / Architektura programu

[English](#english) | [Polski](#polski)

## Module dependencies / Zależności między modułami

Solid arrow = function call. Dashed arrow = event through the `app_events` queue (non-blocking) or callback.
Strzałka ciągła = wywołanie funkcji. Strzałka przerywana = zdarzenie przez kolejkę `app_events` (bez czekania) albo callback.

```mermaid
flowchart TB
    main["main.cpp<br/>init only / tylko inicjalizacja"]

    subgraph UI["ui – display + touch / ekran + dotyk"]
        ui["ui.cpp<br/>screen, list, panel, USB overlay<br/>ekran, lista, panel, nakładka USB"]
        nav["ui_nav.cpp<br/>button navigation<br/>nawigacja przyciskami"]
        port["lvgl_port.c<br/>AXS15231B + touch / dotyk"]
    end

    subgraph PLAYER["player – central module / moduł centralny"]
        player["player.cpp<br/>audio task, playlist<br/>wątek audio, playlista"]
        decoder["decoder.cpp<br/>MP3 / AAC / FLAC / WAV"]
        aout["audio_out.cpp<br/>ES8311 codec / kodek"]
    end

    subgraph SOURCE["source – music source / źródło muzyki"]
        sd["sd_card.cpp<br/>SD card, directories<br/>karta SD, katalogi"]
        usb["usb_disk.cpp<br/>USB flash-drive mode<br/>tryb pendrive"]
        media["media_files.cpp<br/>formats, names<br/>formaty, nazwy"]
    end

    io["io/buttons.cpp<br/>BOOT / PWR buttons<br/>przyciski BOOT / PWR"]
    settings["settings.cpp<br/>settings in NVS<br/>ustawienia w NVS"]
    board["board.cpp<br/>I2C, TCA9554, power<br/>I2C, TCA9554, zasilanie"]
    events(["app_events<br/>event queue / kolejka zdarzeń"])

    main --> UI
    main --> PLAYER
    main --> SOURCE
    main --> io
    main --> settings
    main --> board

    ui --> nav
    ui --> player
    ui --> sd
    ui --> usb
    ui --> settings
    nav --> player
    nav --> board
    port --> board

    player --> decoder
    decoder --> aout
    player --> sd
    decoder --> sd
    sd --> media
    usb --> sd

    io -.->|EV_BUTTON| events
    player -.->|EV_PLAYER_*| events
    sd -.->|EV_CARD_*| events
    usb -.->|EV_USB_EJECT| events
    events -.->|LVGL timer 20 ms / timer LVGL 20 ms| ui
    sd -.->|callback before unmount / przed odmontowaniem| player
```

All modules read constants from `app_config.h` and texts from `lang/strings.h` (left out of the diagram for clarity).
Wszystkie moduły czytają stałe z `app_config.h` i napisy z `lang/strings.h` (na diagramie pominięte dla czytelności).

---

## English

### Modules at a glance

The program is split into functional modules in `src/`. Each module has a `.h` file with its public
interface (`module_name()` functions) and a `.cpp` file with the implementation. Internal variables are
`static`, so other modules only see what is in the header.

| Module | Folder | Responsibility |
|---|---|---|
| **player** (central) | `src/player/` | audio task, playlist, commands, playback state, decoders, codec |
| **source** | `src/source/` | SD card: mounting, detection, lock, directories; USB flash-drive mode; file names and formats |
| **io** | `src/io/` | BOOT and PWR buttons: debounce, click / double click / long press |
| **ui** (display + touch) | `src/ui/` + `lvgl_port.c` | LVGL screen, file list, panel, USB overlay, button navigation, event handling |
| **settings** | `src/settings/` | saving and loading settings in NVS (volume, start directory) |
| **board** | `src/board/` + `i2c_bsp.c` | hardware start: I2C, TCA9554 expander, amplifier, power hold |
| **configuration** | `src/app_config.h` | all pins and constants of the program |
| **events** | `src/app_events.*` | event queue from the modules to the UI |
| **language** | `src/lang/strings.h` | all screen and console texts, PL and EN side by side |

### Files

```
platformio.ini              PlatformIO configuration (board, PSRAM, TinyUSB, -I src);
                            environments waveshare_s3_lcd_349_pl (default) and _en = language
include/lv_conf.h           LVGL 8 configuration (default font font_pl_14)

src/main.cpp                startup only: module init order (setup), empty loop
src/app_config.h            pins and constants: SD card, buttons and timings, audio, tasks, USB, NVS keys
src/app_events.h/.cpp       event queue (EV_BUTTON, EV_PLAYER_*, EV_CARD_*, EV_USB_EJECT)
src/lang/strings.h          texts: TXT_* (screen) and LOG_* (console), L("polski", "english")
src/user_config.h           display, touch and expander pins, resolution (Waveshare)
src/lvgl_port.c/.h          AXS15231B display driver + touch + LVGL port (Waveshare, 90° rotation)
src/i2c_bsp.c/.h            I2C buses (Waveshare)

src/board/board.h/.cpp      board_init(): I2C, TCA9554, NS_MODE, SYS_EN; board_setPowerHold()

src/player/player.h/.cpp    central module: audio task, commands, playlist, status, events
src/player/decoder.h/.cpp   decoders MP3/AAC (Helix), FLAC (dr_flac), WAV (dr_wav)
src/player/audio_out.h/.cpp ES8311 codec: opened at the file's sample rate, mono->stereo,
                            volume, played-frames counter (time)

src/source/sd_card.h/.cpp   SD_MMC: mounting, card detection task, source_lock,
                            directory listing, opening files
src/source/usb_disk.h/.cpp  USB flash-drive mode (MSC): enter/exit, sector read/write at 40 MHz
src/source/media_files.h/.cpp formats by extension, paths, CP850 -> UTF-8 names

src/io/buttons.h/.cpp       button task for BOOT (GPIO0) and PWR (GPIO16) -> EV_BUTTON events

src/settings/settings.h/.cpp Preferences (NVS): volume, start directory

src/ui/ui.h                 public: ui_init()
src/ui/ui_internal.h        shared by ui.cpp and ui_nav.cpp (do not use outside ui/)
src/ui/ui.cpp               screen layout, list, panel, toast, USB overlay, event timer
src/ui/ui_nav.cpp           button navigation: LIST/PANEL zones, highlight,
                            volume editing, power off

src/fonts/font_pl_*.c       fonts with Polish characters (generated by tools/gen_font.py)
lib/...                     Waveshare drivers (axs15231b, touch, tca9554, codec_board,
                            esp_codec_dev), LVGL 8, dr_libs (dr_flac.h, dr_wav.h)
```

The `arduino-libhelix` library (MP3/AAC) is fetched by PlatformIO (`lib_deps`).

### Dependency rules

See the [diagram](#module-dependencies--zależności-między-modułami) above.

- **ui** calls `player`, `source`, `settings` and `board`. Only ui draws on the screen.
- **player** calls only `source` (opening files, card lock). It knows nothing about the screen.
- **source**, **io**, **settings** and **board** know no other module.
- Information flows back to the ui **only as events** (`app_events`). The ui receives them in the LVGL task.
- One exception to the direction of dependencies: before unmounting the card, `source` calls a callback
  registered by `player` (`source_setUnmountCallback`) so the player can close open files. Source does
  not know the player – it only knows a function pointer.

### Module interfaces

**player** (`player/player.h`)
- `player_init(volume)`, `player_start()`
- `player_play(playlist, index)` – new playlist (full paths), start at a position
- `player_command(PCMD_STOP | PCMD_TOGGLE | PCMD_NEXT | PCMD_PREV)`
- `player_setVolume(v)`, `player_volume()`, `player_isPlaying()`
- `player_getStatus(PlayerStatus&)` – playing/paused, time, length, format, Hz, message, path;
  the counters `messageGen` and `trackGen` tell whether the message / track has changed

**source** (`source/sd_card.h`, `source/usb_disk.h`, `source/media_files.h`)
- `source_init()`, `source_startDetect()`, `source_present()`
- `source_lock()` / `source_unlock()` – lock for every card access
- `source_listDir(path, dirs, files)`, `source_dirExists()`, `source_openFile()`
- `usb_disk_enter()` → `USB_ENTER_OK | USB_ENTER_NO_CARD | USB_ENTER_CARD_ERROR`, `usb_disk_exit()`,
  `usb_disk_active()`, `usb_disk_stats()`
- `media_formatOf()`, `media_formatName()`, `media_joinPath()`, `media_parentDir()`, `media_displayName()`

**io** (`io/buttons.h`) – `buttons_init()`; events `BOOT_CLICK`, `BOOT_DOUBLE`, `BOOT_LONG`,
`PWR_CLICK`, `PWR_DOUBLE`, `PWR_LONG`, `PWR_VERYLONG`

**settings** (`settings/settings.h`) – `settings_init()`, `settings_volume()`, `settings_dir()`,
`settings_saveVolume()`, `settings_saveDir()`

**board** (`board/board.h`) – `board_init()`, `board_setPowerHold(on)`

**ui** (`ui/ui.h`) – `ui_init()`

### Events (`app_events.h`)

| Event | Sent by | What the ui does |
|---|---|---|
| `EV_BUTTON` (arg = button) | io | navigation / action (`ui_nav.cpp`) |
| `EV_PLAYER_TRACK` | player | marks the playing file in the list |
| `EV_PLAYER_STATE` | player | play/pause icon, time line |
| `EV_PLAYER_TIME` (every 1 s) | player | track time |
| `EV_PLAYER_MSG` | player | "now playing" text / message |
| `EV_CARD_INSERTED` | source | shows the start directory |
| `EV_CARD_REMOVED` | source | "No SD card" |
| `EV_USB_EJECT` | source (usb_disk) | ends USB mode, back to the list |

Posting an event never blocks the sender (the audio task never waits for the screen). Player events only
say "something changed"; the ui reads the details with `player_getStatus()`, so even a lost event
(full queue) does not leave a wrong state on the screen.

### Tasks

| Task | Core / priority | Module | Job |
|---|---|---|---|
| audio | 1 / 5 | player | commands, decoding, posting events; never calls LVGL |
| LVGL | 0 | ui (lvgl_port) | drawing; a 20 ms timer receives events |
| sd_detect | 1 / 2 | source | checks / mounts the card every 1 s |
| buttons | 1 / 3 | io | polls BOOT/PWR every 5 ms |
| TinyUSB | – | source (usb_disk) | sector read/write in USB mode |

Locks: every card access is guarded by `source_lock()`. Order: `lvgl_lock` first, then
`source_lock`. The audio task never takes `lvgl_lock`. In USB mode the audio and card detection tasks
do not touch the card.

### Example flows

**Selecting a file in the list:** touch / button → `ui.cpp: listClicked` → `player_play(playlist, i)`
→ the audio task opens the file (`decoder_open` via `source_openFile`) → `EV_PLAYER_STATE`,
`EV_PLAYER_TRACK`, `EV_PLAYER_MSG` → the ui updates the icon, the highlight and the title → every second
`EV_PLAYER_TIME` → the ui updates the time.

**Removing the card:** the sd_detect task cannot read sector 0 → the player callback closes the file
→ unmount → `EV_CARD_REMOVED` → the ui shows "No SD card".

**USB mode:** USB button → `usb_disk_enter()` (the player closes files through the callback, FATFS is
unmounted, the card belongs to the computer) → the ui shows the overlay. "Eject" on the computer →
`EV_USB_EJECT` → `usb_disk_exit()` (mount again) → the ui returns to the list.

---

## Polski

### Moduły w skrócie

Program jest podzielony na moduły funkcyjne w katalogu `src/`. Każdy moduł ma plik `.h` z publicznym
interfejsem (funkcje `modul_nazwa()`) i plik `.cpp` z implementacją. Zmienne wewnętrzne są `static`,
więc inne moduły widzą tylko to, co jest w nagłówku.

| Moduł | Katalog | Odpowiedzialność |
|---|---|---|
| **player** (centralny) | `src/player/` | wątek audio, playlista, komendy, stan odtwarzania, dekodery, kodek |
| **source** | `src/source/` | karta SD: montowanie, wykrywanie, blokada, katalogi; tryb pendrive USB; nazwy i formaty plików |
| **io** | `src/io/` | przyciski BOOT i PWR: eliminacja drgań, klik / dwuklik / przytrzymanie |
| **ui** (ekran + dotyk) | `src/ui/` + `lvgl_port.c` | ekran LVGL, lista plików, panel, nakładka USB, nawigacja przyciskami, obsługa zdarzeń |
| **settings** | `src/settings/` | zapis i odczyt ustawień w NVS (głośność, katalog startowy) |
| **board** | `src/board/` + `i2c_bsp.c` | start sprzętu: I2C, ekspander TCA9554, wzmacniacz, podtrzymanie zasilania |
| **konfiguracja** | `src/app_config.h` | wszystkie piny i stałe programu |
| **zdarzenia** | `src/app_events.*` | kolejka zdarzeń od modułów do UI |
| **język** | `src/lang/strings.h` | wszystkie napisy ekranu i konsoli, PL i EN obok siebie |

### Pliki

```
platformio.ini              konfiguracja PlatformIO (płytka, PSRAM, TinyUSB, -I src);
                            środowiska waveshare_s3_lcd_349_pl (domyślne) i _en = język
include/lv_conf.h           konfiguracja LVGL 8 (domyślna czcionka font_pl_14)

src/main.cpp                tylko start: kolejność inicjalizacji modułów (setup), pusta loop
src/app_config.h            piny i stałe: karta SD, przyciski i ich czasy, audio, wątki, USB, klucze NVS
src/app_events.h/.cpp       kolejka zdarzeń (EV_BUTTON, EV_PLAYER_*, EV_CARD_*, EV_USB_EJECT)
src/lang/strings.h          napisy: TXT_* (ekran) i LOG_* (konsola), L("polski", "english")
src/user_config.h           piny ekranu, dotyku, ekspandera i rozdzielczość (Waveshare)
src/lvgl_port.c/.h          sterownik ekranu AXS15231B + dotyk + port LVGL (Waveshare, obrót 90°)
src/i2c_bsp.c/.h            magistrale I2C (Waveshare)

src/board/board.h/.cpp      board_init(): I2C, TCA9554, NS_MODE, SYS_EN; board_setPowerHold()

src/player/player.h/.cpp    moduł centralny: wątek audio, komendy, playlista, status, zdarzenia
src/player/decoder.h/.cpp   dekodery MP3/AAC (Helix), FLAC (dr_flac), WAV (dr_wav)
src/player/audio_out.h/.cpp kodek ES8311: otwarcie z częstotliwością pliku, mono->stereo,
                            głośność, licznik odtworzonych ramek (czas)

src/source/sd_card.h/.cpp   SD_MMC: montowanie, wątek wykrywania karty, blokada source_lock,
                            listowanie katalogów, otwieranie plików
src/source/usb_disk.h/.cpp  tryb pendrive (USB MSC): wejście/wyjście, odczyt/zapis sektorów 40 MHz
src/source/media_files.h/.cpp formaty po rozszerzeniu, ścieżki, nazwy CP850 -> UTF-8

src/io/buttons.h/.cpp       wątek przycisków BOOT (GPIO0) i PWR (GPIO16) -> zdarzenia EV_BUTTON

src/settings/settings.h/.cpp Preferences (NVS): głośność, katalog startowy

src/ui/ui.h                 publiczne: ui_init()
src/ui/ui_internal.h        wspólne dla ui.cpp i ui_nav.cpp (nie używać poza ui/)
src/ui/ui.cpp               budowa ekranu, lista, panel, toast, nakładka USB, timer zdarzeń
src/ui/ui_nav.cpp           nawigacja przyciskami: strefy LISTA/PANEL, podświetlenie,
                            edycja głośności, wyłączanie

src/fonts/font_pl_*.c       czcionki z polskimi znakami (generowane przez tools/gen_font.py)
lib/...                     sterowniki Waveshare (axs15231b, touch, tca9554, codec_board,
                            esp_codec_dev), LVGL 8, dr_libs (dr_flac.h, dr_wav.h)
```

Biblioteka `arduino-libhelix` (MP3/AAC) jest pobierana przez PlatformIO (`lib_deps`).

### Zasady zależności

Zobacz [diagram](#module-dependencies--zależności-między-modułami) na górze.

- **ui** woła `player`, `source`, `settings` i `board`. Tylko ui rysuje na ekranie.
- **player** woła tylko `source` (otwarcie pliku, blokada karty). Nic nie wie o ekranie.
- **source**, **io**, **settings** i **board** nie znają innych modułów.
- Informacje wracają do ui **tylko jako zdarzenia** (`app_events`). ui odbiera je w wątku LVGL.
- Wyjątek od kierunku zależności: przed odmontowaniem karty `source` wywołuje callback zarejestrowany
  przez `player` (`source_setUnmountCallback`), żeby player zamknął otwarte pliki. Source nie zna
  playera – zna tylko wskaźnik do funkcji.

### Interfejsy modułów

**player** (`player/player.h`)
- `player_init(volume)`, `player_start()`
- `player_play(playlista, indeks)` – nowa playlista (pełne ścieżki) i start od pozycji
- `player_command(PCMD_STOP | PCMD_TOGGLE | PCMD_NEXT | PCMD_PREV)`
- `player_setVolume(v)`, `player_volume()`, `player_isPlaying()`
- `player_getStatus(PlayerStatus&)` – gra/pauza, czas, długość, format, Hz, komunikat, ścieżka;
  liczniki `messageGen` i `trackGen` mówią, czy komunikat/utwór się zmienił

**source** (`source/sd_card.h`, `source/usb_disk.h`, `source/media_files.h`)
- `source_init()`, `source_startDetect()`, `source_present()`
- `source_lock()` / `source_unlock()` – blokada każdego dostępu do karty
- `source_listDir(ścieżka, katalogi, pliki)`, `source_dirExists()`, `source_openFile()`
- `usb_disk_enter()` → `USB_ENTER_OK | USB_ENTER_NO_CARD | USB_ENTER_CARD_ERROR`, `usb_disk_exit()`,
  `usb_disk_active()`, `usb_disk_stats()`
- `media_formatOf()`, `media_formatName()`, `media_joinPath()`, `media_parentDir()`, `media_displayName()`

**io** (`io/buttons.h`) – `buttons_init()`; zdarzenia `BOOT_CLICK`, `BOOT_DOUBLE`, `BOOT_LONG`,
`PWR_CLICK`, `PWR_DOUBLE`, `PWR_LONG`, `PWR_VERYLONG`

**settings** (`settings/settings.h`) – `settings_init()`, `settings_volume()`, `settings_dir()`,
`settings_saveVolume()`, `settings_saveDir()`

**board** (`board/board.h`) – `board_init()`, `board_setPowerHold(on)`

**ui** (`ui/ui.h`) – `ui_init()`

### Zdarzenia (`app_events.h`)

| Zdarzenie | Kto wysyła | Co robi ui |
|---|---|---|
| `EV_BUTTON` (arg = przycisk) | io | nawigacja / akcja (`ui_nav.cpp`) |
| `EV_PLAYER_TRACK` | player | zaznacza odtwarzany plik na liście |
| `EV_PLAYER_STATE` | player | ikona play/pauza, linia z czasem |
| `EV_PLAYER_TIME` (co 1 s) | player | czas utworu |
| `EV_PLAYER_MSG` | player | tekst „teraz grane” / komunikat |
| `EV_CARD_INSERTED` | source | pokazuje katalog startowy |
| `EV_CARD_REMOVED` | source | „Brak karty SD” |
| `EV_USB_EJECT` | source (usb_disk) | koniec trybu USB, powrót do listy |

Wysłanie zdarzenia nie blokuje nadawcy (wątek audio nigdy nie czeka na ekran). Zdarzenia playera
mówią tylko „coś się zmieniło” – szczegóły ui czyta z `player_getStatus()`, więc nawet zgubione
zdarzenie (pełna kolejka) nie zostawi błędnego stanu na ekranie.

### Wątki

| Wątek | Rdzeń / priorytet | Moduł | Zadanie |
|---|---|---|---|
| audio | 1 / 5 | player | komendy, dekodowanie, wysyłanie zdarzeń; nigdy nie woła LVGL |
| LVGL | 0 | ui (lvgl_port) | rysowanie; timer co 20 ms odbiera zdarzenia |
| sd_detect | 1 / 2 | source | co 1 s sprawdza / montuje kartę |
| buttons | 1 / 3 | io | co 5 ms odczytuje BOOT/PWR |
| TinyUSB | – | source (usb_disk) | odczyt/zapis sektorów w trybie USB |

Blokady: każdy dostęp do karty idzie pod `source_lock()`. Kolejność: najpierw `lvgl_lock`, potem
`source_lock`. Wątek audio nie bierze `lvgl_lock` wcale. W trybie USB wątki audio i wykrywania karty
nie dotykają karty.

### Przykładowe przepływy

**Wybór pliku na liście:** dotyk / przycisk → `ui.cpp: listClicked` → `player_play(playlista, i)`
→ wątek audio otwiera plik (`decoder_open` przez `source_openFile`) → `EV_PLAYER_STATE`,
`EV_PLAYER_TRACK`, `EV_PLAYER_MSG` → ui odświeża ikonę, zaznaczenie i tytuł → co sekundę
`EV_PLAYER_TIME` → ui odświeża czas.

**Wyjęcie karty:** wątek sd_detect nie może odczytać sektora 0 → callback playera zamyka plik
→ odmontowanie → `EV_CARD_REMOVED` → ui pokazuje „Brak karty SD”.

**Tryb USB:** przycisk USB → `usb_disk_enter()` (player zamyka pliki przez callback, FATFS
odmontowany, karta dla komputera) → ui pokazuje nakładkę. „Wysuń” w komputerze → `EV_USB_EJECT`
→ `usb_disk_exit()` (ponowne montowanie) → ui wraca do listy.
