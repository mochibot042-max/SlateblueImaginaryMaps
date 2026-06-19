#include "sound.h"
#include "pop_sound.h"

#include "driver/i2s_std.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "sound";

#define I2S_BCK_PIN  ((gpio_num_t)CONFIG_MOCHI_I2S_BCK_GPIO)
#define I2S_LRC_PIN  ((gpio_num_t)CONFIG_MOCHI_I2S_LRC_GPIO)
#define I2S_DIN_PIN  ((gpio_num_t)CONFIG_MOCHI_I2S_DIN_GPIO)

#define PITCH_BASE   236
#define PITCH_RANGE  41
#define CHUNK_FRAMES 512

typedef enum { CMD_POP, CMD_WAV } sound_cmd_t;
typedef struct {
    sound_cmd_t cmd;
    char path[128];
} sound_msg_t;

static QueueHandle_t     s_queue   = NULL;
static i2s_chan_handle_t s_tx_chan = NULL;

typedef struct {
    char     riff[4];
    uint32_t riff_size;
    char     wave[4];
    char     fmt[4];
    uint32_t fmt_size;
    uint16_t audio_fmt;
    uint16_t channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    char     data_id[4];
    uint32_t data_size;
} __attribute__((packed)) wav_hdr_t;

static void i2s_reconfigure(uint32_t sample_rate, uint16_t bits, uint16_t channels)
{
    i2s_channel_disable(s_tx_chan);

    i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG(sample_rate);
    i2s_channel_reconfig_std_clock(s_tx_chan, &clk);

    i2s_std_slot_config_t slot = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
        bits,
        channels == 1 ? I2S_SLOT_MODE_MONO : I2S_SLOT_MODE_STEREO
    );
    i2s_channel_reconfig_std_slot(s_tx_chan, &slot);

    i2s_channel_enable(s_tx_chan);
}

static void play_pop(void)
{
    i2s_reconfigure(16000, 16, 1);

    int pitch = PITCH_BASE + (int)(esp_random() % PITCH_RANGE);
    static int16_t chunk[CHUNK_FRAMES * 2]; /* stereo */
    int src = 0, out = 0;

    while (src < POP_SOUND_SAMPLES) {
        int16_t s = pop_sound_data[src];
        chunk[out * 2]     = s;
        chunk[out * 2 + 1] = s;
        out++;
        src = (int)((int64_t)out * pitch / 256);

        if (out >= CHUNK_FRAMES || src >= POP_SOUND_SAMPLES) {
            size_t written;
            i2s_channel_write(s_tx_chan, chunk, out * 4, &written, pdMS_TO_TICKS(500));
            out = 0;
        }
    }
}

static void play_wav(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { ESP_LOGE(TAG, "Cannot open: %s", path); return; }

    wav_hdr_t hdr;
    if (fread(&hdr, sizeof(hdr), 1, f) != 1 ||
        memcmp(hdr.riff, "RIFF", 4) != 0 ||
        memcmp(hdr.wave, "WAVE", 4) != 0) {
        ESP_LOGE(TAG, "Invalid WAV: %s", path);
        fclose(f);
        return;
    }

    ESP_LOGI(TAG, "Playing WAV %s: %luHz %u-bit %u-ch",
             path, (unsigned long)hdr.sample_rate,
             hdr.bits_per_sample, hdr.channels);

    i2s_reconfigure(hdr.sample_rate, hdr.bits_per_sample, hdr.channels);

    static uint8_t pcm[512];
    size_t rem = hdr.data_size;
    while (rem > 0) {
        size_t want = rem < sizeof(pcm) ? rem : sizeof(pcm);
        size_t n = fread(pcm, 1, want, f);
        if (n == 0) break;
        size_t written;
        i2s_channel_write(s_tx_chan, pcm, n, &written, pdMS_TO_TICKS(1000));
        rem -= n;
    }
    fclose(f);
}

static void sound_task(void *arg)
{
    sound_msg_t msg;
    while (1) {
        if (xQueueReceive(s_queue, &msg, portMAX_DELAY) == pdTRUE) {
            if (msg.cmd == CMD_POP) play_pop();
            else                   play_wav(msg.path);
        }
    }
}

void sound_init(void)
{
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan.auto_clear = true;
    ESP_ERROR_CHECK(i2s_new_channel(&chan, &s_tx_chan, NULL));

    i2s_std_config_t std = {
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(16000),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
                        I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_BCK_PIN,
            .ws   = I2S_LRC_PIN,
            .dout = I2S_DIN_PIN,
            .din  = I2S_GPIO_UNUSED,
            .invert_flags = { 0 },
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(s_tx_chan, &std));
    ESP_ERROR_CHECK(i2s_channel_enable(s_tx_chan));

    s_queue = xQueueCreate(4, sizeof(sound_msg_t));
    xTaskCreate(sound_task, "sound", 4096, NULL, 6, NULL);

    ESP_LOGI(TAG, "PCM5102 I2S init (BCK=%d LRC=%d DIN=%d)",
             CONFIG_MOCHI_I2S_BCK_GPIO,
             CONFIG_MOCHI_I2S_LRC_GPIO,
             CONFIG_MOCHI_I2S_DIN_GPIO);
}

void sound_play_pop(void)
{
    if (!s_queue) return;
    sound_msg_t msg = { .cmd = CMD_POP };
    xQueueSend(s_queue, &msg, 0);
}

void sound_play_wav(const char *path)
{
    if (!s_queue || !path) return;
    sound_msg_t msg = { .cmd = CMD_WAV };
    strncpy(msg.path, path, sizeof(msg.path) - 1);
    xQueueSend(s_queue, &msg, 0);
}
