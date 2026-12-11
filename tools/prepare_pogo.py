#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Opt-in local conversion of the pinned SunUEFI keyboard firmware; no device I/O."""
import argparse
import hashlib
import struct
import urllib.request
from pathlib import Path
from piano_multiboot_offline import lz4_frame_compress

URL = "https://raw.githubusercontent.com/slwyts/Project-SunUEFI/1b737c15e27a26dc73017279d96219b3bc78f8b5/vendor/firmware/piano-keyboard/MCU_Upgrade.bin"
SHA256 = "c03d6b650cb85a983359c6686d831875df10ee1206fd31afc1403baefeb7e407"
SIZE = 83436

def convert(raw: bytes) -> bytes:
    if len(raw) != SIZE or hashlib.sha256(raw).hexdigest() != SHA256:
        raise ValueError("MCU firmware does not match pinned OS4.0.6.0.XPYCNXM input")
    hdr = raw[0x7FC0:0x8000]
    if hdr[:7] != b"NANO IC":
        raise ValueError("Invalid NANO IC header")
    size, checksum = struct.unpack_from("<II", hdr, 48)
    if not size or size & 3 or size > 0x10000 - 64 or 0x8000 + size > len(raw):
        raise ValueError("Invalid MCU code size")
    code = raw[0x8000:0x8000 + size]
    if sum(code) & 0xFFFFFFFF != checksum:
        raise ValueError("MCU checksum mismatch")
    return lz4_frame_compress(hdr + code, deterministic=True)

def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument("--download", action="store_true")
    src.add_argument("--input", type=Path)
    ap.add_argument("-o", "--output", type=Path, required=True)
    args = ap.parse_args()
    try:
        if args.download:
            with urllib.request.urlopen(URL, timeout=30) as response:
                raw = response.read(SIZE + 1)
        else:
            with args.input.open("rb") as stream:
                raw = stream.read(SIZE + 1)
        result = convert(raw)
        with args.output.open("xb") as stream:
            stream.write(result)
        print(f"Prepared {args.output} ({len(result)} bytes); no device or BOOT writes.")
    except (OSError, ValueError) as e:
        ap.exit(1, f"Error: {e}\n")

if __name__ == "__main__":
    main()
