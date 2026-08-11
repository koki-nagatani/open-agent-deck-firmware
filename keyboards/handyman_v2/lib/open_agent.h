// Copyright 2026 Open Agent Deck contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "quantum.h"

#define OPEN_AGENT_SLOT_COUNT 5

void open_agent_task(void);
bool open_agent_process_record(uint16_t keycode, keyrecord_t *record);
