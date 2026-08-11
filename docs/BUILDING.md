# Building and releasing

The current release candidate builds successfully and is hardware-validated,
but no UF2 is published through GitHub Releases yet. The build uses QMK's
official toolchain image pinned by digest in `QMK_DOCKER_IMAGE`, so the compiler
toolchain does not depend on packages installed on the host.

Firmware must implement the host repository's
[Raw HID protocol specification](https://github.com/koki-nagatani/open-agent-deck/blob/main/docs/protocol/raw-hid-v1.md).

## Build requirements

The selected build must:

1. Pin or record the exact QMK and Handyman source revisions.
2. Build from publicly available, complete source without binary-only modules.
3. Preserve upstream copyright and SPDX notices.
4. Produce the same firmware configuration used for the published artifact.
5. Document the supported Handyman hardware revision and recovery procedure.
6. Verify normal keys, encoders, existing RGB behavior, and Raw HID separately.

QMK's external userspace support is the preferred starting point because it
keeps project code outside a full QMK fork. The Handyman keyboard definition is
kept in this repository and staged into an exact QMK checkout only while
building.

## Baseline build

Clone QMK and check out the revision recorded in `QMK_COMMIT`, including its
submodules:

```bash
qmk_directory=/path/to/qmk_firmware
git clone --recurse-submodules https://github.com/qmk/qmk_firmware.git "$qmk_directory"
git -C "$qmk_directory" checkout "$(cat QMK_COMMIT)"
git -C "$qmk_directory" submodule update --init --recursive
```

Start Docker, then run from this repository root:

```bash
scripts/test.sh
QMK_HOME="$qmk_directory" scripts/build.sh
```

The script refuses a different or source-modified QMK checkout, including
modified submodules and untracked source outside QMK's `.build` directory. It
also refuses to overwrite an existing `keyboards/handyman_v2` directory. It
removes only the keyboard folder and QMK-root UF2 that it created, even when the
build fails. A successful build copies the output to ignored path
`build/handyman_v2_default.uf2`. The container runs in build-only mode without
USB flashing privileges; flashing is always a separate, explicit step.

The initial unmodified upstream baseline was built with these inputs:

- Handyman: `399e20dff1551c1e30da248661502b9ee2cbf47f`
- QMK: `0456ffb38e67160e2c59a91ab00f424d3765f1f6`
- QMK CLI image: the digest in `QMK_DOCKER_IMAGE`
- Output size: 102,912 bytes
- Output SHA-256: `f0f08bc3941b66afd686568663e98bd7688cd4db3a9265107f0152e768e0350f`

## Development hardware test

The ignored file `build/handyman_v2_default.uf2` is a local build artifact, not
a published release. Before using it, follow the complete
[flashing and recovery guide](FLASHING.md) or its
[Japanese translation](FLASHING.ja.md).

Flashing is intentionally manual; `scripts/build.sh` receives no USB-device
access. After copying the development UF2 through the RP2040 bootloader, use the
host repository's diagnostic commands:

```bash
uv sync --extra device
uv run agent-console device info
uv run agent-console device snapshot --selected 3 \
  off idle running needs_approval completed
```

Confirm separately that Agent LEDs 1 through 5 are the intended physical keys,
the five requested states appear as expected, and approval feedback matches the
flashing guide: brief attention on entering approval, solid green F20 and red
F19 while the selected Agent waits, and brief feedback on the pressed decision
key. Remap/VIA must still connect, and normal keys and encoders must still work.

## Release requirements

Every UF2 release must identify:

- the firmware repository commit;
- the QMK revision used to build it;
- the imported Handyman revision;
- the compatible host protocol version;
- supported hardware and known limitations;
- flashing and recovery instructions.

Release artifacts must be published alongside the complete corresponding
source and build instructions. Generated `.uf2`, `.bin`, `.hex`, `.elf`, and
`.map` files are ignored in normal development and should be attached to a
release rather than committed accidentally.
