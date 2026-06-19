#pragma once

#include "lvgl.h"
#include "ssd1306.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void display_init(void);

/* Drop-in replacements for esp_lvgl_port API used in screen.c / clock_face.c */
bool lvgl_port_lock(int timeout_ms);
void lvgl_port_unlock(void);

#ifdef __cplusplus
}
#endif
