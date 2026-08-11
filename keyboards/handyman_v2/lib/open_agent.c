// Copyright 2026 Open Agent Deck contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lib/open_agent.h"

#include "raw_hid.h"
#include "timer.h"

#include <string.h>

#define OA_REPORT_SIZE 32
#define OA_PAYLOAD_OFFSET 8
#define OA_MAX_PAYLOAD_SIZE 24
#define OA_PROTOCOL_MAJOR 1
#define OA_PROTOCOL_MINOR 5
#define OA_FIRMWARE_MAJOR 0
#define OA_FIRMWARE_MINOR 3
#define OA_FIRMWARE_PATCH 5
#define OA_CAPABILITY_STATE_SNAPSHOT 0x0001
#define OA_CAPABILITY_ACTION_FEEDBACK 0x0002
#define OA_CAPABILITY_SEMANTIC_CONTROLS 0x0004
#define OA_CAPABILITY_STANDBY_DISPLAY 0x0008
#define OA_CAPABILITY_DECISION_MODE_DISPLAY 0x0010
#define OA_ACK_REQUIRED 0x01
#define OA_DUPLICATE_WINDOW_MS 5000
#define OA_ACTION_FEEDBACK_MS 300
#define OA_APPROVAL_ATTENTION_MS 600
#define OA_BLINK_INTERVAL_MS 100
#define OA_MAX_CONTROL_PROFILES 8

enum oa_message_type {
    OA_GET_INFO = 0x01,
    OA_SET_STATE_SNAPSHOT = 0x10,
    OA_SET_ACTION_FEEDBACK = 0x11,
    OA_SET_CONTROL_PROFILE = 0x12,
    OA_ACTIVATE_CONTROL_PROFILE = 0x13,
    OA_SET_DISPLAY_MODE = 0x14,
    OA_SET_DECISION_MODE = 0x15,
    OA_CONTROL_EVENT = 0x20,
    OA_ACK = 0x7F,
    OA_INFO = 0x81,
};

enum oa_disconnected_behavior {
    OA_DISCONNECTED_KEYBOARD = 0x00,
    OA_DISCONNECTED_NO_OP = 0x01,
};

enum oa_semantic_action {
    OA_SELECT_AGENT_1 = 0x01,
    OA_SELECT_AGENT_5 = 0x05,
    OA_APPROVAL_ACCEPT = 0x10,
    OA_APPROVAL_REJECT = 0x11,
    OA_DECISION_MODE_TOGGLE = 0x12,
};

enum oa_action_feedback {
    OA_ACTION_ACCEPTED = 0x01,
    OA_ACTION_REJECTED = 0x02,
};

enum oa_ack_status {
    OA_ACK_SUCCESS = 0x00,
    OA_ACK_UNSUPPORTED_MESSAGE = 0x02,
    OA_ACK_INVALID_PAYLOAD_LENGTH = 0x03,
    OA_ACK_INVALID_PAYLOAD_VALUE = 0x04,
};

enum oa_agent_state {
    OA_STATE_OFF = 0x00,
    OA_STATE_IDLE = 0x01,
    OA_STATE_RUNNING = 0x02,
    OA_STATE_NEEDS_INPUT = 0x03,
    OA_STATE_NEEDS_APPROVAL = 0x04,
    OA_STATE_COMPLETED = 0x05,
    OA_STATE_ERROR = 0x06,
    OA_STATE_INTERRUPTED = 0x07,
};

typedef struct {
    uint8_t selected_slot;
    uint8_t states[OPEN_AGENT_SLOT_COUNT];
} oa_snapshot_t;

typedef struct {
    uint8_t  id;
    uint16_t keycode;
    uint8_t  action;
    uint8_t  disconnected_behavior;
    uint8_t  led_index;
    RGB      available_color;
    RGB      feedback_color;
    uint16_t feedback_duration_ms;
} oa_control_profile_t;

