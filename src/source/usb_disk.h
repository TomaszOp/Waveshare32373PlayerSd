// Tryb pendrive: karta SD udostepniona komputerowi przez USB (MSC), na wylacznosc.
// Na czas trybu FATFS po stronie ESP jest odmontowany (odtwarzacz zamyka pliki przez
// callback z sd_card), a karta jest obslugiwana bezposrednio sterownikiem sdmmc:
// wiele sektorow jednym poleceniem (CMD18/CMD25) i zegar 40 MHz.
// Modul nie rysuje nic na ekranie - wynik zwraca, a wysuniecie dysku zglasza zdarzeniem EV_USB_EJECT.
#ifndef USB_DISK_H
#define USB_DISK_H

#include <stdint.h>

enum UsbEnterResult { USB_ENTER_OK, USB_ENTER_NO_CARD, USB_ENTER_CARD_ERROR };

void usb_disk_init();                 // interfejs MSC w deskryptorze od startu, bez nosnika
UsbEnterResult usb_disk_enter();
bool usb_disk_exit();                 // true = karta zamontowana z powrotem
bool usb_disk_active();
void usb_disk_stats(uint32_t &bytesRead, uint32_t &bytesWritten);

#endif
