#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-2-Clause-Patent
# Package the three release artifacts from an already-built tree:
#   Piano-MultiBoot-Lite-v<ver>.zip, piano-multiboot-offline-pc-v<ver>.zip,
#   piano-multiboot-cli-arm64-v<ver>.tar.gz, plus SHA256SUMS.txt.
# Requires: build/selector.bin, build/bin-{arm64,host}/*, build/pogo_fw.lz4.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
B="$ROOT/build"
OUT="${PIANO_STAGE_DIR:-$B}"
DIST="${DIST_DIR:-$B/release-dist}"
VER=$(sed -n 's/^version=//p' "$ROOT/module/module.prop" | head -n 1 | tr -d '\r')
VER_CODE=$(sed -n 's/^versionCode=//p' "$ROOT/module/module.prop" | head -n 1 | tr -d '\r')
GH_REPO="${PIANO_GITHUB_REPO:-SKI-NIGHT/piano-multiboot}"

mkdir -p "$OUT"
PIANO_STAGE_DIR="$OUT" python3 "$ROOT/tools/build_module_zip.py"
PAY="$OUT/profile-lite/payload"

rm -rf "$DIST"
mkdir -p "$DIST"

# 1. Lite module ZIP
cp -f "$OUT/Piano-MultiBoot-Lite-v${VER}.zip" "$DIST/"

# 2. ARM64 CLI bundle
ARM_STAGE="$OUT/stage-arm64"
rm -rf "$ARM_STAGE"
mkdir -p "$ARM_STAGE/payload"
cp -f "$B/bin-arm64/piano-multiboot-repack" "$B/bin-arm64/piano-multiboot-request" "$ARM_STAGE/"
cp -f "$PAY/selector.bin" "$PAY/pogo_fw.lz4" "$PAY/policy.json" "$ARM_STAGE/payload/"
cp -f "$ROOT/LICENSE" "$ROOT/README.md" "$ARM_STAGE/"
cp -f "$ROOT/vendor/sunuefi/README.md" "$ARM_STAGE/THIRD_PARTY.md"
tar -czf "$DIST/piano-multiboot-cli-arm64-v${VER}.tar.gz" --owner=0 --group=0 -C "$ARM_STAGE" .

# 3. PC offline bundle
PC_STAGE="$OUT/stage-pc"
rm -rf "$PC_STAGE"
mkdir -p "$PC_STAGE/payload" "$PC_STAGE/bin-linux-x86_64"
cp -f "$ROOT/tools/piano_multiboot_offline.py" "$ROOT/tools/prepare_pogo.py" \
      "$ROOT/README.md" "$ROOT/README.en.md" "$ROOT/LICENSE" "$PC_STAGE/"
cp -f "$PAY/selector.bin" "$PAY/pogo_fw.lz4" "$PAY/policy.json" "$PC_STAGE/payload/"
cp -f "$ROOT/vendor/sunuefi/README.md" "$PC_STAGE/THIRD_PARTY.md"
cp -f "$B/bin-host/piano-multiboot-repack" "$B/bin-host/piano-multiboot-request" "$PC_STAGE/bin-linux-x86_64/"
rm -f "$DIST/piano-multiboot-offline-pc-v${VER}.zip"
(cd "$PC_STAGE" && zip -qr "$DIST/piano-multiboot-offline-pc-v${VER}.zip" .)

# 4. Module update metadata for KernelSU / SukiSU / Magisk
python3 - "$DIST/update.json" "$VER" "$VER_CODE" "$GH_REPO" <<'PY'
import json, sys
from pathlib import Path
out, ver, code, repo = Path(sys.argv[1]), sys.argv[2], int(sys.argv[3]), sys.argv[4]
data = {
    "version": ver,
    "versionCode": code,
    "zipUrl": f"https://github.com/{repo}/releases/download/v{ver}/Piano-MultiBoot-Lite-v{ver}.zip",
    "changelog": f"https://raw.githubusercontent.com/{repo}/v{ver}/CHANGELOG.md",
}
out.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8", newline="\n")
PY

# 5. Checksums
(cd "$DIST" && sha256sum Piano-MultiBoot-Lite-* piano-multiboot-cli-arm64-* piano-multiboot-offline-pc-* > SHA256SUMS.txt)
cat "$DIST/SHA256SUMS.txt"
