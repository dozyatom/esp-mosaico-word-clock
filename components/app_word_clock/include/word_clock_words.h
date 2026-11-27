// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Lit words on the grid; order matches the bind table in app_word_clock.c. */
typedef enum {
    WC_WORD_IT,
    WC_WORD_IS,
    WC_WORD_AM,
    WC_WORD_PM,
    WC_WORD_A,
    WC_WORD_QUARTER,
    WC_WORD_TWENTY,
    WC_WORD_FIVE_MIN,
    WC_WORD_HALF,
    WC_WORD_TEN_MIN,
    WC_WORD_TO,
    WC_WORD_PAST,
    WC_WORD_ONE,        /* Hour words ONE..TWELVE are contiguous, in order. */
    WC_WORD_TWO,
    WC_WORD_THREE,
    WC_WORD_FOUR,
    WC_WORD_FIVE,
    WC_WORD_SIX,
    WC_WORD_SEVEN,
    WC_WORD_EIGHT,
    WC_WORD_NINE,
    WC_WORD_TEN,
    WC_WORD_ELEVEN,
    WC_WORD_TWELVE,
    WC_WORD_OCLOCK,
    WC_WORD_COUNT
} wc_word_t;

#define WC_DOT_COUNT 4      /**< Corner dots show the minutes past the 5-minute step. */

/** One displayed state: which words are lit and how many corner dots (0..4). */
typedef struct {
    bool words[WC_WORD_COUNT];
    uint8_t dots;
} wc_frame_t;

/** Fill out for hour 0..23 and minute 0..59; returns false (out cleared,
 * all dark) for out-of-range input or a NULL out. Pure; no global state. */
bool wc_frame_from_time(int hour, int minute, wc_frame_t *out);

#ifdef __cplusplus
}
#endif
