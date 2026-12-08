#!/usr/bin/env python3
r"""Deterministic AuxiliaryOS binary patch: add native GPU thermal policy to DSDT TZC5 (QCOMF153).

Works identically on both:
  - AuxiliaryOS-Piano-MCA-fixed9-trial3.img     (used by quad-boot)
  - AuxiliaryOS-Piano-MCA-fixed9-fastefi-v3.img (used by Piano-DualBoot-WoA v1.0.1)

Exact DSDT ThermalZone (TZC5) emitted after patch:
  _HID = "QCOMF153", _UID = 0, _DEP = { \_SB.PEP0 }
  _TZD = Package(1) { \_SB.GPU0 }
  _PSV = 0x0E80 (3712 dK = 98.05 C, from passive_mc = 98000)
  _MTL = 0x14   (20%)
  _TC1 = 0
  _TC2 = 1
  _TZP = 0
  _CRT = 0x0F8E (3982 dK = 125.05 C, from critical_mc = 125000)
  _TSP = 0x0A   (10 = 1000 ms, replacing hardcoded 2 = 200 ms)

Only 2 regions in the decompressed ARM64 kernel are modified:
  1. 0x236c2c (4 bytes): tail-call `b emit_thermal_zone (0x2365d0)` -> `b tzc5_trampoline (0x67df80)`
  2. 0x67df80..0x67dfd4 (84 bytes): position-independent trampoline + read-only trips struct + "\\_SB.GPU0"
     placed in the verified zero alignment padding at the tail of normal EL1 .text (before _hyp_text_start @ 0x67e000).
"""

import argparse
import hashlib
import json
import pathlib
import struct
import subprocess
import tempfile
import zlib

HOOK_ADDR = 0x236C2C
EMIT_TZ_ADDR = 0x2365D0
CAVE_START = 0x67DF80
CAVE_END = 0x67E000

EXPECTED_EMIT_PROLOGUE = 0xD103C3FF  # sub sp, sp, #0xf0
EXPECTED_HOOK_INSN = 0x17FFFE69      # b #0x2365d0
EXPECTED_QCOMF153_OFF = 0x6E2938

# Verify exact surrounding instructions at 0x236bec..0x236c30
EXPECTED_CALLSITE_CHECKS = {
    0x236BEC: 0xD2800047,  # mov x7, #2
    0x236BF4: 0xD2800006,  # mov x6, #0
    0x236BFC: 0xD2800005,  # mov x5, #0
    0x236C04: 0xD2800004,  # mov x4, #0
    0x236C10: 0xD2800003,  # mov x3, #0
    0x236C14: 0xD2800002,  # mov x2, #0
    0x236C2C: EXPECTED_HOOK_INSN,
}

TRAMPOLINE_ASM_TEMPLATE = r"""
    .text
    .global tzc5_trampoline, gpu_trips, gpu0_str
tzc5_trampoline:
    stp x29, x30, [sp, #-32]!
    mov x29, sp
    adr x8, gpu0_str
    str x8, [sp, #16]
    adr x3, gpu_trips
    add x4, sp, #16
    mov x5, #1
    mov x6, #{tc2}
    mov x7, #{tsp}
    bl  emit_thermal_zone
    ldp x29, x30, [sp], #32
    ret

    .balign 8
gpu_trips:
    .word {passive_mc}
    .word {critical_mc}
    .word 0x7fffffff
    .word 0
    .quad 0
gpu0_str:
    .asciz "\\_SB.GPU0"
    .balign 4
"""


def require(cond: bool, msg: str) -> None:
    if not cond:
        raise ValueError(msg)


