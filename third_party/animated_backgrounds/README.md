# Animated Backgrounds

Home Screen Manager's Animated Backgrounds are built from:

- **LiveShell 1.7.0** by ZiZc3 (https://github.com/ZiZc3/LiveShell), GPL-3.0, in `onionhen/source/liveshell`.
- **OnionHEN 0.9.0-beta2** (GPL-3.0), only the parts LiveShell needs: `libonion_proc`, `libonion_platform`,
  `libonion_payload`, `libonion_ipc`, `libonion_detour`, `libonion_elfldr`, `libNineS`, `include`, `cmake`, `i18n`,
  `platform/ps5/stubs` and `third_party/cjson`.

Both licences are here: `LICENSE` (LiveShell) and `onionhen/LICENSE` (OnionHEN).

## Changes

The OnionHEN parts are unchanged. `onionhen/source/CMakeLists.txt` only lists the parts above.

Every change to LiveShell is inside `#ifdef HSM_BUILD` / `#ifndef HSM_BUILD`, so the original code is still there
next to each change. Built without `HSM_BUILD`, the files are LiveShell 1.7.0 as released.

## Building

Home Screen Manager's `make` runs `build.sh`, which needs cmake, ninja and python3:

    PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk third_party/animated_backgrounds/build.sh <build dir> <output elf>
