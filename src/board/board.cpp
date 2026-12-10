// Modul board - implementacja (opis w board.h).
// Board module - implementation (see board.h).

#include "board/board.h"
#include "i2c_bsp.h"
#include "app_config.h"
#include "esp_err.h"

esp_io_expander_handle_t io_expander = NULL;

// I2C (i2c_bsp), ekspander TCA9554, wyjscia NS_MODE i SYS_EN ustawione na 1.
// I2C (i2c_bsp), TCA9554 expander, NS_MODE and SYS_EN outputs set to 1.
void board_init()
{
  i2c_master_Init();
  i2c_master_bus_handle_t bus = NULL;
  ESP_ERROR_CHECK(i2c_master_get_bus_handle(0, &bus));
  ESP_ERROR_CHECK(esp_io_expander_new_i2c_tca9554(bus, ESP_IO_EXPANDER_I2C_TCA9554_ADDRESS_000, &io_expander));
  // NS_MODE: tryb wzmacniacza glosnika, SYS_EN: podtrzymanie zasilania z akumulatora
  esp_io_expander_set_dir(io_expander, EXAMPLE_EXIO_PIN_NS_MODE | EXAMPLE_EXIO_PIN_SYS_EN, IO_EXPANDER_OUTPUT);
  esp_io_expander_set_level(io_expander, EXAMPLE_EXIO_PIN_NS_MODE | EXAMPLE_EXIO_PIN_SYS_EN, 1);
}

// Ustawia wyjscie SYS_EN ekspandera.
// Sets the SYS_EN output of the expander.
void board_setPowerHold(bool on)
{
  // jak w firmware Waveshare: zdjecie SYS_EN odcina zasilanie z akumulatora
  esp_io_expander_set_level(io_expander, EXAMPLE_EXIO_PIN_SYS_EN, on ? 1 : 0);
}
