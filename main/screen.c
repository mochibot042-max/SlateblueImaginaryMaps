#include "esp_log.h"
#include "display.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "board.h"
#include "gif_loader.h"
#include "clock_face.h"
#include "robot_state.h"
#include "time_mgr.h"
#include "screen.h"

static const char *TAG = "screen";

static lv_obj_t   *s_gif;
static lv_img_dsc_t s_gif_dsc;

static void (*s_activity_cb)(void);
static bool s_backlight_on = false;

/* ──────────────────────────────────────── */
/*  GIF display                             */
/* ──────────────────────────────────────── */
static void show_gif_data(const uint8_t *data, size_t size)
{
    s_gif_dsc.header.always_zero = 0;
    s_gif_dsc.header.cf   = LV_IMG_CF_RAW;
    s_gif_dsc.header.w    = 0;
    s_gif_dsc.header.h    = 0;
    s_gif_dsc.data_size   = size;
    s_gif_dsc.data        = data;

    lv_gif_set_src(s_gif, &s_gif_dsc);

    lv_img_dsc_t *dsc = (lv_img_dsc_t *)lv_img_get_src(s_gif);
    if (dsc && dsc->header.w > 0 && dsc->header.h > 0) {
        uint16_t zoom_w = (uint16_t)(OLED_W * 256 / dsc->header.w);
        uint16_t zoom_h = (uint16_t)(OLED_H * 256 / dsc->header.h);
        uint16_t zoom   = zoom_w < zoom_h ? zoom_w : zoom_h;
        lv_img_set_zoom(s_gif, zoom);
    }
    lv_obj_center(s_gif);
    lv_obj_clear_flag(s_gif, LV_OBJ_FLAG_HIDDEN);
}

/* ──────────────────────────────────────── */
/*  GIF done event                          */
/* ──────────────────────────────────────── */
static void gif_done_cb(lv_event_t *e)
{
    (void)e;
    /* Robot state machine drives next action */
    robot_state_gif_done();
}

/* ──────────────────────────────────────── */
/*  GIF loader callbacks                    */
/* ──────────────────────────────────────── */
static void on_random_gif_loaded(uint8_t *data, size_t size)
{
    if (!data) {
        ESP_LOGE(TAG, "Random GIF load failed");
        robot_state_gif_done();
        return;
    }
    if (!s_backlight_on) {
        s_backlight_on = true;
        board_set_lcd_brightness(100);
    }
    lvgl_port_lock(0);
    show_gif_data(data, size);
    ESP_LOGI(TAG, "Playing random GIF (%u bytes)", (unsigned)size);
    lvgl_port_unlock();
}

static void on_named_gif_loaded(uint8_t *data, size_t size)
{
    if (!data) {
        ESP_LOGE(TAG, "Named GIF load failed — falling back to blank");
        robot_state_gif_done();
        return;
    }
    if (!s_backlight_on) {
        s_backlight_on = true;
        board_set_lcd_brightness(100);
    }
    lvgl_port_lock(0);
    show_gif_data(data, size);
    ESP_LOGI(TAG, "Playing named GIF (%u bytes)", (unsigned)size);
    lvgl_port_unlock();
}

/* ──────────────────────────────────────── */
/*  Touch callbacks                         */
/* ──────────────────────────────────────── */
static void screen_press_cb(lv_event_t *e)
{
    (void)e;
    if (s_activity_cb) s_activity_cb();
    robot_state_activity();
}

/* ──────────────────────────────────────── */
/*  Public API                              */
/* ──────────────────────────────────────── */
void screen_init(void)
{
    gif_loader_init();

    lvgl_port_lock(0);

    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    lv_obj_add_flag(scr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(scr, screen_press_cb, LV_EVENT_PRESSED, NULL);

    /* GIF widget — hidden by default while clock is showing */
    s_gif = lv_gif_create(scr);
    lv_obj_center(s_gif);
    lv_obj_add_event_cb(s_gif, gif_done_cb, LV_EVENT_READY, NULL);
    lv_obj_add_flag(s_gif, LV_OBJ_FLAG_HIDDEN);

    /* Clock faces sit on top */
    clock_face_init(scr);

    lvgl_port_unlock();

    /* Init time manager */
    time_mgr_init();

    /* Show clock on startup */
    lvgl_port_lock(0);
    struct tm t;
    time_mgr_get(&t);
    clock_face_update(&t);
    clock_face_show();
    lvgl_port_unlock();

    if (!s_backlight_on) {
        s_backlight_on = true;
        board_set_lcd_brightness(100);
    }
}

void screen_set_activity_cb(void (*cb)(void))
{
    s_activity_cb = cb;
}

void screen_show_clock(void)
{
    lv_obj_add_flag(s_gif, LV_OBJ_FLAG_HIDDEN);
    clock_face_show();
}

void screen_hide_clock(void)
{
    clock_face_hide();
}

void screen_play_random_gif(void)
{
    gif_loader_request(on_random_gif_loaded);
}

void screen_play_named_gif(const char *name)
{
    gif_loader_request_named(name, on_named_gif_loaded);
}

void screen_dim(int pct)
{
    board_set_lcd_brightness(pct);
}
