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

#pragma once

#include "movement.h"

/*
 * DICE face
 *
 * A polyhedral dice roller: d4, d6, d8, d10, d12, d20 and d100 (d20 by default).
 *
 *   LIGHT  (short press)  cycle to the next die. Does not turn on the LED.
 *   ALARM  (short press)  roll the current die.
 *   ALARM  (long press)   toggle shake-to-roll (SIGNAL indicator shows when on).
 *                         Only available on boards with the accelerometer.
 *
 * The LED is never turned on by this face (LIGHT is the die selector).
 */

typedef struct {
    uint8_t die_index;
    uint8_t animation_frame;
    uint8_t shake_cooldown;
    uint16_t rolled_value;      // 0 = no roll yet
    bool is_rolling;
    bool shake_enabled;
    bool has_accel;
    lis2dw_data_rate_t saved_rate;
    lis2dw_reading_t last_reading;
    bool have_last_reading;
} dice_state_t;

void dice_face_setup(uint8_t watch_face_index, void ** context_ptr);
void dice_face_activate(void *context);
bool dice_face_loop(movement_event_t event, void *context);
void dice_face_resign(void *context);

#define dice_face ((const watch_face_t){ \
    dice_face_setup, \
    dice_face_activate, \
    dice_face_loop, \
    dice_face_resign, \
    NULL, \
})
