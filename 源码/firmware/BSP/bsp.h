#ifndef AB_BSP_H
#define AB_BSP_H
#include "ch32v30x.h"
void bsp_init(void);
uint32_t bsp_ms(void);
uint32_t ab_clock(void);
uint32_t ab_clock_hz(void);
int bsp_read(uint8_t *byte);
int bsp_write(const uint8_t *bytes,unsigned length);
int bsp_key_pressed(void);
void bsp_led(int active);
void bsp_temperature_poll(uint32_t now);
float bsp_temperature(void);
uint16_t bsp_temperature_raw(void);
uint16_t bsp_temperature_flags(void);
extern volatile uint32_t bsp_rx_overflow,bsp_tx_drop;
#endif