static oa_snapshot_t current_snapshot;
static uint8_t       cached_request[OA_REPORT_SIZE];
static uint8_t       cached_response[OA_REPORT_SIZE];
static uint32_t      cached_at;
static bool          has_cached_response;
static bool          action_feedback_active;
static uint8_t       action_feedback;
static uint32_t      action_feedback_started_at;
static bool          approval_attention_active[OPEN_AGENT_SLOT_COUNT];
static uint32_t      approval_attention_started_at[OPEN_AGENT_SLOT_COUNT];
static oa_control_profile_t staged_profiles[OA_MAX_CONTROL_PROFILES];
static oa_control_profile_t active_profiles[OA_MAX_CONTROL_PROFILES];
static bool                 staged_present[OA_MAX_CONTROL_PROFILES];
static uint8_t              staged_generation;
static uint8_t              active_profile_count;
static uint16_t             active_lease_ms;
static uint32_t             active_lease_started_at;
static uint8_t              control_event_sequence;
static bool                 standby_display_active = true;
static bool                 standby_repaint_pending = true;
static bool                 navigation_mode_active;

// The top-row Agent keys run left-to-right while the LED chain runs right-to-left.
static const uint8_t agent_led_indices[OPEN_AGENT_SLOT_COUNT] = {4, 3, 2, 1, 0};

// Handyman's physical chain maps F20, F19, and F18 to indices 17, 18, and 19.
static const uint8_t accept_led_index = 17;
static const uint8_t reject_led_index = 18;
static const uint8_t cancel_led_index = 19;

static bool valid_semantic_action(uint8_t action) {
    return (action >= OA_SELECT_AGENT_1 && action <= OA_SELECT_AGENT_5) || action == OA_APPROVAL_ACCEPT ||
           action == OA_APPROVAL_REJECT || action == OA_DECISION_MODE_TOGGLE;
}

static bool control_lease_active(void) {
    return active_profile_count > 0 && timer_elapsed32(active_lease_started_at) < active_lease_ms;
}

static const oa_control_profile_t *profile_for_action(uint8_t action) {
    if (!control_lease_active()) {
        return NULL;
    }
    for (uint8_t index = 0; index < active_profile_count; index++) {
        if (active_profiles[index].action == action) {
            return &active_profiles[index];
        }
    }
    return NULL;
}

static uint8_t led_for_action(uint8_t action, uint8_t fallback) {
    const oa_control_profile_t *profile = profile_for_action(action);
    return profile == NULL ? fallback : profile->led_index;
}

static void state_hsv(uint8_t state, uint8_t *hue, uint8_t *sat, uint8_t *val) {
    switch (state) {
        case OA_STATE_IDLE:
            *hue = 0;
            *sat = 0;
            *val = 255;
            break;
        case OA_STATE_RUNNING:
            *hue = 170;
            *sat = 255;
            *val = 255;
            break;
        case OA_STATE_NEEDS_INPUT:
            *hue = 21;
            *sat = 255;
            *val = 255;
            break;
        case OA_STATE_NEEDS_APPROVAL:
            *hue = 43;
            *sat = 255;
            *val = 255;
            break;
        case OA_STATE_COMPLETED:
            *hue = 85;
            *sat = 255;
            *val = 255;
            break;
        case OA_STATE_ERROR:
            *hue = 0;
            *sat = 255;
            *val = 255;
            break;
        case OA_STATE_INTERRUPTED:
            *hue = 213;
            *sat = 255;
            *val = 255;
            break;
        default:
            *hue = 0;
            *sat = 0;
            *val = 0;
            break;
    }
}

static void render_snapshot(const oa_snapshot_t *snapshot) {
    rgblight_set_effect_range(OPEN_AGENT_SLOT_COUNT, RGBLIGHT_LED_COUNT - OPEN_AGENT_SLOT_COUNT);
    for (uint8_t index = 0; index < OPEN_AGENT_SLOT_COUNT; index++) {
        uint8_t hue;
        uint8_t sat;
        uint8_t val;
        state_hsv(snapshot->states[index], &hue, &sat, &val);

        bool selected = snapshot->selected_slot == index + 1;
        if (selected && snapshot->states[index] == OA_STATE_OFF) {
            hue = 0;
            sat = 0;
            val = 255;
        } else if (!selected) {
            val = val / 3;
        }

        RGB rgb = hsv_to_rgb((HSV){hue, sat, val});
        // Handyman has no RGBLIGHT_LED_MAP, so these are direct driver indices.
        uint8_t led_index = led_for_action(OA_SELECT_AGENT_1 + index, agent_led_indices[index]);
        rgblight_driver.set_color(led_index, rgb.r, rgb.g, rgb.b);
    }
    rgblight_set();
}

