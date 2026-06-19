#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#include "board.h"
#include "display.h"
#include "sound.h"
#include "screen.h"
#include "robot_state.h"
#include "sntp_mgr.h"

static const char *TAG = "main";

#define DEEP_SLEEP_TIMEOUT_MS (CONFIG_MOCHI_DEEP_SLEEP_TIMEOUT_SEC * 1000)

static TimerHandle_t s_deep_sleep_timer;

static void deep_sleep_timer_cb(TimerHandle_t t)
{
    (void)t;
    ESP_LOGI(TAG, "Deep sleep timeout");
    board_deep_sleep(0);
}

static void reset_deep_sleep_timer(void)
{
    xTimerReset(s_deep_sleep_timer, 0);
}

static void on_btn_press(void)
{
    reset_deep_sleep_timer();
    robot_state_btn_press();
}

static void on_btn_long_press(void)
{
    reset_deep_sleep_timer();
    robot_state_btn_long_press();
}

void app_main(void)
{
    esp_log_level_set("*", ESP_LOG_INFO);

    board_init();
    display_init();
    sound_init();
    screen_init();
    robot_state_init();

    /* Start SNTP sync in background (sets PH timezone, syncs if WiFi configured) */
    sntp_mgr_start();

    s_deep_sleep_timer = xTimerCreate("dsleep",
        pdMS_TO_TICKS(DEEP_SLEEP_TIMEOUT_MS), pdFALSE, NULL, deep_sleep_timer_cb);
    xTimerStart(s_deep_sleep_timer, 0);

    screen_set_activity_cb(reset_deep_sleep_timer);
    board_set_btn_press_cb(on_btn_press);
    board_set_btn_long_press_cb(on_btn_long_press);

    ESP_LOGI(TAG, "Robot clock started — PH time, WiFi sync on boot");
}
