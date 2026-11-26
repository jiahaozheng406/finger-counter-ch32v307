#ifndef AB_CDC_H
#define AB_CDC_H
#include <stdint.h>
void ab_cdc_init(void);
void ab_cdc_poll(void);
int ab_cdc_online(void);
int ab_cdc_read(uint8_t *byte);
int ab_cdc_write(const uint8_t *bytes,unsigned length);
#endif
