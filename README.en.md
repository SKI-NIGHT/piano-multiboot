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
- **Unified Self-Verifying Payloads (`PIANO-UEFIv1`)**: 256-byte header + SHA-256 + embedded Pogo `NANO IC` firmware verification. Accurately detects 4 unified import formats: (1) native `.uefi`; (2) official SunUEFI images (96 MiB `SUNUEFI-SPLITv1` combined `boot.img` or standalone `SunUEFI-UEFI-Fastboot.img`); (3) AuxiliaryOS `.img` (`ANDROID!` v0–v2, compact or 96 MiB + AVBf, with optional `autoboot-windows` injection); (4) UEFI images carrying their own BootShim (raw binary or `ANDROID!`-wrapped Project Mu / EDK2 / UniXNU, stripping trailing fastboot DTB).
- **Atomic 8 KiB Boot Request Pages (`PIANO-NEXTv1` v2)**: Ping-pong dual-page writes with monotonic sequence & IEEE CRC32. Switching next-boot target or toggling menu visibility (`HiddenMask`) modifies only 4 KiB (~40 ms, power-loss safe, no 96 MiB repack required); reinstalling or renaming entries preserves target and hidden state via unique `payload_sha` fallback. Holding a volume key at boot always overrides direct-boot and reveals all hidden entries.
- **Lossless Stock Restoration (`PIANO-RSTRv1` v3)**: Mandatory in-memory 96 MiB roundtrip self-check before writing; supports byte-exact stock restoration (even when `/data` is full / `ENOSPC`) and lossless migration from the official SunUEFI `SUNUEFI-SPLITv1` (with `SUNUEFI-RSTRv1`) combined BOOT, automatically extracting and preserving the embedded `LINUX` entry.
- **Android Module & WebUI (`module/`)**: Works on KernelSU / SukiSU / Magisk with two-stage fast loading, real-time streaming progress & log modal, import staging queue (never flashes BOOT early), dynamic boot-mode sync, and full A/B OTA detection + pre-reboot inactive-slot patching.
- **Pure-Python PC Offline CLI (`tools/piano_multiboot_offline.py`)**: Zero third-party dependencies, strictly file-to-file (refuses `/dev/*` and `\\.\*` device paths, refuses in-place overwrite), verified **100% byte-identical** to the C `piano-multiboot-repack` output across all 96 MiB.

---

## Quick Start

### Option A: Android Module (KernelSU / SukiSU / Magisk)

