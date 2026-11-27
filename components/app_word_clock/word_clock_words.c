// SPDX-License-Identifier: Apache-2.0
#include "word_clock_words.h"

#include <string.h>

#define MINUTES_PER_STEP 5
#define HOURS_PER_HALF_DAY 12
#define NOON 12
/* Steps 0..6 (o'clock to half past) name the current hour; 7..11 the next one. */
#define LAST_PAST_STEP 6

/* Phrase for each 5-minute step, before the hour word. */
static const struct {
    wc_word_t words[3];
    uint8_t count;
} STEP_PHRASES[] = {
    { { WC_WORD_OCLOCK }, 1 },                                /* :00 */
    { { WC_WORD_FIVE_MIN, WC_WORD_PAST }, 2 },                /* :05 */
    { { WC_WORD_TEN_MIN, WC_WORD_PAST }, 2 },                 /* :10 */
    { { WC_WORD_A, WC_WORD_QUARTER, WC_WORD_PAST }, 3 },      /* :15 */
    { { WC_WORD_TWENTY, WC_WORD_PAST }, 2 },                  /* :20 */
    { { WC_WORD_TWENTY, WC_WORD_FIVE_MIN, WC_WORD_PAST }, 3 },/* :25 */
    { { WC_WORD_HALF, WC_WORD_PAST }, 2 },                    /* :30 */
    { { WC_WORD_TWENTY, WC_WORD_FIVE_MIN, WC_WORD_TO }, 3 },  /* :35 */
    { { WC_WORD_TWENTY, WC_WORD_TO }, 2 },                    /* :40 */
    { { WC_WORD_A, WC_WORD_QUARTER, WC_WORD_TO }, 3 },        /* :45 */
    { { WC_WORD_TEN_MIN, WC_WORD_TO }, 2 },                   /* :50 */
    { { WC_WORD_FIVE_MIN, WC_WORD_TO }, 2 },                  /* :55 */
};

bool wc_frame_from_time(int hour, int minute, wc_frame_t *out)
{
    if (!out) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) {
        return false;
    }

    const int step = minute / MINUTES_PER_STEP;
    out->dots = (uint8_t)(minute % MINUTES_PER_STEP);
    out->words[WC_WORD_IT] = true;
    out->words[WC_WORD_IS] = true;
    /* AM/PM follows the actual time, not the hour word ("TEN TO TWELVE PM" at 23:50). */
    out->words[hour < NOON ? WC_WORD_AM : WC_WORD_PM] = true;

    for (uint8_t i = 0; i < STEP_PHRASES[step].count; ++i) {
        out->words[STEP_PHRASES[step].words[i]] = true;
    }

    const int named = (step > LAST_PAST_STEP ? hour + 1 : hour) % HOURS_PER_HALF_DAY;
    /* 0 is shown as TWELVE; 1..11 map onto the contiguous ONE..ELEVEN words. */
    out->words[named == 0 ? WC_WORD_TWELVE : WC_WORD_ONE + (named - 1)] = true;
    return true;
}
