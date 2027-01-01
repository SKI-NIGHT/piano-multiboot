# Piano MultiBoot v2 Architecture & Binary Specification

> Looking for installation and usage instructions? See [README.md](../README.md) ([English](../README.en.md)). This document is the developer reference for on-partition binary formats and runtime protocols.

This document describes the on-partition binary layout and runtime protocols shared identically by:

- `selector/` (AArch64 bare-metal Pre-UEFI selector)
- `android-tools/` (`piano-multiboot-repack` & `piano-multiboot-request` C CLI)
- `tools/piano_multiboot_offline.py` (pure-Python offline manager)
- `module/` (Android KernelSU / SukiSU / Magisk module & WebUI)

> Credit: The Combined BOOT layout and lossless stock restoration catalog design build upon the pioneering work of [Project SunUEFI](https://github.com/slwyts/Project-SunUEFI).

---

## 1. 96 MiB Combined BOOT Layout

Within the 96 MiB (`100,663,296` bytes) Android boot v3/v4 partition (`boot_a` / `boot_b`):

```text
0x00000000 ┌────────────────────────────────────────────────────────┐
           │ Android Boot Header v3/v4 (4 KiB; kernel_size expanded)│
0x00001000 ├────────────────────────────────────────────────────────┤
           │ Stock Android GKI Kernel (in-place; code1 patched -> B)│
           │   ... zero-padded up to align4K(OriginalImageSize) ... │
req_off    ├────────────────────────────────────────────────────────┤
           │ PIANO-NEXTv1 v2 Ping-Pong Request Pages (8 KiB = 2×4K) │
sel_off    ├────────────────────────────────────────────────────────┤
           │ selector.bin (position-independent, <= 128 KiB, 0 .bss)│
           │   └─ Embedded PIANO_MULTI_META (1024 B @ metadata_off) │
entry_1    ├────────────────────────────────────────────────────────┤
           │ PIANO-UEFIv1 Container #1 (4 KiB aligned)              │
           │ ... up to 5 secondary PIANO-UEFIv1 containers ...      │
pogo_off   ├────────────────────────────────────────────────────────┤
           │ [Optional] Fallback Nanosic WN8030 Pogo FW LZ4         │
cat_off    ├────────────────────────────────────────────────────────┤
           │ PIANO-RSTRv1 v3 Lossless Stock Restoration Catalog     │
           │   (320 B header + 4 KiB hdr + 64 B khead + sparse tail)│
new_sec    ├────────────────────────────────────────────────────────┤
           │ Original Ramdisk & Boot Signature Sections (if any)    │
avb_off    ├────────────────────────────────────────────────────────┤
           │ Unsigned AVB0 Descriptor + 64 B AVBf Footer (at 96M-64)│
0x06000000 └────────────────────────────────────────────────────────┘
```

---

## 2. `PIANO-MULTIv2` Metadata (`1024` Bytes)

Embedded at `multiboot_metadata` inside `selector.bin` (see `selector/BootSelect.h`):

| Offset | Size | Field | Description |
| --- | --- | --- | --- |
| `0` | 16 | `Magic` | `"PIANO-MULTIv2\0\0\0"` |
| `16` | 4 | `Version` | `2` |
| `20` | 4 | `Size` | `1024` |
| `24` | 8 | `SelectorOffset` | Kernel-relative offset of `selector.bin` |
| `32` | 8 | `OriginalImageSize` | Original GKI `image_size` span |
| `40` | 8 | `OriginalCode0/1` | Saved original ARM64 `code0` & `code1` instructions |
| `48` | 4 | `EntryCount` | `1..6` (Entry 0 = stock Android, Entries 1..5 = secondary) |
| `52` | 4 | `Flags` | Reserved (`0`) |
| `56` | 8 | `ContainerBytes` | Expanded `kernel_size` covering selector, payloads & RSTRv1 |
| `64` | 16 | `PogoFwOff/Bytes` | Shared WN8030 LZ4 keyboard firmware extent (if present) |
| `80` | 32 | `BundleSha256` | SHA-256 of active entry table; first 16 B = `PIANO-NEXTv1` generation |
| `112` | 144 | `Reserved` | Zero-filled |
| `256` | 768 | `Entries[6]` | Six 128-byte `PIANO_BOOT_ENTRY` records |

Each `PIANO_BOOT_ENTRY` (128 bytes) holds `EntryId`, `Kind` (`ANDROID=1`, `UEFI_SUNUEFI=2`, `UEFI_RAW=3`, `AUXOS=4`), `Flags` (`PRESENT`, `HIDDEN`, `ZERO_X0`), `IconKind`, `AccentRgb`, 16-byte NUL-terminated ASCII `Name` (max 15 chars), `PayloadOff/Bytes`, and 7 kind-specific `Param0..Param6` fields.

---

## 3. `PIANO-UEFIv1` Unified Container (`256`-Byte Header in Page 0)

Every secondary OS/UEFI payload is normalized into a 4 KiB-aligned `PIANO-UEFIv1` container:

- `0..15`: `"PIANO-UEFIv1\0\0\0\0"`
- `16..47`: `Version=1`, `HeaderBytes=256`, `TotalBytes`, `Kind`, `EntryFlags`, `IconKind`, `AccentRgb`
- `48..63`: Default ASCII `Name` (max 15 chars + NUL)
- `64..119`: `Param0..Param6` (container-relative offsets and byte lengths)
- `120..135`: Embedded Pogo LZ4 relative offset & length
- `136..167`: `SHA-256(container[4096 : TotalBytes])`

---

## 4. `PIANO-NEXTv1` v2/v3 Atomic Request Pages (`8 KiB`)

Two consecutive 4 KiB pages at `PAGE + align4K(OriginalImageSize)` implement power-loss-safe ping-pong updates:

- `0..15`: `"PIANO-NEXTv1\0\0\0\0"`
- `16..23`: `Version` (`2` when `RequestFlags == 0`, `3` when `RequestFlags != 0`), `RecordBytes=64`
- `24..31`: Monotonic `Sequence` (`uint64`)
- `32..35`: `Target` (`0` = interactive menu defaulting to Entry `0`, `1..6` = default `Entries[Target - 1]`)
- `36..39`: IEEE CRC32 over bytes `0..63` (with bytes `36..39` zeroed)
- `40..55`: `Generation[16]` (must equal `BundleSha256[0..15]`)
- `56..59`: `HiddenMask` (`uint32`; bit `i` hides `Entries[i]` in chooser, bit `0` always forced `0`; strictly interlocked with the default boot target across WebUI, CLI, and runtime fallback)
- `60..63`: `RequestFlags` (`uint32`; v2 requires `0`; v3 fields):
  - bit `0` (`1U << 0`): `USB_CHARGER` off-mode charging intercept on cold USB/DC charger wakeup via `bootinfo.pureason`, injecting `androidboot.mode = "charger"` into `initrd` `bootconfig` and booting Entry `0`
  - bit `1` (`1U << 1`): `TIMEOUT_SET` — when set, bits `8..15` encode `TimeoutSec` (`0..60`; `0` = skip menu for direct boot, `1..60` = interactive menu countdown). Canonicalization (`Android + 5s -> Target=0, TIMEOUT_SET=0`; `any + 0s -> Target=idx+1, TIMEOUT_SET=0`) preserves wire compatibility with older selectors.

On read, both pages are independently verified against `Generation` and CRC32; the valid page with the higher `Sequence` wins. `HiddenMask` is strictly respected at boot (hidden entries are never displayed; if fewer than 2 entries are visible, the chooser and key-hold check are skipped). Holding **only the Power key** at startup bypasses the `USB_CHARGER` intercept, and in `0s` direct-boot mode (when `>= 2` entries are visible) a continuous single-key Power hold (`250 ms` silent debounce + `1250 ms` visual progress overlay = `1.5 s` total, overlapping non-blocking WN8030 keyboard pre-initialization, with release debounce and transient SPMI fault tolerance) opens the chooser in paused mode (`StartPaused = 1`). Releasing early or pressing a combo key restores the original splash pixels and proceeds directly to the default OS.

---

## 5. `PIANO-RSTRv1` v3 Lossless Catalog

Stores the original 4 KiB Android boot header, original first 64 bytes of the GKI kernel, SHA-256 of the stock kernel and full 96 MiB stock `boot.img`, selector & bundle digests, plus sparse non-zero tail records after `PAGE + orig_kernel_bytes`. Reconstructing stock `boot` is deterministic and verified byte-for-byte via SHA-256.

---

## 6. Android A/B OTA State Machine (`module/manager.sh`)

- `not_installed`: Active slot is stock BOOT and no prior installation marker (`install-state.json`) exists (fresh assistant-only install or user manually restored stock).
- `post_reboot_ota`: Active slot is stock BOOT while `install-state.json` exists (OS update overwrote the slot after reboot).
- `pre_reboot_ota` / `pre_reboot_ota_candidate`: Update Engine (`system-updated-marker` / `bootctl` active-slot flip) or inactive-slot SHA-256 change detected before reboot; user can pre-patch inactive slot in one tap.
- `pre_reboot_ota_patched`: Inactive slot is already wrapped with matching MultiBoot v2 core; safe to reboot.
- `ota_in_progress`: Update Engine actively writing inactive slot (`update-state-next-data-offset != 0`); write actions blocked until OTA finishes.
- `migrate_multiboot`: Official SunUEFI `SUNUEFI-SPLITv1` combined BOOT detected with verified lossless `SUNUEFI-RSTRv1` restoration. Any other non-v2 wrapper is reported as unsupported (`foreign_restorable=false`) and is never overwritten.

---

## 7. Supported Inputs (v2.0.0)

BOOT images accepted by `install` / `restore`: stock Android v3/v4 BOOT, `PIANO-MULTIv2`, and official `SUNUEFI-SPLITv1` + `SUNUEFI-RSTRv1`.

Files accepted by `import-uefi` / `pack-uefi` (identical detection in C and Python, no hints or base containers):

| `source_format` | Input | Container kind |
| --- | --- | --- |
| `piano_uefi` | Native `PIANO-UEFIv1` `.uefi` (verifies embedded Pogo LZ4 + `NANO IC` checksum) | unchanged (metadata / AuxiliaryOS policy restamped) |
| `sunuefi_boot_img` | Official SunUEFI combined `boot.img` (`SUNUEFI-SPLITv1`, no `RSTRv1` required) | `UEFI_SUNUEFI` |
| `sunuefi_fastboot_img` | Official `SunUEFI-UEFI-Fastboot.img` (`ANDROID!` v0..v4, gzip BootShim+3 MiB FD + trailing DTB discarded, `SUNUEFI-APPv1` ramdisk) | `UEFI_SUNUEFI` |
| `auxos_img` | AuxiliaryOS `ANDROID!` v0..v2 image (compact or 96 MiB zero-padded + AVBf) | `AUXOS` |
| `android_uefi_img` | `ANDROID!` v0..v4 wrapped `[BootShim + UEFI FD]` (raw or gzip, trailing DTB discarded, never sets `ZERO_X0`), e.g. Project Mu | `UEFI_RAW` |
| `uefi_bootshim_fd` / `unixnu_bin` | Raw `[BootShim + UEFI FD (+ DTB)]` (`unixnu_bin` sets `ZERO_X0` only on explicit UniXNU fingerprint / Apple DTB) | `UEFI_RAW` |

No BootShim is bundled; raw FDs without an embedded BootShim are rejected.
