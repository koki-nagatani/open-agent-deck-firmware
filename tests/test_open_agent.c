// Copyright 2026 Open Agent Deck contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lib/open_agent.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define REPORT_SIZE 32

bool via_command_kb(uint8_t *data, uint8_t length);

static uint8_t  last_response[REPORT_SIZE];
static uint8_t  last_response_length;
static uint32_t now;
static RGB      led_colors[RGBLIGHT_LED_COUNT];
static uint8_t  written_indices[64];
static uint8_t  led_writes;
static uint8_t  effect_start;
static uint8_t  effect_count;
static uint8_t  flushes;
static uint8_t  mode_reapplies;
static RGB      qmk_effect_color = {5, 9, 12};
static bool     qmk_rgb_enabled  = true;

void raw_hid_send(uint8_t *data, uint8_t length) {
    assert(length == REPORT_SIZE);
    memcpy(last_response, data, length);
    last_response_length = length;
}

uint32_t timer_read32(void) {
    return now;
}

uint32_t timer_elapsed32(uint32_t last) {
    return now - last;
}

RGB hsv_to_rgb(HSV hsv) {
    return (RGB){hsv.hue, hsv.sat, hsv.val};
}

void rgblight_set_effect_range(uint8_t start_pos, uint8_t num_leds) {
    effect_start = start_pos;
    effect_count = num_leds;
}

uint8_t rgblight_get_mode(void) {
    return qmk_rgb_enabled ? 1 : 0;
}

bool rgblight_is_enabled(void) {
    return qmk_rgb_enabled;
}

void rgblight_mode_noeeprom(uint8_t mode) {
    assert(mode == 1);
    mode_reapplies++;
    for (uint8_t index = effect_start; index < effect_start + effect_count; index++) {
        led_colors[index] = qmk_effect_color;
    }
}

static void set_color(int index, uint8_t r, uint8_t g, uint8_t b) {
    assert(index < RGBLIGHT_LED_COUNT);
    led_colors[index] = (RGB){r, g, b};
    if (led_writes < sizeof(written_indices)) {
        written_indices[led_writes] = index;
    }
    led_writes++;
}

const rgblight_driver_t rgblight_driver = {.set_color = set_color};

void rgblight_set(void) {
    flushes++;
}

static void decode_hex(const char *hex, uint8_t *report) {
    for (uint8_t index = 0; index < REPORT_SIZE; index++) {
        unsigned int value;
        assert(sscanf(&hex[index * 2], "%2x", &value) == 1);
        report[index] = value;
    }
}

static void assert_report(const char *expected_hex) {
    uint8_t expected[REPORT_SIZE];
    decode_hex(expected_hex, expected);
    assert(last_response_length == REPORT_SIZE);
    assert(memcmp(last_response, expected, REPORT_SIZE) == 0);
}

static void test_via_passthrough(void) {
    uint8_t via_report[REPORT_SIZE] = {0x01};
    last_response_length            = 0;
    assert(!via_command_kb(via_report, REPORT_SIZE));
    assert(last_response_length == 0);
}

static void test_initial_display_is_qmk_standby(void) {
    for (uint8_t index = 0; index < RGBLIGHT_LED_COUNT; index++) {
        led_colors[index] = (RGB){255, 0, 0};
    }
    open_agent_task();
    assert(effect_start == 0);
    assert(effect_count == RGBLIGHT_LED_COUNT);
    for (uint8_t index = 0; index < RGBLIGHT_LED_COUNT; index++) {
        assert(led_colors[index].r == qmk_effect_color.r);
        assert(led_colors[index].g == qmk_effect_color.g);
        assert(led_colors[index].b == qmk_effect_color.b);
    }
    assert(mode_reapplies == 1);
}

static void test_info_vector(void) {
    uint8_t request[REPORT_SIZE];
    decode_hex("4f4101012a000000000000000000000000000000000000000000000000000000", request);
    assert(via_command_kb(request, REPORT_SIZE));
    assert_report("4f4101812a0800000500030505001f0000000000000000000000000000000000");
}

