#include <dirent.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sensecap-watcher.h"
#include "gif_loader.h"

static const char *TAG = "gif_loader";

#define SD_MOUNT_POINT  "/sdcard"
#define MAX_GIFS        100
#define READ_CHUNK_SIZE (64 * 1024)

static char *s_gif_files[MAX_GIFS];
static int   s_gif_count;

static uint8_t *s_blank_data;
static size_t   s_blank_size;

static uint8_t *s_dma_buf;

static TaskHandle_t s_loader_task;

/* Request queue: mode + name + callback */
typedef enum { LOAD_RANDOM, LOAD_NAMED } load_mode_t;

typedef struct {
    load_mode_t  mode;
    char         name[64];
    void       (*cb)(uint8_t *data, size_t size);
} load_req_t;

static load_req_t    s_req;
static volatile bool s_req_pending = false;

static uint8_t *s_prev_data;

/* ──────────────────────────────────────── */
static void scan_gif_files(void)
{
    DIR *dir = opendir(SD_MOUNT_POINT);
    if (!dir) {
        ESP_LOGE(TAG, "Failed to open %s", SD_MOUNT_POINT);
        return;
    }
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL && s_gif_count < MAX_GIFS) {
        size_t len = strlen(entry->d_name);
        if (len <= 4 || strcasecmp(entry->d_name + len - 4, ".gif") != 0)
            continue;
        if (strncmp(entry->d_name, "._", 2) == 0)
            continue;
        if (strcasecmp(entry->d_name, "blank.gif") == 0)
            continue;
        char path[256];
        snprintf(path, sizeof(path), SD_MOUNT_POINT "/%s", entry->d_name);
        s_gif_files[s_gif_count] = strdup(path);
        if (s_gif_files[s_gif_count]) {
            ESP_LOGI(TAG, "Found: %s", s_gif_files[s_gif_count]);
            s_gif_count++;
        }
    }
    closedir(dir);
    ESP_LOGI(TAG, "%d GIF files found", s_gif_count);
}

static size_t read_file(const char *path, uint8_t **out)
{
    struct stat st;
    if (stat(path, &st) != 0)
        return 0;
    uint8_t *buf = malloc(st.st_size);
    if (!buf)
        return 0;
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        free(buf);
        return 0;
    }
    size_t total = 0;
    while (total < (size_t)st.st_size) {
        size_t to_read = (size_t)st.st_size - total;
        if (to_read > READ_CHUNK_SIZE) to_read = READ_CHUNK_SIZE;
        ssize_t n = read(fd, s_dma_buf, to_read);
        if (n <= 0) break;
        memcpy(buf + total, s_dma_buf, n);
        total += n;
    }
    close(fd);
    if (total != (size_t)st.st_size) {
        free(buf);
        return 0;
    }
    *out = buf;
    return total;
}

static size_t read_file_with_retry(const char *path, uint8_t **out)
{
    size_t size = read_file(path, out);
    if (size > 0) return size;
    ESP_LOGW(TAG, "Read failed, remounting SD card");
    bsp_sdcard_deinit_default();
    vTaskDelay(pdMS_TO_TICKS(200));
    if (bsp_sdcard_init_default() != ESP_OK)
        return 0;
    return read_file(path, out);
}

/* Find file path by base name (no extension needed, tries .gif) */
static bool find_named_path(const char *name, char *out, size_t out_len)
{
    /* Try exact match first */
    for (int i = 0; i < s_gif_count; i++) {
        const char *base = strrchr(s_gif_files[i], '/');
        base = base ? base + 1 : s_gif_files[i];

        /* Compare ignoring .gif extension */
        size_t blen = strlen(base);
        size_t nlen = strlen(name);
        if (blen >= 4 && strcasecmp(base + blen - 4, ".gif") == 0) {
            if (blen - 4 == nlen && strncasecmp(base, name, nlen) == 0) {
                strncpy(out, s_gif_files[i], out_len - 1);
                out[out_len - 1] = '\0';
                return true;
            }
        }
    }
    /* Try SD card directly */
    snprintf(out, out_len, SD_MOUNT_POINT "/%s.gif", name);
    struct stat st;
    return stat(out, &st) == 0;
}

/* ──────────────────────────────────────── */
static void loader_task(void *arg)
{
    (void)arg;
    while (1) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        load_req_t req = s_req;
        s_req_pending = false;

        uint8_t *data = NULL;
        size_t   size = 0;

        if (req.mode == LOAD_NAMED && strlen(req.name) > 0) {
            char path[256] = {0};
            if (find_named_path(req.name, path, sizeof(path))) {
                ESP_LOGI(TAG, "Loading named: %s", path);
                size = read_file_with_retry(path, &data);
            } else {
                ESP_LOGW(TAG, "Named GIF '%s' not found", req.name);
            }
        } else if (s_gif_count > 0) {
            int idx = esp_random() % s_gif_count;
            ESP_LOGI(TAG, "Loading random: %s", s_gif_files[idx]);
            size = read_file_with_retry(s_gif_files[idx], &data);
        }

        free(s_prev_data);
        s_prev_data = data;

        if (req.cb) req.cb(data, size);
    }
}

/* ──────────────────────────────────────── */
int gif_loader_init(void)
{
    esp_err_t err = bsp_sdcard_init_default();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to mount SD card: %s", esp_err_to_name(err));
        return 0;
    }
    scan_gif_files();
    s_dma_buf  = heap_caps_malloc(READ_CHUNK_SIZE, MALLOC_CAP_DMA);
    s_blank_size = read_file(SD_MOUNT_POINT "/blank.gif", &s_blank_data);
    if (!s_blank_data)
        ESP_LOGW(TAG, "blank.gif not found on SD card");

    xTaskCreate(loader_task, "gif_loader", 4096, NULL, 5, &s_loader_task);
    return s_gif_count;
}

const uint8_t *gif_loader_get_blank(size_t *out_size)
{
    if (out_size) *out_size = s_blank_size;
    return s_blank_data;
}

void gif_loader_request(void (*cb)(uint8_t *data, size_t size))
{
    if (s_gif_count == 0) return;
    s_req.mode = LOAD_RANDOM;
    s_req.name[0] = '\0';
    s_req.cb   = cb;
    s_req_pending = true;
    xTaskNotifyGive(s_loader_task);
}

void gif_loader_request_named(const char *name, void (*cb)(uint8_t *data, size_t size))
{
    strncpy(s_req.name, name, sizeof(s_req.name) - 1);
    s_req.name[sizeof(s_req.name) - 1] = '\0';
    s_req.mode = LOAD_NAMED;
    s_req.cb   = cb;
    s_req_pending = true;
    xTaskNotifyGive(s_loader_task);
}
