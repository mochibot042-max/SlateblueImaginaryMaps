#include "ssd1306.h"
#include "board.h"

#include "driver/i2c.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "ssd1306";

#define SSD1306_ADDR   0x3C
#define I2C_TIMEOUT_MS 100

static esp_err_t write_cmd(uint8_t cmd)
{
    uint8_t buf[2] = {0x00, cmd};
    return i2c_master_write_to_device(BOARD_I2C_PORT, SSD1306_ADDR,
                                      buf, sizeof(buf),
                                      pdMS_TO_TICKS(I2C_TIMEOUT_MS));
}

static esp_err_t write_data(const uint8_t *data, size_t len)
{
    uint8_t *buf = malloc(len + 1);
    if (!buf) return ESP_ERR_NO_MEM;
    buf[0] = 0x40;
    memcpy(buf + 1, data, len);
    esp_err_t ret = i2c_master_write_to_device(BOARD_I2C_PORT, SSD1306_ADDR,
                                               buf, len + 1,
                                               pdMS_TO_TICKS(I2C_TIMEOUT_MS));
    free(buf);
    return ret;
}

void ssd1306_init(void)
{
    static const uint8_t init_seq[] = {
        0xAE,        /* display off */
        0xD5, 0x80,  /* clock div */
        0xA8, 0x3F,  /* multiplex ratio (64-1) */
        0xD3, 0x00,  /* display offset 0 */
        0x40,        /* start line 0 */
        0x8D, 0x14,  /* charge pump ON */
        0x20, 0x00,  /* horizontal addressing mode */
        0xA1,        /* col 127 → SEG0 */
        0xC8,        /* COM scan dec */
        0xDA, 0x12,  /* COM pins */
        0x81, 0xCF,  /* contrast */
        0xD9, 0xF1,  /* precharge */
        0xDB, 0x40,  /* Vcom */
        0xA4,        /* follow RAM */
        0xA6,        /* normal (not inverted) */
        0xAF,        /* display on */
    };

    for (size_t i = 0; i < sizeof(init_seq); i++) {
        esp_err_t err = write_cmd(init_seq[i]);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Init cmd 0x%02X failed: %s", init_seq[i], esp_err_to_name(err));
            return;
        }
    }
    ESP_LOGI(TAG, "SSD1306 128x64 initialized");
}

void ssd1306_set_contrast(uint8_t contrast)
{
    write_cmd(0x81);
    write_cmd(contrast);
}

void ssd1306_flush_buffer(const uint8_t *buf_1024)
{
    /* Set full-screen column + page address */
    write_cmd(0x21); write_cmd(0x00); write_cmd(0x7F);
    write_cmd(0x22); write_cmd(0x00); write_cmd(0x07);

    /* Write all 8*128 = 1024 bytes in one shot */
    write_data(buf_1024, 1024);
}
