#include "board.h"

#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/spi_master.h"
#include "driver/rtc_io.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdspi_host.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ssd1306.h"

static const char *TAG = "board";

static sdmmc_card_t *s_sd_card = NULL;

static void (*s_btn_press_cb)(void)      = NULL;
static void (*s_btn_release_cb)(void)    = NULL;
static void (*s_btn_long_press_cb)(void) = NULL;

static TaskHandle_t   s_btn_task        = NULL;
static volatile TickType_t s_press_tick = 0;
static volatile bool  s_pressed         = false;

#define LONG_PRESS_TICKS  pdMS_TO_TICKS(CONFIG_MOCHI_LONG_PRESS_MS)

/* ── Button ISR: just wake the task ── */
static void IRAM_ATTR btn_isr(void *arg)
{
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(s_btn_task, &woken);
    portYIELD_FROM_ISR(woken);
}

static void btn_task(void *arg)
{
    while (1) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(20));   /* debounce */

        int level = gpio_get_level(CONFIG_MOCHI_BUTTON_GPIO);

        if (level == 0) {
            /* ── Pressed ── */
            s_pressed    = true;
            s_press_tick = xTaskGetTickCount();
            if (s_btn_press_cb) s_btn_press_cb();
        } else {
            /* ── Released ── */
            if (s_pressed) {
                s_pressed = false;
                TickType_t held = xTaskGetTickCount() - s_press_tick;
                if (held >= LONG_PRESS_TICKS) {
                    if (s_btn_long_press_cb) s_btn_long_press_cb();
                } else {
                    if (s_btn_release_cb) s_btn_release_cb();
                }
            }
        }
    }
}

static void button_init(void)
{
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << CONFIG_MOCHI_BUTTON_GPIO,
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_ANYEDGE,
    };
    gpio_config(&io);

    xTaskCreate(btn_task, "btn", 2048, NULL, 10, &s_btn_task);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(CONFIG_MOCHI_BUTTON_GPIO, btn_isr, NULL);
}

/* ── I2C for OLED ── */
static void i2c_init(void)
{
    i2c_config_t conf = {
        .mode             = I2C_MODE_MASTER,
        .sda_io_num       = CONFIG_MOCHI_I2C_SDA_GPIO,
        .scl_io_num       = CONFIG_MOCHI_I2C_SCL_GPIO,
        .sda_pullup_en    = GPIO_PULLUP_ENABLE,
        .scl_pullup_en    = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 400000,
    };
    ESP_ERROR_CHECK(i2c_param_config(BOARD_I2C_PORT, &conf));
    ESP_ERROR_CHECK(i2c_driver_install(BOARD_I2C_PORT, I2C_MODE_MASTER, 0, 0, 0));
    ESP_LOGI(TAG, "I2C init done (SDA=%d SCL=%d)",
             CONFIG_MOCHI_I2C_SDA_GPIO, CONFIG_MOCHI_I2C_SCL_GPIO);
}

/* ── SD card via SPI ── */
static esp_err_t sd_mount(void)
{
    esp_vfs_fat_sdmmc_mount_config_t mount_cfg = {
        .format_if_mount_failed = false,
        .max_files              = 5,
        .allocation_unit_size   = 16 * 1024,
    };

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();

    spi_bus_config_t bus = {
        .mosi_io_num     = CONFIG_MOCHI_SD_MOSI_GPIO,
        .miso_io_num     = CONFIG_MOCHI_SD_MISO_GPIO,
        .sclk_io_num     = CONFIG_MOCHI_SD_CLK_GPIO,
        .quadwp_io_num   = -1,
        .quadhd_io_num   = -1,
        .max_transfer_sz = 4096,
    };
    spi_bus_initialize(host.slot, &bus, SDSPI_DEFAULT_DMA);

    sdspi_device_config_t dev = SDSPI_DEVICE_CONFIG_DEFAULT();
    dev.gpio_cs  = CONFIG_MOCHI_SD_CS_GPIO;
    dev.host_id  = host.slot;

    esp_err_t err = esp_vfs_fat_sdspi_mount("/sdcard", &host, &dev,
                                             &mount_cfg, &s_sd_card);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SD mount failed: %s", esp_err_to_name(err));
    } else {
        ESP_LOGI(TAG, "SD card mounted (CS=%d MOSI=%d CLK=%d MISO=%d)",
                 CONFIG_MOCHI_SD_CS_GPIO, CONFIG_MOCHI_SD_MOSI_GPIO,
                 CONFIG_MOCHI_SD_CLK_GPIO, CONFIG_MOCHI_SD_MISO_GPIO);
        sdmmc_card_print_info(stdout, s_sd_card);
    }
    return err;
}

/* ── Public API ── */

void board_init(void)
{
    ESP_LOGI(TAG, "Board init (DOIT ESP32 DevKit V1)");
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    ESP_LOGI(TAG, "Wake cause: %d", (int)cause);

    i2c_init();
    sd_mount();
    button_init();

    ESP_LOGI(TAG, "Board init done");
}

void board_sd_remount(void)
{
    ESP_LOGW(TAG, "Remounting SD card...");
    if (s_sd_card) {
        esp_vfs_fat_sdcard_unmount("/sdcard", s_sd_card);
        s_sd_card = NULL;
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    sd_mount();
}

void board_set_btn_press_cb(void (*cb)(void))      { s_btn_press_cb = cb; }
void board_set_btn_release_cb(void (*cb)(void))    { s_btn_release_cb = cb; }
void board_set_btn_long_press_cb(void (*cb)(void)) { s_btn_long_press_cb = cb; }

void board_deep_sleep(uint32_t time_sec)
{
    ESP_LOGI(TAG, "Entering deep sleep (timer=%lus)", (unsigned long)time_sec);

    if (time_sec > 0)
        esp_sleep_enable_timer_wakeup((uint64_t)time_sec * 1000000ULL);

    /* Wakeup on button press (active LOW, GPIO must be RTC-capable) */
    esp_sleep_enable_ext0_wakeup((gpio_num_t)CONFIG_MOCHI_BUTTON_GPIO, 0);
    rtc_gpio_pullup_en((gpio_num_t)CONFIG_MOCHI_BUTTON_GPIO);
    rtc_gpio_pulldown_dis((gpio_num_t)CONFIG_MOCHI_BUTTON_GPIO);

    esp_deep_sleep_start();
}

void board_set_lcd_brightness(int percent)
{
    /* Map 0-100% → SSD1306 contrast 0-255 */
    if (percent < 0)   percent = 0;
    if (percent > 100) percent = 100;
    ssd1306_set_contrast((uint8_t)(percent * 255 / 100));
}
