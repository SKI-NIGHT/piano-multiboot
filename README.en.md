# Piano MultiBoot

[简体中文](README.md) | **English**

[![CI & Release](https://github.com/SKI-NIGHT/piano-multiboot/actions/workflows/ci-release.yml/badge.svg)](https://github.com/SKI-NIGHT/piano-multiboot/actions/workflows/ci-release.yml)
[![Device](https://img.shields.io/badge/Device-Xiaomi%20Pad%208%20Pro%20(piano)-38bdf8.svg)](docs/ARCHITECTURE.md)
[![SoC](https://img.shields.io/badge/SoC-Snapdragon%208%20Elite%20(SM8750)-f59e0b.svg)](docs/ARCHITECTURE.md)
[![Protocol](https://img.shields.io/badge/Protocol-PIANO--MULTIv2%20%2B%20PIANO--UEFIv1-10b981.svg)](docs/ARCHITECTURE.md)
[![License](https://img.shields.io/badge/License-BSD--2--Clause--Patent-6366f1.svg)](LICENSE)

Unified **Pre-UEFI Multi-Boot Chain**, **Android WebUI Module**, and **Pure-Python PC Offline Image Manager** for **Xiaomi Pad 8 Pro (`piano` / Qualcomm SM8750)**.

Built around a non-destructive **Combined BOOT** architecture, Piano MultiBoot hosts **1 to 6 OS / UEFI entries** (fixed Entry 0 = stock Android GKI + up to 5 dynamic Windows / Linux / macOS / custom UEFI payloads) inside the standard 96 MiB `boot` partition — **without erasing stock `dtbo`, without breaking stock HyperOS or Recovery**, and with **byte-exact lossless stock BOOT restoration** at any time.

> [!IMPORTANT]
> **Attribution & Special Thanks — Project SunUEFI**
> This project's Combined BOOT zero-`dtbo`-erase architecture, lossless stock BOOT restoration catalog design, Snapdragon 8 Elite (`piano`) Pre-UEFI bring-up, `PianoUEFI-product.fd` / `SUNUEFI-APPv1` (SimpleInit) Linux ecosystem compatibility, and Nanosic WN8030 magnetic keyboard firmware integration are deeply inspired by and built upon the pioneering work of **[Project SunUEFI](https://github.com/slwyts/Project-SunUEFI)** (`slwyts/Project-SunUEFI`). Sincere thanks to the Project SunUEFI authors and community! See [Credits & Acknowledgments](#credits--acknowledgments) for full attribution.

---

## Architecture Overview

```mermaid
flowchart LR
    ABL["Xiaomi XBL / ABL"] --> SEL["Pre-UEFI Selector<br/>PIANO-MULTIv2 · 60fps Dark Dock<br/>Vol Keys / Pogo Keyboard 1..6"]
    SEL -->|"Entry 0 (5s default)"| AND["Stock Android GKI<br/>Untouched HyperOS"]
    SEL -->|"KIND=AUXOS"| WIN["AuxiliaryOS<br/>fast-EFI v3 + TZC5<br/>Windows 11 ARM64"]
    SEL -->|"KIND=UEFI_SUNUEFI"| LIN["SunUEFI (EDK2)<br/>SimpleInit APPv1<br/>Mainline Linux"]
    SEL -->|"KIND=UEFI_RAW"| MAC["UniXNU / Custom UEFI<br/>BootShim + UEFI FD (+ DTB)"]
```

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for full binary specifications (`PIANO-MULTIv2`, `PIANO-UEFIv1`, `PIANO-NEXTv1` v2, and `PIANO-RSTRv1` v3).

---

## Key Features

- **Bare-Metal 60fps Pre-UEFI Chooser (`selector/`)**: Position-independent, zero-relocation, zero-`.bss` (`< 128 KiB`) AArch64 selector featuring a dynamic 2/3/4/5/6-card Dark Horizontal Dock UI on the inherited 3200×2136 framebuffer, EL1 1:1 MMU burst blitting, volume-key control, and **Nanosic WN8030 magnetic keyboard** support (`1..6`, arrows, `Enter`, `Esc`).
- **Unified Self-Verifying Payloads (`PIANO-UEFIv1`)**: 256-byte header + SHA-256 verification. Auto-detects and converts `.uefi`, AuxiliaryOS `.img` (optional `autoboot-windows` injection), SunUEFI `app.bin`/`fd.bin`/`boot.img`, UniXNU `.bin`, and raw UEFI `.fd` (auto-prepends 432 B `BootShim`).
- **Atomic 8 KiB Boot Request Pages (`PIANO-NEXTv1` v2)**: Ping-pong dual-page writes with monotonic sequence & IEEE CRC32. Switching next-boot target or toggling menu visibility (`HiddenMask`) modifies only 4 KiB (~40 ms, power-loss safe, no 96 MiB repack required). Holding a volume key at boot always overrides direct-boot and reveals all hidden entries.
- **Lossless Stock Restoration (`PIANO-RSTRv1` v3)**: Mandatory in-memory 96 MiB roundtrip self-check before writing; supports byte-exact stock restoration and lossless migration from legacy `PIANO-MULTIv1`, `PIANO-DUALv1`, and `SUNUEFI-SPLITv1`.
- **Android Module & WebUI (`module/`)**: Works on KernelSU / SukiSU / Magisk with two-stage fast loading, real-time streaming progress & log modal, assistant-only zero-preselection staging mode, dynamic boot-mode sync, and full A/B OTA detection + pre-reboot inactive-slot patching.
- **Pure-Python PC Offline CLI (`tools/piano_multiboot_offline.py`)**: Zero third-party dependencies, strictly file-to-file (refuses `/dev/*` and `\\.\*` device paths, refuses in-place overwrite), verified **100% byte-identical** to the C `piano-multiboot-repack` output across all 96 MiB.

---

## Quick Start

### Option A: Android Module (KernelSU / SukiSU / Magisk)

1. Flash `Piano-MultiBoot-Dual-v1.1.0.zip` (~15 MiB) or `Piano-MultiBoot-Quad-v1.1.0.zip` (~47 MiB) in KernelSU / SukiSU / Magisk:
   - **Volume+**: Immediately patch the active `boot` slot with the ZIP's default entries (with 96 MiB readback verification).
   - **Volume−** (or timeout): Install the assistant module only without touching `boot` (starts with 0 preselected built-in payloads so you can pick entries freely in WebUI).
2. Reboot Android once after a fresh install to activate the module, then open the module **WebUI**.

### Option B: PC Pure-Python Offline Tool (Zero Device I/O)

```bash
# Inspect any 96 MiB boot.img (stock, MultiBoot v2, or legacy)
python3 tools/piano_multiboot_offline.py status boot_stock.img

# Pack with a preset or custom entries (always writes a new --output file)
python3 tools/piano_multiboot_offline.py install -i boot_stock.img -o boot_quad.img --preset quad
python3 tools/piano_multiboot_offline.py install -i boot_stock.img -o boot_custom.img \
  --entry windows --entry "UEFI_SHELL|uefi|A855F7|MyUEFI.fd"

# Add, rename, upgrade, remove, or switch target / HiddenMask offline
python3 tools/piano_multiboot_offline.py add -i boot_quad.img -o boot_5os.img -f MyUEFI.fd --name "UEFI SHELL" --icon uefi
python3 tools/piano_multiboot_offline.py rename -i boot_5os.img -o boot_ren.img -e "UEFI SHELL" --name "EDK2_2.1+"
python3 tools/piano_multiboot_offline.py switch -i boot_ren.img -o boot_win.img --target windows --hide macos
python3 tools/piano_multiboot_offline.py remove -i boot_win.img -o boot_4os.img -e macos

# Losslessly restore byte-exact 96 MiB stock Android boot.img
python3 tools/piano_multiboot_offline.py restore -i boot_quad.img -o boot_restored_stock.img
```

---

## AuxiliaryOS Windows Direct Boot

In the WebUI, set automatic Windows startup and the AuxiliaryOS menu duration during import or upgrade, or use the gear button for an existing AuxiliaryOS entry. Turning off direct boot restores the original AuxiliaryOS menu. With direct boot enabled, **0 seconds** skips the AuxiliaryOS menu and **1–60 seconds** displays an interactive countdown before starting Windows. To skip the outer MultiBoot menu as well, set the default boot target to that entry.

Automatic startup requires a unique Windows Boot Manager. If it is missing or ambiguous, AuxiliaryOS opens its normal menu. The PC tool edits an existing BOOT image without reimporting the source file.

    python3 tools/piano_multiboot_offline.py windows-direct -i boot_quad.img -o boot_direct.img -e "WINDOWS DP" --direct-windows 1 --windows-menu-seconds 0

The status command reports the direct boot setting per AuxiliaryOS entry. The same flags are available during import with pack-uefi, install, add, and upgrade. Omitting both flags during a prepacked AuxiliaryOS import preserves its settings.

## Entry Naming Rules (Enforced Across All 4 Layers)

- **Length**: `1..15` ASCII characters (trimmed, collapsed spaces, uppercased).
- **Allowed charset**: `A-Z`, `0-9`, space, `-`, `_`, `.`, `+` (must include at least one alphanumeric character).
- **Reserved / uniqueness**: `ANDROID` is reserved for Entry 0; duplicate names (case-insensitive) are rejected across WebUI, shell, C CLI, and the Python offline tool.

---

## Building & Testing

```bash
# Build ARM64 static & host x86_64 C CLI tools
bash tools/build_android_tools.sh

# Full build (selector + CLI + payloads + Dual/Quad module ZIPs)
bash build_all.sh

# Run the 13-stage verification suite (includes 5000+ fast-EFI tests & Python <-> C 96 MiB parity)
bash tests/run_tests.sh
```

---

## Credits & Acknowledgments

- **[Project SunUEFI](https://github.com/slwyts/Project-SunUEFI)** (`@slwyts` & contributors): Pioneering Combined BOOT architecture, lossless `RSTRv1` restoration concept, `piano` (SM8750) EDK2 UEFI & `SUNUEFI-APPv1` (SimpleInit) ecosystem, Nanosic WN8030 keyboard firmware research, and seamless `SUNUEFI-SPLITv1` compatibility.
- **[UniXNU](https://github.com/UniXNU/UniXNU)**: ARM64 UEFI boot-chain research and `mu_basecore` foundation.
- **AuxiliaryOS / Project Aloha / EDK2 (`mu_basecore`)**: Windows on ARM boot environment and `libfdt` / UEFI headers.
- **[KernelSU](https://github.com/tiann/KernelSU)** / **SukiSU** / **Magisk**: Android module & WebUI runtime.

## License

Licensed under **[BSD-2-Clause-Patent](LICENSE)**. Please preserve original copyright & SPDX headers and maintain attribution links to [Project SunUEFI](https://github.com/slwyts/Project-SunUEFI) when redistributing or deriving from this work.

## Lite: BootShim and bundled keyboard firmware

Lite and PC bundles include a source-built BSD-2-Clause-Patent SunUEFI BootShim for compatible FDs linked at 0xA7100000 with size 0x300000. Other FDs require a matching shim or a pre-wrapped payload. See [vendor/sunuefi](vendor/sunuefi). Lite and PC release bundles include pogo_fw.lz4, converted from the pinned upstream OEM WN8030 binary. No third-party OS payload is included. The OEM firmware is not covered by the BSD source license; redistribution rights have not been independently established. See [third-party notices](vendor/sunuefi/README.md). The following commands are only needed for source builds or manual regeneration.

```bash
python3 tools/prepare_pogo.py --download -o pogo_fw.lz4
# or: python3 tools/prepare_pogo.py --input MCU_Upgrade.bin -o pogo_fw.lz4
```

For the PC bundle omit tools/ from the script path. Place the result in payload/ for offline use, or explicitly copy it as root to the installed module's `/data/adb/modules/piano_multiboot/payload/pogo_fw.lz4` and reinstall the wrapper via WebUI. Copying alone does not change BOOT; the preparation tool performs no device I/O. A verified global Pogo firmware in the active payload directory takes priority over firmware embedded in an entry so updates take effect.
