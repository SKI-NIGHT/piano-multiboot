#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Deterministic synthetic fixtures for the self-contained test suite.

No proprietary or external images are needed. Usage:
    python3 tests/fixtures.py OUT_DIR [--selector build/selector.bin --selector-json build/selector.json]

Writes into OUT_DIR:
    stock.img           96 MiB Android v4 boot (GKI-like kernel, ramdisk, signature, AVB footer)
    stock-noavb.img     same layout without AVB footer
    banner.txt          Linux version banner embedded in the stock kernel
    pogo_fw.lz4         synthetic NANO IC keyboard firmware (LZ4 frame)
    payload/            selector.bin + pogo_fw.lz4 + policy.json (only with --selector)
    raw-shim.bin        BootShim + UEFI FD                 (uefi_bootshim_fd)
    unixnu.bin          BootShim + UEFI FD + appended DTB  (unixnu_bin)
    raw-noshim.fd       UEFI FD without BootShim           (must be rejected)
    aux.img             AuxiliaryOS ANDROID! v0 image      (auxos_img)
    sunuefi-split.img   official-style SunUEFI combined boot (SUNUEFI-SPLITv1 + SUNUEFI-RSTRv1)
    sunuefi-norstr.img  SunUEFI combined boot without restore catalog
    legacy-wrapper.img  retired early-transition wrapper (must be rejected)
