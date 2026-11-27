# app_time_sync

Device-only networking: joins the Wi-Fi network saved in Vibe Mode and keeps
the system clock in UTC through SNTP (`pool.ntp.org`). The word clock reads
time through `app_time_sync_get_utc()`, whose signature matches
`app_word_clock_time_fn`, without a build dependency between the two.

Dependencies: ESP-IDF `esp_wifi`, `esp_netif`, `esp_event`, `esp_timer`,
`lwip` (SNTP), `log` and `mbedtls` (credential zeroization).

## Usage

```c
app_config_wifi_t wifi;
if (app_config_load_wifi(&wifi) == ESP_OK) {
    app_time_sync_start(wifi.ssid, wifi.password);
}
mbedtls_platform_zeroize(&wifi, sizeof(wifi));
```

## Behavior

- **Credentials:** copied into the Wi-Fi driver with `WIFI_STORAGE_RAM` and
  the temporary config is zeroized; nothing is written to flash or logged.
  An empty password joins an open network; otherwise the minimum security is
  WPA2-PSK (WPA3-SAE also accepted).
- **Reconnect:** on disconnect, retries after 1 s, doubling up to 60 s; the
  delay resets after an IP address is obtained.
- **SNTP:** started with Wi-Fi; it retries on its own until the network is up
  and re-syncs periodically (`CONFIG_LWIP_SNTP_UPDATE_DELAY`, default 1 hour).
  After the first sync the clock keeps running through Wi-Fi outages.
- **Time zone:** always UTC/GMT (`gmtime_r`), with no daylight-saving shift.

## Contracts

- `app_time_sync_start()` runs once from the startup task. It returns
  `ESP_ERR_INVALID_ARG` for NULL or out-of-range credentials,
  `ESP_ERR_INVALID_STATE` when already started, or the failing ESP-IDF error;
  on failure it rolls back what it created. An existing default event loop
  (for example from ESP-Iris) is reused.
- `app_time_sync_get_utc()` is non-blocking and callable from any task. It
  returns false until the first SNTP sync. The `synced` flag is atomic; other
  state is owned by the startup task and the default event loop task.
- This is a process-wide singleton because Wi-Fi and SNTP are. There is no
  stop function; the device keeps networking until reboot.
- ESP-Iris's TCP transport binds to the interface this component creates.
