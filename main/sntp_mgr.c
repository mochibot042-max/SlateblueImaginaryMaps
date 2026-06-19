#include <string.h>
#include <time.h>
#include <sys/time.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "sntp_mgr.h"

static const char *TAG = "sntp_mgr";

#define PH_TZ            "PHT-8"
#define NTP_SERVER0      "pool.ntp.org"
#define NTP_SERVER1      "time.cloudflare.com"
#define WIFI_MAX_RETRY   5
#define WIFI_TIMEOUT_MS  15000
#define SNTP_TIMEOUT_MS  10000

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

static EventGroupHandle_t s_wifi_eg;
static int                s_retry    = 0;
static volatile bool      s_synced   = false;
static bool               s_netif_ok = false;

/* ─── Event handler ─── */
static void wifi_event_handler(void *arg, esp_event_base_t base,
                               int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry < WIFI_MAX_RETRY) {
            esp_wifi_connect();
            s_retry++;
            ESP_LOGW(TAG, "WiFi retry %d/%d", s_retry, WIFI_MAX_RETRY);
        } else {
            xEventGroupSetBits(s_wifi_eg, WIFI_FAIL_BIT);
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *ev = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&ev->ip_info.ip));
        s_retry = 0;
        xEventGroupSetBits(s_wifi_eg, WIFI_CONNECTED_BIT);
    }
}

/* ─── SNTP sync callback ─── */
static void sntp_sync_cb(struct timeval *tv)
{
    (void)tv;
    s_synced = true;
    struct tm t;
    time_t now;
    time(&now);
    localtime_r(&now, &t);
    ESP_LOGI(TAG, "SNTP synced → PH time: %02d:%02d:%02d  %04d-%02d-%02d",
             t.tm_hour, t.tm_min, t.tm_sec,
             t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
}

/* ─── Background task ─── */
static void sntp_task(void *arg)
{
    (void)arg;

    /* Set PH timezone first so all time calls are in PHT */
    setenv("TZ", PH_TZ, 1);
    tzset();

    /* NVS needed for WiFi */
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    /* Init network stack once */
    if (!s_netif_ok) {
        ESP_ERROR_CHECK(esp_netif_init());
        ESP_ERROR_CHECK(esp_event_loop_create_default());
        esp_netif_create_default_wifi_sta();
        s_netif_ok = true;
    }

    s_wifi_eg = xEventGroupCreate();

    /* Init WiFi */
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t h_any, h_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL, &h_any));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL, &h_ip));

    wifi_config_t wifi_cfg = {};
    strncpy((char *)wifi_cfg.sta.ssid,     CONFIG_MOCHI_WIFI_SSID,
            sizeof(wifi_cfg.sta.ssid) - 1);
    strncpy((char *)wifi_cfg.sta.password, CONFIG_MOCHI_WIFI_PASS,
            sizeof(wifi_cfg.sta.password) - 1);
    wifi_cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Connecting to '%s'...", CONFIG_MOCHI_WIFI_SSID);

    EventBits_t bits = xEventGroupWaitBits(s_wifi_eg,
        WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
        pdFALSE, pdFALSE, pdMS_TO_TICKS(WIFI_TIMEOUT_MS));

    if (!(bits & WIFI_CONNECTED_BIT)) {
        ESP_LOGW(TAG, "WiFi not available — using internal clock only");
        goto cleanup;
    }

    /* Connected → start SNTP */
    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, NTP_SERVER0);
    esp_sntp_setservername(1, NTP_SERVER1);
    sntp_set_time_sync_notification_cb(sntp_sync_cb);
    esp_sntp_init();

    /* Wait for sync */
    uint32_t waited = 0;
    while (!s_synced && waited < SNTP_TIMEOUT_MS) {
        vTaskDelay(pdMS_TO_TICKS(500));
        waited += 500;
    }

    if (!s_synced)
        ESP_LOGW(TAG, "SNTP did not sync within timeout");

    esp_sntp_stop();

cleanup:
    /* Disconnect WiFi — internal RTC keeps the time */
    esp_wifi_disconnect();
    vTaskDelay(pdMS_TO_TICKS(200));
    esp_wifi_stop();
    esp_wifi_deinit();
    esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, h_any);
    esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, h_ip);
    vEventGroupDelete(s_wifi_eg);

    ESP_LOGI(TAG, "WiFi released. Clock running on internal RTC (PH timezone).");
    vTaskDelete(NULL);
}

/* ─── Public API ─── */
void sntp_mgr_start(void)
{
    if (strlen(CONFIG_MOCHI_WIFI_SSID) == 0) {
        /* No WiFi configured — just set timezone */
        setenv("TZ", PH_TZ, 1);
        tzset();
        ESP_LOGI(TAG, "No WiFi SSID set — timezone set to PHT (UTC+8), no sync");
        return;
    }
    xTaskCreate(sntp_task, "sntp", 8192, NULL, 3, NULL);
}

bool sntp_mgr_is_synced(void)
{
    return s_synced;
}
