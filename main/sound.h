#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void sound_init(void);

/* Play the embedded pop sound (non-blocking, from internal flash). */
void sound_play_pop(void);

/* Play a WAV file from the SD card (non-blocking).
 * path example: "/sdcard/yawn.wav"
 * File must be PCM 16-bit, any sample rate, mono or stereo. */
void sound_play_wav(const char *path);

#ifdef __cplusplus
}
#endif
