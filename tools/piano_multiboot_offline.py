#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Piano MultiBoot v2 — Pure-Python PC Offline BOOT Image Manager.

Strictly offline file-to-file tool (NO ADB, NO Fastboot, NO block-device I/O).
100% binary-compatible with piano-multiboot-repack & piano-multiboot-request:
  - PIANO-MULTIv2 (1024 B dynamic entry table, up to 6 OS entries)
  - PIANO-NEXTv1 v2 (8 KiB dual-page atomic target + HiddenMask + CRC32)
  - PIANO-RSTRv1 v3 (320 B lossless stock Android BOOT catalog + SHA-256)
  - PIANO-UEFIv1   (256 B self-verifying unified UEFI/AuxOS container)
  - Lossless migration from official SunUEFI SUNUEFI-SPLITv1 combined BOOT

Subcommands:
  status           Inspect a 96 MiB boot.img (stock, MultiBoot v2, or SunUEFI combined)
  install          Pack stock / MultiBoot v2 / SunUEFI combined boot.img into MultiBoot v2 image
  add              Add an OS/UEFI entry to a MultiBoot v2 image
  remove           Remove a secondary entry (1..5) and reclaim BOOT space
  upgrade          Replace an existing entry's UEFI/AuxOS payload in place
  rename           Change an existing secondary entry's name/icon/accent
  windows-direct   Configure AuxiliaryOS Windows direct-boot policy in place
  switch           Update PIANO-NEXTv1 v2 target and/or menu HiddenMask (8 KiB)
  restore          Losslessly reconstruct exact 96 MiB stock Android boot.img
  inspect-uefi     Inspect a .uefi / SunUEFI boot.img / AuxiliaryOS .img / BootShim UEFI file
  pack-uefi        Convert a supported file into a PIANO-UEFIv1 .uefi
  extract-entries  Export embedded PIANO-UEFIv1 payloads + entries.conf from boot.img
"""

from __future__ import annotations

import argparse
import gzip
import hashlib
import json
import os
import re
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
import zlib
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Sequence, Tuple

# ============================================================================
# Binary Protocol Constants (exact 1:1 parity with BootSelect.h & repack.c)
# ============================================================================
PAGE = 4096
BOOT_BYTES = 96 * 1024 * 1024
META_SIZE = 1024
ENTRY_SIZE = 128
MAX_ENTRIES = 6
CATALOG_HEADER = 320
CATALOG_LIMIT = 2 * 1024 * 1024
MAX_SELECTOR = 128 * 1024
AVB_RESERVE_BYTES = 69632

UEFI_HDR_SIZE = 256
UEFI_FD_3MB = 3 * 1024 * 1024

SUN_CAT_HEADER = 320

MULTIV2_MAGIC = b"PIANO-MULTIv2\0\0\0"
CATALOG_MAGIC = b"PIANO-RSTRv1\0\0\0\0"
REQUEST_MAGIC = b"PIANO-NEXTv1\0\0\0\0"
SUN_SPLIT_MAGIC = b"SUNUEFI-SPLITv1\0"
SUN_RSTR_MAGIC = b"SUNUEFI-RSTRv1\0\0"
UEFI_MAGIC = b"PIANO-UEFIv1\0\0\0\0"
APP_MAGIC = b"SUNUEFI-APPv1\0\0\0"

KIND_NONE = 0
KIND_ANDROID = 1
KIND_UEFI_SUNUEFI = 2
KIND_UEFI_RAW = 3
KIND_AUXOS = 4

ICON_ANDROID = 0
ICON_LINUX = 1
ICON_MACOS = 2
ICON_WINDOWS = 3
ICON_UEFI = 4

EF_PRESENT = 1 << 0
EF_HIDDEN = 1 << 1
EF_ZERO_X0 = 1 << 2

KIND_NAMES = {
    KIND_NONE: "none",
    KIND_ANDROID: "android",
    KIND_UEFI_SUNUEFI: "uefi_sunuefi",
    KIND_UEFI_RAW: "uefi_raw",
    KIND_AUXOS: "auxos",
}

ICON_NAMES = {
    ICON_ANDROID: "android",
    ICON_LINUX: "linux",
    ICON_MACOS: "macos",
    ICON_WINDOWS: "windows",
    ICON_UEFI: "uefi",
}

ICON_ACCENTS = {
    ICON_ANDROID: 0x3DDC84,
    ICON_LINUX: 0xF59E0B,
    ICON_MACOS: 0x60A5FA,
    ICON_WINDOWS: 0x38BDF8,
    ICON_UEFI: 0xA855F7,
}

DEFAULT_WINDOWS_MENU_SECONDS = 3

AUTOBOOT_UNIT_YAML = b"""name: autoboot-windows
type: service
timeout: infinity
description: Start Windows when AuxiliaryOS finds exactly one Windows Boot Manager
wanted-by:
  - user
  - desktop-session
after:
  - system
  - bootmgrd
before:
  - desktop-session
requires:
  - bootmgrd
conditions:
  bus-object: /kernel/window/0
  retry: 1
service:
  mode: once
  console: log
  actions:
    start:
      execute: [/bin/sh, /etc/esysmgr/piano-autoboot-windows.sh, "%u"]
"""

# AuxiliaryOS checks its startup marker before opening the menu. Seed it in
# the initramfs for zero seconds so the desktop cannot show a competing menu.
AUTOBOOT_MENU_MARKER = b"piano-autoboot-windows\n"
# bootmenu --list columns are backend, entry ID, title and detail (tab-separated).
# The entry ID names the volume containing bootmgfw.efi, usually the ESP.
AUTOBOOT_SCRIPT = br"""seconds="$1"
marker=/tmp/.bootmenu-shown
marker_owner=piano-autoboot-windows
marker_temp=""
fallback() {
    # Release only our marker. --startup claims it atomically if the
    # desktop is also trying to open its startup menu.
    if [ "$seconds" = 0 ] && [ "$(/bin/toolbox cat "$marker" 2>/dev/null)" = "$marker_owner" ]; then
        /bin/toolbox rm -f "$marker"
        if [ -n "$marker_temp" ]; then
            /bin/toolbox rm -f "$marker_temp"
        fi
        /bin/bootmenu --startup
    fi
    exit 0
}
if [ "$seconds" = 0 ] && [ ! -e "$marker" ]; then
    # Some AuxiliaryOS builds mount a new /tmp after unpacking the initramfs.
    temp=$(/bin/toolbox mktemp /tmp/piano-bootmenu.XXXXXX)
    if [ -n "$temp" ]; then
        /bin/toolbox printf '%s\n' "$marker_owner" > "$temp"
        if /bin/toolbox ln -s "$temp" "$marker" 2>/dev/null; then
            marker_temp="$temp"
        else
            /bin/toolbox rm -f "$temp"
        fi
    fi
fi
if ! entries=$(/bin/bootmenu --list); then
    fallback
fi
# AuxiliaryOS sh requires pipelines and logical lists to stay on one line.
target=$(/bin/toolbox printf '%s\n' "$entries" | /bin/toolbox grep '^UEFI	windows:.*	' | /bin/toolbox cut -f 2)
case "$target" in
    windows:|windows:*:*|*[!a-zA-Z0-9:._-]*) fallback ;;
    windows:*) ;;
    *) fallback ;;
esac
if [ "$seconds" -gt 0 ]; then
    if ! /bin/bootmenu --startup --timeout "$seconds" --default "$target"; then
        /bin/toolbox rm -f "$marker"
    fi
else
    /bin/busctl --timeout -1 call /system/bootmgr Boot "{\"id\":\"$target\"}"
    # If the EFI call returns, the loader did not leave AuxiliaryOS running
    # Windows. Offer the user the normal menu again.
    fallback