def sha256_hex(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def align(val: int, unit: int) -> int:
    return (val + unit - 1) // unit * unit


def boot_id(payload: bytes, ramdisk: bytes) -> bytes:
    h = hashlib.sha1()
    for sec in (payload, ramdisk, b""):
        h.update(sec)
        h.update(struct.pack("<I", len(sec)))
    return h.digest()


def branch_insn(at: int, target: int, link: bool = False) -> int:
    delta = target - at
    require(delta % 4 == 0 and -(1 << 27) <= delta < (1 << 27), f"Branch out of range: {at:#x} -> {target:#x}")
    return (0x94000000 if link else 0x14000000) | ((delta // 4) & 0x03FFFFFF)


def unpack_boot_img(image: bytes):
    require(len(image) == (96 << 20) and image[:8] == b"ANDROID!", "Expected 96 MiB ANDROID! v0 boot image")
    ks, _, rs, _, second, _, _, page, version, _ = struct.unpack_from("<10I", image, 8)
    require((page, second, version) == (2048, 0, 0), f"Unexpected boot header: page={page} second={second} ver={version}")
    require(image[-64:-60] == b"AVBf", "Missing AVBf footer")
    rp = page + align(ks, page)
    span, vp, vs = struct.unpack_from(">QQQ", image, len(image) - 52)
    require(span == align(rp + rs, page) and align(span, 4096) <= vp, "Unexpected AVB payload span")
    require(vp + vs <= len(image) - 64, "AVB metadata overlaps footer")
    payload = image[page : page + ks]
    ramdisk = image[rp : rp + rs]
    vbmeta = image[vp : vp + vs]
    require(boot_id(payload, ramdisk) == image[576:596], "Boot ID mismatch")
    for pad in (image[page + ks : rp], image[rp + rs : vp], image[vp + vs : -64]):
        require(not any(pad), "Nonzero bytes in boot image padding")
    gz = zlib.decompressobj(31)
    kernel = gz.decompress(payload)
    dtb = gz.unused_data
    require(gz.eof and dtb[:4] == b"\xd0\x0d\xfe\xed", "Failed to split gzip kernel + appended DTB")
    return kernel, dtb, ramdisk, vbmeta, page, vp


def repack_boot_img(orig_image: bytes, kernel: bytes, dtb: bytes, ramdisk: bytes, vbmeta: bytes, page: int, vp: int) -> bytes:
    comp = zlib.compressobj(9, zlib.DEFLATED, 31)
    payload = comp.compress(kernel) + comp.flush() + dtb
    rp = page + align(len(payload), page)
    span = align(rp + len(ramdisk), page)
    require(align(span, 4096) <= vp, "Repacked payload overlaps AVB metadata")
    out = bytearray(len(orig_image))
    out[:page] = orig_image[:page]
    out[page : page + len(payload)] = payload
    out[rp : rp + len(ramdisk)] = ramdisk
    out[vp : vp + len(vbmeta)] = vbmeta
    out[-64:] = orig_image[-64:]
    struct.pack_into("<I", out, 8, len(payload))
    out[576:596] = boot_id(payload, ramdisk)
    struct.pack_into(">Q", out, len(out) - 52, span)
    return bytes(out)


def simulate_emit_tz_dk(temp_mc: int) -> int:
    """Exact bit-for-bit simulation of emit_thermal_zone's ARM64 signed div-by-100 + 2732."""
    w0 = struct.unpack("<i", struct.pack("<i", temp_mc))[0]
    w1 = 0x51EB851F
    prod = w0 * w1  # smull x1, w0, w1
    x1 = prod >> 37  # asr x1, x1, #0x25
    q = x1 - (w0 >> 31)
    return q + 0xAAC


def assemble_trampoline(passive_mc: int, critical_mc: int, tc2: int, tsp: int, tools_prefix: str = "aarch64-linux-gnu-"):
    asm = TRAMPOLINE_ASM_TEMPLATE.format(
        passive_mc=passive_mc,
        critical_mc=critical_mc,
        tc2=tc2,
        tsp=tsp,
    )
    with tempfile.TemporaryDirectory(prefix="piano-tzc5-") as td:
        root = pathlib.Path(td)
        src = root / "trampoline.S"
        obj = root / "trampoline.o"
        elf = root / "trampoline.elf"
        raw = root / "trampoline.bin"
        src.write_text(asm, encoding="ascii")
        subprocess.run([tools_prefix + "as", "-o", str(obj), str(src)], check=True)
        subprocess.run(
            [
                tools_prefix + "ld",
                f"-Ttext={CAVE_START:#x}",
                "-e",
                "tzc5_trampoline",
                f"--defsym=emit_thermal_zone={EMIT_TZ_ADDR:#x}",
                "-o",
                str(elf),
                str(obj),
            ],
            check=True,
        )
        subprocess.run([tools_prefix + "objcopy", "-j", ".text", "-O", "binary", str(elf), str(raw)], check=True)
        nm_out = subprocess.check_output([tools_prefix + "nm", "-n", str(elf)], text=True)
        dis_out = subprocess.check_output([tools_prefix + "objdump", "-d", str(elf)], text=True)
        syms = {name: int(addr, 16) for addr, _, name in (ln.split() for ln in nm_out.splitlines() if len(ln.split()) == 3)}
        blob = raw.read_bytes()
    require(syms["tzc5_trampoline"] == CAVE_START, f"Unexpected trampoline start {syms['tzc5_trampoline']:#x}")
    require(len(blob) <= CAVE_END - CAVE_START, f"Trampoline {len(blob)} B exceeds cave {CAVE_END - CAVE_START} B")
    return blob, syms, dis_out


def patch_kernel(kernel: bytes, passive_mc: int, critical_mc: int, tc2: int, tsp: int):
    # Preconditions
    require(struct.unpack_from("<I", kernel, EMIT_TZ_ADDR)[0] == EXPECTED_EMIT_PROLOGUE, "Unexpected emit_thermal_zone prologue")
    require(kernel[EXPECTED_QCOMF153_OFF : EXPECTED_QCOMF153_OFF + 9] == b"QCOMF153\x00", "QCOMF153 string mismatch")
    require(kernel[0x8CEAD0] == 1, "Unexpected UCSI role byte at 0x8CEAD0")
    for off, expected in EXPECTED_CALLSITE_CHECKS.items():
        actual = struct.unpack_from("<I", kernel, off)[0]
        require(actual == expected, f"Callsite mismatch at {off:#x}: got {actual:#010x}, expected {expected:#010x}")
    require(not any(kernel[CAVE_START:CAVE_END]), f"Code cave {CAVE_START:#x}..{CAVE_END:#x} is not all zero")

    blob, syms, dis_out = assemble_trampoline(passive_mc, critical_mc, tc2, tsp)
    edited = bytearray(kernel)
    hook_word = branch_insn(HOOK_ADDR, CAVE_START, link=False)
    struct.pack_into("<I", edited, HOOK_ADDR, hook_word)
    edited[CAVE_START : CAVE_START + len(blob)] = blob
    patched = bytes(edited)

    # Strict diff verification: ZERO bytes modified outside hook (4 B) + cave blob
    allowed = set(range(HOOK_ADDR, HOOK_ADDR + 4)) | set(range(CAVE_START, CAVE_START + len(blob)))
    changed = [i for i, (a, b) in enumerate(zip(kernel, patched)) if a != b]
    outside = [i for i in changed if i not in allowed]
    require(not outside, f"Unexpected modifications outside allowed ranges: {[hex(x) for x in outside[:10]]}")

    # Verify struct & string directly from patched kernel bytes
    trips_off = syms["gpu_trips"]
    str_off = syms["gpu0_str"]
    p_mc, c_mc, a_mc, pad, al0 = struct.unpack_from("<iiiIQ", patched, trips_off)
    require((p_mc, c_mc, a_mc, pad, al0) == (passive_mc, critical_mc, 0x7FFFFFFF, 0, 0), "Trips struct readback mismatch")
    require(patched[str_off : str_off + 10] == b"\\_SB.GPU0\x00", "GPU0 string readback mismatch")

    psv_dk = simulate_emit_tz_dk(p_mc)
    crt_dk = simulate_emit_tz_dk(c_mc)
    meta = {
        "hook_offset": hex(HOOK_ADDR),
        "hook_original": f"0x{EXPECTED_HOOK_INSN:08x}",
        "hook_patched": f"0x{hook_word:08x}",
        "cave_start": hex(CAVE_START),
        "cave_end": hex(CAVE_END),
        "trampoline_bytes": len(blob),
        "trampoline_end": hex(CAVE_START + len(blob)),
        "cave_free_remaining": (CAVE_END - CAVE_START) - len(blob),
        "total_changed_bytes": len(changed),
        "symbols": {k: hex(v) for k, v in syms.items()},
        "tzc5_params": {
            "passive_mc": p_mc,
            "passive_dk_hex": f"0x{psv_dk:04X}",
            "passive_c": round(psv_dk / 10.0 - 273.15, 2),
            "critical_mc": c_mc,
            "critical_dk_hex": f"0x{crt_dk:04X}",
            "critical_c": round(crt_dk / 10.0 - 273.15, 2),
            "tzd": "\\_SB.GPU0",
            "mtl": 20,
            "tc1": 0,
            "tc2": tc2,
            "tzp": 0,
            "tsp": tsp,
            "tsp_ms": tsp * 100,
        },
        "objdump": dis_out,
    }
    return patched, meta


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--input", required=True, type=pathlib.Path)
    ap.add_argument("--output", required=True, type=pathlib.Path)
    ap.add_argument("--report", type=pathlib.Path, default=None)
    ap.add_argument("--passive-mc", type=int, default=98000, help="Passive trip in mC (98000 -> 0x0E80 = 98.05 C)")
    ap.add_argument("--critical-mc", type=int, default=125000, help="Critical trip in mC (125000 -> 0x0F8E = 125.05 C)")
    ap.add_argument("--tc2", type=int, default=1)
    ap.add_argument("--tsp", type=int, default=10, help="Sampling period in tenths of second (10 = 1000 ms)")
    args = ap.parse_args()

    orig_img = args.input.read_bytes()
    kernel, dtb, ramdisk, vbmeta, page, vp = unpack_boot_img(orig_img)
    patched_kernel, meta = patch_kernel(kernel, args.passive_mc, args.critical_mc, args.tc2, args.tsp)
    out_img = repack_boot_img(orig_img, patched_kernel, dtb, ramdisk, vbmeta, page, vp)

    # Full readback verification of output boot image
    rb_k, rb_dtb, rb_rd, rb_vb, rb_page, rb_vp = unpack_boot_img(out_img)
    require(rb_k == patched_kernel, "Readback kernel mismatch")
    require(rb_dtb == dtb and rb_rd == ramdisk and rb_vb == vbmeta, "Readback dtb/ramdisk/vbmeta mismatch")
    require((rb_page, rb_vp) == (page, vp), "Readback header geometry mismatch")

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(out_img)

    report = {
        "input_path": str(args.input),
        "input_sha256": sha256_hex(orig_img),
        "input_kernel_sha256": sha256_hex(kernel),
        "output_path": str(args.output),
        "output_sha256": sha256_hex(out_img),
        "output_kernel_sha256": sha256_hex(patched_kernel),
        "dtb_sha256": sha256_hex(dtb),
        "ramdisk_sha256": sha256_hex(ramdisk),
        "vbmeta_sha256": sha256_hex(vbmeta),
        "patch": meta,
    }
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    print(f"OK: {args.output.name}")
    print(f"  input  SHA-256: {report['input_sha256']}")
    print(f"  output SHA-256: {report['output_sha256']}")
    print(f"  kernel SHA-256: {report['input_kernel_sha256'][:16]} -> {report['output_kernel_sha256'][:16]}")
    print(f"  changed bytes : {meta['total_changed_bytes']} (hook=4 B @ {meta['hook_offset']}, cave={meta['trampoline_bytes']} B @ {meta['cave_start']}..{meta['trampoline_end']})")
    print(f"  TZC5 ACPI     : _PSV={meta['tzc5_params']['passive_dk_hex']} ({meta['tzc5_params']['passive_c']} C), _CRT={meta['tzc5_params']['critical_dk_hex']} ({meta['tzc5_params']['critical_c']} C), _TZD={meta['tzc5_params']['tzd']}, _TC1=0, _TC2={args.tc2}, _MTL=20%, _TSP={args.tsp} ({args.tsp*100} ms)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