static void test_decision_mode_semantic_action(void) {
    uint8_t profile[REPORT_SIZE] = {'O', 'A', 1, 0x12, 60, 15, 1, 0,
                                    9,   0,   0x6d, 0, 0x12, 1, 19, 255,
                                    170, 0,   255,  170, 0, 44, 1};
    assert(via_command_kb(profile, REPORT_SIZE));
    assert(last_response[9] == 0x00);

    uint8_t activate[REPORT_SIZE] = {'O', 'A', 1, 0x13, 61, 4, 1, 0, 9, 1, 0xB8, 0x0B};
    assert(via_command_kb(activate, REPORT_SIZE));
    assert(last_response[9] == 0x00);

    keyrecord_t pressed = {.event = {.pressed = true}};
    last_response_length = 0;
    assert(!open_agent_process_record(0x006D, &pressed));
    assert(last_response[3] == 0x20);
    assert(last_response[8] == 0x12);
    assert(last_response[9] == 1);
}

static void test_navigation_mode_leds_remain_ui_controls_during_approval(void) {
    uint8_t snapshot[REPORT_SIZE] = {'O', 'A', 1, 0x10, 71, 6, 1, 0, 3, 0, 0, 1, 0, 0};
    assert(via_command_kb(snapshot, REPORT_SIZE));

    uint8_t navigation[REPORT_SIZE] = {'O', 'A', 1, 0x15, 72, 1, 1, 0, 1};
    assert(via_command_kb(navigation, REPORT_SIZE));
    assert(last_response[8] == 0x15);
    assert(last_response[9] == 0x00);
    assert(led_colors[17].r == 85 && led_colors[17].g == 255);
    assert(led_colors[18].r == 0 && led_colors[18].g == 255);
    assert(led_colors[19].r == 255 && led_colors[19].g == 170 && led_colors[19].b == 0);

    snapshot[4]  = 73;
    snapshot[11] = 4;
    assert(via_command_kb(snapshot, REPORT_SIZE));
    assert(led_colors[17].g == 255);
    assert(led_colors[18].g == 255);
    assert(led_colors[19].r == 255 && led_colors[19].g == 170);

    snapshot[4]  = 74;
    snapshot[11] = 1;
    assert(via_command_kb(snapshot, REPORT_SIZE));
    navigation[4] = 75;
    navigation[8] = 0;
    assert(via_command_kb(navigation, REPORT_SIZE));
    assert(led_colors[17].g == 0);
    assert(led_colors[18].g == 0);
    assert(led_colors[19].r == 0);

    // Enabling navigation after approval attention has started must also
    // leave the mode control visible after the regular render task.
    snapshot[4]  = 76;
    snapshot[11] = 4;
    assert(via_command_kb(snapshot, REPORT_SIZE));
    navigation[4] = 77;
    navigation[8] = 1;
    assert(via_command_kb(navigation, REPORT_SIZE));
    open_agent_task();
    assert(led_colors[17].g == 255);
    assert(led_colors[18].g == 255);
    assert(led_colors[19].r == 255 && led_colors[19].g == 170 && led_colors[19].b == 0);
    navigation[4] = 78;
    navigation[8] = 0;
    assert(via_command_kb(navigation, REPORT_SIZE));
}

