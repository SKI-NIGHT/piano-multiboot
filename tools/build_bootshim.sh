#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
mkdir -p "$ROOT/build"
"${BOOTSELECT_CC:-clang}" --target=aarch64-linux-gnu -c -DFD_BASE=0xA7100000 -DFD_SIZE=0x300000 "$ROOT/vendor/sunuefi/BootShim.S" -o "$ROOT/build/bootshim.o"
"${BOOTSELECT_OBJCOPY:-llvm-objcopy}" -O binary "$ROOT/build/bootshim.o" "$ROOT/build/bootshim.bin"
python3 - "$ROOT/build/bootshim.bin" <<'PY'
import struct, sys
from pathlib import Path
b = Path(sys.argv[1]).read_bytes()
assert 64 <= len(b) <= 4096 and len(b) % 16 == 0
assert b[56:60] == b"ARMd"
assert struct.unpack_from("<QQ", b, 8) == (0xA7100000, 0x300000)
insn = struct.unpack_from("<I", b)[0]
assert insn & 0x9F00001F == 0x10000001
assert (((insn >> 5) & 0x7FFFF) << 2 | ((insn >> 29) & 3)) == len(b)
print("BootShim verified:", len(b), "bytes")
PY
