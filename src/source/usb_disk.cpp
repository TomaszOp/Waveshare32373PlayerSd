// Modul source / usb_disk - implementacja trybu pendrive (opis w usb_disk.h).
// source module / usb_disk - USB flash-drive mode implementation (see usb_disk.h).

#include <Arduino.h>
#include <USB.h>
#include <USBMSC.h>
#include "driver/sdmmc_host.h"
#include "sdmmc_cmd.h"
#include "source/usb_disk.h"
#include "source/sd_card.h"
#include "app_config.h"
#include "app_events.h"
#include "lang/strings.h"

static USBMSC msc;                          // globalny obiekt -> interfejs MSC w deskryptorze USB od startu
static volatile bool usbMode = false;
static sdmmc_card_t usbCard;
static bool usbCardOk = false;
static DMA_ATTR uint8_t usbDmaBuf[USB_MSC_BUF] __attribute__((aligned(4)));
static volatile uint32_t usbBytesRd = 0, usbBytesWr = 0;

// Stan trybu i liczniki transferu.
// Mode state and transfer counters.
bool usb_disk_active() { return usbMode; }

void usb_disk_stats(uint32_t &rd, uint32_t &wr)
{
  rd = usbBytesRd;
  wr = usbBytesWr;
}

// Callback TinyUSB: komputer czyta sektory. Czyta z karty do bufora DMA porcjami po USB_MSC_BUF
// i kopiuje do bufora USB. -1 = blad.
// TinyUSB callback: the computer reads sectors. Reads from the card into the DMA buffer in USB_MSC_BUF
// chunks and copies to the USB buffer. -1 = error.
static int32_t mscRead(uint32_t lba, uint32_t offset, void *buffer, uint32_t bufsize)
{
  if (!usbMode || !usbCardOk) return -1;
  uint8_t *dst = (uint8_t *)buffer;
  uint32_t left = bufsize;
  while (left) {
    uint32_t n = min(left, (uint32_t)USB_MSC_BUF);
    if (sdmmc_read_sectors(&usbCard, usbDmaBuf, lba, n / 512) != ESP_OK) return -1;
    memcpy(dst, usbDmaBuf, n);
    dst += n; lba += n / 512; left -= n;
  }
  usbBytesRd += bufsize;
  return bufsize;
}

// Callback TinyUSB: komputer zapisuje sektory. Kopiuje do bufora DMA i zapisuje na karte. -1 = blad.
// TinyUSB callback: the computer writes sectors. Copies to the DMA buffer and writes to the card. -1 = error.
static int32_t mscWrite(uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t bufsize)
{
  if (!usbMode || !usbCardOk) return -1;
  uint8_t *src = buffer;
  uint32_t left = bufsize;
  while (left) {
    uint32_t n = min(left, (uint32_t)USB_MSC_BUF);
    memcpy(usbDmaBuf, src, n);
    if (sdmmc_write_sectors(&usbCard, usbDmaBuf, lba, n / 512) != ESP_OK) return -1;
    src += n; lba += n / 512; left -= n;
  }
  usbBytesWr += bufsize;
  return bufsize;
}

// Callback TinyUSB: "Wysun" w komputerze (start=0, load_eject=1). Wolany z watku TinyUSB,
// wiec tylko wysyla EV_USB_EJECT - reszta dzieje sie w UI.
// TinyUSB callback: "Eject" on the computer (start=0, load_eject=1). Called from the TinyUSB task,
// so it only posts EV_USB_EJECT - the rest happens in the UI.
static bool mscStartStop(uint8_t power_condition, bool start, bool load_eject)
{
  if (usbMode && load_eject && !start) events_post(EV_USB_EJECT);
  return true;
}

// Inicjalizuje karte sterownikiem sdmmc: 1-bit na pinach plytki, 40 MHz, jesli karta obsluguje high speed.
// Initializes the card with the sdmmc driver: 1-bit on the board pins, 40 MHz if the card supports high speed.
static bool usbCardInit()
{
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  host.flags = SDMMC_HOST_FLAG_1BIT;
  host.max_freq_khz = SDMMC_FREQ_HIGHSPEED;
  sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
  slot.clk = (gpio_num_t)SD_CLK_PIN;
  slot.cmd = (gpio_num_t)SD_CMD_PIN;
  slot.d0 = (gpio_num_t)SD_D0_PIN;
  slot.width = 1;
  slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
  if (sdmmc_host_init() != ESP_OK) return false;
  if (sdmmc_host_init_slot(host.slot, &slot) != ESP_OK || sdmmc_card_init(&host, &usbCard) != ESP_OK) {
    sdmmc_host_deinit();
    return false;
  }
  Serial.printf(LOG_USB_CARD, (unsigned)usbCard.csd.capacity, usbCard.real_freq_khz);
  return true;
}

// Nazwa urzadzenia, callbacki, zapis dozwolony, brak nosnika.
// Device name, callbacks, writing allowed, no media.
void usb_disk_init()
{
  msc.vendorID(USB_MSC_VENDOR);
  msc.productID(USB_MSC_PRODUCT);
  msc.productRevision(USB_MSC_REVISION);
  msc.onRead(mscRead);
  msc.onWrite(mscWrite);
  msc.onStartStop(mscStartStop);
  msc.isWritable(true);
  msc.mediaPresent(false);
}

// Pod blokada: odmontowanie FATFS (player zamyka pliki), inicjalizacja karty sterownikiem sdmmc;
// po bledzie ponowne montowanie. Potem nosnik MSC widoczny dla komputera.
// Under the lock: unmount FATFS (player closes files), init the card with the sdmmc driver;
// on error mount again. Then the MSC media becomes visible to the computer.
UsbEnterResult usb_disk_enter()
{
  if (usbMode) return USB_ENTER_OK;
  if (!source_present()) return USB_ENTER_NO_CARD;
  // odtwarzacz zamyka pliki (callback), FATFS po stronie ESP wylaczony - karta tylko dla komputera
  source_lock();
  source_unmountLocked();
  usbCardOk = usbCardInit();
  if (!usbCardOk) {
    source_mountLocked();             // nie udalo sie - wracamy do odtwarzacza
    source_unlock();
    return USB_ENTER_CARD_ERROR;
  }
  usbBytesRd = 0;
  usbBytesWr = 0;
  usbMode = true;
  source_unlock();
  msc.begin(usbCard.csd.capacity, 512);
  msc.mediaPresent(true);
  return USB_ENTER_OK;
}

// Ukrywa nosnik, czeka 50 ms na trwajace polecenie USB, zwalnia sterownik sdmmc i montuje FATFS.
// Hides the media, waits 50 ms for a running USB command, releases the sdmmc driver and mounts FATFS.
bool usb_disk_exit()
{
  if (!usbMode) return source_present();
  msc.mediaPresent(false);
  vTaskDelay(pdMS_TO_TICKS(50));      // niech trwajace polecenie USB sie zakonczy
  source_lock();
  usbMode = false;
  if (usbCardOk) sdmmc_host_deinit();
  usbCardOk = false;
  bool ok = source_mountLocked();     // montujemy od nowa - komputer mogl zmienic pliki
  source_unlock();
  Serial.printf(LOG_USB_END, ok ? LOG_OK : LOG_MISSING);
  return ok;
}