static void set_led_hsv(uint8_t index, HSV hsv) {
    RGB rgb = hsv_to_rgb(hsv);
    rgblight_driver.set_color(index, rgb.r, rgb.g, rgb.b);
}

static void render_standby_display(void) {
    rgblight_set_effect_range(0, RGBLIGHT_LED_COUNT);
    if (standby_repaint_pending) {
        if (rgblight_is_enabled()) {
            rgblight_mode_noeeprom(rgblight_get_mode());
        } else {
            for (uint8_t index = 0; index < RGBLIGHT_LED_COUNT; index++) {
                rgblight_driver.set_color(index, 0, 0, 0);
            }
        }
        standby_repaint_pending = false;
    }
}

static bool approval_selected(void) {
    return current_snapshot.selected_slot != 0 &&
           current_snapshot.states[current_snapshot.selected_slot - 1] == OA_STATE_NEEDS_APPROVAL;
}

static void render_action_buttons(void) {
    HSV off = {0, 0, 0};
    const oa_control_profile_t *accept = profile_for_action(OA_APPROVAL_ACCEPT);
    const oa_control_profile_t *reject = profile_for_action(OA_APPROVAL_REJECT);
    const oa_control_profile_t *mode = profile_for_action(OA_DECISION_MODE_TOGGLE);
    uint8_t accept_index = accept == NULL ? accept_led_index : accept->led_index;
    uint8_t reject_index = reject == NULL ? reject_led_index : reject->led_index;
    uint8_t mode_index = mode == NULL ? cancel_led_index : mode->led_index;
    bool controls_visible = navigation_mode_active || approval_selected();
    if (controls_visible && accept != NULL) {
        rgblight_driver.set_color(accept_index, accept->available_color.r, accept->available_color.g, accept->available_color.b);
    } else {
        set_led_hsv(accept_index, controls_visible ? (HSV){85, 255, 255} : off);
    }
    if (controls_visible && reject != NULL) {
        rgblight_driver.set_color(reject_index, reject->available_color.r, reject->available_color.g, reject->available_color.b);
    } else {
        set_led_hsv(reject_index, controls_visible ? (HSV){0, 255, 255} : off);
    }
    if (navigation_mode_active && mode != NULL) {
        rgblight_driver.set_color(mode_index, mode->available_color.r, mode->available_color.g, mode->available_color.b);
    } else {
        set_led_hsv(mode_index, off);
    }
}

static void render_approval_attention(void) {
    bool restore_snapshot = false;
    for (uint8_t index = 0; index < OPEN_AGENT_SLOT_COUNT; index++) {
        if (!approval_attention_active[index]) {
            continue;
        }
        uint32_t elapsed = timer_elapsed32(approval_attention_started_at[index]);
        if (elapsed >= OA_APPROVAL_ATTENTION_MS) {
            approval_attention_active[index] = false;
            restore_snapshot                 = true;
            continue;
        }
    }
    if (restore_snapshot) {
        render_snapshot(&current_snapshot);
        render_action_buttons();
    }
    for (uint8_t index = 0; index < OPEN_AGENT_SLOT_COUNT; index++) {
        if (!approval_attention_active[index]) {
            continue;
        }
        uint32_t elapsed = timer_elapsed32(approval_attention_started_at[index]);
        HSV hsv = (elapsed / OA_BLINK_INTERVAL_MS) % 2 == 0 ? (HSV){43, 255, 255} : (HSV){0, 0, 0};
        set_led_hsv(led_for_action(OA_SELECT_AGENT_1 + index, agent_led_indices[index]), hsv);
    }
}

