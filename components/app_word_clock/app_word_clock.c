// SPDX-License-Identifier: Apache-2.0

#include "app_word_clock.h"

#include <stdlib.h>
#include <string.h>

#include "bundle_gsp.h"
#include "word_clock_words.h"

#define REFRESH_PERIOD_MS 1000

typedef esp_gsp_err_t (*visible_setter_t)(esp_gsp_handle_t, bool);

/* Generated overlay setters, indexed by wc_word_t. Names come from ui/gen_scene.py. */
static const visible_setter_t WORD_SETTERS[WC_WORD_COUNT] = {
    [WC_WORD_IT] = gsp_clock_w_it_set_visible,
    [WC_WORD_IS] = gsp_clock_w_is_set_visible,
    [WC_WORD_AM] = gsp_clock_w_am_set_visible,
    [WC_WORD_PM] = gsp_clock_w_pm_set_visible,
    [WC_WORD_A] = gsp_clock_w_a_set_visible,
    [WC_WORD_QUARTER] = gsp_clock_w_quarter_set_visible,
    [WC_WORD_TWENTY] = gsp_clock_w_twenty_set_visible,
    [WC_WORD_FIVE_MIN] = gsp_clock_w_five_min_set_visible,
    [WC_WORD_HALF] = gsp_clock_w_half_set_visible,
    [WC_WORD_TEN_MIN] = gsp_clock_w_ten_min_set_visible,
    [WC_WORD_TO] = gsp_clock_w_to_set_visible,
    [WC_WORD_PAST] = gsp_clock_w_past_set_visible,
    [WC_WORD_ONE] = gsp_clock_w_one_set_visible,
    [WC_WORD_TWO] = gsp_clock_w_two_set_visible,
    [WC_WORD_THREE] = gsp_clock_w_three_set_visible,
    [WC_WORD_FOUR] = gsp_clock_w_four_set_visible,
    [WC_WORD_FIVE] = gsp_clock_w_five_set_visible,
    [WC_WORD_SIX] = gsp_clock_w_six_set_visible,
    [WC_WORD_SEVEN] = gsp_clock_w_seven_set_visible,
    [WC_WORD_EIGHT] = gsp_clock_w_eight_set_visible,
    [WC_WORD_NINE] = gsp_clock_w_nine_set_visible,
    [WC_WORD_TEN] = gsp_clock_w_ten_set_visible,
    [WC_WORD_ELEVEN] = gsp_clock_w_eleven_set_visible,
    [WC_WORD_TWELVE] = gsp_clock_w_twelve_set_visible,
    [WC_WORD_OCLOCK] = gsp_clock_w_oclock_set_visible,
};

/* Corner dots, lit clockwise from the top-left as minutes pass the step. */
static const visible_setter_t DOT_SETTERS[WC_DOT_COUNT] = {
    gsp_clock_dot_1_set_visible, gsp_clock_dot_2_set_visible,
    gsp_clock_dot_3_set_visible, gsp_clock_dot_4_set_visible,
};

/* Only this implementation can observe or mutate refresh state. */
struct app_word_clock {
    esp_gsp_handle_t ui;
    app_word_clock_time_fn source;
    void *source_ctx;
    void *timer;
    /* What the scene currently shows; every overlay starts hidden in the scene. */
    bool word_shown[WC_WORD_COUNT];
    bool dot_shown[WC_DOT_COUNT];
    bool has_time;
    int hour;
    int minute;
    esp_gsp_err_t last_error;
};

static void remember_error(struct app_word_clock *state, esp_gsp_err_t err)
{
    if (err != ESP_GSP_OK) {
        state->last_error = err;
    }
}

/* Apply one overlay change; the cache only moves on success so a failed
 * setter is retried on the next refresh. */
static void apply(struct app_word_clock *state, visible_setter_t setter, bool *shown, bool want)
{
    if (*shown == want) {
        return;
    }
    const esp_gsp_err_t err = setter(state->ui, want);
    remember_error(state, err);
    if (err == ESP_GSP_OK) {
        *shown = want;
    }
}

static void refresh(struct app_word_clock *state)
{
    int hour = 0;
    int minute = 0;
    wc_frame_t frame;
    /* An unknown time, or a source reporting out-of-range values, leaves the grid dark. */
    const bool valid = state->source(state->source_ctx, &hour, &minute)
                       && wc_frame_from_time(hour, minute, &frame);
    if (!valid) {
        memset(&frame, 0, sizeof(frame));
    }
    state->has_time = valid;
    state->hour = valid ? hour : 0;
    state->minute = valid ? minute : 0;

    for (unsigned i = 0; i < WC_WORD_COUNT; ++i) {
        apply(state, WORD_SETTERS[i], &state->word_shown[i], frame.words[i]);
    }
    for (unsigned i = 0; i < WC_DOT_COUNT; ++i) {
        apply(state, DOT_SETTERS[i], &state->dot_shown[i], i < frame.dots);
    }
}

static void refresh_tick(esp_gsp_handle_t ui, void *ctx)
{
    (void)ui;
    refresh(ctx);
}

esp_gsp_err_t app_word_clock_create(esp_gsp_handle_t ui, app_word_clock_time_fn source,
                                    void *source_ctx, app_word_clock_handle_t *out_handle)
{
    if (!out_handle) {
        return ESP_GSP_ERR_INVALID_ARG;
    }
    *out_handle = NULL;
    if (!ui || !source) {
        return ESP_GSP_ERR_INVALID_ARG;
    }
    struct app_word_clock *state = calloc(1, sizeof(*state));
    if (!state) {
        return ESP_GSP_ERR_NO_MEM;
    }
    state->ui = ui;
    state->source = source;
    state->source_ctx = source_ctx;
    refresh(state);
    /* Publish the context to the timer only after the first frame is applied. */
    state->timer = esp_gsp_timer_create(ui, REFRESH_PERIOD_MS, refresh_tick, state);
    if (!state->timer) {
        free(state);
        return ESP_GSP_ERR_NO_MEM;
    }
    *out_handle = state;
    return ESP_GSP_OK;
}

esp_gsp_err_t app_word_clock_read(app_word_clock_handle_t handle,
                                  app_word_clock_snapshot_t *out_snapshot)
{
    if (!handle || !out_snapshot) {
        return ESP_GSP_ERR_INVALID_ARG;
    }
    *out_snapshot = (app_word_clock_snapshot_t) {
        .has_time = handle->has_time,
        .hour = handle->hour,
        .minute = handle->minute,
        .last_error = handle->last_error,
    };
    return ESP_GSP_OK;
}

esp_gsp_err_t app_word_clock_destroy(app_word_clock_handle_t *handle)
{
    if (!handle) {
        return ESP_GSP_ERR_INVALID_ARG;
    }
    struct app_word_clock *state = *handle;
    if (!state) {
        return ESP_GSP_OK;
    }
    if (state->timer) {
        const esp_gsp_err_t err = esp_gsp_timer_delete(state->ui, state->timer);
        if (err != ESP_GSP_OK) {
            return err;
        }
        state->timer = NULL;
    }
    free(state);
    *handle = NULL;
    return ESP_GSP_OK;
}
