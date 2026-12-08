#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
S="${SELECTOR_BUILD_DIR:-/tmp/piano-multiboot-selector-build}"
B="$ROOT/build"
LLVM_BIN="${LLVM_BIN:-/home/ubuntu/piano/llvm-21/bin}"
READELF="$LLVM_BIN/llvm-readelf"
NM="$LLVM_BIN/llvm-nm"
[ -x "$READELF" ] || READELF="$(command -v llvm-readelf || command -v readelf)"
[ -x "$NM" ] || NM="$(command -v llvm-nm || command -v nm)"

mkdir -p "$S" "$B"
cp -f "$ROOT"/selector/* "$S/"
rm -rf "$S/out"
make -C "$S" all

RELOCS=$("$READELF" -r "$S/out/bootselect_multi.elf")
echo "$RELOCS"
echo "$RELOCS" | grep -q "There are no relocations"

SECS=$("$READELF" -S "$S/out/bootselect_multi.elf")
echo "$SECS"
if echo "$SECS" | grep -Eq ' \.(got|bss) '; then
  echo "ERROR: unexpected .got or .bss section in bootselect_multi.elf" >&2
  exit 1
fi
if "$READELF" -r "$S/out/"*.o | grep -Eq 'R_AARCH64_ABS(64|32)'; then
  echo "ERROR: absolute pointer relocation found in selector objects!" >&2
  exit 1
fi

S="$S" B="$B" NM="$NM" python3 - << 'PY'
import hashlib, json, os, subprocess
from pathlib import Path

s_dir = Path(os.environ['S'])
out_dir = Path(os.environ['B'])
elf = s_dir / 'out' / 'bootselect_multi.elf'
raw_bin = (s_dir / 'out' / 'bootselect_multi.bin').read_bytes()
nm = subprocess.check_output([os.environ['NM'], str(elf)], text=True)
syms = {p[2]: int(p[0], 16) for l in nm.splitlines() if len(p := l.split()) == 3}

stack_start = syms['__stack_start']
img_end = syms['__image_end']
meta_off = syms['multiboot_metadata']

padded = raw_bin + b'\x00' * (stack_start - len(raw_bin))
assert len(padded) == stack_start and (len(padded) & 15) == 0, (len(padded), stack_start)
assert len(padded) + 8192 == img_end, (len(padded), img_end)
assert meta_off + 1024 <= 4096, f'multiboot_metadata at {meta_off} exceeds first 4 KiB'
assert padded[meta_off:meta_off+1024] == bytes(1024), 'multiboot_metadata slot is not zeroed'
assert img_end <= 131072, f'selector_mem {img_end} exceeds 128 KiB'

(out_dir / 'selector.bin').write_bytes(padded)
manifest = {
    'file': 'selector.bin',
    'bytes': len(padded),
    'memory_bytes': img_end,
    'metadata_offset': meta_off,
    'sha256': hashlib.sha256(padded).hexdigest(),
}
(out_dir / 'selector.json').write_text(json.dumps(manifest, indent=2) + '\n')
print('Built unified selector.json:', json.dumps(manifest))
PY