static void render_action_feedback(void) {
    bool visible = (timer_elapsed32(action_feedback_started_at) / OA_BLINK_INTERVAL_MS) % 2 == 0;
    HSV  off     = {0, 0, 0};
    const oa_control_profile_t *accept = profile_for_action(OA_APPROVAL_ACCEPT);
    const oa_control_profile_t *reject = profile_for_action(OA_APPROVAL_REJECT);
    uint8_t accept_index = accept == NULL ? accept_led_index : accept->led_index;
    uint8_t reject_index = reject == NULL ? reject_led_index : reject->led_index;
    if (action_feedback == OA_ACTION_ACCEPTED && visible && accept != NULL) {
        rgblight_driver.set_color(accept_index, accept->feedback_color.r, accept->feedback_color.g, accept->feedback_color.b);
    } else {
        set_led_hsv(accept_index, action_feedback == OA_ACTION_ACCEPTED && visible ? (HSV){85, 255, 255} : off);
    }
    if (action_feedback == OA_ACTION_REJECTED && visible && reject != NULL) {
        rgblight_driver.set_color(reject_index, reject->feedback_color.r, reject->feedback_color.g, reject->feedback_color.b);
    } else {
        set_led_hsv(reject_index, action_feedback == OA_ACTION_REJECTED && visible ? (HSV){0, 255, 255} : off);
    }
}

static uint16_t action_feedback_duration(void) {
    uint8_t semantic_action = action_feedback == OA_ACTION_ACCEPTED ? OA_APPROVAL_ACCEPT : OA_APPROVAL_REJECT;
    const oa_control_profile_t *profile = profile_for_action(semantic_action);
    return profile == NULL ? OA_ACTION_FEEDBACK_MS : profile->feedback_duration_ms;
}

void open_agent_task(void) {
    // Reassert host-owned LEDs after QMK's RGB effect task, including profiles
    // that move a semantic control into the normal effect range.
    if (standby_display_active) {
        render_standby_display();
        rgblight_set();
        return;
    }
    render_snapshot(&current_snapshot);
    render_approval_attention();
    // Action controls are the final owner of their configured LEDs. This is
    // especially important when navigation is enabled after approval
    // attention has already started.
    render_action_buttons();
    if (action_feedback_active && timer_elapsed32(action_feedback_started_at) >= action_feedback_duration()) {
        action_feedback_active = false;
    }
    if (action_feedback_active) {
        render_action_feedback();
    }
    rgblight_set();
}

static void initialize_response(uint8_t *response, uint8_t type, uint8_t sequence, uint8_t payload_length) {
    memset(response, 0, OA_REPORT_SIZE);
    response[0] = 'O';
    response[1] = 'A';
    response[2] = OA_PROTOCOL_MAJOR;
    response[3] = type;
    response[4] = sequence;
    response[5] = payload_length;
}

static void make_ack(uint8_t *response, const uint8_t *request, uint8_t status) {
    initialize_response(response, OA_ACK, request[4], 2);
    response[OA_PAYLOAD_OFFSET]     = request[3];
    response[OA_PAYLOAD_OFFSET + 1] = status;
}

static void make_info(uint8_t *response, uint8_t sequence) {
    initialize_response(response, OA_INFO, sequence, 8);
    response[8]  = OA_PROTOCOL_MINOR;
    response[9]  = OA_FIRMWARE_MAJOR;
    response[10] = OA_FIRMWARE_MINOR;
    response[11] = OA_FIRMWARE_PATCH;
    response[12] = OPEN_AGENT_SLOT_COUNT;
    uint16_t capabilities = OA_CAPABILITY_STATE_SNAPSHOT | OA_CAPABILITY_ACTION_FEEDBACK |
                            OA_CAPABILITY_SEMANTIC_CONTROLS | OA_CAPABILITY_STANDBY_DISPLAY |
                            OA_CAPABILITY_DECISION_MODE_DISPLAY;
    response[14] = capabilities & 0xFF;
    response[15] = capabilities >> 8;
}

static bool valid_snapshot(const uint8_t *request, oa_snapshot_t *snapshot) {
    snapshot->selected_slot = request[OA_PAYLOAD_OFFSET];
    if (snapshot->selected_slot > OPEN_AGENT_SLOT_COUNT) {
        return false;
    }

    for (uint8_t index = 0; index < OPEN_AGENT_SLOT_COUNT; index++) {
        snapshot->states[index] = request[OA_PAYLOAD_OFFSET + 1 + index];
        if (snapshot->states[index] > OA_STATE_INTERRUPTED) {
            return false;
        }
    }
    return true;
}

static bool snapshot_is_all_off(const oa_snapshot_t *snapshot) {
    if (snapshot->selected_slot != 0) {
        return false;
    }
    for (uint8_t index = 0; index < OPEN_AGENT_SLOT_COUNT; index++) {
        if (snapshot->states[index] != OA_STATE_OFF) {
            return false;
        }
    }
    return true;
}

