#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later

set -euo pipefail

readonly repository_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
readonly test_binary="$(mktemp "${TMPDIR:-/tmp}/open-agent-test.XXXXXX")"
trap 'rm -f -- "$test_binary"' EXIT

cc \
    -std=c11 \
    -Wall \
    -Wextra \
    -Werror \
    -I "$repository_root/tests/stubs" \
    -I "$repository_root/keyboards/handyman_v2" \
    "$repository_root/keyboards/handyman_v2/lib/open_agent.c" \
    "$repository_root/tests/test_open_agent.c" \
    -o "$test_binary"

"$test_binary"
