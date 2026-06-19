#pragma once

#include <stdint.h>
#include "driver/i2c.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BOARD_I2C_PORT    I2C_NUM_0

void board_init(void);
void board_sd_remount(void);

void board_set_btn_press_cb(void (*cb)(void));
void board_set_btn_release_cb(void (*cb)(void));
void board_set_btn_long_press_cb(void (*cb)(void));

void board_deep_sleep(uint32_t time_sec);
void board_set_lcd_brightness(int percent);

#ifdef __cplusplus
}
#endif