static bool parse_control_profile(const uint8_t *request, oa_control_profile_t *profile) {
    profile->id                    = request[9];
    profile->keycode               = request[10] | ((uint16_t)request[11] << 8);
    profile->action                = request[12];
    profile->disconnected_behavior = request[13];
    profile->led_index             = request[14];
    profile->available_color       = (RGB){request[15], request[16], request[17]};
    profile->feedback_color        = (RGB){request[18], request[19], request[20]};
    profile->feedback_duration_ms  = request[21] | ((uint16_t)request[22] << 8);
    return profile->id < OA_MAX_CONTROL_PROFILES && profile->keycode != 0 && valid_semantic_action(profile->action) &&
           profile->disconnected_behavior <= OA_DISCONNECTED_NO_OP && profile->led_index < RGBLIGHT_LED_COUNT &&
           profile->feedback_duration_ms >= 50 && profile->feedback_duration_ms <= 5000;
}

static bool activate_profiles(const uint8_t *request) {
    uint8_t generation = request[8];
    uint8_t count      = request[9];
    uint16_t lease_ms  = request[10] | ((uint16_t)request[11] << 8);
    if (count == 0 || count > OA_MAX_CONTROL_PROFILES || generation != staged_generation || lease_ms < 500 ||
        lease_ms > 10000) {
        return false;
    }
    for (uint8_t index = 0; index < count; index++) {
        if (!staged_present[index]) {
            return false;
        }
    }
    memcpy(active_profiles, staged_profiles, sizeof(active_profiles));
    active_profile_count    = count;
    active_lease_ms         = lease_ms;
    active_lease_started_at = timer_read32();
    render_snapshot(&current_snapshot);
    render_action_buttons();
    return true;
}

static bool duplicate_request(const uint8_t *request) {
    return has_cached_response && timer_elapsed32(cached_at) <= OA_DUPLICATE_WINDOW_MS &&
           memcmp(request, cached_request, OA_REPORT_SIZE) == 0;
}

static void send_and_cache(const uint8_t *request, uint8_t *response) {
    memcpy(cached_request, request, OA_REPORT_SIZE);
    memcpy(cached_response, response, OA_REPORT_SIZE);
    cached_at           = timer_read32();
    has_cached_response = true;
    raw_hid_send(response, OA_REPORT_SIZE);
}

