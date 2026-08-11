# Default keymap

The compiled Layer 0 is the recovery and first-use layout for Open Agent Deck.
It matches the layout validated on the development Handyman v2.

![Handyman v2 Layer 0 keymap](assets/handyman-v2-keymap.png)

## Everyday controls

| Control | Open Agent Deck action |
| --- | --- |
| `F13`–`F17` | Select Agent 1–5 |
| `Shift+F13` | Show the selected Agent's Git diff |
| `Shift+F14` | Focus the selected Agent |
| `Shift+F15` | Return to the provider's Agent window |
| `Shift+F16` | Open or reuse the Agent's shell window |
| `Ctrl+F17` | Open the provider's model selector |
| `Ctrl+F18` | Open the reasoning-effort selector |
| `F18` | Toggle provider-UI navigation mode |
| `F19` | Reject, cancel, or go back when available |
| `F20` | Confirm the visible choice when available |

The wheels emit ordinary arrow and Enter keys, so they also work in normal
terminal selection screens:

- Left and center wheels: clockwise = Up, counterclockwise = Down.
- Lower-right selection wheel: clockwise = Down, counterclockwise = Up.
- Pressing any of the three wheels sends Enter.

Wheel and arrow keys move through the provider's visible choices. F20 and F19
send input only while the Host reports permission attention or explicit
navigation mode. Provider-specific behavior and safety constraints are
documented in the Host
[provider hook guide](https://github.com/koki-nagatani/open-agent-deck/blob/main/docs/PROVIDER_HOOKS.md).

## Compiled fallback layout

```text
Agent row:       F13  F14  F15  F16  F17

Host actions:    Esc  Shift+F13  Shift+F14  Shift+F15  Shift+F16
                      Diff       Focus      Agent      Terminal

Inner row 1:          Shift+F17  Enter  Up    Enter  Shift+F18
Inner row 2:          Shift+F19  Left   Down  Right  Enter
Inner row 3:          Ctrl+F17   Ctrl+F18

Decision row:                         F18       F19     F20
                                      UI mode   Back    Confirm

Media:              Volume Up  Mute  Volume Down
```

The dedicated media controls remain Volume Up, Mute, and Volume Down.

The host interprets F13 through F17 and modified F13 through F16 according to
its configurable semantic keymap. For a selected Agent in `NEEDS_APPROVAL`,
F20 sends the provider's visible accept shortcut and F19 sends Escape/reject.
F18 enters explicit UI navigation mode; in that mode F19 sends Escape/back and
F20 sends Enter/confirm to the visible provider UI. Without a live lease they
do not emit ordinary keyboard input, preventing accidental terminal input.

## Remap persistence

Remap/VIA stores its dynamic keymap in the keyboard's EEPROM. That saved layout
normally survives flashing a new UF2 and overrides the compiled layout.

Use Remap's **Save/Restore Keymaps** feature before testing a new default. To
apply the compiled layout after flashing, choose **Reset Keymap** in Remap. This
immediately discards the active dynamic layout, so do it only after saving a
known-good keymap. A saved cloud keymap can then be restored through Remap.

The keymap PDF is useful as a visual backup but is not an importable keymap
file. Remap's JSON import is for a keyboard definition, not for exporting the
active dynamic keymap.
