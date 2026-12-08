#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Build unified PIANO-UEFIv1 self-verifying OS payload containers for Piano MultiBoot v2:
  - windows.uefi (KIND=AUXOS)       : AuxiliaryOS (fast-EFI v3 + TZC5 98°C) + DTB + initrd + Pogo FW
  - linux.uefi   (KIND=UEFI_SUNUEFI): SunUEFI BootShim + PianoUEFI-product.fd + SimpleInit APPv1 + Pogo FW
  - macos.uefi   (KIND=UEFI_RAW)    : UniXNU BootShim + bundled FD + DTB (ZERO_X0) + Pogo FW
Plus standard 432 B bootshim.bin & pogo_fw.lz4 staged into dual/quad profiles so users can
add/remove/upgrade arbitrary UEFI/AuxOS entries directly on device.
"""
import argparse
import gzip
import hashlib
import json
import re
import shutil
import struct
import subprocess
from pathlib import Path

PAGE = 4096
UEFI_HDR_BYTES = 256
UEFI_MAGIC = b"PIANO-UEFIv1\0\0\0\0"
APP_MAGIC  = b"SUNUEFI-APPv1\0\0\0"

KIND_UEFI_SUNUEFI = 2
KIND_UEFI_RAW     = 3
KIND_AUXOS        = 4

ICON_ANDROID = 0
ICON_LINUX   = 1
ICON_MACOS   = 2
ICON_WINDOWS = 3
ICON_UEFI    = 4

EF_PRESENT = 1
EF_ZERO_X0 = 4

import os
ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"

DEFAULT_AUXOS = Path(os.environ.get("AUXOS_IMG", "/mnt/f/Piano_unixnu/dual-boot/build/AuxiliaryOS-Piano-MCA-fixed9-fastefi-v3-tzc5-98c.img"))
DEFAULT_POGO  = Path(os.environ.get("POGO_FW", "/home/ubuntu/piano/triple-boot/Project-SunUEFI/vendor/firmware/piano-keyboard/MCU_Upgrade.bin"))
DEFAULT_SUN   = Path(os.environ.get("SUNUEFI_PAYLOAD_DIR", "/home/ubuntu/piano/triple-boot/v1.0.0/mod_inner/payload"))
DEFAULT_MACOS = Path(os.environ.get("UNIXNU_BIN", "/mnt/f/Piano_unixnu/triple-boot/build/unixnu-kernel-field-triple.bin"))

AUTOBOOT_UNIT_YAML = b"""name: autoboot-windows
type: service
description: Automatically boot Windows Boot Manager once display and ADSP/GLINK are ready
wanted-by:
  - user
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
      execute: [/bin/busctl, --timeout, "-1", call, /system/bootmgr, Boot, '{"id":"windows:sda37"}']
