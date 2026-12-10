// Start sprzetu plytki: magistrala I2C, ekspander TCA9554, wzmacniacz, podtrzymanie zasilania.
#ifndef BOARD_H
#define BOARD_H

#include "esp_io_expander_tca9554.h"

extern esp_io_expander_handle_t io_expander;   // uzywany tez w ui/lvgl_port.c

void board_init();
// SYS_EN: true = podtrzymanie zasilania z akumulatora, false = odciecie (wylaczenie)
void board_setPowerHold(bool on);

#endif
