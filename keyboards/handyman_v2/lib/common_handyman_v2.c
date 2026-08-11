// Copyright 2025 Hayashi (@w_vwbw)
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lib/common_handyman_v2.h"
#include "lib/add_keycodes.h"
#include "lib/open_agent.h"

h2_config_t h2_config;      // eeprom保存用

/* eeprom */
// 初期化
void eeconfig_init_kb(void) {
    h2_config.rgb_layers = true;
    eeconfig_update_kb(h2_config.raw);

    eeconfig_init_user();
}

// 実タスク
bool process_record_kb(uint16_t keycode, keyrecord_t* record) {
    if (!open_agent_process_record(keycode, record)) {
        return false;
    }
    // 追加キーコードタスク
    process_record_addedkeycodes(keycode, record);

    return process_record_user(keycode, record);
}

void housekeeping_task_kb(void) {
    open_agent_task();
    housekeeping_task_user();
}

/* マトリクス走査 */
// 初期化
void matrix_init_kb(void) {
    h2_config.raw = eeconfig_read_kb();

    matrix_init_user();
}
