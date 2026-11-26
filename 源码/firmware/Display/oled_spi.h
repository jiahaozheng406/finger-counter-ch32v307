#ifndef AB_OLED_SPI_H
#define AB_OLED_SPI_H
#include <stdint.h>
/* Trial profiles, not hardware identification: 0 SSD1306; 1 SH1106, 128x64. */
void oled_spi_init(unsigned profile);
void oled_spi_draw(const uint8_t rows[8]);
#endif
