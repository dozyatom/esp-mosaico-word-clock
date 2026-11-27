// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_gsp.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Opaque UI controller; ownership and threading contracts: ../README.md. */
typedef struct app_word_clock *app_word_clock_handle_t;

/** Time source polled on the UI loop once per second. Write the current UTC
 * hour (0..23) and minute (0..59) and return true, or return false while the
 * time is unknown (the grid then stays dark). Must not block. */
typedef bool (*app_word_clock_time_fn)(void *ctx, int *out_hour, int *out_minute);

/** Value copy for diagnostics; no pointers into private controller state. */
typedef struct {
    bool has_time;              /**< True once the source returned a valid time. */
    int hour;                   /**< Last displayed hour 0..23; valid when has_time. */
    int minute;                 /**< Last displayed minute 0..59; valid when has_time. */
    esp_gsp_err_t last_error;   /**< Most recent setter/timer error, or ESP_GSP_OK. */
} app_word_clock_snapshot_t;

/** Create the clock controller for ui and show the current time immediately.
 * ui/source/out_handle must be non-NULL; ui and source_ctx must outlive it.
 * Returns ESP_GSP_OK or a GSP error; clears *out_handle on failure. */
esp_gsp_err_t app_word_clock_create(esp_gsp_handle_t ui, app_word_clock_time_fn source,
                                    void *source_ctx, app_word_clock_handle_t *out_handle);

/** Copy diagnostics to out_snapshot; both arguments must be non-NULL.
 * Call on the UI loop or after dispatch stops; this is not a cross-thread read. */
esp_gsp_err_t app_word_clock_read(app_word_clock_handle_t handle,
                                  app_word_clock_snapshot_t *out_snapshot);

/** Stop the refresh timer, release the controller and clear *handle.
 * Quiesce timer dispatch first and keep the borrowed ui alive.
 * Returns ESP_GSP_OK or a GSP error; retains the handle if cleanup fails. */
esp_gsp_err_t app_word_clock_destroy(app_word_clock_handle_t *handle);

#ifdef __cplusplus
}
#endif