"""


def align_to(n: int, unit: int) -> int:
    return (n + unit - 1) & ~(unit - 1)


def sha256_bytes(data: bytes) -> bytes:
    return hashlib.sha256(data).digest()


def sha256_hex(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def write_uefi_header(
    buf: bytearray,
    total: int,
    kind: int,
    flags: int,
    icon: int,
    accent: int,
    name: str,
    params: tuple[int, int, int, int, int, int, int],
    pogo_rel: int,
    pogo_bytes: int,
) -> bytes:
    payload_sha = sha256_bytes(bytes(buf[PAGE:total]))
    hdr = bytearray(UEFI_HDR_BYTES)
    hdr[0:16] = UEFI_MAGIC
    struct.pack_into("<IIQIIII", hdr, 16, 1, UEFI_HDR_BYTES, total, kind, flags | EF_PRESENT, icon, accent & 0xFFFFFF)
    name_b = name.upper().encode("ascii")[:15]
    hdr[48 : 48 + len(name_b)] = name_b
    struct.pack_into("<9Q", hdr, 64, *params, pogo_rel, pogo_bytes)
    hdr[136:168] = payload_sha
    buf[0:UEFI_HDR_BYTES] = hdr
    return payload_sha


def _cpio_newc_entry(name: str, mode: int, data: bytes, ino: int) -> bytes:
    name_b = name.encode("utf-8") + b"\x00"
    nlink = 2 if (mode & 0o170000) == 0o040000 else 1
    hdr = (
        f"070701{ino:08X}{mode:08X}0000000000000000{nlink:08X}00000000"
        f"{len(data):08X}00000000000000000000000000000000{len(name_b):08X}00000000"
    ).encode("ascii")
    out = bytearray(hdr)
    out += name_b
    while len(out) & 3:
        out.append(0)
    out += data
    while len(out) & 3:
        out.append(0)
    return bytes(out)


def ensure_direct_windows_initrd(initrd: bytes) -> bytes:
    if not initrd.startswith((b"070701", b"070702")):
        raise SystemExit("AuxiliaryOS initramfs is not uncompressed newc cpio")
    if b"etc/esysmgr/units/autoboot-windows.yaml" in initrd:
        return initrd
    pos = 0
    trailer_pos = None
    max_ino = 0x200000
    while pos + 110 <= len(initrd) and initrd[pos : pos + 6] in (b"070701", b"070702"):
        ino = int(initrd[pos + 6 : pos + 14], 16)
        if ino > max_ino:
            max_ino = ino
        filesize = int(initrd[pos + 54 : pos + 62], 16)
        namesize = int(initrd[pos + 94 : pos + 102], 16)
        name = initrd[pos + 110 : pos + 110 + namesize - 1].decode("utf-8", "replace")
        if name == "TRAILER!!!":
            trailer_pos = pos
            break
        data_off = (pos + 110 + namesize + 3) & ~3
        pos = (data_off + filesize + 3) & ~3
    if trailer_pos is None:
        raise SystemExit("could not find TRAILER!!! in AuxiliaryOS initramfs")

    extra = bytearray()
    entries = [
        ("etc", 0o040755, b""),
        ("etc/esysmgr", 0o040755, b""),
        ("etc/esysmgr/units", 0o040755, b""),
        ("etc/esysmgr/units/autoboot-windows.yaml", 0o100644, AUTOBOOT_UNIT_YAML),
    ]
    for idx, (ename, emode, edata) in enumerate(entries, start=1):
        extra += _cpio_newc_entry(ename, emode, edata, max_ino + idx)
    extra += _cpio_newc_entry("TRAILER!!!", 0, b"", 0)
    merged = bytearray(initrd[:trailer_pos]) + extra
    while len(merged) & 511:
        merged.append(0)
    return bytes(merged)


def pack_pogo_lz4(pogo_path: Path) -> bytes:
    raw = pogo_path.read_bytes()
    if len(raw) < 0x8004:
        raise SystemExit("pogo MCU_Upgrade.bin too small")
    hdr = raw[0x7FC0:0x8000]
    if hdr[:7] != b"NANO IC":
        raise SystemExit("pogo MCU_Upgrade.bin missing NANO IC magic at 0x7FC0")
    code_sz, expect_sum = struct.unpack_from("<II", hdr, 48)
    if code_sz == 0 or code_sz > 0x10000 or (code_sz & 3) or 0x8000 + code_sz > len(raw):
        raise SystemExit(f"invalid pogo MCU code size {code_sz}")
    code = raw[0x8000 : 0x8000 + code_sz]
    if (sum(code) & 0xFFFFFFFF) != expect_sum:
        raise SystemExit("pogo MCU_Upgrade.bin code byte-sum mismatch")
    return subprocess.check_output(["lz4", "-9", "-B5", "--no-frame-crc", "-c"], input=hdr + code)


def build_windows_uefi(auxos_img: Path, pogo_lz4: bytes, out_path: Path) -> dict:
    aux = auxos_img.read_bytes()
    if len(aux) < 4096 or aux[:8] != b"ANDROID!":
        raise SystemExit("AuxiliaryOS image missing ANDROID! magic")
    ksize, _, rsize, _, _, _, _, psize, hver = struct.unpack_from("<9I", aux, 8)
    if hver != 0 or psize not in (2048, 4096):
        raise SystemExit(f"unexpected AuxiliaryOS header v{hver} page={psize}")
    k_region = aux[psize : psize + ksize]
    if k_region[:3] != b"\x1f\x8b\x08":
        raise SystemExit("AuxiliaryOS kernel is not gzip")
    dtb = None
    dtb_rel_off = None
    for m in re.finditer(b"\xd0\x0d\xfe\xed", k_region):
        off = m.start()
        if off + 40 > len(k_region):
            continue
        tsize = struct.unpack_from(">I", k_region, off + 4)[0]
        if 4096 <= tsize <= 512 * 1024 and off + tsize == len(k_region):
            dtb = k_region[off : off + tsize]
            dtb_rel_off = off
            break
    if dtb is None:
        raise SystemExit("could not locate appended DTB")

    kernel_raw = gzip.decompress(k_region[:dtb_rel_off])
    if len(kernel_raw) < 64 or kernel_raw[56:60] != b"ARMd":
        raise SystemExit("decompressed kernel missing ARMd magic")
    kernel_lz4 = subprocess.check_output(["lz4", "-9", "-B5", "--no-frame-crc", "-c"], input=kernel_raw)

    r_off = psize + align_to(ksize, psize)
    initrd = ensure_direct_windows_initrd(aux[r_off : r_off + rsize])

    k_off = PAGE
    d_off = align_to(k_off + len(kernel_lz4), PAGE)
    i_off = align_to(d_off + len(dtb), PAGE)
    if pogo_lz4:
        p_off = align_to(i_off + len(initrd), PAGE)
        total = align_to(p_off + len(pogo_lz4), PAGE)
    else:
        p_off = 0
        total = align_to(i_off + len(initrd), PAGE)

    buf = bytearray(total)
    buf[k_off : k_off + len(kernel_lz4)] = kernel_lz4
    buf[d_off : d_off + len(dtb)] = dtb
    buf[i_off : i_off + len(initrd)] = initrd
    if pogo_lz4:
        buf[p_off : p_off + len(pogo_lz4)] = pogo_lz4

    payload_sha = write_uefi_header(
        buf, total, KIND_AUXOS, EF_PRESENT, ICON_WINDOWS, 0x38BDF8, "WINDOWS",
        (k_off, len(kernel_lz4), len(kernel_raw), d_off, len(dtb), i_off, len(initrd)),
        p_off, len(pogo_lz4),
    )
    out_path.write_bytes(buf)
    return {
        "key": "windows",
        "name": "WINDOWS",
        "icon": "windows",
        "accent": "38BDF8",
        "kind": "auxos",
        "file": out_path.name,
        "source": auxos_img.name,
        "bytes": total,
        "sha256": sha256_hex(bytes(buf)),
        "payload_sha256": payload_sha.hex(),
        "kernel_raw_bytes": len(kernel_raw),
        "kernel_lz4_bytes": len(kernel_lz4),
        "dtb_bytes": len(dtb),
        "initrd_bytes": len(initrd),
        "pogo_fw_bytes": len(pogo_lz4),
    }


def build_linux_uefi(sun_dir: Path, pogo_lz4: bytes, out_path: Path) -> dict:
    shim = (sun_dir / "shim.bin").read_bytes()
    fd   = (sun_dir / "fd.bin").read_bytes()
    app  = (sun_dir / "app.bin").read_bytes()
    if len(app) < 64 or app[:16] != APP_MAGIC:
        raise SystemExit("invalid SunUEFI app.bin magic")
    ver, hsz, app_bytes = struct.unpack_from("<IIQ", app, 16)
    if ver != 1 or hsz != 64 or 64 + app_bytes != len(app) or sha256_bytes(app[64:]) != app[32:64]:
        raise SystemExit("invalid SunUEFI app.bin integrity")

    shim_off = PAGE
    app_off = align_to(shim_off + len(shim) + len(fd), PAGE)
    if pogo_lz4:
        pogo_off = align_to(app_off + len(app), PAGE)
        total = align_to(pogo_off + len(pogo_lz4), PAGE)
    else:
        pogo_off = 0
        total = align_to(app_off + len(app), PAGE)

    buf = bytearray(total)
    buf[shim_off : shim_off + len(shim)] = shim
    buf[shim_off + len(shim) : shim_off + len(shim) + len(fd)] = fd
    buf[app_off : app_off + len(app)] = app
    if pogo_lz4:
        buf[pogo_off : pogo_off + len(pogo_lz4)] = pogo_lz4

    payload_sha = write_uefi_header(
        buf, total, KIND_UEFI_SUNUEFI, EF_PRESENT, ICON_LINUX, 0xF59E0B, "LINUX",
        (shim_off, len(shim), len(fd), app_off, len(app), 0, 0),
        pogo_off, len(pogo_lz4),
    )
    out_path.write_bytes(buf)
    return {
        "key": "linux",
        "name": "LINUX",
        "icon": "linux",
        "accent": "F59E0B",
        "kind": "uefi_sunuefi",
        "file": out_path.name,
        "bytes": total,
        "sha256": sha256_hex(bytes(buf)),
        "payload_sha256": payload_sha.hex(),
        "shim_bytes": len(shim),
        "fd_bytes": len(fd),
        "app_bytes": len(app),
        "pogo_fw_bytes": len(pogo_lz4),
    }


def build_macos_uefi(macos_uefi: Path, pogo_lz4: bytes, out_path: Path) -> dict:
    raw = macos_uefi.read_bytes()
    if len(raw) < 4096:
        raise SystemExit("macOS UniXNU payload too small")
    pay_off = PAGE
    if pogo_lz4:
        pogo_off = align_to(pay_off + len(raw), PAGE)
        total = align_to(pogo_off + len(pogo_lz4), PAGE)
    else:
        pogo_off = 0
        total = align_to(pay_off + len(raw), PAGE)
    buf = bytearray(total)
    buf[pay_off : pay_off + len(raw)] = raw
    if pogo_lz4:
        buf[pogo_off : pogo_off + len(pogo_lz4)] = pogo_lz4

    payload_sha = write_uefi_header(
        buf, total, KIND_UEFI_RAW, EF_PRESENT | EF_ZERO_X0, ICON_MACOS, 0x60A5FA, "MACOS",
        (pay_off, len(raw), 0, 0, 0, 0, 0),
        pogo_off, len(pogo_lz4),
    )
    out_path.write_bytes(buf)
    return {
        "key": "macos",
        "name": "MACOS",
        "icon": "macos",
        "accent": "60A5FA",
        "kind": "uefi_raw",
        "file": out_path.name,
        "source": macos_uefi.name,
        "bytes": total,
        "sha256": sha256_hex(bytes(buf)),
        "payload_sha256": payload_sha.hex(),
        "payload_bytes": len(raw),
        "pogo_fw_bytes": len(pogo_lz4),
    }


def stage_profile(
    name: str,
    sel_meta: dict,
    sel_path: Path,
    bootshim_path: Path,
    pogo_lz4: bytes,
    entries: list[tuple[Path, dict]],
) -> None:
    prof_dir = BUILD / f"profile-{name}" / "payload"
    if prof_dir.exists():
        shutil.rmtree(prof_dir)
    prof_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(sel_path, prof_dir / "selector.bin")
    shutil.copy2(bootshim_path, prof_dir / "bootshim.bin")
    if pogo_lz4:
        (prof_dir / "pogo_fw.lz4").write_bytes(pogo_lz4)

    conf_lines = ["# Piano MultiBoot v2 default entries: KEY|NAME|ICON|ACCENT|PATH"]
    builtins_json = []
    for src_p, meta in entries:
        shutil.copy2(src_p, prof_dir / src_p.name)
        conf_lines.append(f"{meta['key']}|{meta['name']}|{meta['icon']}|{meta['accent']}|{src_p.name}")
        builtins_json.append({
            "key": meta["key"],
            "name": meta["name"],
            "icon": meta["icon"],
            "accent": f"#{meta['accent'].lower()}",
            "kind": meta["kind"],
            "file": src_p.name,
            "bytes": meta["bytes"],
            "sha256": meta["sha256"],
        })

    (prof_dir / "default_entries.conf").write_text("\n".join(conf_lines) + "\n", encoding="utf-8")

    policy = {
        "schema_version": 3,
        "wrapper": "PIANO-MULTIv2+RSTRv1",
        "profile": name,
        "entry_policy": "mode-a-menu-default",
        "max_entries": 6,
        "selector_bytes": sel_meta["bytes"],
        "selector_memory_bytes": sel_meta["memory_bytes"],
        "selector_metadata_offset": sel_meta["metadata_offset"],
        "selector_sha256": sel_meta["sha256"],
        "bootshim_bytes": bootshim_path.stat().st_size,
        "bootshim_sha256": sha256_hex(bootshim_path.read_bytes()),
        "builtins": builtins_json,
    }
    (prof_dir / "policy.json").write_text(json.dumps(policy, indent=2) + "\n", encoding="utf-8")
    print(f"Staged profile-{name}: entries={[b['key'] for b in builtins_json]}")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--auxos-img", type=Path, default=DEFAULT_AUXOS)
    ap.add_argument("--pogo-fw", type=Path, default=DEFAULT_POGO)
    ap.add_argument("--sunuefi-dir", type=Path, default=DEFAULT_SUN)
    ap.add_argument("--macos-uefi", type=Path, default=DEFAULT_MACOS)
    args = ap.parse_args()

    pay_dir = BUILD / "payloads"
    pay_dir.mkdir(parents=True, exist_ok=True)

    sel_path = BUILD / "selector.bin"
    sel_meta = json.loads((BUILD / "selector.json").read_text(encoding="utf-8"))
    pogo_lz4 = pack_pogo_lz4(args.pogo_fw) if args.pogo_fw and args.pogo_fw.exists() else b""
    bootshim_path = args.sunuefi_dir / "shim.bin"
    if not bootshim_path.is_file():
        raise SystemExit(f"missing bootshim: {bootshim_path}")

    win_path = pay_dir / "windows.uefi"
    win_meta = build_windows_uefi(args.auxos_img, pogo_lz4, win_path)
    print("Built windows.uefi:", json.dumps(win_meta))

    linux_path = pay_dir / "linux.uefi"
    linux_meta = build_linux_uefi(args.sunuefi_dir, pogo_lz4, linux_path)
    print("Built linux.uefi:", json.dumps(linux_meta))

    macos_path = pay_dir / "macos.uefi"
    macos_meta = build_macos_uefi(args.macos_uefi, pogo_lz4, macos_path)
    print("Built macos.uefi:", json.dumps(macos_meta))

    manifest = {
        "format": "PIANO-UEFIv1",
        "selector": sel_meta,
        "windows": win_meta,
        "linux": linux_meta,
        "macos": macos_meta,
    }
    (pay_dir / "payloads-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    stage_profile("dual", sel_meta, sel_path, bootshim_path, pogo_lz4, [
        (win_path, win_meta),
    ])
    stage_profile("quad", sel_meta, sel_path, bootshim_path, pogo_lz4, [
        (linux_path, linux_meta),
        (macos_path, macos_meta),
        (win_path, win_meta),
    ])
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
