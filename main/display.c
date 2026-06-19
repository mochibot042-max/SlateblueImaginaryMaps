#include "display.h"
#include "ssd1306.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "display";

/* 1024-byte shadow buffer in SSD1306 page format (8 pages × 128 cols) */
static uint8_t s_oled_shadow[1024];

/* LVGL draw buffer: 128 * 8 pixels (one page) at 2 bytes/pixel (RGB565) */
static lv_color_t s_lv_buf[OLED_W * 8];
static lv_disp_draw_buf_t s_draw_buf;
static lv_disp_drv_t      s_disp_drv;

static SemaphoreHandle_t s_mutex = NULL;

/* ── LVGL flush callback: RGB565 → SSD1306 1-bit page format ── */
static void flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *px)
{
    int w = area->x2 - area->x1 + 1;

    for (int y = area->y1; y <= area->y2 && y < OLED_H; y++) {
        int page = y / 8;
        int bit  = y % 8;
        for (int x = area->x1; x <= area->x2 && x < OLED_W; x++) {
            lv_color_t c = px[(y - area->y1) * w + (x - area->x1)];
            bool white = (c.ch.red || c.ch.green || c.ch.blue);
            if (white)
                s_oled_shadow[page * OLED_W + x] |=  (1u << bit);
            else
                s_oled_shadow[page * OLED_W + x] &= ~(1u << bit);
        }
    }

    if (lv_disp_flush_is_last(drv)) {
        ssd1306_flush_buffer(s_oled_shadow);
    }
    lv_disp_flush_ready(drv);
}

/* ── Round flush area to 8-row page boundaries ── */
static void rounder_cb(lv_disp_drv_t *drv, lv_area_t *area)
{
    (void)drv;
    area->y1 = (area->y1 / 8) * 8;
    area->y2 = ((area->y2 / 8) + 1) * 8 - 1;
    if (area->y2 >= OLED_H) area->y2 = OLED_H - 1;
}

/* ── LVGL tick: called every 2 ms ── */
static void tick_cb(void *arg)
{
    (void)arg;
    lv_tick_inc(2);
}

/* ── LVGL handler task ── */
static void lvgl_task(void *arg)
{
    while (1) {
        if (xSemaphoreTakeRecursive(s_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
            lv_task_handler();
            xSemaphoreGiveRecursive(s_mutex);
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void display_init(void)
{
    ssd1306_init();
    memset(s_oled_shadow, 0, sizeof(s_oled_shadow));

    lv_init();

    lv_disp_draw_buf_init(&s_draw_buf, s_lv_buf, NULL, OLED_W * 8);

    lv_disp_drv_init(&s_disp_drv);
    s_disp_drv.hor_res   = OLED_W;
    s_disp_drv.ver_res   = OLED_H;
    s_disp_drv.flush_cb  = flush_cb;
    s_disp_drv.rounder_cb = rounder_cb;
    s_disp_drv.draw_buf  = &s_draw_buf;
    lv_disp_drv_register(&s_disp_drv);

    s_mutex = xSemaphoreCreateRecursiveMutex();

    /* Tick timer at 2 ms */
    esp_timer_handle_t tick_timer;
    esp_timer_create_args_t timer_args = {
        .callback = tick_cb,
        .name     = "lv_tick",
    };
    esp_timer_create(&timer_args, &tick_timer);
    esp_timer_start_periodic(tick_timer, 2000);

    /* Handler task on core 0 (core 1 is free for WiFi/SD) */
    xTaskCreatePinnedToCore(lvgl_task, "lvgl", 8192, NULL, 5, NULL, 0);

    ESP_LOGI(TAG, "LVGL %d.%d.%d ready (128×64 OLED)",
             lv_version_major(), lv_version_minor(), lv_version_patch());
}

bool lvgl_port_lock(int timeout_ms)
{
    if (!s_mutex) return true;
    return xSemaphoreTakeRecursive(s_mutex,
               timeout_ms < 0 ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

void lvgl_port_unlock(void)
{
    if (s_mutex) xSemaphoreGiveRecursive(s_mutex);
}