fi
exit 0
"""

SCRIPT_DIR = Path(__file__).resolve().parent
DEFAULT_PAYLOAD_CANDIDATES = [
    SCRIPT_DIR.parent / "build" / "profile-lite" / "payload",
    SCRIPT_DIR / "payload",
]


class OfflineToolError(RuntimeError):
    """Raised on any validation or format error."""


# ============================================================================
# Strict Offline File Guards & Common Helpers
# ============================================================================
def _is_forbidden_device_path(raw: str) -> bool:
    s = raw.strip()
    low = s.lower()
    if low.startswith(("/dev/", "\\\\.\\", "\\\\?\\", "//./", "//?/")):
        return True
    if low.startswith("\\\\") and not low.startswith("\\\\localhost\\"):
        # Allow normal UNC shares only if not device namespaces
        return low.startswith(("\\\\.\\", "\\\\?\\"))
    return False


def ensure_regular_input_file(path_str: str, max_bytes: int = 128 * 1024 * 1024) -> Path:
    if _is_forbidden_device_path(path_str):
        raise OfflineToolError(f"Offline-only tool refuses device path: {path_str}")
    p = Path(path_str)
    if not p.exists():
        raise OfflineToolError(f"Input file not found: {p}")
    st = p.stat()
    if not stat.S_ISREG(st.st_mode):
        raise OfflineToolError(f"Offline-only tool accepts regular files only: {p}")
    if st.st_size <= 0 or st.st_size > max_bytes:
        raise OfflineToolError(f"File size out of bounds ({st.st_size} bytes): {p}")
    return p


def ensure_safe_output_path(out_str: str, forbid_inputs: Sequence[Path] = ()) -> Path:
    if _is_forbidden_device_path(out_str):
        raise OfflineToolError(f"Offline-only tool refuses device output path: {out_str}")
    out = Path(out_str)
    if out.exists():
        st = out.stat()
        if not stat.S_ISREG(st.st_mode):
            raise OfflineToolError(f"Output path is not a regular file: {out}")
    resolved_out = out.resolve()
    for inp in forbid_inputs:
        if resolved_out == inp.resolve():
            raise OfflineToolError(
                f"Refusing to overwrite input image in place ({out}); please specify a distinct --output file."
            )
    return out


def write_file_verified(out_path: Path, data: bytes) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    fd, tmp_name = tempfile.mkstemp(prefix=".piano_mb_", suffix=".tmp", dir=str(out_path.parent))
    tmp_path = Path(tmp_name)
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        rb = tmp_path.read_bytes()
        if len(rb) != len(data) or rb != data:
            raise OfflineToolError(f"Output readback verification failed for {out_path}")
        os.replace(tmp_path, out_path)
    except Exception:
        try:
            tmp_path.unlink(missing_ok=True)
        except OSError:
            pass
        raise


def align_to(n: int, u: int) -> int:
    return (n + u - 1) & ~(u - 1)


def sha256_bytes(data: bytes | memoryview) -> bytes:
    return hashlib.sha256(data).digest()


def sha256_hex(data: bytes | memoryview) -> str:
    return hashlib.sha256(data).hexdigest()


def fmt_size(b: int) -> str:
    if b >= 1048576:
        return f"{b / 1048576.0:.2f} MiB"
    return f"{b / 1024.0:.1f} KiB"


def parse_icon(s: Optional[str], default: int) -> int:
    if not s:
        return default
    low = s.strip().lower()
    mapping = {
        "android": ICON_ANDROID, "0": ICON_ANDROID,
        "linux": ICON_LINUX, "1": ICON_LINUX,
        "macos": ICON_MACOS, "2": ICON_MACOS,
        "windows": ICON_WINDOWS, "3": ICON_WINDOWS,
        "uefi": ICON_UEFI, "4": ICON_UEFI,
    }
    if low in mapping:
        return mapping[low]
    raise OfflineToolError(f"Unsupported icon '{s}' (allowed: linux, macos, windows, uefi)")


def parse_accent_hex(s: Optional[str]) -> int:
    if not s:
        return 0
    t = s.strip().lstrip("#")
    if len(t) != 6 or any(c not in "0123456789abcdefABCDEF" for c in t):
        raise OfflineToolError(f"Invalid accent RGB hex '{s}' (expected 6 hex digits, e.g. 38BDF8)")
    return int(t, 16)


# ============================================================================
# Canonical Entry Name Validation (100% identical to WebUI / manager.sh / C)
# ============================================================================
_ALLOWED_NAME_RE = re.compile(r"^[A-Z0-9 _.+-]+$")


def sanitize_name(raw: Optional[str], fallback: str = "UEFI") -> str:
    out: List[str] = []
    last_sp = True
    for ch in (raw or ""):
        o = ord(ch)
        if 97 <= o <= 122:
            ch = chr(o - 32)
        if ("A" <= ch <= "Z") or ("0" <= ch <= "9") or ch in "-_.+":
            out.append(ch)
            last_sp = False
        elif ch == " " and not last_sp:
            out.append(" ")
            last_sp = True
        if len(out) >= 15:
            break
    s = "".join(out).rstrip(" ")
    if not s:
        s = fallback[:15] if fallback else "UEFI"
    return s


def validate_entry_name(raw: str) -> str:
    if raw is None:
        raise OfflineToolError("Entry name cannot be empty.")
    s = re.sub(r" +", " ", raw.strip())
    if not s:
        raise OfflineToolError("Entry name cannot be empty.")
    upper = s.upper()
    if not _ALLOWED_NAME_RE.match(upper):
        raise OfflineToolError(
            f"Invalid entry name '{raw}': allowed 1..15 ASCII chars [A-Z 0-9 space - _ . +] only."
        )
    if not any(("A" <= c <= "Z") or ("0" <= c <= "9") for c in upper):
        raise OfflineToolError(f"Invalid entry name '{raw}': must contain at least one letter or digit.")
    if len(upper) > 15:
        raise OfflineToolError(f"Invalid entry name '{raw}': exceeds 15 ASCII characters.")
    if upper == "ANDROID":
        raise OfflineToolError("Entry name 'ANDROID' is reserved for stock Android Entry 0.")
    return upper


# ============================================================================
# PIANO-NEXTv1 v2 Atomic Request Pages (8 KiB dual ping-pong + IEEE CRC32)
# ============================================================================
def request_crc32(record: bytes | bytearray) -> int:
    buf = bytearray(record[:64])
    buf[36:40] = b"\x00\x00\x00\x00"
    return zlib.crc32(buf) & 0xFFFFFFFF


BOOT_TIMEOUT_DEFAULT_SEC = 5
BOOT_TIMEOUT_MAX_SEC = 60

REQ_FLAG_USB_CHARGER = 1 << 0
REQ_FLAG_TIMEOUT_SET = 1 << 1
REQ_TIMEOUT_SHIFT = 8
REQ_TIMEOUT_MASK = 0xFF << REQ_TIMEOUT_SHIFT
REQ_FLAG_MASK = REQ_FLAG_USB_CHARGER | REQ_FLAG_TIMEOUT_SET | REQ_TIMEOUT_MASK


def request_flags_valid(rflags: int) -> bool:
    if rflags & ~REQ_FLAG_MASK:
        return False
    if rflags & REQ_FLAG_TIMEOUT_SET:
        sec = (rflags & REQ_TIMEOUT_MASK) >> REQ_TIMEOUT_SHIFT
        return sec <= BOOT_TIMEOUT_MAX_SEC
    return (rflags & REQ_TIMEOUT_MASK) == 0


def request_default_entry(target: int, entry_count: int = MAX_ENTRIES) -> int:
    max_t = entry_count if 1 <= entry_count <= MAX_ENTRIES else MAX_ENTRIES
    if 1 <= target <= max_t:
        return target - 1
    return 0


def request_timeout_sec(target: int, rflags: int) -> int:
    if rflags & REQ_FLAG_TIMEOUT_SET:
        sec = (rflags & REQ_TIMEOUT_MASK) >> REQ_TIMEOUT_SHIFT
        return sec if sec <= BOOT_TIMEOUT_MAX_SEC else BOOT_TIMEOUT_DEFAULT_SEC
    return BOOT_TIMEOUT_DEFAULT_SEC if target == 0 else 0


def normalize_boot_request(default_entry: int, timeout_sec: int, base_flags: int) -> Tuple[int, int]:
    clean_base = base_flags & REQ_FLAG_USB_CHARGER
    if timeout_sec < 0 or timeout_sec > BOOT_TIMEOUT_MAX_SEC:
        timeout_sec = BOOT_TIMEOUT_DEFAULT_SEC
    if timeout_sec == 0:
        return (default_entry + 1, clean_base)
    if default_entry == 0 and timeout_sec == BOOT_TIMEOUT_DEFAULT_SEC:
        return (0, clean_base)
    return (default_entry + 1, clean_base | REQ_FLAG_TIMEOUT_SET | ((timeout_sec << REQ_TIMEOUT_SHIFT) & REQ_TIMEOUT_MASK))


def _parse_one_request_page(page: bytes, generation: bytes, entry_count: int) -> Optional[Tuple[int, int, int, int]]:
    if len(page) < 64 or not any(generation):
        return None
    if page[0:16] != REQUEST_MAGIC or page[40:56] != generation:
        return None
    ver, rec_sz, seq, target, stored_crc = struct.unpack_from("<IIQII", page, 16)
    if ver not in (1, 2, 3) or rec_sz != 64 or target > entry_count:
        return None
    if stored_crc != request_crc32(page):
        return None
    if ver == 1:
        if any(page[56:64]):
            return None
        hmask = 0
        rflags = 0
    elif ver == 2:
        hmask, rsv = struct.unpack_from("<II", page, 56)
        if rsv != 0:
            return None
        hmask &= ~1
        rflags = 0
    else:
        hmask, rflags = struct.unpack_from("<II", page, 56)
        if not request_flags_valid(rflags):
            return None
        hmask &= ~1
    if seq == 0 and (target != 0 or hmask != 0 or rflags != 0):
        return None
    return (seq, target, hmask & ((1 << entry_count) - 1), rflags & REQ_FLAG_MASK)


def read_request_pages(pages: bytes, generation: bytes, entry_count: int = MAX_ENTRIES) -> Tuple[int, int, int, int, int]:
    """Returns (sequence, target, hidden_mask, request_flags, active_page_index)."""
    if not 1 <= entry_count <= MAX_ENTRIES:
        return (0, 0, 0, 0, -1)
    p0 = _parse_one_request_page(pages[0:PAGE], generation, entry_count)
    p1 = _parse_one_request_page(pages[PAGE : 2 * PAGE], generation, entry_count)
    if p0 is None and p1 is None:
        return (0, 0, 0, 0, -1)
    if p0 is None:
        return (p1[0], p1[1], p1[2], p1[3], 1)  # type: ignore[index]
    if p1 is None:
        return (p0[0], p0[1], p0[2], p0[3], 0)
    if p0[0] == p1[0]:
        if p0[1] != p1[1] or p0[2] != p1[2] or p0[3] != p1[3]:
            return (0, 0, 0, 0, -1)
        return (p0[0], p0[1], p0[2], p0[3], 0)
    return (p1[0], p1[1], p1[2], p1[3], 1) if p1[0] > p0[0] else (p0[0], p0[1], p0[2], p0[3], 0)


def make_request_page_v2(generation: bytes, seq: int, target: int, hidden_mask: int, request_flags: int = 0) -> bytes:
    rf = request_flags & REQ_FLAG_MASK
    page = bytearray(PAGE)
    page[0:16] = REQUEST_MAGIC
    struct.pack_into("<IIQI", page, 16, 3 if rf else 2, 64, seq, target)
    page[40:56] = generation[:16]
    struct.pack_into("<II", page, 56, hidden_mask & ~1, rf)
    struct.pack_into("<I", page, 36, request_crc32(page))
    return bytes(page)


# ============================================================================
# LZ4 Frame Encoder (for AuxiliaryOS raw .img import; auto-uses lz4 or pure-Py)
# ============================================================================
def _lz4_compress_block_pure(src: bytes) -> bytes:
    """Fast pure-Python LZ4 raw block compressor (spec-compliant, zero deps)."""
    n = len(src)
    if n < 13:
        return b""
    out = bytearray()
    htab = [-1] * 4096
    anchor = 0
    i = 0
    mflimit = n - 12
    mv = memoryview(src)

    while i < mflimit:
        v = (src[i] | (src[i + 1] << 8) | (src[i + 2] << 16) | (src[i + 3] << 24))
        h = ((v * 2654435761) & 0xFFFFFFFF) >> 20
        ref = htab[h]
        htab[h] = i
        if ref < 0 or (i - ref) > 65535 or mv[ref : ref + 4] != mv[i : i + 4]:
            i += 1
            continue

        # Found a match >= 4 bytes
        lit_len = i - anchor
        mlen = 4
        max_m = n - 5 - i
        while mlen < max_m and src[ref + mlen] == src[i + mlen]:
            mlen += 1

        token = (min(lit_len, 15) << 4) | min(mlen - 4, 15)
        out.append(token)
        if lit_len >= 15:
            rem = lit_len - 15
            while rem >= 255:
                out.append(255)
                rem -= 255
            out.append(rem)
        if lit_len:
            out.extend(mv[anchor:i])
        offset = i - ref
        out.append(offset & 0xFF)
        out.append((offset >> 8) & 0xFF)
        if mlen - 4 >= 15:
            rem = (mlen - 4) - 15
            while rem >= 255:
                out.append(255)
                rem -= 255
            out.append(rem)

        i += mlen
        anchor = i

    # Trailing literals
    lit_len = n - anchor
    out.append(min(lit_len, 15) << 4)
    if lit_len >= 15:
        rem = lit_len - 15
        while rem >= 255:
            out.append(255)
            rem -= 255
        out.append(rem)
    out.extend(mv[anchor:n])
    return bytes(out)


def _xxh32_header_checksum(flg: int, bd: int) -> int:
    """XXH32(bytes([flg, bd]), seed=0) >> 8 & 0xFF for standard 2-byte LZ4 frame header."""
    p1 = 2654435761
    p2 = 2246822519
    p3 = 3266489917
    p4 = 668265263
    p5 = 374761393
    h = (p5 + 2) & 0xFFFFFFFF
    for b in (flg, bd):
        h = (h + b * p5) & 0xFFFFFFFF
        h = (((h << 11) | (h >> 21)) & 0xFFFFFFFF) * p1 & 0xFFFFFFFF
    h ^= h >> 15
    h = (h * p2) & 0xFFFFFFFF
    h ^= h >> 13
    h = (h * p3) & 0xFFFFFFFF
    h ^= h >> 16
    return (h >> 8) & 0xFF


def lz4_frame_compress(raw: bytes, *, deterministic: bool = False) -> bytes:
    """Compress raw bytes into LZ4 Frame (B5 256 KiB blocks, no content CRC)."""
    if deterministic:
        return _lz4_frame_compress_pure(raw)
    try:
        import lz4.frame  # type: ignore[import-not-found]
        return lz4.frame.compress(
            raw,
            block_size=lz4.frame.BLOCKSIZE_MAX256KB,
            block_linked=False,
            content_checksum=False,
            block_checksum=False,
        )
    except Exception:
        pass

    lz4_bin = shutil.which("lz4")
    if lz4_bin:
        return subprocess.check_output([lz4_bin, "-9", "-B5", "--no-frame-crc", "-c"], input=raw)

    return _lz4_frame_compress_pure(raw)


def _lz4_frame_compress_pure(raw: bytes) -> bytes:
    flg = 0x60  # version=01, block_indep=1, block_csum=0, content_size=0, content_csum=0
    bd = 0x50   # B5 = 256 KiB max block size
    hc = _xxh32_header_checksum(flg, bd)
    out = bytearray(b"\x04\x22\x4D\x18")
    out.extend((flg, bd, hc))
    blk_sz = 256 * 1024
    for pos in range(0, len(raw), blk_sz):
        chunk = raw[pos : pos + blk_sz]
        comp = _lz4_compress_block_pure(chunk)
        if comp and len(comp) < len(chunk):
            out.extend(struct.pack("<I", len(comp)))
            out.extend(comp)
        else:
            out.extend(struct.pack("<I", len(chunk) | 0x80000000))
            out.extend(chunk)
    out.extend(b"\x00\x00\x00\x00")
    return bytes(out)


# ============================================================================
# PIANO-UEFIv1 Unified Container Parser, Inspector & Builder
# ============================================================================
@dataclass
class UefiPkgHeader:
    total_bytes: int
    kind: int
    entry_flags: int
    icon_kind: int
    accent_rgb: int
    default_name: str
    params: Tuple[int, int, int, int, int, int, int]
    pogo_rel: int
    pogo_bytes: int
    payload_sha: bytes
    file_sha: bytes


def lz4_frame_decompress(src: bytes, max_out: int = 0x10000) -> Optional[bytes]:
    """Minimal LZ4 Frame decompressor matching selector/AuxLz4.c."""
    if len(src) < 11 or struct.unpack_from("<I", src, 0)[0] != 0x184D2204:
        return None
    flg = src[4]
    if (flg & 0xC0) != 0x40:
        return None
    has_blk_crc = bool(flg & 0x10)
    pos = 6 + (8 if flg & 0x08 else 0) + (4 if flg & 0x01 else 0) + 1
    if pos + 4 > len(src):
        return None
    out = bytearray()
    while True:
        if pos + 4 > len(src):
            return None
        bh = struct.unpack_from("<I", src, pos)[0]
        pos += 4
        if bh == 0:
            break
        uncomp = bool(bh & 0x80000000)
        bsz = bh & 0x7FFFFFFF
        if pos + bsz > len(src):
            return None
        blk = src[pos : pos + bsz]
        pos += bsz
        if uncomp:
            if len(out) + bsz > max_out:
                return None
            out += blk
        else:
            s = 0
            while s < bsz:
                tok = blk[s]
                s += 1
                lit = tok >> 4
                if lit == 15:
                    while True:
                        if s >= bsz:
                            return None
                        ex = blk[s]
                        s += 1
                        lit += ex
                        if ex != 255:
                            break
                if s + lit > bsz or len(out) + lit > max_out:
                    return None
                out += blk[s : s + lit]
                s += lit
                if s >= bsz:
                    break
                if s + 2 > bsz:
                    return None
                off = blk[s] | (blk[s + 1] << 8)
                s += 2
                if off == 0 or off > len(out):
                    return None
                mlen = (tok & 0x0F) + 4
                if (tok & 0x0F) == 15:
                    while True:
                        if s >= bsz:
                            return None
                        ex = blk[s]
                        s += 1
                        mlen += ex
                        if ex != 255:
                            break
                if len(out) + mlen > max_out:
                    return None
                for _ in range(mlen):
                    out.append(out[-off])
        if has_blk_crc:
            if pos + 4 > len(src):
                return None
            pos += 4
    return bytes(out)


def validate_pogo_fw(lz4: bytes) -> bool:
    """Validate WN8030 keyboard firmware: LZ4 frame -> 64B NANO IC header + code checksum."""
    if not 64 <= len(lz4) <= 0x20000:
        return False
    raw = lz4_frame_decompress(lz4, 0x10000)
    if raw is None or len(raw) < 68 or raw[:7] != b"NANO IC":
        return False
    code_size, checksum = struct.unpack_from("<II", raw, 48)
    if code_size != len(raw) - 64 or (code_size & 3) != 0:
        return False
    return (sum(raw[64:]) & 0xFFFFFFFF) == checksum


def verify_sunuefi_app(buf: bytes) -> bool:
    if len(buf) < 128 or buf[0:16] != APP_MAGIC:
        return False
    ver, hsz = struct.unpack_from("<II", buf, 16)
    if ver != 1 or hsz != 64:
        return False
    body = struct.unpack_from("<Q", buf, 24)[0]
    if body < 64 or body != len(buf) - 64:
        return False
    return sha256_bytes(buf[64 : 64 + body]) == buf[32:64]


def app_in_region(region: bytes) -> int:
    """SUNUEFI-APPv1 at the start of a zero-padded region (e.g. fastboot ramdisk)."""
    if len(region) < 128 or region[0:16] != APP_MAGIC:
        return 0
    body = struct.unpack_from("<Q", region, 24)[0]
    if body < 64 or body > len(region) - 64:
        return 0
    n = 64 + body
    if any(region[n:]):
        return 0
    return n if verify_sunuefi_app(region[:n]) else 0


def parse_uefi_pkg(buf: bytes) -> UefiPkgHeader:
    if len(buf) < PAGE + 64 or (len(buf) & (PAGE - 1)):
        raise OfflineToolError("PIANO-UEFIv1 size is invalid (must be 4 KiB-aligned and >= 4160 B).")
    if buf[0:16] != UEFI_MAGIC:
        raise OfflineToolError("Missing PIANO-UEFIv1 magic.")
    ver, hsz, total, kind, eflags, icon, accent = struct.unpack_from("<IIQIIII", buf, 16)
    if ver != 1 or hsz != UEFI_HDR_SIZE or total != len(buf):
        raise OfflineToolError("Corrupt PIANO-UEFIv1 header dimensions.")
    raw_name = buf[48:64].split(b"\x00", 1)[0].decode("ascii", "ignore")
    def_name = sanitize_name(raw_name, "UEFI")
    p = struct.unpack_from("<7Q", buf, 64)
    pogo_rel, pogo_bytes = struct.unpack_from("<QQ", buf, 120)
    payload_sha = bytes(buf[136:168])

    def valid_range(offset: int, size: int, alignment: int = PAGE) -> bool:
        return PAGE <= offset <= len(buf) and offset % alignment == 0 and size <= len(buf) - offset

    def overlap(a: int, n: int, b: int, m: int) -> bool:
        return n > 0 and m > 0 and a < b + m and b < a + n

    first_bytes = p[1]
    if kind == KIND_UEFI_SUNUEFI:
        first_bytes += p[2]
        if (p[1] < 64 or p[2] < 0x10000 or not valid_range(p[0], first_bytes, 4) or
                p[4] < 64 or not valid_range(p[3], p[4]) or
                overlap(p[0], first_bytes, p[3], p[4]) or any(p[5:]) or
                not verify_sunuefi_app(buf[p[3] : p[3] + p[4]])):
            raise OfflineToolError("PIANO-UEFIv1 SunUEFI extents or APPv1 signature invalid.")
    elif kind == KIND_UEFI_RAW:
        if not 0x10000 <= p[1] <= 0x02000000 or not valid_range(p[0], p[1]) or any(p[2:]):
            raise OfflineToolError("PIANO-UEFIv1 raw UEFI extents invalid.")
    elif kind == KIND_AUXOS:
        if (p[1] < 64 or not 0x100000 <= p[2] <= 0x03000000 or not valid_range(p[0], p[1]) or
                not 64 <= p[4] <= 0x80000 or not valid_range(p[3], p[4]) or
                not 64 <= p[6] <= 0x100000 or not valid_range(p[5], p[6]) or
                overlap(p[0], p[1], p[3], p[4]) or overlap(p[0], p[1], p[5], p[6]) or
                overlap(p[3], p[4], p[5], p[6])):
            raise OfflineToolError("PIANO-UEFIv1 AuxOS extents invalid.")
    else:
        raise OfflineToolError(f"Unsupported PIANO-UEFIv1 kind={kind}.")

    if (not pogo_bytes and pogo_rel) or (pogo_bytes and (
            not 64 <= pogo_bytes <= 0x20000 or not valid_range(pogo_rel, pogo_bytes) or
            overlap(pogo_rel, pogo_bytes, p[0], first_bytes) or
            overlap(pogo_rel, pogo_bytes, p[3], p[4]) or
            overlap(pogo_rel, pogo_bytes, p[5], p[6]) or
            buf[pogo_rel : pogo_rel + 4] != b"\x04\x22\x4D\x18" or
            not validate_pogo_fw(buf[pogo_rel : pogo_rel + pogo_bytes]))):
        raise OfflineToolError("PIANO-UEFIv1 embedded Pogo LZ4 invalid.")

    if sha256_bytes(buf[PAGE:]) != payload_sha:
        raise OfflineToolError("PIANO-UEFIv1 payload SHA-256 verification failed.")

    return UefiPkgHeader(
        total_bytes=total,
        kind=kind,
        entry_flags=eflags,
        icon_kind=icon,
        accent_rgb=accent & 0xFFFFFF,
        default_name=def_name,
        params=p,
        pogo_rel=pogo_rel,
        pogo_bytes=pogo_bytes,
        payload_sha=payload_sha,
        file_sha=sha256_bytes(buf),
    )


def write_uefi_pkg_header(
    buf: bytearray,
    kind: int,
    flags: int,
    icon: int,
    accent: int,
    name: str,
    params: Tuple[int, int, int, int, int, int, int],
    pogo_rel: int,
    pogo_bytes: int,
) -> bytes:
    total = len(buf)
    payload_sha = sha256_bytes(memoryview(buf)[PAGE:total])
    hdr = bytearray(UEFI_HDR_SIZE)
    hdr[0:16] = UEFI_MAGIC
    struct.pack_into("<IIQIIII", hdr, 16, 1, UEFI_HDR_SIZE, total, kind, flags | EF_PRESENT, icon, accent & 0xFFFFFF)
    nb = sanitize_name(name, "UEFI").encode("ascii")[:15]
    hdr[48 : 48 + len(nb)] = nb
    struct.pack_into("<9Q", hdr, 64, *params, pogo_rel, pogo_bytes)
    hdr[136:168] = payload_sha
    buf[0:UEFI_HDR_SIZE] = hdr
    return payload_sha


def _cpio_newc_entry(name: str, mode: int, data: bytes, ino: int) -> bytes:
    name_b = name.encode("utf-8") + b"\x00"
    nlink = 2 if (mode & 0o170000) == 0o040000 else 1
    hdr = (
        f"070701{ino:08X}{mode:08X}0000000000000000{nlink:08X}00000000"
        f"{len(data):08X}00000000000000000000000000000000{len(name_b):08X}00000000"
    ).encode("ascii")
    out = bytearray(hdr) + name_b
    while len(out) & 3:
        out.append(0)
    out += data
    while len(out) & 3:
        out.append(0)
    return bytes(out)


AUX_AUTOBOOT_DIRS = ("etc", "etc/esysmgr", "etc/esysmgr/units")
AUX_AUTOBOOT_SCRIPT_PATH = "etc/esysmgr/piano-autoboot-windows.sh"
AUX_AUTOBOOT_UNIT_PATH = "etc/esysmgr/units/autoboot-windows.yaml"
AUX_AUTOBOOT_MARKER_PATH = "tmp/.bootmenu-shown"


def rewrite_aux_autoboot(initrd: bytes, seconds: int) -> bytes:
    """Use -1 to disable the managed service, or 0..60 for its menu delay."""
    if not -1 <= seconds <= 60:
        raise OfflineToolError("Invalid Windows menu time.")
    pos = 0
    max_ino = 0x200000
    present = set()
    kept = bytearray()
    while pos + 110 <= len(initrd) and initrd[pos : pos + 6] in (b"070701", b"070702"):
        try:
            ino = int(initrd[pos + 6 : pos + 14], 16)
            size = int(initrd[pos + 54 : pos + 62], 16)
            namesize = int(initrd[pos + 94 : pos + 102], 16)
        except ValueError as exc:
            raise OfflineToolError("Invalid AuxiliaryOS initramfs CPIO header.") from exc
        name_end = pos + 110 + namesize
        data_off = align_to(name_end, 4)
        nxt = align_to(data_off + size, 4)
        if namesize < 1 or nxt > len(initrd) or initrd[name_end - 1] != 0:
            raise OfflineToolError("Invalid AuxiliaryOS initramfs CPIO entry.")
        name = initrd[pos + 110 : name_end - 1].decode("utf8", "replace")
        if name.startswith("./"):
            name = name[2:]
        if name == "TRAILER!!!":
            if any(initrd[nxt:]):
                raise OfflineToolError("Additional data after the AuxiliaryOS initramfs CPIO archive.")
            break
        owned_marker = (name == AUX_AUTOBOOT_MARKER_PATH and
                        initrd[data_off:data_off + size] == AUTOBOOT_MENU_MARKER)
        if name not in (AUX_AUTOBOOT_UNIT_PATH, AUX_AUTOBOOT_SCRIPT_PATH) and not owned_marker:
            kept += initrd[pos:nxt]
            present.add(name)
            max_ino = max(max_ino, ino)
        pos = nxt
    else:
        raise OfflineToolError("Could not locate TRAILER!!! in AuxiliaryOS initramfs.")
    if seconds < 0 and len(kept) == pos:
        return initrd
    if seconds >= 0:
        items = [(name, 0o040755, b"") for name in AUX_AUTOBOOT_DIRS if name not in present]
        items += [
            (AUX_AUTOBOOT_SCRIPT_PATH, 0o100644, AUTOBOOT_SCRIPT),
            (AUX_AUTOBOOT_UNIT_PATH, 0o100644, AUTOBOOT_UNIT_YAML % seconds),
        ]
        if seconds == 0 and AUX_AUTOBOOT_MARKER_PATH not in present:
            if "tmp" not in present:
                items.append(("tmp", 0o041777, b""))
            items.append((AUX_AUTOBOOT_MARKER_PATH, 0o100644, AUTOBOOT_MENU_MARKER))
        if max_ino > 0xFFFFFFFF - len(items):
            raise OfflineToolError("AuxiliaryOS initramfs inode number is too large.")
        for ino, (name, mode, data) in enumerate(items, start=max_ino + 1):
            kept += _cpio_newc_entry(name, mode, data, ino)
    kept += _cpio_newc_entry("TRAILER!!!", 0, b"", 0)
    total = align_to(max(len(kept), 4096), 512)
    if total > 0x100000:
        raise OfflineToolError("AuxiliaryOS initramfs exceeds the Selector's 1 MiB limit.")
    return bytes(kept).ljust(total, b"\0")


def ensure_direct_windows_initrd(initrd: bytes) -> bytes:
    if AUX_AUTOBOOT_UNIT_PATH.encode() in initrd:
        return initrd
    return rewrite_aux_autoboot(initrd, DEFAULT_WINDOWS_MENU_SECONDS)


def effective_windows_menu(direct: Optional[bool], seconds: Optional[int]) -> Optional[int]:
    if seconds is not None and not 0 <= seconds <= 60:
        raise OfflineToolError("Windows menu time must be between 0 and 60 seconds.")
    if direct is False:
        return -1
    if seconds is not None:
        return seconds
    return DEFAULT_WINDOWS_MENU_SECONDS if direct else None


def pack_aux_components(k_lz4: bytes, k_raw_size: int, dtb: bytes, initrd: bytes, pogo: bytes,
                        name: str, icon: int, accent: int, flags: int = EF_PRESENT) -> bytes:
    k_off = PAGE
    d_off = align_to(k_off + len(k_lz4), PAGE)
    i_off = align_to(d_off + len(dtb), PAGE)
    p_off = align_to(i_off + len(initrd), PAGE) if pogo else 0
    total = align_to(p_off + len(pogo) if pogo else i_off + len(initrd), PAGE)
    buf = bytearray(total)
    buf[k_off:k_off + len(k_lz4)] = k_lz4
    buf[d_off:d_off + len(dtb)] = dtb
    buf[i_off:i_off + len(initrd)] = initrd
    if pogo:
        buf[p_off:p_off + len(pogo)] = pogo
    write_uefi_pkg_header(buf, KIND_AUXOS, flags, icon, accent, name,
                          (k_off, len(k_lz4), k_raw_size, d_off, len(dtb), i_off, len(initrd)),
                          p_off, len(pogo))
    return bytes(buf)


def aux_autoboot_status(initrd: bytes) -> dict:
    has_auto = AUX_AUTOBOOT_UNIT_PATH.encode() in initrd
    match = re.search(rb'/etc/esysmgr/piano-autoboot-windows\.sh, "([0-9]{1,2})"\]', initrd)
    return {"has_autoboot": has_auto, "windows_menu_seconds": int(match[1]) if has_auto and match else None}


GZIP_CAP = 64 * 1024 * 1024
RAW_UEFI_MAX = 0x02000000


def _inflate_single_gzip(data: bytes, max_bytes: int = GZIP_CAP) -> Optional[bytes]:
    """Decompress a single RFC 1952 gzip member; ignore any trailing data (e.g. appended DTB)."""
    if len(data) < 18 or data[:3] != b"\x1f\x8b\x08":
        return None
    try:
        dec = zlib.decompressobj(16 + zlib.MAX_WBITS)
        out = dec.decompress(data, max_bytes + 1)
        out += dec.flush()
    except zlib.error:
        return None
    if not dec.eof or len(out) > max_bytes:
        return None
    return out


def _fv_header_valid(buf: bytes, fv: int) -> Optional[int]:
    """Validate EFI_FIRMWARE_VOLUME_HEADER at offset fv ('_FVH' at fv + 0x28). Returns FvLength."""
    if fv < 64 or fv > PAGE or (fv & 3) or len(buf) - fv < 0x48:
        return None
    h = memoryview(buf)[fv:]
    if bytes(h[0x28:0x2C]) != b"_FVH":
        return None
    flen = struct.unpack_from("<Q", h, 0x20)[0]
    hlen = struct.unpack_from("<H", h, 0x30)[0]
    if h[0x37] != 2 or hlen < 0x48 or (hlen & 1) or hlen > 0x1000 or hlen > len(buf) - fv:
        return None
    if flen < hlen or flen > len(buf) - fv:
        return None
    words = struct.unpack_from(f"<{hlen // 2}H", h, 0)
    if sum(words) & 0xFFFF:
        return None
    return flen


def _find_bootshim_fv(buf: bytes) -> Optional[Tuple[int, int]]:
    """Return (shim_bytes, fv_len) for a BootShim + UEFI FD payload, or None."""
    if len(buf) < 0x20000:
        return None
    lim = min(len(buf), 65536)
    pos = buf.find(b"_FVH", 0x68, lim)
    while pos != -1:
        fv = pos - 0x28
        flen = _fv_header_valid(buf, fv)
        if flen is not None:
            if struct.unpack_from("<I", buf, 0)[0] == 0 and struct.unpack_from("<I", buf, 4)[0] == 0:
                return None
            return fv, flen
        pos = buf.find(b"_FVH", pos + 1, lim)
    return None


def _is_unixnu(buf: bytes, shim: int, fv_len: int) -> bool:
    """UniXNU: fingerprinted 192-byte shim, or appended Apple DTB after the FD."""
    if shim == 192 and struct.unpack_from("<II", buf, 0) == (0x10000601, 0x1400000F):
        return True
    start = shim + fv_len
    if start >= len(buf):
        return False
    pos = buf.find(b"\xd0\x0d\xfe\xed", start)
    if pos == -1 or len(buf) - pos < 0x40:
        return False
    ts = struct.unpack_from(">I", buf, pos + 4)[0]
    if ts < 0x40 or ts > len(buf) - pos:
        return False
    return b"apple," in buf[pos : pos + ts]


def _parse_android(raw: bytes) -> Optional[Tuple[int, int, int, int, int]]:
    """Parse ANDROID! header v0..v4 -> (hver, k_off, k_len, r_off, r_len) or None."""
    if len(raw) < 2 * PAGE or raw[:8] != b"ANDROID!":
        return None
    hver = struct.unpack_from("<I", raw, 40)[0]
    ks = struct.unpack_from("<I", raw, 8)[0]
    if hver <= 2:
        page = struct.unpack_from("<I", raw, 36)[0]
        rs = struct.unpack_from("<I", raw, 16)[0]
        if page < 2048 or page > 16384 or (page & (page - 1)):
            return None
    elif hver <= 4:
        page = PAGE
        rs = struct.unpack_from("<I", raw, 12)[0]
    else:
        return None
    ko = page
    ro = page + align_to(ks, page)
    if ks == 0 or ko + ks > len(raw) or ro > len(raw) or rs > len(raw) - ro:
        return None
    return hver, ko, ks, ro, rs


def _parse_auxos_img(raw: bytes) -> Tuple[bytes, bytes, bytes, bool]:
    """Returns (kernel_raw, dtb, initrd, has_autoboot)."""
    if len(raw) < 4096 or raw[0:8] != b"ANDROID!":
        raise OfflineToolError("AuxiliaryOS image missing ANDROID! magic.")
    ksize, _, rsize, _, _, _, _, psize, hver = struct.unpack_from("<9I", raw, 8)
    if hver not in (0, 1, 2) or psize not in (2048, 4096):
        raise OfflineToolError(f"Unsupported AuxiliaryOS header v{hver} page={psize}.")
    r_off = psize + align_to(ksize, psize)
    if ksize < 1024 or rsize < 110 or rsize > 1024 * 1024 or psize + ksize > len(raw) or r_off + rsize > len(raw):
        raise OfflineToolError("Invalid or truncated AuxiliaryOS kernel/ramdisk bounds.")
    k_region = raw[psize : psize + ksize]
    if k_region[:3] != b"\x1f\x8b\x08":
        raise OfflineToolError("AuxiliaryOS kernel is not gzip-compressed.")
    dtb = None
    dtb_off = None
    for m in re.finditer(b"\xd0\x0d\xfe\xed", k_region):
        off = m.start()
        if off + 40 > len(k_region):
            continue
        tsize = struct.unpack_from(">I", k_region, off + 4)[0]
        if 4096 <= tsize <= 512 * 1024 and off + tsize == len(k_region):
            dtb = k_region[off : off + tsize]
            dtb_off = off
            break
    if dtb is None or dtb_off is None:
        raise OfflineToolError("Could not locate appended DTB in AuxiliaryOS kernel.")
    dtb_low = dtb.lower()
    if b"piano" not in dtb_low and b"sm8750" not in dtb_low:
        raise OfflineToolError("Appended DTB is not for Xiaomi Pad 8 Pro (piano / sm8750).")
    kernel_raw = _inflate_single_gzip(k_region[:dtb_off], 48 * 1024 * 1024)
    if kernel_raw is None or len(kernel_raw) < 64 or kernel_raw[56:60] != b"ARMd":
        raise OfflineToolError("Decompressed AuxiliaryOS kernel gzip or ARMd magic check failed.")
    initrd = raw[r_off : r_off + rsize]
    if not initrd.startswith((b"070701", b"070702")) or b"TRAILER!!!" not in initrd:
        raise OfflineToolError("AuxiliaryOS ramdisk is not a valid newc cpio.")
    has_ab = b"etc/esysmgr/units/autoboot-windows.yaml" in initrd
    return kernel_raw, dtb, initrd, has_ab


def inspect_sunuefi_split(raw: bytes) -> Tuple[Optional[Tuple[int, int, int, int, int, int]], str]:
    """Locates SUNUEFI-SPLITv1 inside an official combined boot.img.

    Returns ((shim_off, shim_bytes, fd_off, fd_bytes, app_off, app_bytes), "") with
    image-relative offsets, or (None, error).
    """
    if len(raw) < 2 * PAGE or raw[0:8] != b"ANDROID!":
        return None, "not an ANDROID! boot image"
    kbytes = struct.unpack_from("<I", raw, 8)[0]
    if kbytes >= 2 * PAGE and PAGE + kbytes <= len(raw):
        k = memoryview(raw)[PAGE : PAGE + kbytes]
        b = struct.unpack_from("<I", k, 4)[0]
        if (b >> 26) == 5:
            disp = b & 0x3FFFFFF
            if disp & 0x2000000:
                disp -= 0x4000000
            sel = 4 + disp * 4
            if 2 * PAGE <= sel < kbytes:
                scan = min(kbytes - sel, 131072)
                for i in range(0, scan - 128 + 1, 4):
                    m = k[sel + i : sel + i + 128]
                    if bytes(m[0:16]) != SUN_SPLIT_MAGIC or struct.unpack_from("<II", m, 16) != (1, 128):
                        continue
                    soff, sbytes, fbytes, aoff, abytes = struct.unpack_from("<5Q", m, 48)
                    if (64 <= sbytes <= PAGE and fbytes >= 0x10000 and
                            soff <= kbytes and sbytes + fbytes <= kbytes - soff and
                            aoff <= kbytes and abytes <= kbytes - aoff and
                            verify_sunuefi_app(bytes(k[aoff : aoff + abytes]))):
                        return (PAGE + soff, sbytes, PAGE + soff + sbytes, fbytes, PAGE + aoff, abytes), ""
                    return None, "SUNUEFI-SPLITv1 extents or SUNUEFI-APPv1 integrity invalid"
    return None, "ANDROID! boot.img does not contain a SUNUEFI-SPLITv1 descriptor"


UNSUPPORTED_IMPORT_MSG = (
    "unsupported file (expected: 1) PIANO-UEFIv1 .uefi, 2) official SunUEFI boot.img or "
    "SunUEFI-UEFI-Fastboot.img, 3) AuxiliaryOS .img, 4) UEFI image with its own BootShim, "
    "raw or ANDROID!-wrapped)"
)


def _detect_uefi(raw: bytes) -> Tuple[dict, dict]:
    """Unified 4-format detector matching android-tools/uefi_pkg.h up_detect()."""
    res = {
        "valid": False,
        "source_format": "",
        "kind": "none",
        "suggested_name": "UEFI",
        "suggested_icon": "uefi",
        "suggested_accent": "#a855f7",
        "has_fvh": False,
        "has_fdt": False,
        "has_autoboot": False,
        "file_bytes": len(raw),
        "payload_bytes": 0,
        "pogo_bytes": 0,
        "sha256": sha256_hex(raw),
        "error": "",
    }
    parts: dict = {}
    if len(raw) < 64:
        res["error"] = "File too small."
        return res, parts

    # 1. Native PIANO-UEFIv1
    if len(raw) >= PAGE + 64 and raw[0:16] == UEFI_MAGIC:
        try:
            h = parse_uefi_pkg(raw)
        except OfflineToolError as exc:
            res["error"] = str(exc)
            return res, parts
        res.update(
            valid=True,
            source_format="piano_uefi",
            kind=KIND_NAMES[h.kind],
            suggested_name=h.default_name,
            suggested_icon=ICON_NAMES.get(h.icon_kind, "uefi"),
            suggested_accent=f"#{h.accent_rgb:06x}",
            payload_bytes=h.total_bytes,
            pogo_bytes=h.pogo_bytes,
        )
        if h.kind == KIND_AUXOS:
            i, il = h.params[5:]
            res.update(aux_autoboot_status(raw[i:i + il]))
        return res, parts

    # 2. ANDROID! boot images
    andr = _parse_android(raw)
    if andr is not None:
        hver, k_off, k_len, r_off, r_len = andr
        if hver >= 3:
            split, _ = inspect_sunuefi_split(raw)
            if split:
                s_off, s_n, f_off, f_n, a_off, a_n = split
                res.update(
                    valid=True, source_format="sunuefi_boot_img", kind="uefi_sunuefi",
                    suggested_name="LINUX", suggested_icon="linux", suggested_accent="#f59e0b",
                    payload_bytes=s_n + f_n + a_n,
                )
                parts = {"shim": raw[s_off : s_off + s_n], "fd": raw[f_off : f_off + f_n],
                         "app": raw[a_off : a_off + a_n]}
                return res, parts
        if hver <= 2 and r_len >= 110 and raw[r_off : r_off + 6] in (b"070701", b"070702"):
            try:
                kraw, dtb, initrd, _ = _parse_auxos_img(raw)
            except OfflineToolError as exc:
                res["error"] = f"{exc}; {UNSUPPORTED_IMPORT_MSG}"
                return res, parts
            res.update(
                valid=True, source_format="auxos_img", kind="auxos",
                suggested_name="WINDOWS", suggested_icon="windows", suggested_accent="#38bdf8",
                **aux_autoboot_status(initrd),
                payload_bytes=len(kraw) + len(dtb) + len(initrd),
            )
            parts = {"aux": (kraw, dtb, initrd)}
            return res, parts

        k_seg = raw[k_off : k_off + k_len]
        if k_len >= 18 and k_seg[:3] == b"\x1f\x8b\x08":
            kp = _inflate_single_gzip(k_seg)
            if kp is None:
                res["error"] = f"ANDROID! kernel gzip stream is corrupt; {UNSUPPORTED_IMPORT_MSG}"
                return res, parts
        else:
            kp = k_seg

        fv_hit = _find_bootshim_fv(kp)
        if fv_hit is not None:
            shim_n, _ = fv_hit
            res["has_fvh"] = True
            r_seg = raw[r_off : r_off + r_len]
            if r_len >= 16 and r_seg[:16] == APP_MAGIC:
                app_n = app_in_region(r_seg)
                if not app_n:
                    res["error"] = "SunUEFI fastboot ramdisk has invalid SUNUEFI-APPv1 header, SHA-256, or non-zero padding"
                    return res, parts
                if len(kp) - shim_n != UEFI_FD_3MB:
                    res["error"] = "SunUEFI fastboot image kernel must hold BootShim + 3 MiB FD"
                    return res, parts
                res.update(
                    valid=True, source_format="sunuefi_fastboot_img", kind="uefi_sunuefi",
                    suggested_name="LINUX", suggested_icon="linux", suggested_accent="#f59e0b",
                    payload_bytes=len(kp) + app_n,
                )
                parts = {"shim": kp[:shim_n], "fd": kp[shim_n:], "app": r_seg[:app_n]}
                return res, parts
            if len(kp) > RAW_UEFI_MAX:
                res["error"] = "UEFI payload exceeds 32 MiB"
                return res, parts
            # Never ZERO_X0: x0 keeps the ABL FDT for ANDROID!-wrapped UEFI images.
            res.update(
                valid=True, source_format="android_uefi_img", kind="uefi_raw",
                suggested_name="UEFI", suggested_icon="uefi", suggested_accent="#a855f7",
                payload_bytes=len(kp),
            )
            parts = {"raw": kp, "flags": EF_PRESENT}
            return res, parts

        res["error"] = (
            f"ANDROID! v{hver} image is not a supported UEFI/SunUEFI/AuxiliaryOS payload "
            f"(stock Android boot images cannot be imported); {UNSUPPORTED_IMPORT_MSG}"
        )
        return res, parts

    # 3. Raw BootShim + UEFI FD (+ optional internal / appended DTB)
    if len(raw) <= RAW_UEFI_MAX:
        fv_hit = _find_bootshim_fv(raw)
        if fv_hit is not None:
            shim_n, fv_len = fv_hit
            res["has_fvh"] = True
            if _is_unixnu(raw, shim_n, fv_len):
                res.update(
                    valid=True, source_format="unixnu_bin", kind="uefi_raw",
                    suggested_name="MACOS", suggested_icon="macos", suggested_accent="#60a5fa",
                    has_fdt=True, payload_bytes=len(raw),
                )
                parts = {"raw": raw, "flags": EF_PRESENT | EF_ZERO_X0}
            else:
                res.update(
                    valid=True, source_format="uefi_bootshim_fd", kind="uefi_raw",
                    suggested_name="UEFI", suggested_icon="uefi", suggested_accent="#a855f7",
                    payload_bytes=len(raw),
                )
                parts = {"raw": raw, "flags": EF_PRESENT}
            return res, parts
        if len(raw) >= 0x20000 and raw[:65536].find(b"_FVH") != -1:
            res["error"] = ("UEFI FD without an embedded BootShim is not supported; "
                            "use an image that carries its own BootShim")
            return res, parts

    res["error"] = UNSUPPORTED_IMPORT_MSG
    return res, parts


def inspect_uefi_bytes(raw: bytes) -> dict:
    info, _ = _detect_uefi(raw)
    return info


def build_uefi_container(
    raw: bytes,
    *,
    opt_name: Optional[str] = None,
    opt_icon: Optional[str] = None,
    opt_accent: Optional[str] = None,
    direct_windows: Optional[bool] = None,
    windows_menu_seconds: Optional[int] = None,
) -> Tuple[bytes, dict]:
    info, parts = _detect_uefi(raw)
    if not info["valid"]:
        raise OfflineToolError(f"Unsupported or corrupt UEFI/OS input: {info['error']}")

    def_icon = parse_icon(info["suggested_icon"], ICON_UEFI)
    final_icon = parse_icon(opt_icon, def_icon) if opt_icon else def_icon
    parsed_acc = parse_accent_hex(opt_accent) if opt_accent else 0
    if parsed_acc:
        final_accent = parsed_acc
    elif opt_icon:
        final_accent = ICON_ACCENTS[final_icon]
    else:
        final_accent = int(info["suggested_accent"].lstrip("#"), 16)

    if opt_name:
        final_name = validate_entry_name(opt_name)
    else:
        final_name = sanitize_name(info["suggested_name"], "UEFI")

    fmt = info["source_format"]
    mode = effective_windows_menu(direct_windows, windows_menu_seconds)
    meta = {"name": final_name, "icon": ICON_NAMES[final_icon], "accent": f"#{final_accent:06x}"}

    # Case 1: Native PIANO-UEFIv1 -> restamp metadata / AuxiliaryOS policy if requested
    if fmt == "piano_uefi":
        h = parse_uefi_pkg(raw)
        if h.kind == KIND_AUXOS and mode is not None:
            k, kc, kr, d, ds, i, il = h.params
            initrd = rewrite_aux_autoboot(raw[i:i + il], mode)
            out = pack_aux_components(raw[k:k + kc], kr, raw[d:d + ds], initrd,
                                      raw[h.pogo_rel:h.pogo_rel + h.pogo_bytes],
                                      final_name, final_icon, final_accent, h.entry_flags)
            info.update(aux_autoboot_status(initrd))
        else:
            buf = bytearray(raw)
            write_uefi_pkg_header(
                buf, h.kind, h.entry_flags, final_icon, final_accent, final_name,
                h.params, h.pogo_rel, h.pogo_bytes,
            )
            out = bytes(buf)
        parse_uefi_pkg(out)
        return out, {**info, **meta, "bytes": len(out), "sha256": sha256_hex(out)}

    # Case 2: AuxiliaryOS .img
    if fmt == "auxos_img":
        kraw, dtb, initrd = parts["aux"]
        initrd = ensure_direct_windows_initrd(initrd) if mode is None else rewrite_aux_autoboot(initrd, mode)
        out = pack_aux_components(lz4_frame_compress(kraw), len(kraw), dtb, initrd, b"",
                                  final_name, final_icon, final_accent)
        parse_uefi_pkg(out)
        return out, {**info, **aux_autoboot_status(initrd), **meta,
                     "bytes": len(out), "pogo_bytes": 0, "sha256": sha256_hex(out)}

    # Case 3: Official SunUEFI (combined boot.img or fastboot image)
    if "app" in parts:
        shim_b, fd_b, app_b = parts["shim"], parts["fd"], parts["app"]
        sf_off = PAGE
        app_off = align_to(sf_off + len(shim_b) + len(fd_b), PAGE)
        total = align_to(app_off + len(app_b), PAGE)
        buf = bytearray(total)
        buf[sf_off : sf_off + len(shim_b)] = shim_b
        buf[sf_off + len(shim_b) : sf_off + len(shim_b) + len(fd_b)] = fd_b
        buf[app_off : app_off + len(app_b)] = app_b
        write_uefi_pkg_header(
            buf, KIND_UEFI_SUNUEFI, EF_PRESENT, final_icon, final_accent, final_name,
            (sf_off, len(shim_b), len(fd_b), app_off, len(app_b), 0, 0), 0, 0,
        )
        out = bytes(buf)
        parse_uefi_pkg(out)
        return out, {**info, **meta, "bytes": len(out), "pogo_bytes": 0, "sha256": sha256_hex(out)}

    # Case 4: UEFI_RAW (android_uefi_img, uefi_bootshim_fd, unixnu_bin)
    raw_pay = parts["raw"]
    eflags = parts["flags"]
    total = align_to(PAGE + len(raw_pay), PAGE)
    buf = bytearray(total)
    buf[PAGE : PAGE + len(raw_pay)] = raw_pay
    write_uefi_pkg_header(
        buf, KIND_UEFI_RAW, eflags, final_icon, final_accent, final_name,
        (PAGE, len(raw_pay), 0, 0, 0, 0, 0), 0, 0,
    )
    out = bytes(buf)
    parse_uefi_pkg(out)
    return out, {**info, **meta, "bytes": len(out), "pogo_bytes": 0, "sha256": sha256_hex(out)}


# ============================================================================
# Stock BOOT, AVB Footer, MultiBoot v2 & Legacy RSTRv1 Parsing / Packing
# ============================================================================
@dataclass
class AvbInfo:
    present: bool = False
    original_bytes: int = 0
    vbmeta_offset: int = 0
    vbmeta_bytes: int = 0
    rollback: int = 0
    desc_offset: int = 0
    desc_bytes: int = 0


@dataclass
class StockInfo:
    kernel_bytes: int
    ramdisk_bytes: int
    sig_bytes: int
    code0: int
    code1: int
    span: int
    sections_offset: int
    sections_bytes: int
    avb: AvbInfo


@dataclass
class BootEntryMeta:
    entry_id: int
    kind: int
    flags: int
    icon_kind: int
    accent_rgb: int
    name: str
    payload_off: int
    payload_bytes: int
    params: Tuple[int, int, int, int, int, int, int]


@dataclass
class MultiV2Meta:
    selector_offset: int
    original_image_size: int
    original_code0: int
    original_code1: int
    entry_count: int
    flags: int
    container_bytes: int
    pogo_fw_off: int
    pogo_fw_bytes: int
    bundle_sha256: bytes
    entries: List[BootEntryMeta]


@dataclass
class LoadedEntry:
    data: bytes
    hdr: UefiPkgHeader
    name: str
    icon: int
    accent: int


@dataclass
class SelectorCore:
    selector: bytes
    sel_mem: int
    sel_meta_off: int
    sel_sha: bytes
    fallback_pogo: bytes = b""


def parse_avb(data: bytes) -> AvbInfo:
    if len(data) < 64 or data[-64:-60] != b"AVBf":
        return AvbInfo()
    f = data[-64:]
    orig, vb_off, vb_sz = struct.unpack_from(">QQQ", f, 12)
    if orig <= 0 or orig > vb_off or vb_sz < 256 or vb_off + vb_sz > len(data) - 64:
        raise OfflineToolError("Invalid AVB footer bounds.")
    v = data[vb_off : vb_off + vb_sz]
    if v[0:4] != b"AVB0":
        raise OfflineToolError("AVB footer points to missing AVB0 header.")
    auth, aux = struct.unpack_from(">QQ", v, 12)
    doff, dlen, rb = struct.unpack_from(">QQQ", v, 96)
    if 256 + auth + aux > vb_sz or doff + dlen > aux:
        raise OfflineToolError("Invalid AVB0 descriptor bounds.")
    return AvbInfo(True, orig, vb_off, vb_sz, rb, vb_off + 256 + auth + doff, dlen)


def parse_stock_boot(data: bytes) -> StockInfo:
    if len(data) != BOOT_BYTES or data[0:8] != b"ANDROID!":
        raise OfflineToolError("Input is not a 96 MiB ANDROID! boot image.")
    kbytes, rbytes = struct.unpack_from("<II", data, 8)
    hsz = struct.unpack_from("<I", data, 20)[0]
    hver = struct.unpack_from("<I", data, 40)[0]
    if hver not in (3, 4) or hsz not in (1580, 1584):
        raise OfflineToolError(f"Unsupported Android boot header v{hver} (size={hsz}).")
    sbytes = struct.unpack_from("<I", data, 1580)[0] if hver == 4 else 0
    if kbytes < 64 or PAGE + kbytes > len(data):
        raise OfflineToolError("Invalid kernel_bytes in ANDROID! header.")
    k = memoryview(data)[PAGE:]
    if bytes(k[56:60]) != b"ARMd":
        raise OfflineToolError("Android GKI kernel missing ARMd magic.")
    c0, c1 = struct.unpack_from("<II", k, 0)
    if (c1 >> 26) != 5:
        raise OfflineToolError("Kernel code1 is not an ARM64 unconditional branch.")
    span = struct.unpack_from("<Q", k, 16)[0]
    if span < kbytes or span > 0x08000000:
        raise OfflineToolError("Unexpected kernel image_size span.")
    sec_off = PAGE + align_to(kbytes, PAGE)
    sec_bytes = align_to(rbytes, PAGE) + align_to(sbytes, PAGE)
    if sec_off + sec_bytes > len(data):
        raise OfflineToolError("Truncated ramdisk/signature sections.")
    return StockInfo(kbytes, rbytes, sbytes, c0, c1, span, sec_off, sec_bytes, parse_avb(data))


def extract_kernel_release(stock_boot: bytes, kbytes: int) -> str:
    k = stock_boot[PAGE : PAGE + kbytes]
    idx = k.find(b"Linux version ")
    if idx == -1:
        return ""
    frag = k[idx + 14 : idx + 14 + 128]
    end = len(frag)
    for sep in (b" ", b"\n", b"\r", b"\x00"):
        p = frag.find(sep)
        if p != -1 and p < end:
            end = p
    return frag[:end].decode("ascii", "ignore")


def decode_branch_selector(boot: bytes) -> Optional[Tuple[int, int]]:
    if len(boot) != BOOT_BYTES or boot[0:8] != b"ANDROID!":
        return None
    kbytes = struct.unpack_from("<I", boot, 8)[0]
    if kbytes < 2 * PAGE or PAGE + kbytes > BOOT_BYTES:
        return None
    k = memoryview(boot)[PAGE:]
    if bytes(k[56:60]) != b"ARMd":
        return None
    b = struct.unpack_from("<I", k, 4)[0]
    if (b >> 26) != 5:
        return None
    disp = b & 0x3FFFFFF
    if disp & 0x2000000:
        disp -= 0x4000000
    sel = 4 + disp * 4
    if sel < 2 * PAGE or sel >= kbytes or (sel & (PAGE - 1)):
        return None
    return (kbytes, sel)


def parse_multiv2_meta_bytes(blob: bytes) -> MultiV2Meta:
    ver, sz, sel_off, orig_sz, c0, c1, ecount, flags, cbytes, pogo_off, pogo_bytes = struct.unpack_from(
        "<IIQQIIIIQQQ", blob, 16
    )
    if blob[0:16] != MULTIV2_MAGIC or ver != 2 or sz != META_SIZE:
        raise OfflineToolError("Invalid PIANO-MULTIv2 metadata header.")
    bundle_sha = bytes(blob[80:112])
    entries: List[BootEntryMeta] = []
    for i in range(min(ecount, MAX_ENTRIES)):
        off = 256 + i * ENTRY_SIZE
        eid, kind, ef, ic, acc, _ = struct.unpack_from("<6I", blob, off)
        nm = blob[off + 24 : off + 40].split(b"\x00", 1)[0].decode("ascii", "ignore")
        poff, pbytes = struct.unpack_from("<QQ", blob, off + 40)
        params = struct.unpack_from("<7Q", blob, off + 56)
        entries.append(BootEntryMeta(eid, kind, ef, ic, acc & 0xFFFFFF, nm, poff, pbytes, params))
    return MultiV2Meta(sel_off, orig_sz, c0, c1, ecount, flags, cbytes, pogo_off, pogo_bytes, bundle_sha, entries)


def find_multiv2_meta(boot: bytes) -> Optional[Tuple[int, int, MultiV2Meta]]:
    """Returns (sel_off, meta_rel_off, MultiV2Meta) or None."""
    dec = decode_branch_selector(boot)
    if not dec:
        return None
    kbytes, sel = dec
    k = memoryview(boot)[PAGE:]
    scan_len = min(kbytes - sel, 8192)
    for i in range(0, scan_len - META_SIZE + 1, 4):
        p = k[sel + i : sel + i + META_SIZE]
        if bytes(p[0:16]) == MULTIV2_MAGIC:
            ver, sz, s_off = struct.unpack_from("<IIQ", p, 16)
            cbytes = struct.unpack_from("<Q", p, 56)[0]
            if ver == 2 and sz == META_SIZE and s_off == sel and cbytes <= kbytes:
                return (sel, i, parse_multiv2_meta_bytes(bytes(p)))
    return None


def _restore_from_rstr_catalog(wrapped: bytes, cat_off: int, kbytes: int, hdr_sz: int) -> Optional[bytes]:
    k = memoryview(wrapped)[PAGE:]
    c = k[cat_off:]
    cat_bytes, orig_file, orig_k, _, tail_start, records = struct.unpack_from("<6Q", c, 24)
    if (orig_file != BOOT_BYTES or orig_k < 64 or PAGE + orig_k > BOOT_BYTES or
            tail_start != PAGE + orig_k or cat_bytes < hdr_sz + PAGE + 64 or
            cat_off + cat_bytes > kbytes):
        return None
    out = bytearray(BOOT_BYTES)
    out[0:PAGE] = c[hdr_sz : hdr_sz + PAGE]
    out[PAGE : PAGE + orig_k] = k[0:orig_k]
    out[PAGE : PAGE + 64] = c[hdr_sz + PAGE : hdr_sz + PAGE + 64]
    if sha256_bytes(memoryview(out)[PAGE : PAGE + orig_k]) != bytes(c[128:160]):
        return None
    pos = hdr_sz + PAGE + 64
    for _ in range(records):
        if pos + 16 > cat_bytes:
            return None
        roff, rlen = struct.unpack_from("<QQ", c, pos)
        pos += 16
        if pos + rlen > cat_bytes or roff < tail_start or roff + rlen > BOOT_BYTES:
            return None
        out[roff : roff + rlen] = c[pos : pos + rlen]
        pos += rlen
    if sha256_bytes(out) != bytes(c[96:128]):
        return None
    return bytes(out)


def _compute_payload_end_v2(meta: MultiV2Meta, sel_off: int, sel_mem: int) -> int:
    end = align_to(sel_off + sel_mem, PAGE)
    for e in meta.entries[1:]:
        end = max(end, e.payload_off + e.payload_bytes)
    if meta.pogo_fw_off and meta.pogo_fw_bytes:
        end = max(end, meta.pogo_fw_off + meta.pogo_fw_bytes)
    return align_to(end, PAGE)


def restore_multiv2_boot(wrapped: bytes) -> Tuple[bytes, MultiV2Meta, SelectorCore, int]:
    """Returns (stock_bytes, meta, embedded_selector_core, req_file_offset)."""
    found = find_multiv2_meta(wrapped)
    if not found:
        raise OfflineToolError("Input is not a PIANO-MULTIv2 wrapped boot image.")
    sel_off, meta_rel, meta = found
    kbytes = struct.unpack_from("<I", wrapped, 8)[0]
    k = memoryview(wrapped)[PAGE:]
    if not (1 <= meta.entry_count <= MAX_ENTRIES):
        raise OfflineToolError("Invalid EntryCount in PIANO-MULTIv2 metadata.")

    cat_off = None
    start = align_to(sel_off + PAGE, 16)
    limit = kbytes - (CATALOG_HEADER + PAGE + 64)
    for off in range(start, limit + 1, 16):
        if k[off] == ord("P") and bytes(k[off : off + 16]) == CATALOG_MAGIC:
            ver, hsz = struct.unpack_from("<II", k, off + 16)
            if ver == 3 and hsz == CATALOG_HEADER:
                cat_off = off
                break
    if cat_off is None:
        raise OfflineToolError("Missing PIANO-RSTRv1 v3 catalog in PIANO-MULTIv2 image.")

    c = k[cat_off:]
    cat_bytes, orig_file, orig_k, orig_span, tail_start = struct.unpack_from("<5Q", c, 24)
    sel_bytes, sel_mem, meta_off = struct.unpack_from("<3Q", c, 72)
    floor = align_to(sel_off + sel_mem, PAGE)
    if (orig_file != BOOT_BYTES or orig_span != meta.original_image_size or not 64 <= orig_k <= orig_span <= sel_off or
            tail_start != PAGE + orig_k or meta.container_bytes != kbytes or floor > cat_off or
            cat_off != align_to(_compute_payload_end_v2(meta, sel_off, sel_mem), 16) or
            cat_off + cat_bytes > kbytes or align_to(cat_off + cat_bytes, PAGE) != kbytes or
            sel_bytes > sel_mem or sel_mem > MAX_SELECTOR or meta_off != meta_rel or
            meta_off + META_SIZE > sel_bytes):
        raise OfflineToolError("Invalid PIANO-RSTRv1 v3 catalog dimensions.")
    for entry in meta.entries[1:]:
        if not floor <= entry.payload_off < entry.payload_off + entry.payload_bytes <= cat_off:
            raise OfflineToolError("Invalid BOOT entry payload bounds.")
    if (meta.pogo_fw_off or meta.pogo_fw_bytes) and not (
            floor <= meta.pogo_fw_off < meta.pogo_fw_off + meta.pogo_fw_bytes <= cat_off):
        raise OfflineToolError("Invalid BOOT Pogo firmware bounds.")

    sel_clean = bytearray(k[sel_off : sel_off + sel_bytes])
    sel_clean[meta_off : meta_off + META_SIZE] = b"\x00" * META_SIZE
    sel_sha = sha256_bytes(sel_clean)
    if sel_sha != bytes(c[160:192]):
        raise OfflineToolError("Embedded selector.bin SHA-256 mismatch.")
    if meta.bundle_sha256 != bytes(c[192:224]):
        raise OfflineToolError("Embedded bundle SHA-256 mismatch.")

    stock = _restore_from_rstr_catalog(wrapped, cat_off, kbytes, CATALOG_HEADER)
    if stock is None:
        raise OfflineToolError("RSTRv1 v3 stock restoration SHA-256 verification failed.")

    pogo = b""
    pogo_in_entry = any(
        e.payload_off <= meta.pogo_fw_off < e.payload_off + e.payload_bytes
        for e in meta.entries[1:]
    )
    if (not pogo_in_entry and meta.pogo_fw_off and meta.pogo_fw_bytes and
            meta.pogo_fw_off + meta.pogo_fw_bytes <= kbytes):
        pogo = bytes(k[meta.pogo_fw_off : meta.pogo_fw_off + meta.pogo_fw_bytes])

    req_koff = align_to(orig_span, PAGE)
    req_file_off = PAGE + req_koff if req_koff + 2 * PAGE == sel_off else -1
    core = SelectorCore(bytes(sel_clean), sel_mem, meta_off, sel_sha, pogo)
    return stock, meta, core, req_file_off


def has_foreign_wrapper(boot: bytes) -> bool:
    """Any other PIANO-* / SUNUEFI-* wrapper at the selector branch target is unsupported."""
    dec = decode_branch_selector(boot)
    if not dec:
        return False
    kbytes, sel = dec
    k = memoryview(boot)[PAGE:]
    region = bytes(k[sel : sel + min(kbytes - sel, 131072)])
    for magic in (b"PIANO-", b"SUNUEFI-"):
        pos = region.find(magic)
        while pos != -1:
            if pos % 4 == 0 and pos + 16 <= len(region):
                return True
            pos = region.find(magic, pos + 1)
    return False


def try_restore_legacy(boot: bytes) -> Tuple[Optional[str], Optional[bytes]]:
    """Detects & losslessly restores an official SUNUEFI-SPLITv1 combined BOOT.

    Returns ("UNSUPPORTED", None) for any other non-v2 multiboot wrapper.
    """
    dec = decode_branch_selector(boot)
    if not dec:
        return None, None
    kbytes, sel = dec
    k = memoryview(boot)[PAGE:]
    sun_scan = min(kbytes - sel, 131072)
    if bytes(k[sel : sel + sun_scan]).find(SUN_SPLIT_MAGIC) != -1:
        for off in range(PAGE, kbytes - (SUN_CAT_HEADER + PAGE + 64) + 1, 16):
            if k[off] == ord("S") and bytes(k[off : off + 16]) == SUN_RSTR_MAGIC:
                if struct.unpack_from("<II", k, off + 16) == (1, SUN_CAT_HEADER):
                    st = _restore_from_rstr_catalog(boot, off, kbytes, SUN_CAT_HEADER)
                    return "SUNUEFI-SPLITv1", st
        return "SUNUEFI-SPLITv1", None
    if find_multiv2_meta(boot) is None and has_foreign_wrapper(boot):
        return "UNSUPPORTED", None
    return None, None

def compute_bundle_sha_v2(entries: Sequence[LoadedEntry]) -> bytes:
    buf = bytearray(4 + len(entries) * 64)
    struct.pack_into("<I", buf, 0, 1 + len(entries))
    pos = 4
    for le in entries:
        struct.pack_into("<4I", buf, pos, le.hdr.kind, le.hdr.entry_flags, le.icon, le.accent & 0xFFFFFF)
        nb = le.name.encode("ascii")[:15]
        buf[pos + 16 : pos + 16 + len(nb)] = nb
        buf[pos + 32 : pos + 64] = le.hdr.file_sha
        pos += 64
    return sha256_bytes(buf)


def _add_unsigned_avb(out: bytearray, orig_end: int, stock: bytes, avb: AvbInfo) -> None:
    desc = stock[avb.desc_offset : avb.desc_offset + avb.desc_bytes]
    props = bytearray()
    at = 0
    while at + 16 <= len(desc):
        tag, body = struct.unpack_from(">QQ", desc, at)
        sz = 16 + body
        if at + sz > len(desc):
            raise OfflineToolError("Corrupt AVB property descriptor in stock boot.")
        if tag == 0:
            props.extend(desc[at : at + sz])
        at += sz
    hash_bytes = 168
    desc_bytes = len(props) + hash_bytes
    aux = align_to(desc_bytes, 64)
    meta_bytes = 256 + aux
    offset = align_to(orig_end, PAGE)
    if offset + align_to(meta_bytes, PAGE) > BOOT_BYTES - PAGE:
        raise OfflineToolError("Wrapped AVB metadata does not fit in 96 MiB BOOT.")

    v = bytearray(meta_bytes)
    v[0:4] = b"AVB0"
    struct.pack_into(">I", v, 4, 1)
    struct.pack_into(">Q", v, 20, aux)
    struct.pack_into(">QQ", v, 104, desc_bytes, avb.rollback)
    v[128:152] = b"piano-multiboot-repack 2"

    d_off = 256
    struct.pack_into(">QQQ", v, d_off, 2, hash_bytes - 16, orig_end)
    v[d_off + 24 : d_off + 30] = b"sha256"
    struct.pack_into(">III", v, d_off + 56, 4, 0, 32)
    v[d_off + 132 : d_off + 136] = b"boot"
    v[d_off + 136 : d_off + 168] = sha256_bytes(memoryview(out)[:orig_end])
    if props:
        v[d_off + hash_bytes : d_off + hash_bytes + len(props)] = props
    out[offset : offset + meta_bytes] = v

    f = bytearray(64)
    f[0:4] = b"AVBf"
    struct.pack_into(">I", f, 4, 1)
    struct.pack_into(">QQQ", f, 12, orig_end, offset, meta_bytes)
    out[BOOT_BYTES - 64 : BOOT_BYTES] = f


def _pack_multiv2_meta(
    sel_off: int,
    s: StockInfo,
    total_kernel: int,
    pogo_off: int,
    pogo_bytes: int,
    bundle_sha: bytes,
    entries: Sequence[LoadedEntry],
    entry_offs: Sequence[int],
) -> bytes:
    meta = bytearray(META_SIZE)
    meta[0:16] = MULTIV2_MAGIC
    struct.pack_into(
        "<IIQQIIIIQQQ", meta, 16,
        2, META_SIZE, sel_off, s.span, s.code0, s.code1,
        1 + len(entries), 0, total_kernel, pogo_off, pogo_bytes,
    )
    meta[80:112] = bundle_sha

    # Entry 0: Stock Android
    struct.pack_into("<6I", meta, 256, 0, KIND_ANDROID, EF_PRESENT, ICON_ANDROID, 0x3DDC84, 0)
    meta[256 + 24 : 256 + 31] = b"ANDROID"

    # Entries 1..N
    for i, le in enumerate(entries):
        off = 256 + (i + 1) * ENTRY_SIZE
        base = entry_offs[i]
        eflags = EF_PRESENT | (le.hdr.entry_flags & (EF_HIDDEN | EF_ZERO_X0))
        struct.pack_into("<6I", meta, off, i + 1, le.hdr.kind, eflags, le.icon, le.accent & 0xFFFFFF, 0)
        nb = le.name.encode("ascii")[:15]
        meta[off + 24 : off + 24 + len(nb)] = nb
        struct.pack_into("<QQ", meta, off + 40, base, len(le.data))
        hp = le.hdr.params
        if le.hdr.kind == KIND_UEFI_SUNUEFI:
            ep = (base + hp[0], hp[1], hp[2], base + hp[3], hp[4], 0, 0)
        elif le.hdr.kind == KIND_UEFI_RAW:
            ep = (base + hp[0], hp[1], 0, 0, 0, 0, 0)
        elif le.hdr.kind == KIND_AUXOS:
            ep = (base + hp[0], hp[1], hp[2], base + hp[3], hp[4], base + hp[5], hp[6])
        else:
            ep = (0, 0, 0, 0, 0, 0, 0)
        struct.pack_into("<7Q", meta, off + 56, *ep)
    return bytes(meta)


def build_multiv2_boot(
    stock: bytes,
    core: SelectorCore,
    entries: Sequence[LoadedEntry],
    *,
    init_target: int = 0,
    init_hidden: int = 0,
    init_flags: int = 0,
) -> Tuple[bytes, int, bytes]:
    """Packs 96 MiB PIANO-MULTIv2 image and enforces mandatory in-memory lossless roundtrip check.
    Returns (packed_bytes, boot_used_bytes, bundle_sha).
    """
    if len(entries) > MAX_ENTRIES - 1:
        raise OfflineToolError(f"At most {MAX_ENTRIES - 1} secondary OS entries supported.")
    seen_names = {"ANDROID"}
    for le in entries:
        nm = validate_entry_name(le.name)
        if nm in seen_names:
            raise OfflineToolError(f"Duplicate OS entry name: '{nm}'.")
        seen_names.add(nm)

    s = parse_stock_boot(stock)
    bundle_sha = compute_bundle_sha_v2(entries)

    req_off = align_to(s.span, PAGE)
    sel_off = req_off + 2 * PAGE
    cur = align_to(sel_off + core.sel_mem, PAGE)

    entry_offs: List[int] = []
    pogo_off = 0
    pogo_bytes = 0
    for le in entries:
        entry_offs.append(cur)
        if not pogo_bytes and le.hdr.pogo_bytes:
            pogo_off = cur + le.hdr.pogo_rel
            pogo_bytes = le.hdr.pogo_bytes
        cur = align_to(cur + len(le.data), PAGE)

    append_fallback_pogo = False
    if len(core.fallback_pogo) >= 64:
        pogo_off = cur
        pogo_bytes = len(core.fallback_pogo)
        append_fallback_pogo = True
        cur = align_to(cur + pogo_bytes, PAGE)

    cat_off = align_to(cur, 16)

    # Sparse non-zero tail records after PAGE + kernel_bytes
    tail_buf = bytearray()
    tail_recs = 0
    off = PAGE + s.kernel_bytes
    zero_page = b"\x00" * PAGE
    mv_stock = memoryview(stock)
    while off < BOOT_BYTES:
        step = min(PAGE, BOOT_BYTES - off)
        chunk = mv_stock[off : off + step]
        if (step == PAGE and chunk != zero_page) or (step != PAGE and any(chunk)):
            end = off + step
            while end < BOOT_BYTES:
                nstep = min(PAGE, BOOT_BYTES - end)
                nc = mv_stock[end : end + nstep]
                if (nstep == PAGE and nc == zero_page) or (nstep != PAGE and not any(nc)):
                    break
                end += nstep
            clen = end - off
            if len(tail_buf) + 16 + clen > CATALOG_LIMIT:
                raise OfflineToolError("Sparse stock tail exceeds 2 MiB RSTRv1 catalog limit.")
            tail_buf.extend(struct.pack("<QQ", off, clen))
            tail_buf.extend(mv_stock[off:end])
            tail_recs += 1
            off = end
        else:
            off += step

    cat_bytes = CATALOG_HEADER + PAGE + 64 + len(tail_buf)
    total_kernel = align_to(cat_off + cat_bytes, PAGE)
    new_sec_off = PAGE + total_kernel
    raw_end = new_sec_off + s.sections_bytes
    total_used = raw_end + (AVB_RESERVE_BYTES if s.avb.present else 0)
    if total_kernel >= 0x08000000 or total_used >= BOOT_BYTES:
        raise OfflineToolError(
            f"Combined entries exceed 96 MiB BOOT capacity (need {fmt_size(total_used)}, max {fmt_size(BOOT_BYTES)})."
        )

    out = bytearray(BOOT_BYTES)
    out[0 : PAGE + s.kernel_bytes] = mv_stock[0 : PAGE + s.kernel_bytes]
    struct.pack_into("<I", out, 8, total_kernel)

    # Patch ARM64 kernel header branch -> selector and expanded image_size
    if ((sel_off - 4) // 4) >= (1 << 25):
        raise OfflineToolError("Selector offset exceeds ARM64 B-branch range.")
    branch = 0x14000000 | (((sel_off - 4) // 4) & 0x03FFFFFF)
    struct.pack_into("<I", out, PAGE + 4, branch)
    struct.pack_into("<Q", out, PAGE + 16, total_kernel)

    entry_count = 1 + len(entries)
    if init_target > entry_count:
        raise OfflineToolError(f"Requested boot target {init_target} exceeds entry count {entry_count}.")
    valid_hmask = ((1 << entry_count) - 1) & ~1
    final_h = init_hidden & valid_hmask
    final_f = init_flags & REQ_FLAG_MASK
    init_seq = 1 if (init_target or final_h or final_f) else 0
    rp = make_request_page_v2(bundle_sha[:16], init_seq, init_target, final_h, final_f)
    out[PAGE + req_off : PAGE + req_off + PAGE] = rp
    out[PAGE + req_off + PAGE : PAGE + req_off + 2 * PAGE] = rp

    # Copy selector + embed 1024-byte PIANO_MULTI_META
    out[PAGE + sel_off : PAGE + sel_off + len(core.selector)] = core.selector
    meta_blob = _pack_multiv2_meta(sel_off, s, total_kernel, pogo_off, pogo_bytes, bundle_sha, entries, entry_offs)
    out[PAGE + sel_off + core.sel_meta_off : PAGE + sel_off + core.sel_meta_off + META_SIZE] = meta_blob

    # Copy PIANO-UEFIv1 entry containers
    for i, le in enumerate(entries):
        dst = PAGE + entry_offs[i]
        out[dst : dst + len(le.data)] = le.data
    if append_fallback_pogo:
        out[PAGE + pogo_off : PAGE + pogo_off + pogo_bytes] = core.fallback_pogo

    # Write PIANO-RSTRv1 v3 catalog
    cat = bytearray(CATALOG_HEADER)
    cat[0:16] = CATALOG_MAGIC
    struct.pack_into(
        "<II9Q", cat, 16,
        3, CATALOG_HEADER, cat_bytes, BOOT_BYTES, s.kernel_bytes, s.span,
        PAGE + s.kernel_bytes, tail_recs, len(core.selector), core.sel_mem, core.sel_meta_off,
    )
    cat[96:128] = sha256_bytes(stock)
    cat[128:160] = sha256_bytes(mv_stock[PAGE : PAGE + s.kernel_bytes])
    cat[160:192] = core.sel_sha
    cat[192:224] = bundle_sha
    struct.pack_into("<I", cat, 224, entry_count)

    c_dst = PAGE + cat_off
    out[c_dst : c_dst + CATALOG_HEADER] = cat
    out[c_dst + CATALOG_HEADER : c_dst + CATALOG_HEADER + PAGE] = mv_stock[0:PAGE]
    out[c_dst + CATALOG_HEADER + PAGE : c_dst + CATALOG_HEADER + PAGE + 64] = mv_stock[PAGE : PAGE + 64]
    out[c_dst + CATALOG_HEADER + PAGE + 64 : c_dst + cat_bytes] = tail_buf

    if s.sections_bytes:
        out[new_sec_off : new_sec_off + s.sections_bytes] = mv_stock[s.sections_offset : s.sections_offset + s.sections_bytes]
    if s.avb.present:
        _add_unsigned_avb(out, raw_end, stock, s.avb)

    packed = bytes(out)
    # Mandatory in-memory lossless roundtrip self-check before returning!
    rt_stock, _, _, _ = restore_multiv2_boot(packed)
    if rt_stock != stock:
        raise OfflineToolError("INTERNAL ERROR: in-memory lossless roundtrip self-check FAILED.")
    return packed, total_used, bundle_sha


# ============================================================================
# Payload Directory & Entry Resolution Helpers
# ============================================================================
def resolve_payload_dir(opt_dir: Optional[str]) -> Optional[Path]:
    if opt_dir:
        p = Path(opt_dir)
        if not p.is_dir():
            raise OfflineToolError(f"--payload-dir not found: {p}")
        return p
    for cand in DEFAULT_PAYLOAD_CANDIDATES:
        if (cand / "policy.json").is_file() and (cand / "selector.bin").is_file():
            return cand
    return None


def load_payload_asset(pdir: Path, filename: str, size_key: str, sha_key: str) -> bytes:
    pol_path = pdir / "policy.json"
    asset_path = pdir / filename
    pol = json.loads(pol_path.read_text(encoding="utf-8"))
    if not asset_path.is_file():
        if size_key in pol or sha_key in pol:
            raise OfflineToolError(f"{filename} is missing but declared in policy.json.")
        return b""
    if size_key not in pol and sha_key not in pol:
        return asset_path.read_bytes()
    if size_key not in pol or sha_key not in pol:
        raise OfflineToolError(f"Incomplete {filename} metadata in policy.json.")
    asset = asset_path.read_bytes()
    try:
        valid = (len(asset) == int(pol[size_key]) and
                 sha256_bytes(asset).hex() == str(pol[sha_key]).lower())
    except (KeyError, TypeError, ValueError) as exc:
        raise OfflineToolError(f"Invalid {filename} metadata in policy.json.") from exc
    if not valid:
        raise OfflineToolError(f"{filename} SHA-256/size mismatch vs policy.json.")
    return asset


def load_payload_pogo(pdir: Path) -> bytes:
    data = load_payload_asset(pdir, "pogo_fw.lz4", "pogo_fw_bytes", "pogo_fw_sha256")
    if data and not validate_pogo_fw(data):
        raise OfflineToolError(f"pogo_fw.lz4 in {pdir} failed NANO IC firmware validation.")
    return data


def load_selector_core_from_dir(pdir: Path) -> SelectorCore:
    pol_path = pdir / "policy.json"
    sel_path = pdir / "selector.bin"
    if not pol_path.is_file() or not sel_path.is_file():
        raise OfflineToolError(f"payload-dir missing policy.json or selector.bin: {pdir}")
    pol = json.loads(pol_path.read_text(encoding="utf-8"))
    sel = sel_path.read_bytes()
    sel_mem = int(pol["selector_memory_bytes"])
    sel_meta_off = int(pol["selector_metadata_offset"])
    expect_bytes = int(pol["selector_bytes"])
    expect_sha = str(pol["selector_sha256"]).lower()
    if len(sel) != expect_bytes or len(sel) > sel_mem or sel_mem > MAX_SELECTOR or (sel_meta_off & 15) or sel_meta_off + META_SIZE > len(sel):
        raise OfflineToolError("selector.bin layout mismatch vs policy.json.")
    if any(sel[sel_meta_off : sel_meta_off + META_SIZE]):
        raise OfflineToolError("selector.bin metadata slot is non-zero.")
    sel_sha = sha256_bytes(sel)
    if sel_sha.hex() != expect_sha:
        raise OfflineToolError("selector.bin SHA-256 mismatch vs policy.json.")
    pogo = load_payload_pogo(pdir)
    return SelectorCore(sel, sel_mem, sel_meta_off, sel_sha, pogo)


def apply_payload_pogo(core: SelectorCore, pdir: Optional[Path]) -> SelectorCore:
    if pdir:
        pogo = load_payload_pogo(pdir)
        if pogo:
            core.fallback_pogo = pogo
    return core


def load_entry_from_file(
    spec_path: str,
    *,
    pdir: Optional[Path],
    opt_name: Optional[str] = None,
    opt_icon: Optional[str] = None,
    opt_accent: Optional[str] = None,
    direct_windows: Optional[bool] = None,
    windows_menu_seconds: Optional[int] = None,
) -> LoadedEntry:
    p = Path(spec_path)
    if not p.is_file() and pdir and (pdir / spec_path).is_file():
        p = pdir / spec_path
    raw = ensure_regular_input_file(str(p), 128 * 1024 * 1024).read_bytes()
    if len(raw) >= PAGE + 64 and raw[:16] == UEFI_MAGIC and direct_windows is None and windows_menu_seconds is None:
        hdr = parse_uefi_pkg(raw)
        name = validate_entry_name(opt_name) if opt_name else sanitize_name(hdr.default_name, "UEFI")
        if name == "ANDROID":
            raise OfflineToolError("Secondary entry cannot use reserved name 'ANDROID'.")
        icon = parse_icon(opt_icon, hdr.icon_kind) if opt_icon else hdr.icon_kind
        parsed_acc = parse_accent_hex(opt_accent) if opt_accent else 0
        accent = parsed_acc or (ICON_ACCENTS[icon] if opt_icon else (hdr.accent_rgb or ICON_ACCENTS[icon]))
        return LoadedEntry(data=raw, hdr=hdr, name=name, icon=icon, accent=accent)
    uefi_bytes, meta = build_uefi_container(
        raw,
        opt_name=opt_name,
        opt_icon=opt_icon,
        opt_accent=opt_accent,
        direct_windows=direct_windows, windows_menu_seconds=windows_menu_seconds,
    )
    hdr = parse_uefi_pkg(uefi_bytes)
    return LoadedEntry(
        data=uefi_bytes,
        hdr=hdr,
        name=meta["name"],
        icon=parse_icon(meta["icon"], hdr.icon_kind),
        accent=int(meta["accent"].lstrip("#"), 16),
    )

def extract_loaded_entries_from_boot(boot: bytes, meta: MultiV2Meta) -> List[LoadedEntry]:
    k = memoryview(boot)[PAGE:]
    out: List[LoadedEntry] = []
    for e in meta.entries[1:]:
        blob = bytes(k[e.payload_off : e.payload_off + e.payload_bytes])
        hdr = parse_uefi_pkg(blob)
        out.append(LoadedEntry(data=blob, hdr=hdr, name=e.name, icon=e.icon_kind, accent=e.accent_rgb))
    return out


def parse_entry_spec(spec: str) -> Tuple[Optional[str], Optional[str], Optional[str], str]:
    """Parses 'PATH', 'NAME|ICON|ACCENT|PATH', or 'KEY|NAME|ICON|ACCENT|PATH'."""
    parts = spec.split("|")
    if len(parts) == 1:
        return None, None, None, parts[0].strip()
    if len(parts) == 4:
        return parts[0].strip() or None, parts[1].strip() or None, parts[2].strip() or None, parts[3].strip()
    if len(parts) >= 5:
        return parts[1].strip() or None, parts[2].strip() or None, parts[3].strip() or None, parts[4].strip()
    raise OfflineToolError(f"Invalid entry spec '{spec}' (expected PATH or NAME|ICON|ACCENT|PATH).")


def resolve_target_arg(arg: str, entries: Sequence[LoadedEntry]) -> int:
    low = arg.strip().lower()
    if low == "menu":
        return 0
    if low == "android":
        return 1
    if low.startswith("entry:"):
        try:
            idx = int(low[6:])
        except ValueError as exc:
            raise OfflineToolError(f"Invalid target '{arg}'.") from exc
        if not (0 <= idx <= len(entries)):
            raise OfflineToolError(f"Target '{arg}' out of range (valid: entry:0..entry:{len(entries)}).")
        return idx + 1
    for i, le in enumerate(entries):
        if le.name.lower() == low:
            return i + 2
    raise OfflineToolError(f"Unknown boot target '{arg}' (available: menu, android, {', '.join(e.name for e in entries)}).")


def resolve_secondary_index(selector: str, entries: Sequence[LoadedEntry]) -> int:
    """Resolves secondary entry 1..N (returns 0-based index into secondary list)."""
    s = selector.strip()
    if s.isdigit():
        idx = int(s)
        if idx == 0:
            raise OfflineToolError("Entry 0 (ANDROID) is fixed and cannot be modified or removed.")
        if 1 <= idx <= len(entries):
            return idx - 1
        raise OfflineToolError(f"Entry index {idx} out of range (1..{len(entries)}).")
    up = s.upper()
    if up == "ANDROID":
        raise OfflineToolError("Entry 0 (ANDROID) is fixed and cannot be modified or removed.")
    for i, le in enumerate(entries):
        if le.name.upper() == up:
            return i
    raise OfflineToolError(f"Secondary entry '{selector}' not found (available: {', '.join(e.name for e in entries)}).")


def target_to_name(target: int, entry_names: Sequence[str]) -> str:
    if target == 0:
        return "menu"
    if 1 <= target <= len(entry_names):
        return entry_names[target - 1].lower()
    return "unknown"


# ============================================================================
# Image Inspection Helper (used by status & summary outputs)
# ============================================================================
def inspect_boot_image(data: bytes, pdir: Optional[Path] = None) -> dict:
    if len(data) != BOOT_BYTES or data[0:8] != b"ANDROID!":
        raise OfflineToolError("Input is not a 96 MiB ANDROID! boot image.")
    found = find_multiv2_meta(data)
    if found:
        stock, meta, core, req_off = restore_multiv2_boot(data)
        si = parse_stock_boot(stock)
        krel = extract_kernel_release(stock, si.kernel_bytes)
        seq, target, hmask, rflags, active_pg = (0, 0, 0, 0, -1)
        if req_off >= 0:
            seq, target, hmask, rflags, active_pg = read_request_pages(data[req_off : req_off + 2 * PAGE], meta.bundle_sha256[:16], meta.entry_count)
        k = memoryview(data)[PAGE:]
        elist = []
        for e in meta.entries:
            is_hid = (e.entry_id > 0) and (bool(e.flags & EF_HIDDEN) or bool(hmask & (1 << e.entry_id)))
            sha = sha256_hex(k[e.payload_off : e.payload_off + e.payload_bytes]) if e.entry_id > 0 else ""
            elist.append({
                "id": e.entry_id,
                "name": e.name,
                "kind": KIND_NAMES.get(e.kind, "none"),
                "icon": ICON_NAMES.get(e.icon_kind, "uefi"),
                "accent": f"#{e.accent_rgb:06x}",
                "hidden": is_hid,
                "payload_bytes": e.payload_bytes,
                "sha256": sha,
                **(aux_autoboot_status(k[e.params[5]:e.params[5] + e.params[6]].tobytes())
                   if e.kind == KIND_AUXOS else {}),
            })
        boot_used = PAGE + meta.container_bytes + si.sections_bytes + (AVB_RESERVE_BYTES if si.avb.present else 0)
        same_selector = False
        if pdir and (pdir / "policy.json").is_file():
            try:
                dir_core = load_selector_core_from_dir(pdir)
                same_selector = dir_core.sel_sha == core.sel_sha
            except OfflineToolError:
                same_selector = False
        def_idx = request_default_entry(target, meta.entry_count)
        boot_timeout = request_timeout_sec(target, rflags)
        entry_names = [e.name for e in meta.entries]
        return {
            "wrapped": True,
            "format": "PIANO-MULTIv2",
            "legacy_format": "",
            "lossless_restore_ok": True,
            "boot_kernel_release": krel,
            "entry_count": meta.entry_count,
            "max_entries": MAX_ENTRIES,
            "target": target,
            "target_name": target_to_name(target, entry_names),
            "default_entry": def_idx,
            "default_entry_name": target_to_name(def_idx + 1, entry_names),
            "boot_timeout_sec": boot_timeout,
            "hidden_mask": hmask,
            "usb_charger_mode": bool(rflags & REQ_FLAG_USB_CHARGER),
            "sequence": seq,
            "active_request_page": active_pg,
            "generation": meta.bundle_sha256[:16].hex(),
            "same_selector_as_payload_dir": same_selector,
            "boot_used_bytes": boot_used,
            "boot_free_bytes": max(0, BOOT_BYTES - boot_used),
            "boot_max_bytes": BOOT_BYTES,
            "stock_sha256": sha256_hex(stock),
            "image_sha256": sha256_hex(data),
            "entries": elist,
        }

    leg_fmt, leg_stock = try_restore_legacy(data)
    if leg_fmt:
        si = parse_stock_boot(leg_stock) if leg_stock else None
        return {
            "wrapped": False,
            "format": leg_fmt,
            "legacy_format": leg_fmt,
            "lossless_restore_ok": leg_stock is not None,
            "boot_kernel_release": extract_kernel_release(leg_stock, si.kernel_bytes) if (leg_stock and si) else "",
            "entry_count": 0,
            "max_entries": MAX_ENTRIES,
            "target": 0,
            "target_name": "none",
            "hidden_mask": 0,
            "sequence": 0,
            "boot_used_bytes": 0,
            "boot_free_bytes": BOOT_BYTES,
            "boot_max_bytes": BOOT_BYTES,
            "stock_sha256": sha256_hex(leg_stock) if leg_stock else "",
            "image_sha256": sha256_hex(data),
            "entries": [],
        }

    si = parse_stock_boot(data)
    return {
        "wrapped": False,
        "format": "stock",
        "legacy_format": "",
        "lossless_restore_ok": True,
        "boot_kernel_release": extract_kernel_release(data, si.kernel_bytes),
        "entry_count": 0,
        "max_entries": MAX_ENTRIES,
        "target": 0,
        "target_name": "none",
        "hidden_mask": 0,
        "sequence": 0,
        "boot_used_bytes": PAGE + si.kernel_bytes + si.sections_bytes,
        "boot_free_bytes": BOOT_BYTES - (PAGE + si.kernel_bytes + si.sections_bytes),
        "boot_max_bytes": BOOT_BYTES,
        "stock_sha256": sha256_hex(data),
        "image_sha256": sha256_hex(data),
        "entries": [],
    }


def _merge_auto_sunuefi(entries: List[LoadedEntry], auto: Optional[LoadedEntry]) -> List[dict]:
    if auto is None:
        return []
    if any(e.hdr.payload_sha == auto.hdr.payload_sha for e in entries):
        return []
    if len(entries) >= MAX_ENTRIES - 1:
        raise OfflineToolError(
            "cannot auto-import SunUEFI LINUX entry: already at maximum 5 secondary entries; remove one entry first"
        )
    existing = {e.name.upper() for e in entries}
    chosen = "LINUX"
    for n in range(1, 10):
        cand = "LINUX" if n == 1 else f"LINUX {n}"
        if cand not in existing:
            chosen = cand
            break
    data = auto.data
    hdr = auto.hdr
    if chosen != auto.name:
        buf = bytearray(data)
        write_uefi_pkg_header(
            buf, hdr.kind, hdr.entry_flags, auto.icon, auto.accent, chosen,
            hdr.params, hdr.pogo_rel, hdr.pogo_bytes,
        )
        data = bytes(buf)
        hdr = parse_uefi_pkg(data)
    entries.append(LoadedEntry(data=data, hdr=hdr, name=chosen, icon=auto.icon, accent=auto.accent))
    return [{"name": chosen, "sha256": hdr.file_sha.hex()}]


def extract_stock_and_context(data: bytes) -> Tuple[bytes, str, Optional[SelectorCore], List[LoadedEntry], int, int, int, Optional[LoadedEntry]]:
    """From stock / MultiBoot v2 / SunUEFI image -> (stock, migrated_from, embedded_core, existing_entries, target, hidden, flags, auto_sunuefi)."""
    if find_multiv2_meta(data):
        stock, meta, core, req_off = restore_multiv2_boot(data)
        entries = extract_loaded_entries_from_boot(data, meta)
        target, hmask, rflags = 0, 0, 0
        if req_off >= 0:
            _, target, hmask, rflags, _ = read_request_pages(data[req_off : req_off + 2 * PAGE], meta.bundle_sha256[:16], meta.entry_count)
        return stock, "PIANO-MULTIv2", core, entries, target, hmask, rflags, None
    leg_fmt, leg_stock = try_restore_legacy(data)
    if leg_fmt:
        if leg_stock is None:
            if leg_fmt == "UNSUPPORTED":
                raise OfflineToolError("Unsupported legacy multiboot wrapper; flash the matching stock BOOT first.")
            raise OfflineToolError(f"Detected {leg_fmt} image, but its restore catalog verification failed.")
        uefi_bytes, _ = build_uefi_container(data, opt_name="LINUX", opt_icon="linux", opt_accent="F59E0B")
        hdr = parse_uefi_pkg(uefi_bytes)
        auto = LoadedEntry(data=uefi_bytes, hdr=hdr, name="LINUX", icon=ICON_LINUX, accent=0xF59E0B)
        return leg_stock, leg_fmt, None, [], 0, 0, 0, auto
    parse_stock_boot(data)
    return data, "stock", None, [], 0, 0, 0, None


# ============================================================================
# CLI Subcommand Handlers
# ============================================================================
def _print_result(obj: dict, as_json: bool, title: str = "") -> None:
    if as_json:
        print(json.dumps(obj, ensure_ascii=False, indent=2))
        return
    if title:
        print(f"=== {title} ===")
    if "format" in obj and "entries" in obj:
        print(f"Format       : {obj['format']} (wrapped={obj['wrapped']}, lossless_restore_ok={obj.get('lossless_restore_ok')})")
        if obj.get("boot_kernel_release"):
            print(f"Android GKI  : {obj['boot_kernel_release']}")
        if obj.get("wrapped"):
            used = obj["boot_used_bytes"]
            free = obj["boot_free_bytes"]
            print(f"BOOT Space   : {fmt_size(used)} / {fmt_size(BOOT_BYTES)} ({fmt_size(free)} free)")
            print(f"Boot Target  : {obj['default_entry_name']} (timeout={obj.get('boot_timeout_sec', 0)}s, target={obj['target']}, seq={obj['sequence']}, hidden_mask=0x{obj['hidden_mask']:x})")
            print(f"Entries ({obj['entry_count']}/{obj['max_entries']}):")
            for e in obj["entries"]:
                hid = " [HIDDEN]" if e["hidden"] else ""
                sz = "stock in-place" if e["id"] == 0 else fmt_size(e["payload_bytes"])
                print(f"  [{e['id']}] {e['name']:<15}  kind={e['kind']:<12} icon={e['icon']:<7} size={sz}{hid}")
                if e["kind"] == "auxos":
                    seconds = e["windows_menu_seconds"]
                    direct = ("off" if not e["has_autoboot"] else
                              "existing startup service" if seconds is None else
                              "menu hidden" if seconds == 0 else f"{seconds}s menu")
                    print(f"      Windows direct boot: {direct}")
        if obj.get("stock_sha256"):
            print(f"Stock SHA256 : {obj['stock_sha256']}")
        if obj.get("image_sha256"):
            print(f"Image SHA256 : {obj['image_sha256']}")
        if obj.get("output"):
            print(f"Output File  : {obj['output']}")
    else:
        for k, v in obj.items():
            print(f"{k:<24}: {v}")


def cmd_status(args: argparse.Namespace) -> int:
    inp = ensure_regular_input_file(args.input, BOOT_BYTES)
    pdir = resolve_payload_dir(args.payload_dir)
    info = inspect_boot_image(inp.read_bytes(), pdir)
    info["input"] = str(inp)
    _print_result(info, args.json, f"Status: {inp.name}")
    return 0


def cmd_restore(args: argparse.Namespace) -> int:
    inp = ensure_regular_input_file(args.input, BOOT_BYTES)
    out = ensure_safe_output_path(args.output, [inp])
    data = inp.read_bytes()
    if find_multiv2_meta(data):
        stock, _, _, _ = restore_multiv2_boot(data)
        src_fmt = "PIANO-MULTIv2"
    else:
        leg_fmt, stock = try_restore_legacy(data)
        if not leg_fmt or stock is None:
            raise OfflineToolError("Input is not a restorable PIANO-MULTIv2 / SUNUEFI-SPLITv1 boot image.")
        src_fmt = leg_fmt
    write_file_verified(out, stock)
    si = parse_stock_boot(stock)
    res = {
        "operation": "restore",
        "source_format": src_fmt,
        "boot_kernel_release": extract_kernel_release(stock, si.kernel_bytes),
        "stock_sha256": sha256_hex(stock),
        "output": str(out),
        "verified": True,
    }
    _print_result(res, args.json, "Restored Stock Android BOOT")
    return 0


def parse_hidden_mask_arg(raw: str) -> int:
    s = str(raw or "").strip()
    if not s or s.startswith("-") or s.startswith("+"):
        raise OfflineToolError(f"Invalid --hidden-mask '{raw}': expected unsigned 32-bit integer.")
    try:
        v = int(s, 0)
    except ValueError as exc:
        raise OfflineToolError(f"Invalid --hidden-mask '{raw}': expected unsigned 32-bit integer.") from exc
    if v < 0 or v > 0xFFFFFFFF:
        raise OfflineToolError(f"Invalid --hidden-mask '{raw}': out of 32-bit unsigned range.")
    return v


def cmd_install(args: argparse.Namespace) -> int:
    inp = ensure_regular_input_file(args.input, BOOT_BYTES)
    out = ensure_safe_output_path(args.output, [inp])
    pdir = resolve_payload_dir(args.payload_dir)
    stock, migrated_from, embedded_core, previous_entries, prev_t, prev_h, prev_f, auto_sunuefi = extract_stock_and_context(inp.read_bytes())

    if pdir:
        core = load_selector_core_from_dir(pdir)
    elif embedded_core:
        core = embedded_core
    else:
        raise OfflineToolError("Could not find selector.bin/policy.json; pass --payload-dir.")

    specs: List[Tuple[Optional[str], Optional[str], Optional[str], str]] = []
    if args.entries_file:
        cf = ensure_regular_input_file(args.entries_file, 1024 * 1024)
        for ln in cf.read_text(encoding="utf-8").splitlines():
            s = ln.strip()
            if not s or s.startswith("#"):
                continue
            specs.append(parse_entry_spec(s))
    for es in args.entry or []:
        specs.append(parse_entry_spec(es))
    if len(specs) > MAX_ENTRIES - 1:
        raise OfflineToolError(f"At most {MAX_ENTRIES - 1} secondary entries allowed (got {len(specs)}).")

    loaded: List[LoadedEntry] = []
    for nm, ic, ac, sp in specs:
        loaded.append(
            load_entry_from_file(
                sp, pdir=pdir, opt_name=nm, opt_icon=ic, opt_accent=ac,
                direct_windows=None if args.direct_windows is None else bool(args.direct_windows),
                windows_menu_seconds=args.windows_menu_seconds,
            )
        )
    auto_imported = _merge_auto_sunuefi(loaded, auto_sunuefi)

    prev_def = request_default_entry(prev_t, 1 + len(previous_entries))
    prev_to = request_timeout_sec(prev_t, prev_f)
    def_idx = 0
    boot_to = BOOT_TIMEOUT_DEFAULT_SEC
    hmask = 0
    matched_default = prev_def == 0
    if prev_def == 0:
        def_idx = 0
        boot_to = prev_to
    new_ids = {entry.name.lower(): i for i, entry in enumerate(loaded, start=1)}
    old_matched: Dict[int, int] = {}
    claimed_new: set = set()
    for old_id, entry in enumerate(previous_entries, start=1):
        new_id = new_ids.get(entry.name.lower())
        if new_id is not None and new_id not in claimed_new:
            old_matched[old_id] = new_id
            claimed_new.add(new_id)
    for old_id, entry in enumerate(previous_entries, start=1):
        if old_id in old_matched:
            continue
        old_hits = [
            oid for oid, oe in enumerate(previous_entries, start=1)
            if oid not in old_matched and oe.hdr.payload_sha == entry.hdr.payload_sha
        ]
        if len(old_hits) != 1:
            continue
        hits = [
            i for i, ne in enumerate(loaded, start=1)
            if i not in claimed_new and ne.hdr.payload_sha == entry.hdr.payload_sha
        ]
        if len(hits) == 1:
            old_matched[old_id] = hits[0]
            claimed_new.add(hits[0])
    for old_id, new_id in old_matched.items():
        if prev_def == old_id:
            def_idx = new_id
            boot_to = prev_to
            matched_default = True
        if prev_h & (1 << old_id):
            hmask |= 1 << new_id
    if not matched_default:
        def_idx = 0
        boot_to = BOOT_TIMEOUT_DEFAULT_SEC

    explicit_target_or_hide = args.target is not None or args.hidden_mask is not None or bool(args.hide)
    if args.target is not None:
        parsed_t = resolve_target_arg(args.target, loaded)
        def_idx = request_default_entry(parsed_t, 1 + len(loaded))
        if getattr(args, "timeout", None) is None:
            boot_to = BOOT_TIMEOUT_DEFAULT_SEC if parsed_t == 0 else 0
    if getattr(args, "timeout", None) is not None:
        boot_to = int(args.timeout)
    if args.hidden_mask is not None:
        hmask = parse_hidden_mask_arg(args.hidden_mask) & ~1
    for hid in args.hide or []:
        idx = resolve_secondary_index(hid, loaded) + 1
        hmask |= (1 << idx)
    for sid in args.show or []:
        idx = resolve_secondary_index(sid, loaded) + 1
        hmask &= ~(1 << idx)

    valid_hmask = ((1 << (1 + len(loaded))) - 1) & ~1
    hmask &= valid_hmask
    def_is_hidden = def_idx > 0 and (
        bool(hmask & (1 << def_idx)) or bool(loaded[def_idx - 1].hdr.entry_flags & EF_HIDDEN)
    )
    if def_is_hidden:
        if explicit_target_or_hide:
            raise OfflineToolError("Hidden entry cannot be set as default boot target.")
        def_idx = 0
        boot_to = BOOT_TIMEOUT_DEFAULT_SEC

    base_flags = prev_f & REQ_FLAG_USB_CHARGER
    if getattr(args, "usb_charger", None) is not None:
        base_flags = (base_flags | REQ_FLAG_USB_CHARGER) if args.usb_charger else (base_flags & ~REQ_FLAG_USB_CHARGER)
    target, rflags = normalize_boot_request(def_idx, boot_to, base_flags)

    packed, _, _ = build_multiv2_boot(stock, core, loaded, init_target=target, init_hidden=hmask, init_flags=rflags)
    write_file_verified(out, packed)
    res = inspect_boot_image(packed, pdir)
    res["operation"] = "install"
    res["migrated_from"] = migrated_from
    res["auto_imported"] = auto_imported
    res["output"] = str(out)
    _print_result(res, args.json, "Packed PIANO-MULTIv2 BOOT")
    return 0


def cmd_add(args: argparse.Namespace) -> int:
    inp = ensure_regular_input_file(args.input, BOOT_BYTES)
    out = ensure_safe_output_path(args.output, [inp])
    pdir = resolve_payload_dir(args.payload_dir)
    stock, migrated_from, embedded_core, entries, prev_t, prev_h, prev_f, auto_sunuefi = extract_stock_and_context(inp.read_bytes())
    if len(entries) >= MAX_ENTRIES - 1:
        raise OfflineToolError(f"Already at maximum {MAX_ENTRIES} entries (Android + 5 UEFI/OS); remove one first.")
    core = load_selector_core_from_dir(pdir) if pdir else embedded_core
    if not core:
        raise OfflineToolError("Input is not wrapped yet and no --payload-dir found for selector.bin.")

    new_le = load_entry_from_file(
        args.file, pdir=pdir, opt_name=args.name, opt_icon=args.icon, opt_accent=args.accent,
        direct_windows=None if args.direct_windows is None else bool(args.direct_windows),
        windows_menu_seconds=args.windows_menu_seconds,
    )
    entries.append(new_le)
    auto_imported = _merge_auto_sunuefi(entries, auto_sunuefi)
    packed, _, _ = build_multiv2_boot(stock, core, entries, init_target=prev_t, init_hidden=prev_h, init_flags=prev_f)
    write_file_verified(out, packed)
    res = inspect_boot_image(packed, pdir)
    res["operation"] = "add"
    res["added_entry"] = new_le.name
    res["migrated_from"] = migrated_from
    res["auto_imported"] = auto_imported
    res["output"] = str(out)
    _print_result(res, args.json, f"Added Entry '{new_le.name}'")
    return 0


def cmd_remove(args: argparse.Namespace) -> int:
    inp = ensure_regular_input_file(args.input, BOOT_BYTES)
    out = ensure_safe_output_path(args.output, [inp])
    pdir = resolve_payload_dir(args.payload_dir)
    data = inp.read_bytes()
    stock, meta, embedded_core, req_off = restore_multiv2_boot(data)
    entries = extract_loaded_entries_from_boot(data, meta)
    rem_idx = resolve_secondary_index(args.entry, entries)
    removed = entries.pop(rem_idx)
    rem_eid = rem_idx + 1

    prev_t, prev_h, prev_f = 0, 0, 0
    if req_off >= 0:
        _, prev_t, prev_h, prev_f, _ = read_request_pages(data[req_off : req_off + 2 * PAGE], meta.bundle_sha256[:16], meta.entry_count)

    # Remap default entry, timeout & HiddenMask cleanly after entry deletion
    prev_def = request_default_entry(prev_t, meta.entry_count)
    prev_to = request_timeout_sec(prev_t, prev_f)
    if prev_def == rem_eid:
        new_def, new_to = 0, BOOT_TIMEOUT_DEFAULT_SEC
    elif prev_def > rem_eid:
        new_def, new_to = prev_def - 1, prev_to
    else:
        new_def, new_to = prev_def, prev_to
    new_h = 0
    for old_i in range(1, meta.entry_count):
        if old_i == rem_eid:
            continue
        new_i = old_i - 1 if old_i > rem_eid else old_i
        if prev_h & (1 << old_i):
            new_h |= (1 << new_i)
    if new_def > 0 and ((new_h & (1 << new_def)) or (entries[new_def - 1].hdr.entry_flags & EF_HIDDEN)):
        new_def, new_to = 0, BOOT_TIMEOUT_DEFAULT_SEC
    new_t, new_f = normalize_boot_request(new_def, new_to, prev_f)

    core = load_selector_core_from_dir(pdir) if (pdir and args.update_selector) else embedded_core
    core = apply_payload_pogo(core, pdir)
    packed, _, _ = build_multiv2_boot(stock, core, entries, init_target=new_t, init_hidden=new_h, init_flags=new_f)
    write_file_verified(out, packed)
    res = inspect_boot_image(packed, pdir)
    res["operation"] = "remove"
    res["removed_entry"] = removed.name
    res["output"] = str(out)
    _print_result(res, args.json, f"Removed Entry '{removed.name}'")
    return 0


def cmd_upgrade(args: argparse.Namespace) -> int:
    inp = ensure_regular_input_file(args.input, BOOT_BYTES)
    out = ensure_safe_output_path(args.output, [inp])
    settings_only = args.cmd == "windows-direct"
    pdir = None if settings_only else resolve_payload_dir(args.payload_dir)
    data = inp.read_bytes()
    stock, meta, embedded_core, req_off = restore_multiv2_boot(data)
    entries = extract_loaded_entries_from_boot(data, meta)
    idx = resolve_secondary_index(args.entry, entries)
    old = entries[idx]

    prev_t, prev_h, prev_f = 0, 0, 0
    if req_off >= 0:
        _, prev_t, prev_h, prev_f, _ = read_request_pages(data[req_off : req_off + 2 * PAGE], meta.bundle_sha256[:16], meta.entry_count)

    if settings_only:
        if old.hdr.kind != KIND_AUXOS:
            raise OfflineToolError("Choose an AuxiliaryOS entry.")
        blob, _ = build_uefi_container(
            old.data,
            opt_name=old.name,
            opt_icon=ICON_NAMES[old.icon],
            opt_accent=f"{old.accent:06X}",
            direct_windows=bool(args.direct_windows),
            windows_menu_seconds=args.windows_menu_seconds,
        )
        new_le = LoadedEntry(blob, parse_uefi_pkg(blob), old.name, old.icon, old.accent)
    else:
        new_le = load_entry_from_file(
            args.file, pdir=pdir,
            opt_name=old.name, opt_icon=ICON_NAMES[old.icon], opt_accent=f"{old.accent:06X}",
            direct_windows=None if args.direct_windows is None else bool(args.direct_windows),
            windows_menu_seconds=args.windows_menu_seconds,
        )
    entries[idx] = new_le
    prev_def = request_default_entry(prev_t, 1 + len(entries))
    prev_to = request_timeout_sec(prev_t, prev_f)
    if prev_def > 0 and ((prev_h & (1 << prev_def)) or (entries[prev_def - 1].hdr.entry_flags & EF_HIDDEN)):
        prev_t, prev_f = normalize_boot_request(0, BOOT_TIMEOUT_DEFAULT_SEC, prev_f & REQ_FLAG_USB_CHARGER)
    core = load_selector_core_from_dir(pdir) if (pdir and args.update_selector) else embedded_core
    core = apply_payload_pogo(core, pdir)
    packed, _, _ = build_multiv2_boot(stock, core, entries, init_target=prev_t, init_hidden=prev_h, init_flags=prev_f)
    write_file_verified(out, packed)
    res = inspect_boot_image(packed, pdir)
    res["operation"] = args.cmd
    res["upgraded_entry"] = old.name
    res["output"] = str(out)
    verb = "Updated direct boot for" if settings_only else "Upgraded entry"
    _print_result(res, args.json, f"{verb} '{old.name}'")
    return 0


def cmd_rename(args: argparse.Namespace) -> int:
    inp = ensure_regular_input_file(args.input, BOOT_BYTES)
    out = ensure_safe_output_path(args.output, [inp])
    pdir = resolve_payload_dir(args.payload_dir)
    data = inp.read_bytes()
    stock, meta, embedded_core, req_off = restore_multiv2_boot(data)
    entries = extract_loaded_entries_from_boot(data, meta)
    idx = resolve_secondary_index(args.entry, entries)
    old = entries[idx]

    new_name = validate_entry_name(args.name) if args.name else old.name
    new_icon = parse_icon(args.icon, old.icon) if args.icon else old.icon
    new_acc = parse_accent_hex(args.accent) if args.accent else (ICON_ACCENTS[new_icon] if args.icon else old.accent)

    # Re-stamp PIANO-UEFIv1 container header with updated metadata
    buf = bytearray(old.data)
    write_uefi_pkg_header(
        buf, old.hdr.kind, old.hdr.entry_flags, new_icon, new_acc, new_name,
        old.hdr.params, old.hdr.pogo_rel, old.hdr.pogo_bytes,
    )
    new_blob = bytes(buf)
    entries[idx] = LoadedEntry(new_blob, parse_uefi_pkg(new_blob), new_name, new_icon, new_acc)

    prev_t, prev_h, prev_f = 0, 0, 0
    if req_off >= 0:
        _, prev_t, prev_h, prev_f, _ = read_request_pages(data[req_off : req_off + 2 * PAGE], meta.bundle_sha256[:16], meta.entry_count)

    core = apply_payload_pogo(embedded_core, pdir)
    packed, _, _ = build_multiv2_boot(stock, core, entries, init_target=prev_t, init_hidden=prev_h, init_flags=prev_f)
    write_file_verified(out, packed)
    res = inspect_boot_image(packed, pdir)
    res["operation"] = "rename"
    res["old_name"] = old.name
    res["new_name"] = new_name
    res["output"] = str(out)
    _print_result(res, args.json, f"Renamed '{old.name}' -> '{new_name}'")
    return 0


def cmd_switch(args: argparse.Namespace) -> int:
    inp = ensure_regular_input_file(args.input, BOOT_BYTES)
    out = ensure_safe_output_path(args.output, [inp])
    data = bytearray(inp.read_bytes())
    _, meta, _, req_off = restore_multiv2_boot(bytes(data))
    if req_off < 0:
        raise OfflineToolError("PIANO-NEXTv1 request pages not found in boot image.")
    entries = extract_loaded_entries_from_boot(bytes(data), meta)
    gen = meta.bundle_sha256[:16]
    req_pages = bytes(data[req_off : req_off + 2 * PAGE])
    p0 = _parse_one_request_page(req_pages[0:PAGE], gen, meta.entry_count)
    p1 = _parse_one_request_page(req_pages[PAGE : 2 * PAGE], gen, meta.entry_count)
    seq, target, hmask, rflags, active_pg = read_request_pages(req_pages, gen, meta.entry_count)
    if active_pg < 0:
        raise OfflineToolError("Both PIANO-NEXTv1 request pages are invalid or conflicting.")

    def_idx = request_default_entry(target, meta.entry_count)
    boot_to = request_timeout_sec(target, rflags)
    if args.target is not None:
        parsed_t = resolve_target_arg(args.target, entries)
        def_idx = request_default_entry(parsed_t, meta.entry_count)
        if getattr(args, "timeout", None) is None:
            boot_to = BOOT_TIMEOUT_DEFAULT_SEC if parsed_t == 0 else 0
    if getattr(args, "timeout", None) is not None:
        boot_to = int(args.timeout)
    if args.hidden_mask is not None:
        hmask = parse_hidden_mask_arg(args.hidden_mask) & ~1
    for hid in args.hide or []:
        idx = resolve_secondary_index(hid, entries) + 1
        hmask |= (1 << idx)
    for sid in args.show or []:
        idx = resolve_secondary_index(sid, entries) + 1
        hmask &= ~(1 << idx)

    valid_hmask = ((1 << meta.entry_count) - 1) & ~1
    hmask &= valid_hmask
    def_is_hidden = def_idx > 0 and (
        bool(hmask & (1 << def_idx)) or bool(meta.entries[def_idx].flags & EF_HIDDEN)
    )
    if def_is_hidden:
        if args.target is not None and not args.hide and args.hidden_mask is None:
            raise OfflineToolError("Cannot set a hidden entry as default boot target (unhide it first).")
        raise OfflineToolError("Cannot hide the current default boot entry (switch default target first).")

    base_flags = rflags & REQ_FLAG_USB_CHARGER
    if args.usb_charger is not None:
        base_flags = (base_flags | REQ_FLAG_USB_CHARGER) if args.usb_charger else (base_flags & ~REQ_FLAG_USB_CHARGER)
    target, rflags = normalize_boot_request(def_idx, boot_to, base_flags)
    next_seq = seq + 1
    # Match C piano-multiboot-request.c page selection (overwrite invalid or lower-seq page, tie -> page 0).
    if p0 is None:
        next_pg = 0
    elif p1 is None:
        next_pg = 1
    else:
        next_pg = 0 if p0[0] <= p1[0] else 1
    new_page = make_request_page_v2(gen, next_seq, target, hmask, rflags)
    data[req_off + next_pg * PAGE : req_off + (next_pg + 1) * PAGE] = new_page
    write_file_verified(out, bytes(data))
    res = inspect_boot_image(bytes(data))
    res["operation"] = "switch"
    res["output"] = str(out)
    _print_result(res, args.json, "Updated PIANO-NEXTv1 Request Pages")
    return 0


def cmd_inspect_uefi(args: argparse.Namespace) -> int:
    inp = ensure_regular_input_file(args.file, 128 * 1024 * 1024)
    res = inspect_uefi_bytes(inp.read_bytes())
    res["file"] = str(inp)
    _print_result(res, args.json, f"Inspect UEFI: {inp.name}")
    return 0 if res["valid"] else 2


def cmd_pack_uefi(args: argparse.Namespace) -> int:
    inp = ensure_regular_input_file(args.file, 128 * 1024 * 1024)
    out = ensure_safe_output_path(args.output, [inp])
    pdir = resolve_payload_dir(args.payload_dir)
    if pdir:
        load_payload_pogo(pdir)
    uefi_bytes, meta = build_uefi_container(
        inp.read_bytes(),
        opt_name=args.name,
        opt_icon=args.icon,
        opt_accent=args.accent,
        direct_windows=None if args.direct_windows is None else bool(args.direct_windows),
        windows_menu_seconds=args.windows_menu_seconds,
    )
    write_file_verified(out, uefi_bytes)
    meta["operation"] = "pack-uefi"
    meta["output"] = str(out)
    _print_result(meta, args.json, f"Packed PIANO-UEFIv1: {out.name}")
    return 0


def cmd_extract_entries(args: argparse.Namespace) -> int:
    inp = ensure_regular_input_file(args.input, BOOT_BYTES)
    if _is_forbidden_device_path(args.out_dir):
        raise OfflineToolError(f"Offline-only tool refuses device path: {args.out_dir}")
    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    data = inp.read_bytes()
    _, meta, _, _ = restore_multiv2_boot(data)
    entries = extract_loaded_entries_from_boot(data, meta)

    conf_lines = ["# Extracted by piano_multiboot_offline.py: KEY|NAME|ICON|ACCENT|PATH"]
    exported = []
    conf_path = out_dir / "entries.conf"
    planned = []
    for i, le in enumerate(entries, start=1):
        slug = re.sub(r"[^a-z0-9_-]+", "_", le.name.lower()).strip("_") or f"entry{i}"
        fn = f"{i:02d}-{slug}.uefi"
        planned.append((i, le, slug, out_dir / fn))
    # Pre-check ALL destinations before writing any file (all-or-nothing, zero partial export)
    for dest in [conf_path] + [d for _, _, _, d in planned]:
        if dest.exists() or dest.is_symlink():
            raise OfflineToolError(f"Export destination already exists: {dest}")
    for i, le, slug, dest in planned:
        write_file_verified(dest, le.data)
        conf_lines.append(f"{slug}|{le.name}|{ICON_NAMES[le.icon]}|{le.accent:06X}|{dest.resolve()}")
        exported.append({"id": i, "name": le.name, "file": str(dest), "bytes": len(le.data), "sha256": le.hdr.file_sha.hex()})
    write_file_verified(conf_path, ("\n".join(conf_lines) + "\n").encode("utf-8"))
    res = {
        "operation": "extract-entries",
        "input": str(inp),
        "out_dir": str(out_dir),
        "entries_conf": str(conf_path),
        "exported": exported,
    }
    _print_result(res, args.json, f"Extracted {len(exported)} UEFI Entries")
    return 0


# ============================================================================
# Argument Parser
# ============================================================================
def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(
        prog="piano_multiboot_offline.py",
        description="Piano MultiBoot v2 — Pure-Python PC Offline BOOT Image Manager (file-only, zero device I/O).",
    )
    sub = p.add_subparsers(dest="cmd", required=True)

    # status
    s = sub.add_parser("status", help="Inspect a 96 MiB boot.img (stock, MultiBoot v2, or SunUEFI combined)")
    s.add_argument("input", help="Path to 96 MiB boot image file")
    s.add_argument("--payload-dir", help="Optional payload dir to compare selector.bin SHA-256")
    s.add_argument("--json", action="store_true", help="Output JSON")
    s.set_defaults(func=cmd_status)

    # install
    s = sub.add_parser("install", help="Pack stock / MultiBoot v2 / SunUEFI combined boot.img into a MultiBoot v2 image")
    s.add_argument("-i", "--input", required=True, help="Input 96 MiB boot.img (stock, v2, or SunUEFI combined)")
    s.add_argument("-o", "--output", required=True, help="Output 96 MiB MultiBoot v2 image (must differ from --input)")
    s.add_argument("--payload-dir", help="Payload dir containing selector.bin, policy.json and pogo_fw.lz4")
    s.add_argument("--entries-file", help="entries.conf file (KEY|NAME|ICON|ACCENT|PATH)")
    s.add_argument("--entry", action="append", help="Entry spec: PATH or NAME|ICON|ACCENT|PATH (repeatable, max 5)")
    s.add_argument("--target", help="Initial boot target: menu | android | entry:0..5 | <entry-name>")
    s.add_argument("--timeout", type=int, choices=range(61), metavar="0..60", help="Boot menu countdown seconds (0 = direct boot)")
    s.add_argument("--hidden-mask", help="Initial hidden bitmask (e.g. 0x4)")
    s.add_argument("--hide", action="append", help="Hide secondary entry (by index 1..5 or name; repeatable)")
    s.add_argument("--show", action="append", help="Show secondary entry (by index 1..5 or name; repeatable)")
    s.add_argument("--usb-charger", type=int, choices=(0, 1), help="Force off-mode charging on cold USB charger wakeup (0 or 1)")
    s.add_argument("--direct-windows", type=int, choices=(0, 1), help="Set Windows direct boot for AuxiliaryOS")
    s.add_argument("--windows-menu-seconds", type=int, choices=range(61), metavar="0..60")
    s.add_argument("--json", action="store_true")
    s.set_defaults(func=cmd_install)

    # add
    s = sub.add_parser("add", help="Add one OS/UEFI entry to an existing boot image")
    s.add_argument("-i", "--input", required=True, help="Input 96 MiB boot.img")
    s.add_argument("-o", "--output", required=True, help="Output 96 MiB boot.img")
    s.add_argument("-f", "--file", required=True, help="UEFI/AuxOS/SunUEFI file path")
    s.add_argument("--name", help="Custom card name (1..15 ASCII chars: A-Z 0-9 space - _ . +)")
    s.add_argument("--icon", choices=("linux", "macos", "windows", "uefi"), help="Card icon style")
    s.add_argument("--accent", help="Accent color RGB hex (e.g. A855F7)")
    s.add_argument("--direct-windows", type=int, choices=(0, 1), help="Set Windows direct boot for AuxiliaryOS")
    s.add_argument("--windows-menu-seconds", type=int, choices=range(61), metavar="0..60")
    s.add_argument("--payload-dir", help="Payload dir (auto-detected if omitted)")
    s.add_argument("--json", action="store_true")
    s.set_defaults(func=cmd_add)

    # remove
    s = sub.add_parser("remove", help="Remove a secondary entry (1..5 or name) and free BOOT space")
    s.add_argument("-i", "--input", required=True)
    s.add_argument("-o", "--output", required=True)
    s.add_argument("-e", "--entry", required=True, help="Entry index (1..5) or name to remove")
    s.add_argument("--payload-dir")
    s.add_argument("--update-selector", action="store_true", help="Also refresh selector.bin from --payload-dir")
    s.add_argument("--json", action="store_true")
    s.set_defaults(func=cmd_remove)

    # upgrade
    s = sub.add_parser("upgrade", help="Upgrade an existing secondary entry's UEFI/AuxOS payload in place")
    s.add_argument("-i", "--input", required=True)
    s.add_argument("-o", "--output", required=True)
    s.add_argument("-e", "--entry", required=True, help="Entry index (1..5) or name to upgrade")
    s.add_argument("-f", "--file", required=True, help="New .uefi / SunUEFI boot.img / AuxiliaryOS .img / BootShim UEFI file")
    s.add_argument("--direct-windows", type=int, choices=(0, 1), help="Set Windows direct boot for AuxiliaryOS")
    s.add_argument("--windows-menu-seconds", type=int, choices=range(61), metavar="0..60")
    s.add_argument("--payload-dir")
    s.add_argument("--update-selector", action="store_true")
    s.add_argument("--json", action="store_true")
    s.set_defaults(func=cmd_upgrade)

    s = sub.add_parser("windows-direct", help="Change the direct-boot policy of an existing AuxiliaryOS entry")
    s.add_argument("-i", "--input", required=True)
    s.add_argument("-o", "--output", required=True)
    s.add_argument("-e", "--entry", required=True)
    s.add_argument("--direct-windows", type=int, choices=(0, 1), required=True)
    s.add_argument("--windows-menu-seconds", type=int, choices=range(61), metavar="0..60")
    s.add_argument("--json", action="store_true")
    s.set_defaults(func=cmd_upgrade, payload_dir=None, update_selector=False)


    # rename
    s = sub.add_parser("rename", help="Rename or restyle (icon/accent) an existing secondary entry")
    s.add_argument("-i", "--input", required=True)
    s.add_argument("-o", "--output", required=True)
    s.add_argument("-e", "--entry", required=True, help="Entry index (1..5) or current name")
    s.add_argument("--name", help="New card name (1..15 ASCII chars: A-Z 0-9 space - _ . +)")
    s.add_argument("--icon", choices=("linux", "macos", "windows", "uefi"))
    s.add_argument("--accent", help="New RGB hex color (e.g. 38BDF8)")
    s.add_argument("--payload-dir")
    s.add_argument("--json", action="store_true")
    s.set_defaults(func=cmd_rename)

    # switch
    s = sub.add_parser("switch", help="Update boot target, menu timeout, and/or HiddenMask via 8 KiB PIANO-NEXTv1")
    s.add_argument("-i", "--input", required=True)
    s.add_argument("-o", "--output", required=True)
    s.add_argument("--target", help="menu | android | entry:0..5 | <entry-name>")
    s.add_argument("--timeout", type=int, choices=range(61), metavar="0..60", help="Boot menu countdown seconds (0 = direct boot)")
    s.add_argument("--hidden-mask", help="Explicit hidden bitmask (e.g. 0x6)")
    s.add_argument("--hide", action="append", help="Hide entry (index 1..5 or name; repeatable)")
    s.add_argument("--show", action="append", help="Show entry (index 1..5 or name; repeatable)")
    s.add_argument("--usb-charger", type=int, choices=(0, 1), help="Force off-mode charging on cold USB charger wakeup (0 or 1)")
    s.add_argument("--json", action="store_true")
    s.set_defaults(func=cmd_switch)

    # restore
    s = sub.add_parser("restore", help="Losslessly reconstruct exact 96 MiB stock Android boot.img")
    s.add_argument("-i", "--input", required=True)
    s.add_argument("-o", "--output", required=True)
    s.add_argument("--json", action="store_true")
    s.set_defaults(func=cmd_restore)

    # inspect-uefi
    s = sub.add_parser("inspect-uefi", help="Inspect a .uefi / SunUEFI boot.img / AuxiliaryOS .img / BootShim UEFI file")
    s.add_argument("file")
    s.add_argument("--json", action="store_true")
    s.set_defaults(func=cmd_inspect_uefi)

    # pack-uefi
    s = sub.add_parser("pack-uefi", help="Convert any supported file into a verified PIANO-UEFIv1 .uefi container")
    s.add_argument("-f", "--file", required=True)
    s.add_argument("-o", "--output", required=True)
    s.add_argument("--name")
    s.add_argument("--icon", choices=("linux", "macos", "windows", "uefi"))
    s.add_argument("--accent")
    s.add_argument("--direct-windows", type=int, choices=(0, 1), help="Set Windows direct boot for AuxiliaryOS")
    s.add_argument("--windows-menu-seconds", type=int, choices=range(61), metavar="0..60")
    s.add_argument("--payload-dir")
    s.add_argument("--json", action="store_true")
    s.set_defaults(func=cmd_pack_uefi)

    # extract-entries
    s = sub.add_parser("extract-entries", help="Extract embedded .uefi containers + entries.conf from a boot image")
    s.add_argument("-i", "--input", required=True)
    s.add_argument("-d", "--out-dir", required=True)
    s.add_argument("--json", action="store_true")
    s.set_defaults(func=cmd_extract_entries)

    return p


def main(argv: Optional[Sequence[str]] = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        return args.func(args)
    except OfflineToolError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
