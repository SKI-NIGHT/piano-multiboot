#!/usr/bin/env python3
"""Build fast-EFI v3 candidate AuxiliaryOS image from verified MCA fixed-9V trial3 image.

Complete optimization stack (all data-driven from live profiler):
- fast-EFI v2 base:
  1. O(N) fast_choose_free (0x5ff9b0)
  2. Non-RT prot=7 skipping redundant VMA split & memory_changed
  3. EFI_ARENA_GROWTH_PAGES 256 -> 2048 (8 MiB)
- fast-EFI v3 new fixes (#1A, #1B, #1C, #2A, #2B):
  #1A. Rate-limit efi_providers_refresh() in efi_execution_syscall to once per 250 ms per domain
       (eliminates 56,506 calls = 9.39 s).
  #1B. Multi-domain + arena-growth-tolerant fast_walk_memory_map (hashes idle other domains and
       handles monotonic arena growth without falling back to ~100 ms 16 GiB RAM full scan;
       eliminates 3.10 s).
  #1C. Cap EFI_SERIAL_IO_PROTOCOL RX timeout 1,000,000 us -> 1,000 us (1 ms) on unconnected UART
       while keeping TX writes intact (eliminates two 1.00 s stalls = 2.04 s).
  #2A. Offload nanosic_probe (MCU_Upgrade.bin I2C upload) to background kernel thread with
       ExitBootServices completion guard (eliminates 2.66 s serial kernel boot stall).
  #2B. Remove redundant `sleep 1` from autoboot-windows unit (eliminates 1.00 s).
"""

import hashlib
import json
import pathlib
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

SRC_IMG = pathlib.Path(
    "/mnt/f/PianoWoa/work/auxos-mca-trials/mca-fixed9-trial-20261203/AuxiliaryOS-Piano-MCA-fixed9-trial3.img"
)
HERE = pathlib.Path(__file__).resolve().parent
DB = HERE.parent
BUILD_DIR = DB / "build"
STOCK = "/mnt/f/Piano_unixnu/triple-boot/backups/backup_boot_a_stock_os4050.img"

OUT_AUX = BUILD_DIR / "AuxiliaryOS-Piano-MCA-fixed9-fastefi-v3.img"
OUT_KRAW = BUILD_DIR / "k_fastefi_v3.bin"
C_SRC = HERE / "fast_efi_v3.c"

BLK_A_START, BLK_A_END = 0x420960, 0x421000  # 1696 B verified EL1 .text padding
BLK_B_START, BLK_B_END = 0x3EF520, 0x3EF8B0  # 912 B verified EL1 .text padding
BLK_C_START, BLK_C_END = 0x67DE08, 0x67E000  # 504 B verified EL1 .text padding (before .hyp.text)
BLK_D_START, BLK_D_END = 0x681080, 0x682000  # 3968 B verified .text padding (after .hyp.text before _hyp_text_end)
CHOOSE_START, CHOOSE_END = 0x5FF9B0, 0x5FFAE8  # 312 B original choose_free
BSS_STATE = 0x1F17B80   # 552 B fast_state (0x1F17B80..0x1F17DA8)
BSS_V3_CTRL = 0x1F17DC0 # 40 B v3_ctrl (0x1F17DC0..0x1F17DE8)

HELPERS_ASM = r"""
    .section .text.fast_helpers, "ax"
    .global fast_alloc_protect_views, fast_publish_changed, fast_alloc_addr_protect
    .global fast_release_check_prot, fast_release_protect_views, fast_release_memory_changed
    .global fast_serial_timeout, orig_nanosic_probe_tramp

fast_alloc_protect_views:
    cmp  w4, #7
    b.eq 1f
    b    efi_domain_protect_views
1:
    mov  w0, #0
    ret

fast_publish_changed:
    cmp  w2, #7
    b.eq 1f
    mov  w1, #1
    b    efi_domain_memory_changed_locked
1:
    ret

fast_alloc_addr_protect:
    cmp  w23, #7
    b.ne 1f
    b    alloc_addr_skip_protect
1:
    ldr  x0, [sp, #8]
    b    alloc_addr_do_protect

fast_release_check_prot:
    ldr  w1, [x0, #8]
    cmp  w1, #7
    b.eq 1f
    mov  w25, #1
1:
    ldr  w0, [x0]
    ret

fast_release_protect_views:
    cbz  w25, 1f
    b    efi_domain_protect_views
1:
    mov  w0, #0
    ret

fast_release_memory_changed:
    cbz  w25, 1f
    mov  x25, #0
    b    efi_domain_memory_changed_locked
1:
    ret

/* Fix #1C: cap SerialIo RX timeout to 1000 us (1 ms) while preserving TX timeout */
fast_serial_timeout:
    ldr  w1, [x25, #892]
    cbnz w23, 1f
    mov  w2, #1000
    cmp  w1, w2
    csel w1, w2, w1, hi
1:
    ret

/* Fix #2A: execute displaced nanosic_probe prologue instruction and jump to 0x158164 */
orig_nanosic_probe_tramp:
    sub  sp, sp, #0xb0
    b    nanosic_probe_resume
"""

