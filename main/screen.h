#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void screen_init(void);
void screen_set_activity_cb(void (*cb)(void));

void screen_show_clock(void);
void screen_hide_clock(void);

void screen_play_random_gif(void);
void screen_play_named_gif(const char *name);

void screen_dim(int pct);

#ifdef __cplusplus
}
#endif
