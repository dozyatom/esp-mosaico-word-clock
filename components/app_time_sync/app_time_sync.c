// SPDX-License-Identifier: Apache-2.0
#include "app_time_sync.h"

#include <stdatomic.h>
#include <string.h>
#include <time.h>

#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "mbedtls/platform_util.h"

static const char *TAG = "time_sync";

#define NTP_SERVER "pool.ntp.org"
#define RECONNECT_FIRST_DELAY_MS 1000
#define RECONNECT_MAX_DELAY_MS 60000
#define US_PER_MS 1000ULL
#define WPA2_MIN_PASSWORD_LEN 8

/* Singleton: Wi-Fi and SNTP are process-wide services. Fields other than
 * `synced` are touched only by the startup task (before handlers are
 * registered) and the default event loop task. */
static struct {
    bool started;
    atomic_bool synced;
    esp_timer_handle_t reconnect_timer;
    uint32_t reconnect_delay_ms;
} s_sync;

static void reconnect_now(void *arg)
{
    (void)arg;
    const esp_err_t err = esp_wifi_connect();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Wi-Fi connect request failed (%s)", esp_err_to_name(err));
    }
}

static void schedule_reconnect(void)
{
    /* esp_timer_start_once fails if already armed; that keeps one pending retry. */
    if (esp_timer_start_once(s_sync.reconnect_timer,
                             (uint64_t)s_sync.reconnect_delay_ms * US_PER_MS) == ESP_OK) {
        ESP_LOGI(TAG, "Wi-Fi reconnect in %u ms", (unsigned)s_sync.reconnect_delay_ms);
        s_sync.reconnect_delay_ms *= 2;
        if (s_sync.reconnect_delay_ms > RECONNECT_MAX_DELAY_MS) {
            s_sync.reconnect_delay_ms = RECONNECT_MAX_DELAY_MS;
        }
    }
}

static void on_wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    if (id == WIFI_EVENT_STA_START) {
        reconnect_now(NULL);
    } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *event = data;
        ESP_LOGW(TAG, "Wi-Fi disconnected (reason %d)", event ? (int)event->reason : -1);
        schedule_reconnect();
    }
}

static void on_got_ip(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    (void)id;
    (void)data;
    s_sync.reconnect_delay_ms = RECONNECT_FIRST_DELAY_MS;
    ESP_LOGI(TAG, "Wi-Fi connected; waiting for SNTP");
}

static void on_time_synced(struct timeval *tv)
{
    (void)tv;
    if (!atomic_exchange(&s_sync.synced, true)) {
        ESP_LOGI(TAG, "UTC time synchronized");
    }
}

static esp_err_t init_network_core(void)
{
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "netif init");
    /* ESP-Iris or another component may already own the default loop. */
    const esp_err_t err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "event loop: %s", esp_err_to_name(err));
        return err;
    }
    return ESP_OK;
}

static esp_err_t configure_station(const char *ssid, const char *password)
{
    /* Over 128 bytes, but used once on the startup task, which has headroom at
     * this depth; it holds the password, so it is zeroized rather than kept in
     * an instance buffer. */
    wifi_config_t config = { 0 };
    const size_t ssid_len = strlen(ssid);
    const size_t password_len = strlen(password);
    if (ssid_len == 0 || ssid_len > sizeof(config.sta.ssid)
            || password_len > sizeof(config.sta.password)) {
        return ESP_ERR_INVALID_ARG;
    }
    memcpy(config.sta.ssid, ssid, ssid_len);
    memcpy(config.sta.password, password, password_len);
    /* Never fall back to a weaker network than the saved credentials imply. */
    config.sta.threshold.authmode = password_len >= WPA2_MIN_PASSWORD_LEN
                                    ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    const esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &config);
    mbedtls_platform_zeroize(&config, sizeof(config));
    return err;
}

esp_err_t app_time_sync_start(const char *ssid, const char *password)
{
    if (!ssid || !password) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_sync.started) {
        return ESP_ERR_INVALID_STATE;
    }
    s_sync.reconnect_delay_ms = RECONNECT_FIRST_DELAY_MS;
    ESP_RETURN_ON_ERROR(init_network_core(), TAG, "network core");

    const esp_timer_create_args_t timer_args = {
        .callback = reconnect_now,
        .name = "wifi_retry",
    };
    ESP_RETURN_ON_ERROR(esp_timer_create(&timer_args, &s_sync.reconnect_timer), TAG, "timer");

    esp_err_t ret = ESP_OK;
    esp_netif_t *netif = esp_netif_create_default_wifi_sta();
    if (!netif) {
        ret = ESP_ERR_NO_MEM;
        goto fail_timer;
    }
    const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_GOTO_ON_ERROR(esp_wifi_init(&init), fail_netif, TAG, "wifi init");
    /* Credentials come from Vibe Mode shared settings; keep no second copy in flash. */
    ESP_GOTO_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), fail_wifi, TAG, "storage");
    ESP_GOTO_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), fail_wifi, TAG, "mode");
    ESP_GOTO_ON_ERROR(configure_station(ssid, password), fail_wifi, TAG, "station config");
    ESP_GOTO_ON_ERROR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi_event, NULL),
                      fail_wifi, TAG, "wifi events");
    ESP_GOTO_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_got_ip, NULL),
                      fail_wifi_handler, TAG, "ip events");

    /* SNTP retries on its own until the network is up, then re-syncs periodically. */
    esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG(NTP_SERVER);
    sntp.sync_cb = on_time_synced;
    ESP_GOTO_ON_ERROR(esp_netif_sntp_init(&sntp), fail_ip_handler, TAG, "sntp");
    ESP_GOTO_ON_ERROR(esp_wifi_start(), fail_sntp, TAG, "wifi start");

    s_sync.started = true;
    ESP_LOGI(TAG, "Wi-Fi station started");
    return ESP_OK;

fail_sntp:
    esp_netif_sntp_deinit();
fail_ip_handler:
    esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, on_got_ip);
fail_wifi_handler:
    esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi_event);
fail_wifi:
    esp_wifi_deinit();
fail_netif:
    esp_netif_destroy_default_wifi(netif);
fail_timer:
    esp_timer_delete(s_sync.reconnect_timer);
    s_sync.reconnect_timer = NULL;
    return ret;
}

bool app_time_sync_get_utc(void *ctx, int *out_hour, int *out_minute)
{
    (void)ctx;
    if (!out_hour || !out_minute || !atomic_load(&s_sync.synced)) {
        return false;
    }
    const time_t now = time(NULL);
    struct tm utc;
    if (now == (time_t)-1 || !gmtime_r(&now, &utc)) {
        return false;
    }
    *out_hour = utc.tm_hour;
    *out_minute = utc.tm_min;
    return true;
}
