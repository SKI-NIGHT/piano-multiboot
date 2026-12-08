#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
B="$ROOT/build"
STOCK="${STOCK_BOOT:-/mnt/f/Piano_unixnu/triple-boot/backups/backup_boot_a_stock_os4050.img}"

echo "=== [1/5] Building unified dynamic selector.bin ==="
bash "$ROOT/tools/build_selector.sh"

echo "=== [2/5] Building ARM64 static & host x86_64 CLI tools ==="
bash "$ROOT/tools/build_android_tools.sh"

echo "=== [3/5] Building unified PIANO-UEFIv1 payloads (windows/linux/macos) & profiles ==="
python3 "$ROOT/tools/build_payloads.py"

echo "=== [4/5] Packaging Dual & Quad Magisk/KernelSU/SukiSU module ZIPs ==="
python3 "$ROOT/tools/build_module_zip.py" --profile all

if [ -f "$STOCK" ]; then
  echo "=== [5/5] Packing offline Dual / Quad / RAM-test BOOT images ==="
  "$B/bin-host/piano-multiboot-repack" install \
    --device "$STOCK" \
    --payload-dir "$B/profile-dual/payload" \
    --output "$B/multiboot-dual-a.img"

  "$B/bin-host/piano-multiboot-repack" install \
    --device "$STOCK" \
    --payload-dir "$B/profile-quad/payload" \
    --output "$B/multiboot-quad-a.img"

  "$B/bin-host/piano-multiboot-repack" install \
    --device "$STOCK" \
    --payload-dir "$B/profile-quad/payload" \
    --target windows \
    --output "$B/multiboot-quad-ramtest-windows.img"
else
  echo "=== [5/5] Skipping offline boot.img packing (STOCK_BOOT not found: $STOCK) ==="
fi

echo "=== ALL MULTIBOOT ARTIFACTS BUILT SUCCESSFULLY ==="
ls -lh "$B"/Piano-MultiBoot-*.zip "$B"/multiboot-*.img 2>/dev/null || ls -lh "$B"/Piano-MultiBoot-*.zip