bool via_command_kb(uint8_t *data, uint8_t length) {
    if (length < 2 || data[0] != 'O' || data[1] != 'A') {
        return false;
    }
    if (length != OA_REPORT_SIZE || data[2] != OA_PROTOCOL_MAJOR) {
        return true;
    }
    if (duplicate_request(data)) {
        raw_hid_send(cached_response, OA_REPORT_SIZE);
        return true;
    }

    uint8_t response[OA_REPORT_SIZE];
    uint8_t payload_length = data[5];
    if (payload_length > OA_MAX_PAYLOAD_SIZE) {
        make_ack(response, data, OA_ACK_INVALID_PAYLOAD_LENGTH);
        send_and_cache(data, response);
        return true;
    }

    switch (data[3]) {
        case OA_GET_INFO:
            if (payload_length != 0) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_LENGTH);
            } else {
                make_info(response, data[4]);
            }
            break;
        case OA_SET_STATE_SNAPSHOT: {
            oa_snapshot_t next_snapshot;
            if (payload_length != 6) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_LENGTH);
            } else if ((data[6] & OA_ACK_REQUIRED) == 0 || !valid_snapshot(data, &next_snapshot)) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_VALUE);
            } else {
                standby_display_active = false;
                for (uint8_t index = 0; index < OPEN_AGENT_SLOT_COUNT; index++) {
                    if (current_snapshot.states[index] != OA_STATE_NEEDS_APPROVAL &&
                        next_snapshot.states[index] == OA_STATE_NEEDS_APPROVAL) {
                        approval_attention_active[index]     = true;
                        approval_attention_started_at[index] = timer_read32();
                    } else if (next_snapshot.states[index] != OA_STATE_NEEDS_APPROVAL) {
                        approval_attention_active[index] = false;
                    }
                }
                if (snapshot_is_all_off(&next_snapshot)) {
                    action_feedback_active = false;
                }
                current_snapshot = next_snapshot;
                render_snapshot(&current_snapshot);
                render_approval_attention();
                render_action_buttons();
                rgblight_set();
                make_ack(response, data, OA_ACK_SUCCESS);
            }
            break;
        }
        case OA_SET_DISPLAY_MODE:
            if (payload_length != 1) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_LENGTH);
            } else if ((data[6] & OA_ACK_REQUIRED) == 0 || data[8] > 1) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_VALUE);
            } else {
                standby_display_active = data[8] == 1;
                if (standby_display_active) {
                    navigation_mode_active = false;
                }
                standby_repaint_pending = standby_display_active;
                action_feedback_active = false;
                for (uint8_t index = 0; index < OPEN_AGENT_SLOT_COUNT; index++) {
                    approval_attention_active[index] = false;
                }
                if (standby_display_active) {
                    render_standby_display();
                } else {
                    render_snapshot(&current_snapshot);
                    render_action_buttons();
                }
                rgblight_set();
                make_ack(response, data, OA_ACK_SUCCESS);
            }
            break;
        case OA_SET_DECISION_MODE:
            if (payload_length != 1) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_LENGTH);
            } else if ((data[6] & OA_ACK_REQUIRED) == 0 || data[8] > 1) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_VALUE);
            } else {
                navigation_mode_active = data[8] == 1;
                render_action_buttons();
                rgblight_set();
                make_ack(response, data, OA_ACK_SUCCESS);
            }
            break;
        case OA_SET_ACTION_FEEDBACK:
            if (payload_length != 1) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_LENGTH);
            } else if ((data[6] & OA_ACK_REQUIRED) == 0 ||
                       (data[OA_PAYLOAD_OFFSET] != OA_ACTION_ACCEPTED && data[OA_PAYLOAD_OFFSET] != OA_ACTION_REJECTED) ||
                       current_snapshot.selected_slot == 0) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_VALUE);
            } else {
                action_feedback            = data[OA_PAYLOAD_OFFSET];
                action_feedback_started_at = timer_read32();
                action_feedback_active     = true;
                render_action_feedback();
                rgblight_set();
                make_ack(response, data, OA_ACK_SUCCESS);
            }
            break;
        case OA_SET_CONTROL_PROFILE: {
            oa_control_profile_t profile;
            uint8_t generation = data[8];
            if (payload_length != 15) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_LENGTH);
            } else if ((data[6] & OA_ACK_REQUIRED) == 0 || !parse_control_profile(data, &profile)) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_VALUE);
            } else {
                if (generation != staged_generation) {
                    memset(staged_present, 0, sizeof(staged_present));
                    staged_generation = generation;
                }
                staged_profiles[profile.id] = profile;
                staged_present[profile.id]  = true;
                make_ack(response, data, OA_ACK_SUCCESS);
            }
            break;
        }
        case OA_ACTIVATE_CONTROL_PROFILE:
            if (payload_length != 4) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_LENGTH);
            } else if ((data[6] & OA_ACK_REQUIRED) == 0 || !activate_profiles(data)) {
                make_ack(response, data, OA_ACK_INVALID_PAYLOAD_VALUE);
            } else {
                make_ack(response, data, OA_ACK_SUCCESS);
            }
            break;
        default:
            make_ack(response, data, OA_ACK_UNSUPPORTED_MESSAGE);
            break;
    }

    send_and_cache(data, response);
    return true;
}

bool open_agent_process_record(uint16_t keycode, keyrecord_t *record) {
    for (uint8_t index = 0; index < active_profile_count; index++) {
        const oa_control_profile_t *profile = &active_profiles[index];
        if (profile->keycode != keycode) {
            continue;
        }
        if (!control_lease_active()) {
            return profile->disconnected_behavior == OA_DISCONNECTED_KEYBOARD;
        }
        if (record->event.pressed) {
            uint8_t event[OA_REPORT_SIZE];
            uint8_t event_sequence = control_event_sequence++;
            initialize_response(event, OA_CONTROL_EVENT, event_sequence, 3);
            event[8]  = profile->action;
            event[9]  = 1;
            event[10] = event_sequence;
            raw_hid_send(event, OA_REPORT_SIZE);
        }
        return false;
    }
    return true;
}
