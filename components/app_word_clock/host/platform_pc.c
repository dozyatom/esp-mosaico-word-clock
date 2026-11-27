// SPDX-License-Identifier: Apache-2.0
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "app_word_clock.h"
#include "gsp_sim_bridge.h"

/* Simulation time override, read once at startup:
 *   WORD_CLOCK_TIME=HH:MM   show a fixed UTC time
 *   WORD_CLOCK_TIME=none    behave as if the device has no time yet
 *   unset                   follow the host clock in UTC */
#define TIME_OVERRIDE_ENV "WORD_CLOCK_TIME"

typedef enum { SOURCE_HOST_UTC, SOURCE_FIXED, SOURCE_NONE } source_mode_t;

/* The bridge ABI has no caller context. Keep only owned state here. */
static struct {
    app_word_clock_handle_t controller;
    source_mode_t mode;
    int fixed_hour;
    int fixed_minute;
} backend;

static bool host_time(void *ctx, int *out_hour, int *out_minute)
{
    (void)ctx;
    switch (backend.mode) {
    case SOURCE_NONE:
        return false;
    case SOURCE_FIXED:
        *out_hour = backend.fixed_hour;
        *out_minute = backend.fixed_minute;
        return true;
    case SOURCE_HOST_UTC:
    default: {
        const time_t now = time(NULL);
        struct tm utc;
        if (now == (time_t)-1 || !gmtime_r(&now, &utc)) {
            return false;
        }
        *out_hour = utc.tm_hour;
        *out_minute = utc.tm_min;
        return true;
    }
    }
}

static void select_source(void)
{
    const char *value = getenv(TIME_OVERRIDE_ENV);
    backend.mode = SOURCE_HOST_UTC;
    if (!value || !value[0]) {
        return;
    }
    if (strcmp(value, "none") == 0) {
        backend.mode = SOURCE_NONE;
        return;
    }
    int hour = -1;
    int minute = -1;
    char extra;
    if (sscanf(value, "%d:%d%c", &hour, &minute, &extra) == 2
            && hour >= 0 && hour <= 23 && minute >= 0 && minute <= 59) {
        backend.mode = SOURCE_FIXED;
        backend.fixed_hour = hour;
        backend.fixed_minute = minute;
        return;
    }
    fprintf(stderr, "word_clock_backend: ignoring %s=\"%s\" (use HH:MM or none)\n",
            TIME_OVERRIDE_ENV, value);
}

esp_gsp_err_t gsp_bridge_app_init(esp_gsp_handle_t ui)
{
    select_source();
    return app_word_clock_create(ui, host_time, NULL, &backend.controller);
}

void gsp_bridge_app_deinit(esp_gsp_handle_t ui)
{
    (void)ui;
    app_word_clock_snapshot_t snapshot;
    if (app_word_clock_read(backend.controller, &snapshot) == ESP_GSP_OK) {
        if (snapshot.has_time) {
            fprintf(stderr, "word_clock_backend: shown=%02d:%02d UTC, last_error=%d\n",
                    snapshot.hour, snapshot.minute, (int)snapshot.last_error);
        } else {
            fprintf(stderr, "word_clock_backend: shown=no time, last_error=%d\n",
                    (int)snapshot.last_error);
        }
    }
    /* The bridge calls deinit after poll exits; no callbacks can use the state. */
    const esp_gsp_err_t err = app_word_clock_destroy(&backend.controller);
    if (err != ESP_GSP_OK) {
        fprintf(stderr, "word_clock_backend: cleanup failed (%d)\n", err);
    }
}
