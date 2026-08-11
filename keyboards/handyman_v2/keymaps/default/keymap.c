// Copyright 2025 Hayashi (@w_vwbw)
// SPDX-License-Identifier: GPL-3.0-or-later

#include QMK_KEYBOARD_H
#include "lib/add_keycodes.h"

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [0] = LAYOUT(
        KC_F13,       KC_F14,       KC_F15,  KC_F16,       KC_F17,
        KC_ESC,       S(KC_F13),    S(KC_F14), S(KC_F15), S(KC_F16),
        S(KC_F17),    KC_ENT,       KC_UP,   KC_ENT,       S(KC_F18),
        S(KC_F19),    KC_LEFT,      KC_DOWN, KC_RGHT,      KC_ENT,
        C(KC_F17),    C(KC_F18),    KC_F18,  KC_F19,       KC_F20,
        KC_VOLU,      KC_MUTE,      KC_VOLD,
        KC_TRNS,
        KC_TRNS
    )
};

const uint16_t PROGMEM encoder_map[][NUM_ENCODERS][2] = {
    [0] =   {
        ENCODER_CCW_CW(KC_DOWN, KC_UP),
        ENCODER_CCW_CW(KC_DOWN, KC_UP),
        ENCODER_CCW_CW(KC_UP,   KC_DOWN)
    }
};
