#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
T="$ROOT/android-tools"
S="$ROOT/selector"
B="$ROOT/build"

mkdir -p "$B/bin-arm64" "$B/bin-host"

echo "[1/2] Compiling static AArch64 Android binaries..."
aarch64-linux-gnu-gcc -O2 -static -std=c11 -Wall -Wextra -Werror \
  "$T/piano-multiboot-request.c" "$S/BootRequest.c" -o "$B/bin-arm64/piano-multiboot-request"
aarch64-linux-gnu-gcc -O2 -static -std=c11 -Wall -Wextra -Werror \
  "$T/piano-multiboot-repack.c" "$S/BootRequest.c" "$S/AuxLz4.c" -o "$B/bin-arm64/piano-multiboot-repack"
aarch64-linux-gnu-strip "$B/bin-arm64/piano-multiboot-request" "$B/bin-arm64/piano-multiboot-repack"
file "$B/bin-arm64/piano-multiboot-request" "$B/bin-arm64/piano-multiboot-repack"
ls -lh "$B/bin-arm64/"

echo "[2/2] Compiling host x86_64 binaries for offline packing & tests..."
gcc -O2 -std=c11 -Wall -Wextra -Werror \
  "$T/piano-multiboot-request.c" "$S/BootRequest.c" -o "$B/bin-host/piano-multiboot-request"
gcc -O2 -std=c11 -Wall -Wextra -Werror \
  "$T/piano-multiboot-repack.c" "$S/BootRequest.c" "$S/AuxLz4.c" -o "$B/bin-host/piano-multiboot-repack"
ls -lh "$B/bin-host/"
