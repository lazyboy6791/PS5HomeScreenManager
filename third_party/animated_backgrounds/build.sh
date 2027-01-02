#!/usr/bin/env bash
# Builds Animated Backgrounds (LiveShell 1.7.0 by ZiZc3, GPL-3.0) from onionhen/source,
# the parts of OnionHEN 0.9.0-beta2 (GPL-3.0) it needs. Called by Home Screen Manager's Makefile:
#   PS5_PAYLOAD_SDK=/path/to/sdk third_party/animated_backgrounds/build.sh <build dir> <output elf>
# Needs cmake, ninja and python3 (the notification catalog is generated at build time).
set -e

HERE="$(cd "$(dirname "$0")" && pwd)"
TREE="$HERE/onionhen"
BUILD="${1:?build dir}"
OUT="${2:?output elf}"
SDK="${PS5_PAYLOAD_SDK:?set PS5_PAYLOAD_SDK}"

[ -d /usr/lib/llvm-18/bin ] && export PATH="/usr/lib/llvm-18/bin:$PATH" && export LLVM_CONFIG=/usr/lib/llvm-18/bin/llvm-config
export PS5_PAYLOAD_SDK="$SDK"

mkdir -p "$BUILD"
"$SDK/bin/prospero-cmake" -S "$TREE/source" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DPS5_PAYLOAD_SDK="$SDK" -DHSM_BUILD=ON > "$BUILD/configure.log" 2>&1 || { tail -30 "$BUILD/configure.log"; exit 1; }

if ! "$SDK/bin/prospero-cmake" --build "$BUILD" -j"$(nproc)" --target liveshell > "$BUILD/build.log" 2>&1; then
    grep -E "error:|FAILED|undefined symbol" "$BUILD/build.log" | sort -u | head -30
    exit 1
fi

cp "$BUILD/bin/liveshell.elf" "$OUT"
