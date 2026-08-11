// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t hue;
    uint8_t sat;
    uint8_t val;
} HSV;

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} RGB;

typedef struct {
    struct {
        bool pressed;
    } event;
} keyrecord_t;

#define RGBLIGHT_LED_COUNT 22

typedef struct {
    void (*init)(void);
    void (*set_color)(int index, uint8_t red, uint8_t green, uint8_t blue);
    void (*set_color_all)(uint8_t red, uint8_t green, uint8_t blue);
    void (*flush)(void);
} rgblight_driver_t;

extern const rgblight_driver_t rgblight_driver;

RGB hsv_to_rgb(HSV hsv);
void rgblight_set_effect_range(uint8_t start_pos, uint8_t num_leds);
uint8_t rgblight_get_mode(void);
bool rgblight_is_enabled(void);
void rgblight_mode_noeeprom(uint8_t mode);
void rgblight_set(void);