static void test_semantic_control_profile_and_lease(void) {
    uint8_t profile[REPORT_SIZE];
    decode_hex("4f4101122d0f010007066f0010011100ff0012ab34c201000000000000000000", profile);
    now = 2000;
    assert(via_command_kb(profile, REPORT_SIZE));
    assert_report("4f41017f2d020000120000000000000000000000000000000000000000000000");

    // Activate a complete one-entry generation using profile id 0.
    profile[4]  = 46;
    profile[9]  = 0;
    assert(via_command_kb(profile, REPORT_SIZE));
    uint8_t activate[REPORT_SIZE];
    decode_hex("4f4101132f0401000701b80b0000000000000000000000000000000000000000", activate);
    assert(via_command_kb(activate, REPORT_SIZE));
    assert_report("4f41017f2f020000130000000000000000000000000000000000000000000000");

    keyrecord_t pressed = {.event = {.pressed = true}};
    keyrecord_t released = {.event = {.pressed = false}};
    last_response_length = 0;
    assert(!open_agent_process_record(0x006F, &pressed));
    assert_report("4f41012000030000100100000000000000000000000000000000000000000000");
    last_response_length = 0;
    assert(!open_agent_process_record(0x006F, &released));
    assert(last_response_length == 0);

    now = 5000;
    // This profile uses no-op when the Host lease has expired.
    assert(!open_agent_process_record(0x006F, &pressed));

    // A new generation can instead restore ordinary Keyboard HID after expiry.
    uint8_t keyboard_profile[REPORT_SIZE] = {'O', 'A', 1, 0x12, 48, 15, 1, 0,
                                             8,   0,   0x68, 0, 1, 0, 4, 0,
                                             0,   0,   0,    0, 0, 44, 1};
    assert(via_command_kb(keyboard_profile, REPORT_SIZE));
    uint8_t keyboard_activation[REPORT_SIZE] = {'O', 'A', 1, 0x13, 49, 4, 1, 0, 8, 1, 0xE8, 0x03};
    assert(via_command_kb(keyboard_activation, REPORT_SIZE));
    assert(!open_agent_process_record(0x0068, &pressed));

    // Renewing before expiry extends suppression from the renewal time.
    now                    = 5900;
    keyboard_activation[4] = 50;
    assert(via_command_kb(keyboard_activation, REPORT_SIZE));
    now = 6800;
    assert(!open_agent_process_record(0x0068, &pressed));
    now = 6900;
    assert(open_agent_process_record(0x0068, &pressed));
    assert(open_agent_process_record(0x0068, &released));
}

static void test_snapshot_vector_and_duplicate(void) {
    uint8_t request[REPORT_SIZE];
    decode_hex("4f4101102b060100030001020405000000000000000000000000000000000000", request);
    led_writes = 0;
    flushes    = 0;
    now        = 100;
    assert(via_command_kb(request, REPORT_SIZE));
    assert_report("4f41017f2b020000100000000000000000000000000000000000000000000000");
    assert(led_writes == OPEN_AGENT_SLOT_COUNT + 4);
    assert(memcmp(written_indices, (uint8_t[]){4, 3, 2, 1, 0}, 5) == 0);
    assert(flushes == 2);
    assert(effect_start == OPEN_AGENT_SLOT_COUNT);
    assert(effect_count == RGBLIGHT_LED_COUNT - OPEN_AGENT_SLOT_COUNT);
    assert(led_colors[4].b == 0);
    assert(led_colors[3].g == 0);
    assert(led_colors[3].b == 85);
    assert(led_colors[2].r == 170);
    assert(led_colors[2].b == 255);
    assert(led_colors[1].r == 43);
    assert(led_colors[0].r == 85);

    now = 200;
    assert(via_command_kb(request, REPORT_SIZE));
    assert(led_writes == OPEN_AGENT_SLOT_COUNT + 4);
    assert(flushes == 2);
}

static void test_invalid_snapshot_is_atomic(void) {
    uint8_t request[REPORT_SIZE] = {'O', 'A', 1, 0x10, 44, 6, 1, 0, 6, 1, 2, 8, 5, 6};
    RGB previous_color = led_colors[2];
    led_writes         = 0;
    assert(via_command_kb(request, REPORT_SIZE));
    assert(last_response[3] == 0x7F);
    assert(last_response[8] == 0x10);
    assert(last_response[9] == 0x04);
    assert(led_writes == 0);
    assert(memcmp(&led_colors[2], &previous_color, sizeof(RGB)) == 0);
}

static void test_approval_attention_shows_binary_ui_controls(void) {
    uint8_t snapshot[REPORT_SIZE] = {'O', 'A', 1, 0x10, 60, 6, 1, 0, 3, 0, 0, 4, 0, 0};
    now                           = 100;
    assert(via_command_kb(snapshot, REPORT_SIZE));
    assert(led_colors[2].r == 43);
    assert(led_colors[17].g == 255);
    assert(led_colors[18].g == 255);

    now = 200;
    open_agent_task();
    assert(led_colors[2].r == 0);
    assert(led_colors[2].g == 0);
    assert(led_colors[2].b == 0);
    now = 300;
    open_agent_task();
    assert(led_colors[2].r == 43);
    now = 699;
    open_agent_task();
    assert(led_colors[2].r == 0);
    now = 700;
    open_agent_task();
    assert(led_colors[2].r == 43);
    assert(led_colors[2].g == 255);
}