FAST_AUTOBOOT_UNIT_YAML = b"""name: autoboot-windows
type: service
description: Automatically boot Windows Boot Manager once display is ready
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


def align(v, p):
    return (v + p - 1) // p * p


def boot_id(payload, ramdisk):
    d = hashlib.sha1()
    for s in (payload, ramdisk, b""):
        d.update(s)
        d.update(struct.pack("<I", len(s)))
    return d.digest()


def unpack(image):
    assert len(image) == (96 << 20) and image[:8] == b"ANDROID!"
    ks, _, rs, _, second, _, _, page, version, _ = struct.unpack_from("<10I", image, 8)
    assert (page, second, version) == (2048, 0, 0)
    assert image[-64:-60] == b"AVBf"
    rp = page + align(ks, page)
    span, vp, vs = struct.unpack_from(">QQQ", image, len(image) - 52)
    assert span == align(rp + rs, page) and align(span, 4096) <= vp
    assert vp + vs <= len(image) - 64
    payload, ramdisk, vbmeta = image[page : page + ks], image[rp : rp + rs], image[vp : vp + vs]
    assert boot_id(payload, ramdisk) == image[576:596]
    gz = zlib.decompressobj(31)
    kernel = gz.decompress(payload)
    dtb = gz.unused_data
    assert gz.eof
    return kernel, dtb, ramdisk, vbmeta, page, vp


def insn(text):
    with tempfile.TemporaryDirectory() as d:
        d = pathlib.Path(d)
        s, o, b = d / "i.S", d / "i.o", d / "i.bin"
        s.write_text(".text\n" + text + "\n", encoding="ascii")
        subprocess.run(["aarch64-linux-gnu-as", "-o", o, s], check=True)
        subprocess.run(["aarch64-linux-gnu-objcopy", "-j", ".text", "-O", "binary", o, b], check=True)
        raw = b.read_bytes()
        assert len(raw) == 4
        return struct.unpack("<I", raw)[0]


def branch(at, target, link=False):
    delta = target - at
    assert delta % 4 == 0 and -(1 << 27) <= delta < (1 << 27)
    return (0x94000000 if link else 0x14000000) | ((delta // 4) & 0x03FFFFFF)


def compile_and_link():
    defsyms = {
        "mutex_lock_uninterruptible": 0x3104F0,
        "mutex_unlock": 0x310750,
        "malloc": 0x2BB090,
        "free": 0x2BB080,
        "list_first": 0x3FE040,
        "mm_pinned_phys": 0x3636F0,
        "mm_pinned_size": 0x3638A0,
        "efi_arena_primary": 0x389400,
        "efi_arena_extra": 0x389420,
        "efi_arena_record": 0x389440,
        "efi_inventory_generation": 0x38A710,
        "kexec_reserved_generation": 0x2B4890,
        "orig_walk_memory_map_part0": 0x601CF0,
        "orig_efi_domain_allocate_pages": 0x600190,
        "efi_map_snapshot_lock": 0x19F1BD8,
        "inventory_domains": 0x1E617C0,
        "fast_state": BSS_STATE,
        "v3_ctrl": BSS_V3_CTRL,
        "efi_domain_protect_views": 0x389020,
        "efi_domain_memory_changed_locked": 0x38A0B0,
        "alloc_addr_skip_protect": 0x6013E0,
        "alloc_addr_do_protect": 0x601390,
        "orig_efi_providers_refresh": 0x393D80,
        "orig_efi_service_boot_exit": 0x3DD750,
        "task_create_kernel": 0x305800,
        "task_start": 0x307FC0,
        "task_msleep": 0x308BB0,
        "nanosic_probe_resume": 0x158164,
    }
    ld_script = f"""
