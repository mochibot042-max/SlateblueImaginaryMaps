#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include "esp_log.h"
#include "time_mgr.h"

static const char *TAG = "time_mgr";

static const char *s_day_names[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
static const char *s_mon_names[] = {"Jan","Feb","Mar","Apr","May","Jun",
                                     "Jul","Aug","Sep","Oct","Nov","Dec"};

void time_mgr_init(void)
{
    /* Philippines Standard Time — UTC+8.
     * POSIX TZ: offset is hours WEST; PH is 8h EAST so offset = -8 → "PHT-8"
     * sntp_mgr will call this too, but set it here as early fallback. */
    setenv("TZ", "PHT-8", 1);
    tzset();

    struct timeval tv;
    gettimeofday(&tv, NULL);
    if (tv.tv_sec < 1000000000) {
        /* RTC not set (e.g. first cold boot, no SNTP yet) — default to midnight */
        struct tm t = {
            .tm_year = 2025 - 1900,
            .tm_mon  = 0,
            .tm_mday = 1,
            .tm_hour = 0,
            .tm_min  = 0,
            .tm_sec  = 0,
        };
        time_t epoch = mktime(&t);
        tv.tv_sec  = epoch;
        tv.tv_usec = 0;
        settimeofday(&tv, NULL);
        ESP_LOGI(TAG, "RTC cold — defaulting to 2025-01-01 00:00 PHT (SNTP will correct)");
    } else {
        struct tm t;
        time_t now = tv.tv_sec;
        localtime_r(&now, &t);
        ESP_LOGI(TAG, "RTC retained: %02d:%02d:%02d PHT", t.tm_hour, t.tm_min, t.tm_sec);
    }
    ESP_LOGI(TAG, "Timezone: PHT (UTC+8)");
}

void time_mgr_get(struct tm *out)
{
    time_t now;
    time(&now);
    localtime_r(&now, out);
}

void time_mgr_set_hms(int hour, int min, int sec)
{
    struct tm t;
    time_mgr_get(&t);
    t.tm_hour = hour;
    t.tm_min  = min;
    t.tm_sec  = sec;
    struct timeval tv = { .tv_sec = mktime(&t), .tv_usec = 0 };
    settimeofday(&tv, NULL);
    ESP_LOGI(TAG, "Time set to %02d:%02d:%02d", hour, min, sec);
}

void time_mgr_add_hours(int delta)
{
    struct tm t;
    time_mgr_get(&t);
    t.tm_hour = (t.tm_hour + delta + 24) % 24;
    time_mgr_set_hms(t.tm_hour, t.tm_min, t.tm_sec);
}

void time_mgr_add_minutes(int delta)
{
    struct tm t;
    time_mgr_get(&t);
    t.tm_min = (t.tm_min + delta + 60) % 60;
    time_mgr_set_hms(t.tm_hour, t.tm_min, 0);
}

void time_mgr_fmt_time(char *buf, size_t len)
{
    struct tm t;
    time_mgr_get(&t);
    snprintf(buf, len, "%02d:%02d", t.tm_hour, t.tm_min);
}

void time_mgr_fmt_secs(char *buf, size_t len)
{
    struct tm t;
    time_mgr_get(&t);
    snprintf(buf, len, ":%02d", t.tm_sec);
}

void time_mgr_fmt_date(char *buf, size_t len)
{
    struct tm t;
    time_mgr_get(&t);
    snprintf(buf, len, "%s  %d %s", s_day_names[t.tm_wday], t.tm_mday,
             s_mon_names[t.tm_mon]);
}
