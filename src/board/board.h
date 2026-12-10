// Modul board - start sprzetu plytki Waveshare ESP32-S3-Touch-LCD-3.49:
// magistrala I2C, ekspander TCA9554, tryb wzmacniacza (NS_MODE) i podtrzymanie zasilania (SYS_EN).
//
// Board module - hardware start of the Waveshare ESP32-S3-Touch-LCD-3.49:
// I2C bus, TCA9554 expander, amplifier mode (NS_MODE) and power hold (SYS_EN).
#ifndef BOARD_H
#define BOARD_H

#include "esp_io_expander_tca9554.h"

// Uchwyt ekspandera TCA9554 - uzywa go tez lvgl_port.c (reset ekranu, podswietlenie).
// TCA9554 expander handle - also used by lvgl_port.c (display reset, backlight).
extern esp_io_expander_handle_t io_expander;

// Inicjalizuje I2C i TCA9554, wlacza wzmacniacz i podtrzymanie zasilania z akumulatora.
// Wolac przed lvgl_port_init() i inicjalizacja kodeka.
// Initializes I2C and TCA9554, enables the amplifier and the battery power hold.
// Call before lvgl_port_init() and the codec init.
void board_init();

// Ustawia SYS_EN: true = podtrzymanie zasilania z akumulatora, false = odciecie (wylaczenie plytki).
// Przy zasilaniu z USB plytka dziala dalej mimo false.
// Sets SYS_EN: true = keep battery power on, false = cut power (turn the board off).
// When powered from USB the board keeps running despite false.
void board_setPowerHold(bool on);

#endif