"""
from __future__ import annotations

import argparse
import gzip
import hashlib
import json
import random
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import piano_multiboot_offline as pm  # noqa: E402

PAGE = 4096
BOOT_BYTES = 96 * 1024 * 1024
BANNER = (b"Linux version 6.6.30-android15-8-gpianofixture (build@piano) "
          b"(Android clang 17.0.2) #1 SMP PREEMPT Thu Dec 12 00:00:00 UTC 2026")


def align(n: int, a: int) -> int:
    return (n + a - 1) & ~(a - 1)


def rand_bytes(seed: int, n: int) -> bytes:
    return random.Random(seed).randbytes(n)


def make_kernel(size: int = 256 * 1024) -> bytes:
    k = bytearray(rand_bytes(1, size))
    struct.pack_into("<II", k, 0, 0x91005A4D, 0x14000010)  # code0, code1 = b +0x40
    struct.pack_into("<QQQ", k, 8, 0, align(size, PAGE) + 0x10000, 0xA)
    k[56:60] = b"ARMd"
    k[0x2000 : 0x2000 + len(BANNER) + 1] = BANNER + b"\n"
    return bytes(k)


def make_stock(avb: bool = True) -> bytes:
    kernel = make_kernel()
    ramdisk = rand_bytes(2, 300 * 1024)
    sig = rand_bytes(3, 4096)
    out = bytearray(BOOT_BYTES)
    out[0:8] = b"ANDROID!"
    struct.pack_into("<IIIII", out, 8, len(kernel), len(ramdisk), 0x16000123, 1584, 0)
    struct.pack_into("<I", out, 40, 4)
    out[44:56] = b"console=null"
    struct.pack_into("<I", out, 1580, len(sig))
    pos = PAGE
    out[pos : pos + len(kernel)] = kernel
    pos += align(len(kernel), PAGE)
    out[pos : pos + len(ramdisk)] = ramdisk
    pos += align(len(ramdisk), PAGE)
    out[pos : pos + len(sig)] = sig
    pos += align(len(sig), PAGE)
    if avb:
        vb_off = pos
        vb = bytearray(512)
        vb[0:4] = b"AVB0"
        struct.pack_into(">II", vb, 4, 1, 0)
        struct.pack_into(">QQ", vb, 12, 0, 256)
        out[vb_off : vb_off + len(vb)] = vb
        footer = bytearray(64)
        footer[0:4] = b"AVBf"
        struct.pack_into(">II", footer, 4, 1, 0)
        struct.pack_into(">QQQ", footer, 12, pos, vb_off, len(vb))
        out[-64:] = footer
    return bytes(out)


def make_pogo() -> bytes:
    code = rand_bytes(4, 4096)
    hdr = bytearray(64)
    hdr[0:7] = b"NANO IC"
    struct.pack_into("<II", hdr, 48, len(code), sum(code) & 0xFFFFFFFF)
    return pm.lz4_frame_compress(bytes(hdr) + code, deterministic=True)


def make_shim(size: int = 432, seed: int = 5) -> bytes:
    shim = bytearray(rand_bytes(seed, size))
    struct.pack_into("<I", shim, 0, 0x14000002)
    return bytes(shim)


def make_fd(size: int = 3 * 1024 * 1024, seed: int = 6) -> bytes:
    fd = bytearray(size)
    fd[0:4096] = rand_bytes(seed, 4096)
    fd[0x28:0x2C] = b"_FVH"
    fd[size - 4096 :] = rand_bytes(seed + 1, 4096)
    return bytes(fd)


def make_dtb(text: bytes, size: int = 8192) -> bytes:
    dtb = bytearray(size)
    struct.pack_into(">II", dtb, 0, 0xD00DFEED, size)
    dtb[64 : 64 + len(text)] = text
    return bytes(dtb)


def make_app(seed: int = 7, size: int = 64 * 1024) -> bytes:
    body = rand_bytes(seed, size)
    hdr = bytearray(64)
    hdr[0:16] = b"SUNUEFI-APPv1\0\0\0"
    struct.pack_into("<IIQ", hdr, 16, 1, 64, len(body))
    hdr[32:64] = hashlib.sha256(body).digest()
    return bytes(hdr) + body


def make_aux() -> bytes:
    kernel = bytearray(rand_bytes(8, 4096) + bytes(0x100000 - 4096))
    kernel[56:60] = b"ARMd"
    dtb = make_dtb(b"qcom,sm8750\0xiaomi,piano\0Xiaomi Pad 8 Pro\0", 4096)
    region = gzip.compress(bytes(kernel), compresslevel=0, mtime=0) + dtb
    initrd = pm._cpio_newc_entry("init", 0o100755, b"#!/bin/sh\n", 2)
    initrd += pm._cpio_newc_entry("TRAILER!!!", 0, b"", 0)
    header = b"ANDROID!" + struct.pack("<9I", len(region), 0, len(initrd), 0, 0, 0, 0, 2048, 0)
    return header.ljust(2048, b"\0") + region.ljust(align(len(region), 2048), b"\0") + initrd


def wrap_branch(k: bytearray, sel: int) -> None:
    struct.pack_into("<I", k, 4, 0x14000000 | (((sel - 4) // 4) & 0x3FFFFFF))


def rstr_records(stock: bytes, tail_start: int) -> bytes:
    recs = bytearray()
    count = 0
    pos = align(tail_start, PAGE)
    if any(stock[tail_start:pos]):
        recs += struct.pack("<QQ", tail_start, pos - tail_start) + stock[tail_start:pos]
        count += 1
    while pos < BOOT_BYTES:
        if not any(stock[pos : pos + PAGE]):
            pos += PAGE
            continue
        end = pos
        while end < BOOT_BYTES and any(stock[end : end + PAGE]):
            end += PAGE
        recs += struct.pack("<QQ", pos, end - pos) + stock[pos:end]
        count += 1
        pos = end
    return bytes(recs), count


def make_sunuefi_split(stock: bytes, with_rstr: bool = True) -> bytes:
    orig_k = struct.unpack_from("<I", stock, 8)[0]
    shim, fd, app = make_shim(432, 11), make_fd(seed=12), make_app(13)
    sel = align(orig_k, PAGE) + PAGE
    soff = sel + PAGE
    aoff = align(soff + len(shim) + len(fd), PAGE)
    cat_off = align(aoff + len(app), 16)
    k = bytearray(stock[PAGE : PAGE + orig_k])
    k += bytes(cat_off - len(k))
    wrap_branch(k, sel)
    desc = bytearray(128)
    desc[0:16] = b"SUNUEFI-SPLITv1\0"
    struct.pack_into("<II", desc, 16, 1, 128)
    struct.pack_into("<5Q", desc, 48, soff, len(shim), len(fd), aoff, len(app))
    k[sel : sel + 128] = desc
    k[soff : soff + len(shim)] = shim
    k[soff + len(shim) : soff + len(shim) + len(fd)] = fd
    k[aoff : aoff + len(app)] = app
    if with_rstr:
        tail_start = PAGE + orig_k
        recs, count = rstr_records(stock, tail_start)
        cat = bytearray(320)
        cat[0:16] = b"SUNUEFI-RSTRv1\0\0"
        cat_bytes = 320 + PAGE + 64 + len(recs)
        struct.pack_into("<IIQQQQQQ", cat, 16, 1, 320, cat_bytes, BOOT_BYTES, orig_k, 0, tail_start, count)
        cat[96:128] = hashlib.sha256(stock).digest()
        cat[128:160] = hashlib.sha256(stock[PAGE : PAGE + orig_k]).digest()
        k += bytes(cat) + stock[0:PAGE] + stock[PAGE : PAGE + 64] + recs
    out = bytearray(BOOT_BYTES)
    out[0:PAGE] = stock[0:PAGE]
    struct.pack_into("<I", out, 8, len(k))
    out[PAGE : PAGE + len(k)] = k
    return bytes(out)


def make_legacy_wrapper(stock: bytes) -> bytes:
    orig_k = struct.unpack_from("<I", stock, 8)[0]
    sel = align(orig_k, PAGE) + PAGE
    out = bytearray(stock)
    struct.pack_into("<I", out, 8, sel + PAGE)
    k = memoryview(out)[PAGE:]
    wrap_branch(k, sel)  # type: ignore[arg-type]
    k[sel : sel + 16] = b"PIANO-MULTIv1\0\0\0"
    return bytes(out)


def make_payload(out: Path, selector: Path, selector_json: Path, pogo: bytes) -> None:
    out.mkdir(parents=True, exist_ok=True)
    sel = selector.read_bytes()
    meta = json.loads(selector_json.read_text(encoding="utf-8"))
    (out / "selector.bin").write_bytes(sel)
    (out / "pogo_fw.lz4").write_bytes(pogo)
    policy = {
        "schema_version": 4,
        "wrapper": "PIANO-MULTIv2+RSTRv1",
        "profile": "lite",
        "max_entries": 6,
        "selector_bytes": meta["bytes"],
        "selector_memory_bytes": meta["memory_bytes"],
        "selector_metadata_offset": meta["metadata_offset"],
        "selector_sha256": meta["sha256"],
        "pogo_fw_bytes": len(pogo),
        "pogo_fw_sha256": hashlib.sha256(pogo).hexdigest(),
    }
    (out / "policy.json").write_text(json.dumps(policy, indent=2) + "\n", encoding="utf-8")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--selector")
    ap.add_argument("--selector-json")
    args = ap.parse_args()
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    stock = make_stock(True)
    (out / "stock.img").write_bytes(stock)
    (out / "stock-noavb.img").write_bytes(make_stock(False))
    (out / "banner.txt").write_bytes(BANNER)
    pogo = make_pogo()
    (out / "pogo_fw.lz4").write_bytes(pogo)
    if args.selector:
        make_payload(out / "payload", Path(args.selector), Path(args.selector_json), pogo)
    (out / "raw-shim.bin").write_bytes(make_shim() + make_fd())
    (out / "unixnu.bin").write_bytes(make_shim(192, 9) + make_fd(seed=10) + make_dtb(b"apple,arm-platform\0"))
    (out / "raw-noshim.fd").write_bytes(make_fd(seed=14))
    (out / "aux.img").write_bytes(make_aux())
    (out / "sunuefi-split.img").write_bytes(make_sunuefi_split(stock, True))
    (out / "sunuefi-norstr.img").write_bytes(make_sunuefi_split(stock, False))
    (out / "legacy-wrapper.img").write_bytes(make_legacy_wrapper(stock))
    print(f"Fixtures written to {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
