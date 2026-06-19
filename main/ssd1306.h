#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OLED_W  128
#define OLED_H  64

void ssd1306_init(void);
void ssd1306_set_contrast(uint8_t contrast);
void ssd1306_flush_buffer(const uint8_t *buf_1024);

#ifdef __cplusplus
}
#endif