SECTIONS {{
  . = {BLK_B_START:#x};
  .blk_b : {{
    *(.text.fast_helpers)
    *(.text.push_merged)
    *(.text.fast_merge_map)
    *(.text.compute_region_sig)
  }}
  . = {BLK_A_START:#x};
  .blk_a : {{
    *(.text.compute_other_sig)
    *(.text.collect_sorted_spans)
    *(.text.fast_walk_memory_map)
  }}
  . = {BLK_C_START:#x};
  .blk_c : {{
    *(.text.prev_bases_subset)
    *(.blk_c)
    *(.rodata .rodata.*)
  }}
  . = {BLK_D_START:#x};
  .blk_d : {{
    *(.text.page_desc_exact .text.page_desc_exact.*)
    *(.text.fast_snapshot_arena .text.fast_snapshot_arena.*)
    *(.blk_d)
  }}
  . = {CHOOSE_START:#x};
  .blk_choose : {{
    *(.text.fast_choose_free)
  }}
  /DISCARD/ : {{ *(.comment) *(.note.*) *(.eh_frame*) }}
}}
"""
    with tempfile.TemporaryDirectory() as d:
        d = pathlib.Path(d)
        cobj, aobj, elf, lds = d / "c.o", d / "a.o", d / "out.elf", d / "link.ld"
        asmf = d / "h.S"
        asmf.write_text(HELPERS_ASM, encoding="ascii")
        lds.write_text(ld_script, encoding="ascii")
        subprocess.run(
            [
                "aarch64-linux-gnu-gcc",
                "-Os",
                "-Wall",
                "-Wextra",
                "-Werror",
                "-ffreestanding",
                "-fno-pic",
                "-fno-pie",
                "-fno-builtin",
                "-fno-stack-protector",
                "-fno-unwind-tables",
                "-fno-asynchronous-unwind-tables",
                "-ffunction-sections",
                "-c",
                "-o",
                cobj,
                C_SRC,
            ],
            check=True,
        )
        subprocess.run(["aarch64-linux-gnu-as", "-o", aobj, asmf], check=True)
        cmd = ["aarch64-linux-gnu-ld", "-T", str(lds), "-e", "fast_walk_memory_map", "-o", str(elf)]
        for k, v in defsyms.items():
            cmd.append(f"--defsym={k}={v:#x}")
        cmd += [str(cobj), str(aobj)]
        subprocess.run(cmd, check=True)

        sec_out = subprocess.check_output(["aarch64-linux-gnu-readelf", "-S", "-W", str(elf)], text=True)
        print("=== Linked ELF sections ===")
        for l in sec_out.splitlines():
            if ".blk_" in l or ".text" in l or ".rodata" in l or ".data" in l or ".bss" in l:
                print(" ", l)

        out_bins = {}
        for sec in (".blk_a", ".blk_b", ".blk_c", ".blk_d", ".blk_choose"):
            b = d / f"{sec}.bin"
            subprocess.run(["aarch64-linux-gnu-objcopy", "-j", sec, "-O", "binary", str(elf), str(b)], check=True)
            out_bins[sec] = b.read_bytes()

        syms = {}
        for l in subprocess.check_output(["aarch64-linux-gnu-nm", "-n", str(elf)], text=True).splitlines():
            p = l.split()
            if len(p) == 3:
                syms[p[2]] = int(p[0], 16)
        return out_bins, syms


def main():
    raw = SRC_IMG.read_bytes()
    assert hashlib.sha256(raw).hexdigest() == "4569cd4ff6ab158642a409a49d7e4078bd92794151ce89735d61414f92017620"
    kernel, dtb, ramdisk, vbmeta, page, vp = unpack(raw)

    assert not any(kernel[BLK_A_START:BLK_A_END]), "BLK_A not zero!"
    assert not any(kernel[BLK_B_START:BLK_B_END]), "BLK_B not zero!"
    assert not any(kernel[BLK_C_START:BLK_C_END]), "BLK_C not zero!"
    assert not any(kernel[BLK_D_START:BLK_D_END]), "BLK_D not zero!"
    assert not any(kernel[BSS_STATE : BSS_V3_CTRL + 64]), "BSS not zero!"

    bins, syms = compile_and_link()
    print(
        f"Sizes: blk_a={len(bins['.blk_a'])}/{BLK_A_END-BLK_A_START}, "
        f"blk_b={len(bins['.blk_b'])}/{BLK_B_END-BLK_B_START}, "
        f"blk_c={len(bins['.blk_c'])}/{BLK_C_END-BLK_C_START}, "
        f"blk_d={len(bins['.blk_d'])}/{BLK_D_END-BLK_D_START}, "
        f"blk_choose={len(bins['.blk_choose'])}/{CHOOSE_END-CHOOSE_START}"
    )
    assert len(bins[".blk_a"]) <= BLK_A_END - BLK_A_START, "blk_a overflow!"
    assert len(bins[".blk_b"]) <= BLK_B_END - BLK_B_START, "blk_b overflow!"
    assert len(bins[".blk_c"]) <= BLK_C_END - BLK_C_START, "blk_c overflow!"
    assert len(bins[".blk_d"]) <= BLK_D_END - BLK_D_START, "blk_d overflow!"
    assert len(bins[".blk_choose"]) <= CHOOSE_END - CHOOSE_START, "blk_choose overflow!"
    assert syms["fast_choose_free"] == CHOOSE_START

    patches = [
        # --- fast-EFI v2 base ---
        (0x6025E0, 0xF100007F, branch(0x6025E0, syms["fast_walk_memory_map"], link=False)),
        (0x389668, 0xF104027F, insn("cmp x19, #0x800")),
        (0x38966C, 0xD2802002, insn("mov x2, #0x800")),
        (0x5FFDC0, 0x7100141F, insn("cmp w0, #6")),
        (0x5FFDC4, 0x54000108, insn("mov w0, #3")),
        (0x5FFDC8, 0xD2800541, insn("mov w1, #7")),
        (0x5FFDCC, 0x9AC02421, insn("csel w0, w0, w1, eq")),
        (0x5FFDD0, 0x72000021, insn("ret")),
        (0x6001D0, 0x7100145F, insn("cmp w2, #6")),
        (0x6001D8, 0x540000C8, insn("mov w0, #7")),
        (0x6001DC, 0xD2800540, insn("csel w5, w5, w0, eq")),
        (0x6001E0, 0x9AC22400, insn("nop")),
        (0x6001E4, 0x72000000, insn("nop")),
        (0x6001E8, 0x528000E0, insn("nop")),
        (0x6001EC, 0x1A8000A5, insn("nop")),
        (0x6003EC, 0x7100145F, insn("cmp w2, #6")),
        (0x6003F4, 0x540000C8, insn("mov w0, #7")),
        (0x6003F8, 0xD2800540, insn("csel w5, w5, w0, eq")),
        (0x6003FC, 0x9AC22400, insn("nop")),
        (0x600400, 0x72000000, insn("nop")),
        (0x600404, 0x528000E0, insn("nop")),
        (0x600408, 0x1A8000A5, insn("nop")),
        (0x600074, 0x97F623EB, branch(0x600074, syms["fast_alloc_protect_views"], link=True)),
        (0x5FFE98, 0x52800021, insn("mov w2, w25")),
        (0x5FFEB0, 0x17F62880, branch(0x5FFEB0, syms["fast_publish_changed"], link=False)),
        (0x60138C, 0xF94007E0, branch(0x60138C, syms["fast_alloc_addr_protect"], link=False)),
        (0x5FFC0C, 0xB9400000, branch(0x5FFC0C, syms["fast_release_check_prot"], link=True)),
        (0x5FFCA0, 0x97F624E0, branch(0x5FFCA0, syms["fast_release_protect_views"], link=True)),
        (0x5FFD3C, 0x97F628DD, branch(0x5FFD3C, syms["fast_release_memory_changed"], link=True)),
        # --- fast-EFI v3 new fixes ---
        # #1A: rate-limit efi_providers_refresh in efi_execution_syscall
        (0x3DB290, 0x97FEE2BC, branch(0x3DB290, syms["fast_providers_refresh"], link=True)),
        # #1B-guard: invalidate fast host-RAM map cache when AllocatePages fails (e.g. EFI_NOT_FOUND)
        (0x3DCB04, 0x94088DA3, branch(0x3DCB04, syms["fast_alloc_pages_guard"], link=True)),
        # #1C: SerialIo default timeout 1,000,000 us -> 1,000 us + RX cap in serial_transfer
        (0x39B77C, 0x52884800, insn("mov w0, #1000")),
        (0x39B780, 0x72A001E0, insn("nop")),
        (0x39B544, 0x52884801, insn("mov w1, #1000")),
        (0x39B548, 0x72A001E1, insn("nop")),
        (0x39BF58, 0xB9437F21, branch(0x39BF58, syms["fast_serial_timeout"], link=True)),
        # #2A: async nanosic_probe + ExitBootServices completion guard
        (0x158160, 0xD102C3FF, branch(0x158160, syms["async_nanosic_probe"], link=False)),
        (0x3DB008, 0x940009D2, branch(0x3DB008, syms["fast_boot_exit_guard"], link=True)),
    ]

    mod = bytearray(kernel)
    for at, exp, new in patches:
        cur = struct.unpack_from("<I", kernel, at)[0]
        assert cur == exp, f"Mismatch at {at:#x}: got {cur:#010x}, expected {exp:#010x}"
        struct.pack_into("<I", mod, at, new)

    mod[BLK_A_START : BLK_A_START + len(bins[".blk_a"])] = bins[".blk_a"]
    mod[BLK_B_START : BLK_B_START + len(bins[".blk_b"])] = bins[".blk_b"]
    mod[BLK_C_START : BLK_C_START + len(bins[".blk_c"])] = bins[".blk_c"]
    mod[BLK_D_START : BLK_D_START + len(bins[".blk_d"])] = bins[".blk_d"]
    choose_pad = bins[".blk_choose"] + b"\x1f\x20\x03\xd5" * ((CHOOSE_END - CHOOSE_START - len(bins[".blk_choose"])) // 4)
    mod[CHOOSE_START:CHOOSE_END] = choose_pad

    candidate = bytes(mod)
    OUT_KRAW.write_bytes(candidate)

    gz = zlib.compressobj(9, zlib.DEFLATED, 31)
    payload = gz.compress(candidate) + gz.flush() + dtb
    rp = page + align(len(payload), page)
    span = align(rp + len(ramdisk), page)
    assert align(span, 4096) <= vp
    out = bytearray(len(raw))
    out[:page] = raw[:page]
    out[page : page + len(payload)] = payload
    out[rp : rp + len(ramdisk)] = ramdisk
    out[vp : vp + len(vbmeta)] = vbmeta
    out[-64:] = raw[-64:]
    struct.pack_into("<I", out, 8, len(payload))
    out[576:596] = boot_id(payload, ramdisk)
    struct.pack_into(">Q", out, len(out) - 52, span)
    assert unpack(bytes(out)) == (candidate, dtb, ramdisk, vbmeta, page, vp)
    OUT_AUX.write_bytes(out)
    print("WROTE AUX:", OUT_AUX, "SHA-256:", hashlib.sha256(out).hexdigest())

    # Pack into build/winaux.bin, build/payload/*, build/dual-boot-a.img (target=menu) + test copy if requested
    sys.path.insert(0, str(DB))
    import build_winaux
    build_winaux.AUTOBOOT_UNIT_YAML = FAST_AUTOBOOT_UNIT_YAML
    sys.argv = [
        "build_winaux.py",
        "--auxos-img", str(OUT_AUX),
        "--pogo-fw", "/home/ubuntu/piano/src/xiaomipad-8pro-mainline/firmware/nanosic/piano/MCU_Upgrade.bin",
        "--output", str(BUILD_DIR / "winaux.bin"),
        "--manifest", str(BUILD_DIR / "winaux.manifest.json"),
    ]
    build_winaux.main()
    shutil.copy2(BUILD_DIR / "winaux.bin", BUILD_DIR / "payload/winaux.bin")

    pol = json.loads((BUILD_DIR / "payload/policy.json").read_text())
    wa = json.loads((BUILD_DIR / "winaux.manifest.json").read_text())
    pol["winaux_sha256"] = wa["sha256"]
    pol["winaux_bytes"] = wa["bytes"]
    pol["winaux_payload_sha256"] = wa["payload_sha256"]
    (BUILD_DIR / "payload/policy.json").write_text(json.dumps(pol, indent=2) + "\n")

    dual_img = str(BUILD_DIR / "dual-boot-a.img")
    subprocess.run(
        [str(BUILD_DIR / "bin-host/piano-dual-repack"), "install", "--device", STOCK, "--payload-dir", str(BUILD_DIR / "payload"), "--output", dual_img],
        check=True,
    )
    print("READY DUAL-BOOT IMG (target=menu):", dual_img, "SHA-256:", hashlib.sha256(pathlib.Path(dual_img).read_bytes()).hexdigest())


if __name__ == "__main__":
    main()
