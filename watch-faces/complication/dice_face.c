/*
 * MIT License
 *
 * Copyright (c) 2026 Joe
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#if __EMSCRIPTEN__
#include <time.h>
#endif
#include "dice_face.h"
#include "lis2dw.h"
#include "watch.h"

#define DICE_TICK_FREQUENCY 8
#define DICE_ANIMATION_FRAMES 8
// Raw readings are 16-bit left-justified at +-2g, so 1g is about 16384 counts.
// Sum of per-axis change between two polls (125 ms apart) needed to count as a shake.
#define DICE_SHAKE_DELTA 20000
#define DICE_SHAKE_COOLDOWN_TICKS 8  // ignore shakes for 1s after one

static const uint8_t DICE_TYPES[] = {4, 6, 8, 10, 12, 20, 100};
#define NUM_DICE_TYPES (sizeof(DICE_TYPES) / sizeof(DICE_TYPES[0]))

static void _display(dice_state_t *state) {
    char buf[8];
    uint8_t sides = DICE_TYPES[state->die_index];

    // Top: which die. Custom LCD has room for "d20"/"d100"-ish; classic only 2 digits.
    if (sides == 100) {
        watch_display_text_with_fallback(WATCH_POSITION_TOP_LEFT, "d100", " C");
    } else {
        sprintf(buf, "d%d", sides);
        char fb[4];
        sprintf(fb, "%2d", sides);
        watch_display_text_with_fallback(WATCH_POSITION_TOP_LEFT, buf, fb);
    }

    if (state->shake_enabled) watch_set_indicator(WATCH_INDICATOR_SIGNAL);
    else watch_clear_indicator(WATCH_INDICATOR_SIGNAL);

    if (state->rolled_value == 0) {
        watch_display_text(WATCH_POSITION_BOTTOM, "      ");
    } else {
        sprintf(buf, "%6d", state->rolled_value);
        watch_display_text(WATCH_POSITION_BOTTOM, buf);
    }
}

static void _start_roll(dice_state_t *state) {
    uint8_t sides = DICE_TYPES[state->die_index];
#if __EMSCRIPTEN__
    state->rolled_value = rand() % sides + 1;
#else
    state->rolled_value = arc4random_uniform(sides) + 1;
#endif
    state->is_rolling = true;
    state->animation_frame = 0;
}

static void _animate(dice_state_t *state) {
    // Spin a single segment through the main line for a second, then show the result.
    static const char *frames[] = {"-     ", " -    ", "  -   ", "   -  ", "    - ", "     -", "    - ", "   -  "};
    if (state->animation_frame < DICE_ANIMATION_FRAMES) {
        watch_display_text(WATCH_POSITION_BOTTOM, (char *)frames[state->animation_frame]);
        state->animation_frame++;
    } else {
        state->is_rolling = false;
        state->shake_cooldown = DICE_SHAKE_COOLDOWN_TICKS;
        state->have_last_reading = false;
        _display(state);
    }
}

static bool _shake_detected(dice_state_t *state) {
    if (!state->has_accel || !state->shake_enabled) return false;
    lis2dw_reading_t r = lis2dw_get_raw_reading();
    bool shaken = false;
    if (state->have_last_reading) {
        int32_t d = abs((int32_t)r.x - state->last_reading.x)
                  + abs((int32_t)r.y - state->last_reading.y)
                  + abs((int32_t)r.z - state->last_reading.z);
        shaken = d > DICE_SHAKE_DELTA;
    }
    state->last_reading = r;
    state->have_last_reading = true;
    return shaken;
}

void dice_face_setup(uint8_t watch_face_index, void ** context_ptr) {
    (void) watch_face_index;
    if (*context_ptr == NULL) {
        *context_ptr = malloc(sizeof(dice_state_t));
        memset(*context_ptr, 0, sizeof(dice_state_t));
        ((dice_state_t *)*context_ptr)->die_index = 5; // d20 by default
        ((dice_state_t *)*context_ptr)->shake_enabled = true;
    }
#if __EMSCRIPTEN__
    srand(time(NULL));
#endif
}

void dice_face_activate(void *context) {
    dice_state_t *state = (dice_state_t *)context;
    state->rolled_value = 0;
    state->is_rolling = false;
    state->have_last_reading = false;
    state->shake_cooldown = 0;
    // Movement owns the accelerometer; borrow it at 25 Hz while this face is showing.
    state->saved_rate = movement_get_accelerometer_background_rate();
    state->has_accel = (state->saved_rate != LIS2DW_DATA_RATE_POWERDOWN);
    if (state->has_accel) movement_set_accelerometer_background_rate(LIS2DW_DATA_RATE_25_HZ);
    else state->shake_enabled = false;
    movement_request_tick_frequency(DICE_TICK_FREQUENCY);
}

bool dice_face_loop(movement_event_t event, void *context) {
    dice_state_t *state = (dice_state_t *)context;

    switch (event.event_type) {
        case EVENT_ACTIVATE:
            watch_clear_display();
            _display(state);
            break;
        case EVENT_TICK:
            if (state->is_rolling) {
                _animate(state);
            } else if (state->shake_cooldown) {
                state->shake_cooldown--;
            } else if (_shake_detected(state)) {
                _start_roll(state);
            }
            break;
        case EVENT_LIGHT_BUTTON_DOWN:
        case EVENT_LIGHT_LONG_PRESS:
        case EVENT_LIGHT_LONG_UP:
            // Swallow: LIGHT selects the die here and must not drive the LED.
            break;
        case EVENT_LIGHT_BUTTON_UP:
            if (!state->is_rolling) {
                state->die_index = (state->die_index + 1) % NUM_DICE_TYPES;
                state->rolled_value = 0;
                _display(state);
            }
            break;
        case EVENT_ALARM_BUTTON_UP:
            if (!state->is_rolling) _start_roll(state);
            break;
        case EVENT_ALARM_LONG_PRESS:
            if (state->has_accel) {
                state->shake_enabled = !state->shake_enabled;
                state->have_last_reading = false;
                _display(state);
            }
            break;
        case EVENT_TIMEOUT:
            movement_move_to_face(0);
            break;
        case EVENT_LOW_ENERGY_UPDATE:
            break;
        default:
            return movement_default_loop_handler(event);
    }
    return true;
}

void dice_face_resign(void *context) {
    dice_state_t *state = (dice_state_t *)context;
    if (state->has_accel) movement_set_accelerometer_background_rate(state->saved_rate);
    watch_clear_indicator(WATCH_INDICATOR_SIGNAL);
    movement_request_tick_frequency(1);
}
