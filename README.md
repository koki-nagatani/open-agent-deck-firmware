# Open Agent Deck Firmware

Open Agent Deck Firmware is the separately distributed QMK firmware for using
a Handyman v2 as a physical control surface for AI coding agents.

This repository contains imported Handyman keyboard source, build instructions,
upstream notices, and matching source information for each published firmware
artifact. The provider-independent Python host lives in
[open-agent-deck](https://github.com/koki-nagatani/open-agent-deck).

## Status

The repository contains a hardware-validated release candidate for the wired
RP2040-Zero Handyman v2. Protocol 1.5 / firmware 0.3.5 provides five-slot RGB
lifecycle state, semantic Agent and decision controls, approval feedback,
explicit navigation mode, standby restoration, and Remap/VIA compatibility.
No UF2 has been published through GitHub Releases yet; until the first release,
build from the pinned sources and follow the flashing and recovery guide.

## Target

- Hardware: Handyman v2
- Controller: RP2040-Zero
- Firmware base: QMK and the upstream Handyman v2 firmware
- Host transport: the draft Open Agent Deck Raw HID protocol
- Current feature set: per-Agent RGB lifecycle state, semantic controls,
  physical approval feedback, and explicit navigation mode

The firmware remains independent of Codex, Claude Code, and other providers. It
receives logical state from the host and maps it to physical LED positions.

## Repository boundary

This GPL-licensed repository contains QMK-derived firmware code and will contain
firmware artifacts. It does not contain the Python host.

The Apache-2.0 host repository contains the shared
[Raw HID protocol specification](https://github.com/koki-nagatani/open-agent-deck/blob/main/docs/protocol/raw-hid-v1.md)
and does not bundle this firmware, QMK source, or UF2 files. The repositories
will interoperate only through that documented USB protocol.

## Upstream sources

- Handyman v2: <https://github.com/Taro-Hayashi/Handyman-v2>
- QMK Firmware: <https://github.com/qmk/qmk_firmware>

The files under `keyboards/handyman_v2` were initially imported without
modification from upstream Handyman commit
`399e20dff1551c1e30da248661502b9ee2cbf47f` and are now extended by this
project. QMK itself is not vendored; the baseline build pins QMK commit
`0456ffb38e67160e2c59a91ab00f424d3765f1f6` in [QMK_COMMIT](QMK_COMMIT)
and the QMK toolchain container by digest in
[QMK_DOCKER_IMAGE](QMK_DOCKER_IMAGE).

See [NOTICE](NOTICE), [docs/BUILDING.md](docs/BUILDING.md), the
[keymap and everyday controls](docs/KEYMAP.md), and the
[flashing and recovery guide](docs/FLASHING.md). Japanese guides are available
for the [keymap and everyday controls](docs/KEYMAP.ja.md) and
[flashing](docs/FLASHING.ja.md).

## Repository layout

```text
open-agent-deck-firmware/
├── keyboards/
│   └── handyman_v2/
├── docs/
│   └── BUILDING.md
├── scripts/
│   └── build.sh
├── QMK_COMMIT
├── QMK_DOCKER_IMAGE
├── LICENSE
├── NOTICE
└── README.md
```

The Handyman keyboard definition is maintained out-of-tree and copied into the
pinned QMK checkout only for the duration of a build.

The Open Agent handler uses QMK VIA's keyboard-level command hook. Reports with
the `OA` protocol magic are handled by Open Agent Deck; other reports continue
to VIA/Remap unchanged. Agent slots 1 through 5 map to the top row from left to
right, whose physical RGB LED indices are 4 through 0. This mapping was
validated on a Handyman v2. Entering `NEEDS_APPROVAL` briefly blinks that Agent
key before leaving it solid amber. While that Agent is selected, F20 is green
for accept and F19 is red for reject; the chosen decision key briefly blinks
after it is pressed. The action-key mapping, approval/navigation interaction,
standby restoration, normal keys, encoders, and Remap/VIA access have been
validated on the target hardware. Each published UF2 must still identify its
exact source commit and repeat the release checklist in the flashing guide.

## License

This project is licensed under GPL-3.0-or-later. See [LICENSE](LICENSE).

Files derived from upstream projects retain their original copyright notices
and SPDX identifiers. A file-level notice takes precedence where it identifies
a compatible GPL version more specifically.
