// Modul source / usb_disk - tryb pendrive: karta SD udostepniona komputerowi przez USB (MSC), na wylacznosc.
// Na czas trybu FATFS po stronie ESP jest odmontowany (odtwarzacz zamyka pliki przez callback z sd_card),
// a karta jest obslugiwana bezposrednio sterownikiem sdmmc: wiele sektorow jednym poleceniem
// (CMD18/CMD25) i zegar 40 MHz. Modul nie rysuje nic na ekranie - wynik zwraca, a wysuniecie dysku
// w komputerze zglasza zdarzeniem EV_USB_EJECT.
//
// source module / usb_disk - USB flash-drive mode: the SD card is shared with the computer over USB (MSC),
// exclusively. During the mode FATFS on the ESP side is unmounted (the player closes files through the
// sd_card callback) and the card is driven directly by the sdmmc driver: many sectors per command
// (CMD18/CMD25) at 40 MHz. The module draws nothing - it returns results, and reports the drive being
// ejected on the computer with the EV_USB_EJECT event.
#ifndef USB_DISK_H
#define USB_DISK_H

#include <stdint.h>

// Wynik proby wejscia w tryb USB. / Result of entering USB mode.
enum UsbEnterResult {
  USB_ENTER_OK,           // tryb wlaczony / mode enabled
  USB_ENTER_NO_CARD,      // brak karty / no card
  USB_ENTER_CARD_ERROR,   // blad inicjalizacji karty (odtwarzacz wraca do pracy) / card init error (player resumes)
};

// Konfiguruje interfejs MSC (nazwa, callbacki). Interfejs jest w deskryptorze USB od startu, ale bez nosnika.
// Wolac na poczatku setup().
// Configures the MSC interface (name, callbacks). The interface is in the USB descriptor from the start,
// but without media. Call early in setup().
void usb_disk_init();

// Wlacza tryb USB: zatrzymuje dostep ESP do karty i udostepnia ja komputerowi.
// Enables USB mode: stops ESP access to the card and shares it with the computer.
UsbEnterResult usb_disk_enter();

// Wylacza tryb USB i montuje karte od nowa (komputer mogl zmienic pliki). true = karta zamontowana.
// Disables USB mode and mounts the card again (the computer may have changed files). true = card mounted.
bool usb_disk_exit();

// true = tryb USB aktywny (karta nalezy do komputera). / true = USB mode active (the card belongs to the computer).
bool usb_disk_active();

// Liczba bajtow odczytanych i zapisanych przez komputer od wejscia w tryb USB.
// Bytes read and written by the computer since entering USB mode.
void usb_disk_stats(uint32_t &bytesRead, uint32_t &bytesWritten);

#endif
