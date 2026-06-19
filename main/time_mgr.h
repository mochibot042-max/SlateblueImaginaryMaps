#pragma once

#include <stdint.h>
#include <stddef.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

void time_mgr_init(void);
void time_mgr_get(struct tm *out);
void time_mgr_set_hms(int hour, int min, int sec);
void time_mgr_add_hours(int delta);
void time_mgr_add_minutes(int delta);

void time_mgr_fmt_time(char *buf, size_t len);
void time_mgr_fmt_secs(char *buf, size_t len);
void time_mgr_fmt_date(char *buf, size_t len);

#ifdef __cplusplus
}
#endif
