#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#include "lvgl.h"
#include "robot_state.h"
#include "clock_face.h"
#include "time_mgr.h"
#include "board.h"
#include "screen.h"

static const char *TAG = "robot_state";

#define ANIM_INTERVAL_MS  (CONFIG_MOCHI_ANIM_INTERVAL_SEC  * 1000)
#define SLEEP_INTERVAL_MS (CONFIG_MOCHI_SLEEP_INTERVAL_SEC * 1000)

static robot_state_t s_state = ROBOT_STATE_CLOCK;
static TimerHandle_t s_anim_timer  = NULL;
static TimerHandle_t s_sleep_timer = NULL;
static lv_timer_t   *s_clock_tick  = NULL;

/* Timeset sub-state */
static int s_timeset_field = 0; /* 0=hours, 1=minutes */

/* ──────────────────────────────────────── */
/*  Clock tick (runs inside LVGL task)      */
/* ──────────────────────────────────────── */
static void clock_tick_cb(lv_timer_t *tmr)
{
    (void)tmr;
    if (s_state != ROBOT_STATE_CLOCK && s_state != ROBOT_STATE_TIME_SET)
        return;
    struct tm t;
    time_mgr_get(&t);
    clock_face_update(&t);
}

/* ──────────────────────────────────────── */
/*  FreeRTOS timer callbacks                */
/* ──────────────────────────────────────── */
static void anim_timer_cb(TimerHandle_t t)
{
    (void)t;
    if (s_state != ROBOT_STATE_CLOCK)
        return;
    ESP_LOGI(TAG, "Idle → play random animation");
    s_state = ROBOT_STATE_ANIM;
    lvgl_port_lock(0);
    screen_hide_clock();
    lvgl_port_unlock();
    screen_play_random_gif();
}

static void sleep_timer_cb(TimerHandle_t t)
{
    (void)t;
    if (s_state != ROBOT_STATE_CLOCK)
        return;
    ESP_LOGI(TAG, "Long idle → yawn");
    s_state = ROBOT_STATE_YAWN;
    xTimerStop(s_anim_timer, 0);
    lvgl_port_lock(0);
    screen_hide_clock();
    lvgl_port_unlock();
    screen_play_named_gif("yawn");
}

/* ──────────────────────────────────────── */
/*  Enter / exit clock state                */
/* ──────────────────────────────────────── */
static void enter_clock_state(void)
{
    s_state = ROBOT_STATE_CLOCK;
    board_set_lcd_brightness(100);
    lvgl_port_lock(0);
    screen_show_clock();
    lvgl_port_unlock();
    xTimerReset(s_anim_timer, 0);
    xTimerReset(s_sleep_timer, 0);
    ESP_LOGI(TAG, "→ CLOCK");
}

/* ──────────────────────────────────────── */
/*  Public API                              */
/* ──────────────────────────────────────── */
void robot_state_init(void)
{
    s_state = ROBOT_STATE_CLOCK;

    s_anim_timer = xTimerCreate("anim",
        pdMS_TO_TICKS(ANIM_INTERVAL_MS), pdFALSE, NULL, anim_timer_cb);
    s_sleep_timer = xTimerCreate("sleep",
        pdMS_TO_TICKS(SLEEP_INTERVAL_MS), pdFALSE, NULL, sleep_timer_cb);

    /* Clock face updates every second (inside LVGL task) */
    lvgl_port_lock(0);
    s_clock_tick = lv_timer_create(clock_tick_cb, 1000, NULL);
    lvgl_port_unlock();

    xTimerStart(s_anim_timer, 0);
    xTimerStart(s_sleep_timer, 0);

    ESP_LOGI(TAG, "Robot state init: anim=%ds, sleep=%ds",
             CONFIG_MOCHI_ANIM_INTERVAL_SEC, CONFIG_MOCHI_SLEEP_INTERVAL_SEC);
}

void robot_state_activity(void)
{
    if (s_state == ROBOT_STATE_ASLEEP) {
        /* Wake up */
        enter_clock_state();
        return;
    }
    xTimerReset(s_anim_timer, 0);
    xTimerReset(s_sleep_timer, 0);
}

void robot_state_gif_done(void)
{
    switch (s_state) {
        case ROBOT_STATE_ANIM:
            ESP_LOGI(TAG, "Anim done → CLOCK");
            enter_clock_state();
            break;

        case ROBOT_STATE_YAWN:
            ESP_LOGI(TAG, "Yawn done → ASLEEP");
            s_state = ROBOT_STATE_ASLEEP;
            board_set_lcd_brightness(20);
            screen_play_named_gif("sleepy");
            break;

        case ROBOT_STATE_ASLEEP:
            /* Loop sleepy.gif while asleep */
            screen_play_named_gif("sleepy");
            break;

        default:
            enter_clock_state();
            break;
    }
}

void robot_state_btn_press(void)
{
    ESP_LOGI(TAG, "btn_press in state %d", (int)s_state);

    switch (s_state) {
        case ROBOT_STATE_CLOCK:
            /* Cycle clock face */
            robot_state_activity();
            lvgl_port_lock(0);
            clock_face_next();
            lvgl_port_unlock();
            break;

        case ROBOT_STATE_TIME_SET:
            /* Increment current field */
            if (s_timeset_field == 0)
                time_mgr_add_hours(1);
            else
                time_mgr_add_minutes(1);
            robot_state_activity();
            break;

        case ROBOT_STATE_ASLEEP:
        case ROBOT_STATE_YAWN:
        case ROBOT_STATE_ANIM:
            robot_state_activity();
            break;

        default:
            break;
    }
}

void robot_state_btn_long_press(void)
{
    ESP_LOGI(TAG, "btn_long_press in state %d", (int)s_state);

    switch (s_state) {
        case ROBOT_STATE_CLOCK:
            /* Enter time-set: start with hours */
            s_state = ROBOT_STATE_TIME_SET;
            s_timeset_field = 0;
            xTimerStop(s_anim_timer, 0);
            xTimerStop(s_sleep_timer, 0);
            lvgl_port_lock(0);
            if (clock_face_get_type() != CLOCK_FACE_DIGITAL) {
                /* Switch to digital for time-set visibility */
                while (clock_face_get_type() != CLOCK_FACE_DIGITAL)
                    clock_face_next();
            }
            clock_face_set_timeset(true, 0);
            lvgl_port_unlock();
            ESP_LOGI(TAG, "→ TIME_SET (hours)");
            break;

        case ROBOT_STATE_TIME_SET:
            if (s_timeset_field == 0) {
                /* Move to minutes */
                s_timeset_field = 1;
                lvgl_port_lock(0);
                clock_face_set_timeset(true, 1);
                lvgl_port_unlock();
                ESP_LOGI(TAG, "TIME_SET → minutes");
            } else {
                /* Confirm and exit */
                s_timeset_field = 0;
                lvgl_port_lock(0);
                clock_face_set_timeset(false, 0);
                lvgl_port_unlock();
                ESP_LOGI(TAG, "TIME_SET done");
                enter_clock_state();
            }
            break;

        default:
            robot_state_activity();
            break;
    }
}

robot_state_t robot_state_get(void)
{
    return s_state;
}
