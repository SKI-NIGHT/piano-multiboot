#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-2-Clause-Patent
# One-shot local build: selector + CLI + pinned WN8030 firmware + release artifacts.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
B="$ROOT/build"
mkdir -p "$B"

echo "=== [1/4] Building unified dynamic selector.bin ==="
bash "$ROOT/tools/build_selector.sh"

echo "=== [2/4] Building ARM64 static & host x86_64 CLI tools ==="
bash "$ROOT/tools/build_android_tools.sh"

echo "=== [3/4] Preparing pinned WN8030 keyboard firmware ==="
if [ ! -f "$B/pogo_fw.lz4" ]; then
  python3 "$ROOT/tools/prepare_pogo.py" --download -o "$B/pogo_fw.lz4"
else
  echo "Using existing $B/pogo_fw.lz4"
fi

echo "=== [4/4] Packaging Lite module, ARM64 CLI and PC offline bundles ==="
bash "$ROOT/tools/package_release.sh"

echo "=== ALL MULTIBOOT ARTIFACTS BUILT SUCCESSFULLY ==="
