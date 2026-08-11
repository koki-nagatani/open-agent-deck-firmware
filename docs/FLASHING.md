# Flashing and recovery for Handyman v2

This guide covers safely flashing Open Agent Deck development firmware to a
Handyman v2 and restoring the upstream firmware if testing fails.

## Before flashing

This development firmware targets the wired RP2040-Zero Handyman v2. Verifying
the Agent state display requires all 22 optional SK6812MINI-E RGB LEDs to be
installed. Do not run this development flashing test on another controller
variant or a unit without the RGB LEDs.

1. Use Remap's GitHub **Save/Restore Keymaps** feature to save the current
   keymap, then verify that the saved entry appears under your keymaps. A PDF
   cheat sheet and an imported keyboard-definition JSON are not restorable
   keymap backups. See the [default keymap guide](KEYMAP.md).
2. Download and retain the upstream Handyman v2
   [recovery UF2](https://github.com/Taro-Hayashi/Handyman-v2/releases/latest/download/tarohayashi_handymanv2_vial.uf2).
3. Confirm that `build/handyman_v2_default.uf2` exists after running the build.
4. Identify the physical `BOOT` button on the RP2040-Zero using the upstream
   [BOOT-button photo](https://github.com/Taro-Hayashi/Handyman-v2/blob/main/doc/img/IMG_8012.jpg).
   It is not the separate Handyman reset button, which the upstream guide says
   has no function in the wired configuration. If a prebuilt enclosure prevents
   safe access to the controller, do not force it open; consult the upstream
   [build guide](https://github.com/Taro-Hayashi/Handyman-v2/blob/main/doc/BUILD_EN.md)
   or the seller's instructions first.

## Flash the development UF2

1. Disconnect the Handyman USB cable.
2. Hold the RP2040-Zero's physical `BOOT` button identified in the photo while
   reconnecting USB. Do not use the Handyman reset button.
3. Release `BOOT` after the RP2040 USB drive appears in Finder. It is commonly
   named `RPI-RP2`.
4. Copy `build/handyman_v2_default.uf2` to that drive.
5. Wait for the copy to complete. The drive disappears and the Handyman
   restarts automatically; do not disconnect it during the copy.

QMK Toolbox is not required for RP2040 UF2 copying. See QMK's official
[RP2040 flashing instructions](https://docs.qmk.fm/flashing#raspberry-pi-rp2040-uf2).

## Verify the device

From the host repository:

```bash
uv sync --extra device
uv run agent-console device info
uv run agent-console device snapshot --selected 3 \
  off idle running needs_approval completed
```

The expected info is protocol 1.5, firmware 0.3.5, five slots, and capabilities
`0x001f`. The snapshot must report `State snapshot applied.`. Also verify all
five physical Agent LEDs: the top row from left to right is Agent 1 through 5,
mapped to physical LED indices 4 through 0. Also verify Remap/VIA connectivity,
normal keys, all encoders, and normal startup after reconnecting USB.

After confirming the saved cloud keymap, use Remap's **Reset Keymap** action to
apply the compiled [default keymap](KEYMAP.md). Verify the Agent and host-action
rows, arrow cluster, all three Enter presses, F18 through F20, media controls,
and both directions of every encoder. The right selection wheel must emit Up
when turned counterclockwise and Down when turned clockwise.

Start the Host with Raw HID enabled, then stop it cleanly. After shutdown, the
Agent and action LEDs must leave the lifecycle display and return to the same
normal keyboard-layer lighting as the other keys.

For a live permission test, select an Agent whose state becomes
`NEEDS_APPROVAL`. Its Agent key should blink briefly and then remain solid
amber, while the provider's complete native choice UI remains visible. F18
must remain inactive; F20 must light green and F19 red for the visible binary
accept/reject shortcuts.

Press F18 to enter navigation mode. F18 must light
amber, F20 green, and F19 red. Press F18 again and verify that all three return
to their inactive display. Enter navigation mode again, use the wheel or arrow
keys to highlight a native provider choice, then verify F20 sends Enter and F19
sends Escape. These controls operate the visible provider UI and never return a
blind Hook decision.

## Restore upstream firmware

1. Disconnect USB.
2. Hold physical `BOOT` while reconnecting USB.
3. Copy the saved upstream recovery UF2 to the RP2040 USB drive.
4. Reconnect through Remap and restore the saved keymap if necessary.

Do not assume that dynamic keymap storage survives every firmware operation.
Keep both the recovery UF2 and the saved keymap before testing development
firmware.