[Releases](https://github.com/SKI-NIGHT/piano-multiboot/releases) ship the following assets:

| Asset | Contents |
| --- | --- |
| **`Piano-MultiBoot-Lite-v2.0.0.zip`** | KernelSU / SukiSU / Magisk assistant module with source-built Selector, static ARM64 tools and the WN8030 keyboard firmware. **No third-party OS payloads**; import them in the WebUI. |
| **`piano-multiboot-offline-pc-v2.0.0.zip`** | PC pure-Python offline tool bundle (`selector.bin` / `pogo_fw.lz4` / `policy.json` plus Linux x86_64 C CLI). |
| **`piano-multiboot-cli-arm64-v2.0.0.tar.gz`** | Static Android ARM64 CLI (`piano-multiboot-repack` / `piano-multiboot-request`) plus `payload/` (`selector.bin` / `pogo_fw.lz4` / `policy.json`). |
| `SHA256SUMS.txt` | SHA-256 checksums of the assets above. |

> [!NOTE]
> Since v2.0.0 only the Lite module is published: no Dual / Quad bundles or built-in presets, no bundled BootShim, and no support for early transition formats such as `PIANO-MULTIv1` / `PIANO-DUALv1` (flash the matching stock BOOT first).

1. Flash `Piano-MultiBoot-Lite-v2.0.0.zip` in KernelSU / SukiSU / Magisk. Flashing **only installs module files and never modifies `boot`**.
2. Reboot Android once to activate the module, then open the module **WebUI** and use `+ Add` to import a `.uefi`, an official SunUEFI image (`boot.img` or `SunUEFI-UEFI-Fastboot.img`), an AuxiliaryOS `.img`, or a UEFI image carrying its own BootShim (raw or `ANDROID!`-wrapped Project Mu / EDK2 / UniXNU), and tap **Install**. If the device already runs an official `SUNUEFI-SPLITv1` (with `SUNUEFI-RSTRv1`) combined BOOT, you can tap **Upgrade** directly without pre-importing anything — the embedded `LINUX` entry is preserved automatically.

### Option B: PC Pure-Python Offline Tool (Zero Device I/O)

In the extracted `piano-multiboot-offline-pc-v2.0.0.zip`, the script sits at the bundle root and built-in components live in `payload/`. Examples below use repository paths; drop the `tools/` prefix when using the release bundle.

```bash
# Inspect any 96 MiB boot.img (stock, MultiBoot v2, or SunUEFI combined)
python3 tools/piano_multiboot_offline.py status boot_stock.img

# Pack with your own payloads (always writes a new --output file)
#   --entry format: "NAME|ICON|ACCENT|PATH" (ICON: linux / macos / windows / uefi; empty ACCENT = icon default)
python3 tools/piano_multiboot_offline.py install -i boot_stock.img -o boot_mb.img --payload-dir payload \
  --entry "WINDOWS|windows||AuxiliaryOS.img" \
  --entry "MACOS|macos||macos.uefi"

# Add, rename, upgrade, remove, or switch target / HiddenMask offline
python3 tools/piano_multiboot_offline.py add -i boot_mb.img -o boot_3os.img -f MyUEFI.img --name "UEFI SHELL" --icon uefi
python3 tools/piano_multiboot_offline.py rename -i boot_3os.img -o boot_ren.img -e "UEFI SHELL" --name "EDK2_2.1+"
python3 tools/piano_multiboot_offline.py switch -i boot_ren.img -o boot_win.img --target windows --hide macos
python3 tools/piano_multiboot_offline.py remove -i boot_win.img -o boot_2os.img -e macos

# Losslessly restore byte-exact 96 MiB stock Android boot.img
python3 tools/piano_multiboot_offline.py restore -i boot_mb.img -o boot_restored_stock.img
```

---

## AuxiliaryOS Windows Direct Boot

In the WebUI, set automatic Windows startup and the AuxiliaryOS menu duration during import or upgrade, or use the gear button for an existing AuxiliaryOS entry. Turning off direct boot restores the original AuxiliaryOS menu. With direct boot enabled, **0 seconds** skips the AuxiliaryOS menu and **1–60 seconds** displays an interactive countdown before starting Windows. To skip the outer MultiBoot menu as well, set the default boot target to that entry.

Automatic startup requires a unique Windows Boot Manager. If it is missing or ambiguous, AuxiliaryOS opens its normal menu. The PC tool edits an existing BOOT image without reimporting the source file.

    python3 tools/piano_multiboot_offline.py windows-direct -i boot_mb.img -o boot_direct.img -e windows --direct-windows 1 --windows-menu-seconds 0

The status command reports the direct boot setting per AuxiliaryOS entry. The same flags are available during import with pack-uefi, install, add, and upgrade. Omitting both flags during a prepacked AuxiliaryOS import preserves its settings.

## Entry Naming Rules (Enforced Across All 4 Layers)

- **Length**: `1..15` ASCII characters (trimmed, collapsed spaces, uppercased).
- **Allowed charset**: `A-Z`, `0-9`, space, `-`, `_`, `.`, `+` (must include at least one alphanumeric character).
- **Reserved / uniqueness**: `ANDROID` is reserved for Entry 0; duplicate names (case-insensitive) are rejected across WebUI, shell, C CLI, and the Python offline tool.

---

## Building & Testing

```bash
# One-shot build: selector + CLI + keyboard firmware + the three release artifacts (build/release-dist/)
bash build_all.sh

# Or step by step
bash tools/build_selector.sh
bash tools/build_android_tools.sh
python3 tools/prepare_pogo.py --download -o build/pogo_fw.lz4
bash tools/package_release.sh

# Self-contained verification suite (no external images; optional PIANO_REAL_IMAGES_DIR for C/Python real-image parity)
bash tests/run_tests.sh
```

---

## Lite: bundled keyboard firmware and BootShim notes

All three release artifacts include `pogo_fw.lz4`, converted from the pinned upstream OEM WN8030 binary, together with `policy.json`. No third-party OS payload is included. The OEM firmware is not covered by the BSD source license; redistribution rights have not been independently established. See [third-party notices](vendor/sunuefi/README.md).

Since v2.0.0 no BootShim is bundled: imported UEFI images must carry their own BootShim matching their FD_BASE / FD_SIZE (official SunUEFI, Project Mu, EDK2 and UniXNU releases do). Raw `.fd` files without a BootShim are rejected. The following commands are only needed for source builds or manual firmware regeneration.

```bash
python3 tools/prepare_pogo.py --download -o pogo_fw.lz4
# or: python3 tools/prepare_pogo.py --input MCU_Upgrade.bin -o pogo_fw.lz4
```

Place the result in payload/ for offline use, or explicitly copy it as root to the installed module's `/data/adb/modules/piano_multiboot/payload/pogo_fw.lz4` and reinstall the wrapper via WebUI. Copying alone does not change BOOT; the preparation tool performs no device I/O. A verified global Pogo firmware in the active payload directory takes priority over firmware embedded in an entry so updates take effect.

---

## Credits & Acknowledgments

- **[Project SunUEFI](https://github.com/slwyts/Project-SunUEFI)** (`@slwyts` & contributors): Pioneering Combined BOOT architecture, lossless `RSTRv1` restoration concept, `piano` (SM8750) EDK2 UEFI & `SUNUEFI-APPv1` (SimpleInit) ecosystem, Nanosic WN8030 keyboard firmware research, and seamless `SUNUEFI-SPLITv1` compatibility.
- **[UniXNU](https://github.com/UniXNU/UniXNU)**: ARM64 UEFI boot-chain research and `mu_basecore` foundation.
- **AuxiliaryOS / Project Aloha / EDK2 (`mu_basecore`)**: Windows on ARM boot environment and `libfdt` / UEFI headers.
- **[KernelSU](https://github.com/tiann/KernelSU)** / **SukiSU** / **Magisk**: Android module & WebUI runtime.

## License

Licensed under **[BSD-2-Clause-Patent](LICENSE)**. Please preserve original copyright & SPDX headers and maintain attribution links to [Project SunUEFI](https://github.com/slwyts/Project-SunUEFI) when redistributing or deriving from this work.
