#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later

set -euo pipefail

readonly repository_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
readonly expected_qmk_commit="$(tr -d '[:space:]' < "$repository_root/QMK_COMMIT")"
readonly qmk_image="$(tr -d '[:space:]' < "$repository_root/QMK_DOCKER_IMAGE")"
readonly qmk_home="${QMK_HOME:-}"

if [[ -z "$qmk_home" ]]; then
    echo "QMK_HOME must point to the pinned QMK Firmware checkout." >&2
    exit 2
fi

if [[ ! -f "$qmk_home/Makefile" ]]; then
    echo "QMK_HOME is not a usable QMK Firmware checkout: $qmk_home" >&2
    exit 2
fi

actual_qmk_commit="$(git -C "$qmk_home" rev-parse HEAD)"
if [[ "$actual_qmk_commit" != "$expected_qmk_commit" ]]; then
    echo "QMK commit mismatch: expected $expected_qmk_commit, got $actual_qmk_commit" >&2
    exit 2
fi

qmk_changes="$(git -C "$qmk_home" status --porcelain=v1 --untracked-files=all -- . ':(exclude).build/**')"
if [[ -n "$qmk_changes" ]]; then
    echo "QMK checkout has source changes outside .build; use a clean checkout." >&2
    exit 2
fi

if ! git -C "$qmk_home" submodule foreach --quiet --recursive \
    'test -z "$(git status --porcelain=v1 --untracked-files=all)"'; then
    echo "QMK checkout has a modified or untracked file in a submodule." >&2
    exit 2
fi

readonly keyboard_target="${qmk_home%/}/keyboards/handyman_v2"
readonly artifact="$qmk_home/handyman_v2_default.uf2"
if [[ -e "$keyboard_target" ]]; then
    echo "QMK checkout already contains keyboards/handyman_v2; refusing to overwrite it." >&2
    exit 2
fi
if [[ -e "$artifact" ]]; then
    echo "QMK checkout already contains handyman_v2_default.uf2; refusing to overwrite it." >&2
    exit 2
fi

cleanup() {
    rm -f -- "$artifact"
    rm -rf -- "$keyboard_target"
}
trap cleanup EXIT

cp -R "$repository_root/keyboards/handyman_v2" "$keyboard_target"

docker run --rm \
    --user "$(id -u):$(id -g)" \
    --workdir /qmk_firmware \
    --volume "$qmk_home:/qmk_firmware" \
    "$qmk_image" \
    make handyman_v2:default

if [[ ! -f "$artifact" ]]; then
    echo "QMK build completed without the expected UF2: $artifact" >&2
    exit 1
fi

mkdir -p "$repository_root/build"
cp "$artifact" "$repository_root/build/handyman_v2_default.uf2"
echo "Built build/handyman_v2_default.uf2"