static void test_action_feedback_pulses_pressed_button(void) {
    uint8_t snapshot[REPORT_SIZE] = {'O', 'A', 1, 0x10, 65, 6, 1, 0, 3, 0, 0, 4, 0, 0};
    now                           = 800;
    assert(via_command_kb(snapshot, REPORT_SIZE));

    uint8_t accepted[REPORT_SIZE] = {'O', 'A', 1, 0x11, 61, 1, 1, 0, 1};
    led_writes                    = 0;
    flushes                       = 0;
    assert(via_command_kb(accepted, REPORT_SIZE));
    assert_report("4f41017f3d020000110000000000000000000000000000000000000000000000");
    assert(led_writes == 2);
    assert(written_indices[0] == 17);
    assert(led_colors[17].g != 0);
    assert(led_colors[18].g == 0);

    now = 900;
    open_agent_task();
    assert(led_colors[17].r == 0);
    now = 1000;
    open_agent_task();
    assert(led_colors[17].g != 0);
    now = 1100;
    open_agent_task();
    assert(led_colors[17].g == 255);
    assert(led_colors[18].g == 255);

    uint8_t rejected[REPORT_SIZE] = {'O', 'A', 1, 0x11, 62, 1, 1, 0, 2};
    assert(via_command_kb(rejected, REPORT_SIZE));
    assert(led_colors[17].g == 0);
    assert(led_colors[18].r == 0);
    assert(led_colors[18].g == 255);

    uint8_t all_off[REPORT_SIZE] = {'O', 'A', 1, 0x10, 66, 6, 1, 0, 0, 0, 0, 0, 0, 0};
    assert(via_command_kb(all_off, REPORT_SIZE));
    now = 1200;
    open_agent_task();
    assert(led_colors[17].r == 0);
    assert(led_colors[17].g == 0);
    assert(led_colors[18].r == 0);
    assert(led_colors[18].g == 0);
}

static void test_action_feedback_rejects_invalid_requests(void) {
    uint8_t invalid[REPORT_SIZE] = {'O', 'A', 1, 0x11, 63, 1, 1, 0, 3};
    assert(via_command_kb(invalid, REPORT_SIZE));
    assert(last_response[9] == 0x04);

    invalid[4] = 64;
    invalid[5] = 0;
    assert(via_command_kb(invalid, REPORT_SIZE));
    assert(last_response[9] == 0x03);
}

static void test_standby_display_and_snapshot_reactivation(void) {
    for (uint8_t index = 0; index < RGBLIGHT_LED_COUNT; index++) {
        led_colors[index] = (RGB){255, 0, 0};
    }
    uint8_t standby[REPORT_SIZE] = {'O', 'A', 1, 0x14, 67, 1, 1, 0, 1};
    assert(via_command_kb(standby, REPORT_SIZE));
    assert_report("4f41017f43020000140000000000000000000000000000000000000000000000");
    assert(effect_start == 0);
    assert(effect_count == RGBLIGHT_LED_COUNT);
    assert(mode_reapplies == 2);
    for (uint8_t index = 0; index < RGBLIGHT_LED_COUNT; index++) {
        assert(led_colors[index].r == qmk_effect_color.r);
        assert(led_colors[index].g == qmk_effect_color.g);
        assert(led_colors[index].b == qmk_effect_color.b);
    }

    now += 20000;
    open_agent_task();
    assert(effect_start == 0);
    assert(effect_count == RGBLIGHT_LED_COUNT);
    for (uint8_t index = 0; index < RGBLIGHT_LED_COUNT; index++) {
        assert(led_colors[index].r == qmk_effect_color.r);
        assert(led_colors[index].g == qmk_effect_color.g);
        assert(led_colors[index].b == qmk_effect_color.b);
    }
    assert(mode_reapplies == 2);

    uint8_t active_snapshot[REPORT_SIZE] = {'O', 'A', 1, 0x10, 68, 6, 1, 0, 0, 0, 0, 0, 0, 0};
    assert(via_command_kb(active_snapshot, REPORT_SIZE));
    open_agent_task();
    for (uint8_t index = 0; index < OPEN_AGENT_SLOT_COUNT; index++) {
        assert(led_colors[index].r == 0);
        assert(led_colors[index].g == 0);
        assert(led_colors[index].b == 0);
    }
    assert(led_colors[17].r == 0);
    assert(led_colors[18].r == 0);
    assert(led_colors[19].r == 0);
}

