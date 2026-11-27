// SPDX-License-Identifier: Apache-2.0
/* Host unit test for the time-to-words mapping. From the project root:
 *   cc -std=c11 -Wall -Wextra -Werror -Icomponents/app_word_clock/include \
 *      components/app_word_clock/word_clock_words.c \
 *      components/app_word_clock/test/test_words.c -o build-test-words && ./build-test-words
 */
#include <stdio.h>
#include <string.h>

#include "word_clock_words.h"

/* Names in wc_word_t order, used to render a frame as a sentence. */
static const char *const NAMES[WC_WORD_COUNT] = {
    "IT", "IS", "AM", "PM", "A", "QUARTER", "TWENTY", "FIVE", "HALF", "TEN",
    "TO", "PAST", "ONE", "TWO", "THREE", "FOUR", "FIVE", "SIX", "SEVEN",
    "EIGHT", "NINE", "TEN", "ELEVEN", "TWELVE", "OCLOCK",
};

/* Reading order on the grid, so the sentence reads naturally. */
static const wc_word_t READING_ORDER[WC_WORD_COUNT] = {
    WC_WORD_IT, WC_WORD_IS, WC_WORD_AM, WC_WORD_PM, WC_WORD_A, WC_WORD_QUARTER,
    WC_WORD_TWENTY, WC_WORD_FIVE_MIN, WC_WORD_HALF, WC_WORD_TEN_MIN, WC_WORD_TO,
    WC_WORD_PAST, WC_WORD_NINE, WC_WORD_ONE, WC_WORD_SIX, WC_WORD_THREE,
    WC_WORD_FOUR, WC_WORD_FIVE, WC_WORD_TWO, WC_WORD_EIGHT, WC_WORD_ELEVEN,
    WC_WORD_SEVEN, WC_WORD_TWELVE, WC_WORD_TEN, WC_WORD_OCLOCK,
};

static int failures;

static void render(const wc_frame_t *frame, char *out, size_t size)
{
    out[0] = '\0';
    for (size_t i = 0; i < WC_WORD_COUNT; ++i) {
        if (frame->words[READING_ORDER[i]]) {
            if (out[0]) {
                strncat(out, " ", size - strlen(out) - 1);
            }
            strncat(out, NAMES[READING_ORDER[i]], size - strlen(out) - 1);
        }
    }
}

static void expect(int hour, int minute, const char *sentence, unsigned dots)
{
    wc_frame_t frame;
    char text[160];
    const bool ok = wc_frame_from_time(hour, minute, &frame);
    render(&frame, text, sizeof(text));
    if (!ok || strcmp(text, sentence) != 0 || frame.dots != dots) {
        printf("FAIL %02d:%02d -> \"%s\" dots=%u, want \"%s\" dots=%u\n",
               hour, minute, text, frame.dots, sentence, dots);
        ++failures;
    }
}

static void expect_invalid(int hour, int minute)
{
    wc_frame_t frame;
    memset(&frame, 0xA5, sizeof(frame));
    char text[160];
    const bool ok = wc_frame_from_time(hour, minute, &frame);
    render(&frame, text, sizeof(text));
    if (ok || text[0] || frame.dots) {
        printf("FAIL %d:%d should be rejected with a dark frame\n", hour, minute);
        ++failures;
    }
}

/* Every valid minute lights IT IS, exactly one of AM/PM, exactly one hour word,
 * a matching TO/PAST/OCLOCK and dots equal to minute % 5. */
static void sweep(void)
{
    for (int h = 0; h < 24; ++h) {
        for (int m = 0; m < 60; ++m) {
            wc_frame_t f;
            if (!wc_frame_from_time(h, m, &f)) {
                printf("FAIL %02d:%02d rejected\n", h, m);
                ++failures;
                continue;
            }
            int hours = 0;
            for (int w = WC_WORD_ONE; w <= WC_WORD_TWELVE; ++w) {
                hours += f.words[w];
            }
            const int relation = f.words[WC_WORD_TO] + f.words[WC_WORD_PAST] + f.words[WC_WORD_OCLOCK];
            if (!f.words[WC_WORD_IT] || !f.words[WC_WORD_IS] || hours != 1 || relation != 1
                    || f.words[WC_WORD_AM] == f.words[WC_WORD_PM] || f.words[WC_WORD_AM] != (h < 12)
                    || f.dots != m % 5 || f.words[WC_WORD_OCLOCK] != (m < 5)) {
                printf("FAIL sweep %02d:%02d\n", h, m);
                ++failures;
            }
        }
    }
}

int main(void)
{
    expect(0, 0, "IT IS AM TWELVE OCLOCK", 0);
    expect(0, 4, "IT IS AM TWELVE OCLOCK", 4);
    expect(1, 5, "IT IS AM FIVE PAST ONE", 0);
    expect(2, 10, "IT IS AM TEN PAST TWO", 0);
    expect(3, 17, "IT IS AM A QUARTER PAST THREE", 2);
    expect(4, 20, "IT IS AM TWENTY PAST FOUR", 0);
    expect(5, 29, "IT IS AM TWENTY FIVE PAST FIVE", 4);
    expect(6, 30, "IT IS AM HALF PAST SIX", 0);
    expect(6, 35, "IT IS AM TWENTY FIVE TO SEVEN", 0);
    expect(7, 40, "IT IS AM TWENTY TO EIGHT", 0);
    expect(8, 45, "IT IS AM A QUARTER TO NINE", 0);
    expect(9, 50, "IT IS AM TEN TO TEN", 0);
    expect(10, 55, "IT IS AM FIVE TO ELEVEN", 0);
    expect(11, 58, "IT IS AM FIVE TO TWELVE", 3);
    expect(12, 0, "IT IS PM TWELVE OCLOCK", 0);
    expect(12, 35, "IT IS PM TWENTY FIVE TO ONE", 0);
    expect(19, 32, "IT IS PM HALF PAST SEVEN", 2);
    expect(23, 50, "IT IS PM TEN TO TWELVE", 0);
    expect(23, 59, "IT IS PM FIVE TO TWELVE", 4);
    expect_invalid(-1, 0);
    expect_invalid(24, 0);
    expect_invalid(12, 60);
    expect_invalid(12, -1);
    if (wc_frame_from_time(0, 0, NULL)) {
        printf("FAIL NULL output accepted\n");
        ++failures;
    }
    sweep();
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("word clock words: all tests passed\n");
    return 0;
}
