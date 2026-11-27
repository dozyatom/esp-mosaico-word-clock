// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Join the given Wi-Fi network (reconnecting with backoff) and keep UTC in
 * sync over SNTP. Call once from the startup task; ssid/password are copied
 * into the RAM-only Wi-Fi config, and password "" means an open network. */
esp_err_t app_time_sync_start(const char *ssid, const char *password);

/** Current UTC hour 0..23 and minute 0..59; false until the first SNTP sync.
 * Any task; non-blocking. ctx is unused (matches app_word_clock_time_fn). */
bool app_time_sync_get_utc(void *ctx, int *out_hour, int *out_minute);

#ifdef __cplusplus
}
#endif