static void test_standby_clears_stale_host_colors_when_qmk_rgb_is_disabled(void) {
    uint8_t active_snapshot[REPORT_SIZE] = {'O', 'A', 1, 0x10, 69, 6, 1, 0, 1, 2, 3, 4, 5, 6};
    assert(via_command_kb(active_snapshot, REPORT_SIZE));
    qmk_rgb_enabled = false;

    uint8_t standby[REPORT_SIZE] = {'O', 'A', 1, 0x14, 70, 1, 1, 0, 1};
    assert(via_command_kb(standby, REPORT_SIZE));
    for (uint8_t index = 0; index < RGBLIGHT_LED_COUNT; index++) {
        assert(led_colors[index].r == 0);
        assert(led_colors[index].g == 0);
        assert(led_colors[index].b == 0);
    }
    qmk_rgb_enabled = true;
}

static void test_duplicate_identity_expiry_and_timer_wrap(void) {
    uint8_t request[REPORT_SIZE] = {'O', 'A', 1, 0x10, 50, 6, 1, 0, 1, 1, 1, 1, 1, 1};
    now                          = 1000;
    led_writes                   = 0;
    assert(via_command_kb(request, REPORT_SIZE));
    assert(led_writes == OPEN_AGENT_SLOT_COUNT + 3);

    request[9] = 2;
    now        = 1100;
    assert(via_command_kb(request, REPORT_SIZE));
    assert(led_writes == (OPEN_AGENT_SLOT_COUNT + 3) * 2);

    now = 6101;
    assert(via_command_kb(request, REPORT_SIZE));
    assert(led_writes == (OPEN_AGENT_SLOT_COUNT + 3) * 3);

    request[4] = 51;
    now        = UINT32_MAX - 100;
    assert(via_command_kb(request, REPORT_SIZE));
    assert(led_writes == (OPEN_AGENT_SLOT_COUNT + 3) * 4);
    now = 50;
    assert(via_command_kb(request, REPORT_SIZE));
    assert(led_writes == (OPEN_AGENT_SLOT_COUNT + 3) * 4);
}

static void test_missing_ack_and_wrong_major(void) {
    uint8_t request[REPORT_SIZE] = {'O', 'A', 1, 0x10, 45, 6, 0, 0, 0, 0, 0, 0, 0, 0};
    assert(via_command_kb(request, REPORT_SIZE));
    assert(last_response[9] == 0x04);

    last_response_length = 0;
    request[2]           = 2;
    assert(via_command_kb(request, REPORT_SIZE));
    assert(last_response_length == 0);
}

int main(void) {
    test_via_passthrough();
    test_initial_display_is_qmk_standby();
    test_info_vector();
    test_semantic_control_profile_and_lease();
    test_decision_mode_semantic_action();
    test_navigation_mode_leds_remain_ui_controls_during_approval();
    test_snapshot_vector_and_duplicate();
    test_invalid_snapshot_is_atomic();
    test_approval_attention_shows_binary_ui_controls();
    test_action_feedback_pulses_pressed_button();
    test_action_feedback_rejects_invalid_requests();
    test_standby_display_and_snapshot_reactivation();
    test_standby_clears_stale_host_colors_when_qmk_rgb_is_disabled();
    test_duplicate_identity_expiry_and_timer_wrap();
    test_missing_ack_and_wrong_major();
    puts("open_agent protocol tests passed");
}
