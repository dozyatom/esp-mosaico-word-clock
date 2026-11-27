# app_word_clock

Owns the word clock display: the 11 × 10 letter grid scene, the time-to-words
mapping and the refresh timer. It is the same controller on device and Host.
It depends only on the public ESP-GSP API and the bindings generated from
`ui/main.json`; it never imports display, BSP, networking or `main`. Time comes
from a caller-supplied source function, so the device uses SNTP and the
simulator uses the host clock.

## Files

- `word_clock_words.c` / `include/word_clock_words.h`: pure mapping from
  hour 0–23 and minute 0–59 to lit words and corner dots. No GSP, no globals.
- `app_word_clock.c` / `include/app_word_clock.h`: GSP controller. Polls the
  time source every 1000 ms and toggles only the overlays that changed.
- `ui/gen_scene.py`: generates `ui/main.json` (letter grid, word overlays,
  dots). Edit the script, not the JSON, then re-run it.
- `ui/fonts/`: DejaVu Sans (regular for dim letters, bold for lit words).
- `host/`: desktop adapter and its separate CMake build; excluded from the
  ESP32 build.
- `test/test_words.c`: host unit test for the mapping.

## Display rules

- `IT IS` is always lit once the time is known.
- Words change every 5 minutes, rounding down: `:00` O'CLOCK, `:05` FIVE PAST,
  `:10` TEN PAST, `:15` A QUARTER PAST, `:20` TWENTY PAST, `:25` TWENTY FIVE
  PAST, `:30` HALF PAST, `:35`–`:55` the same phrases with TO and the next hour.
- Corner dots show the 1–4 minutes past the step, lighting clockwise from the
  top-left.
- `AM` is lit from 00:00 to 11:59 and `PM` from 12:00 to 23:59, following the
  actual time (23:50 shows TEN TO TWELVE PM). Hour 0 and 12 read TWELVE.
- While the source returns false, every word and dot is dark.

The scene uses one hidden, opaque overlay per word with bright letters drawn on
top of the dim grid. The controller only calls the generated `*_set_visible`
setters, so it needs no color binds.

## Usage

```c
static bool my_time(void *ctx, int *hour, int *minute) { ... }

app_word_clock_handle_t clock = NULL;
esp_gsp_err_t err = app_word_clock_create(ui, my_time, NULL, &clock);
/* If err == ESP_GSP_OK, keep ui, clock and the source context alive. */
```

## Contracts

- **Ownership:** the controller borrows `ui` and the source context and owns
  its private state and GSP timer. It registers no event callback.
- **Threading:** create once from the startup task (Host: before polling).
  The time source and all setters run on the GSP timer, i.e. the UI loop; the
  source must not block. Snapshots are value copies read on that loop or after
  it is quiescent.
- **Errors:** create returns `ESP_GSP_ERR_INVALID_ARG` for NULL arguments and
  `ESP_GSP_ERR_NO_MEM` when the state or timer cannot be allocated; the output
  slot is cleared on failure. Setter failures during refresh are recorded in
  the snapshot's `last_error`, and the failed overlay is retried next second.
- **Shutdown:** Host shutdown exits polling before `app_word_clock_destroy()`
  and closes GSP afterward. The device keeps both alive until reboot. Deleting
  the timer is not a join for a callback already selected for execution, so
  quiesce GSP before destroying. Failed cleanup retains the handle for retry.

## Testing

From the project root:

```sh
cc -std=c11 -Wall -Wextra -Werror -Icomponents/app_word_clock/include \
   components/app_word_clock/word_clock_words.c \
   components/app_word_clock/test/test_words.c -o build-test-words && ./build-test-words
```

The simulator adapter reads `WORD_CLOCK_TIME` at startup: `HH:MM` fixes the
time, `none` simulates a device without time, and unset follows the host UTC
clock.
