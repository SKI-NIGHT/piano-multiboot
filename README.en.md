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
> This project's Combined BOOT zero-`dtbo`-erase architecture, lossless restoration catalog concept, Snapdragon 8 Elite (`piano`) Pre-UEFI bring-up, `PianoUEFI-product.fd` / `SUNUEFI-APPv1` compatibility, and WN8030 magnetic keyboard firmware integration are deeply inspired by and built upon **[Project SunUEFI](https://github.com/slwyts/Project-SunUEFI)** (`slwyts/Project-SunUEFI`).

---

## Architecture Overview

```mermaid
flowchart LR
    ABL["Xiaomi XBL / ABL"] --> SEL["Pre-UEFI Selector<br/>PIANO-MULTIv2 · 60fps Dark Dock<br/>Vol Keys / Pogo Keyboard 1..6"]
    SEL -->|"Entry 0 (5s default)"| AND["Stock Android GKI<br/>Untouched HyperOS"]
    SEL -->|"KIND=AUXOS"| WIN["AuxiliaryOS<br/>fast-EFI v3 + TZC5<br/>Windows 11 ARM64"]
    SEL -->|"KIND=UEFI_SUNUEFI"| LIN["SunUEFI (EDK2)<br/>SimpleInit APPv1<br/>Linux"]
    SEL -->|"KIND=UEFI_RAW"| MAC["Project Mu / EDK2 / UniXNU<br/>BootShim + UEFI FD"]
```

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for full binary specifications.

---

## Key Features

- **Bare-Metal 60fps Pre-UEFI Chooser (`selector/`)**: Position-independent, zero-relocation (`< 128 KiB`) AArch64 chooser on the 3200×2136 framebuffer with 2–6 card Dark Dock UI, volume keys, and **Nanosic WN8030 magnetic keyboard** support. Press any volume key after the boot logo appears to force the multi-boot menu and reveal all entries.
- **4 Unified Import Formats (`PIANO-UEFIv1`)**: Self-verifying 256-byte header + SHA-256 + embedded Pogo firmware verification:
  1. Native `.uefi` packages;
  2. Official SunUEFI images (96 MiB `SUNUEFI-SPLITv1` combined `boot.img` or standalone `SunUEFI-UEFI-Fastboot.img`);
  3. AuxiliaryOS `.img` (`ANDROID!` v0–v2, compact or 96 MiB + AVBf, with optional Windows direct-boot injection);
  4. UEFI images carrying their own BootShim (raw binary or `ANDROID!`-wrapped Project Mu / EDK2 / UniXNU; trailing fastboot DTB stripped; bare `.fd` without BootShim rejected).
- **Atomic 8 KiB Boot Request Pages (`PIANO-NEXTv1` v2)**: Ping-pong dual-page writes + CRC32 (~40 ms, power-loss safe). Reinstalling or renaming entries preserves target and hidden state via unique `payload_sha` fallback.
- **Lossless Restoration & Migration (`PIANO-RSTRv1` v3)**: Mandatory 96 MiB in-memory roundtrip & readback verification; restores stock `boot` even when `/data` is full (`ENOSPC`); migrating from official `SUNUEFI-SPLITv1` (with `SUNUEFI-RSTRv1`) automatically preserves and imports the embedded `LINUX` entry.
- **Two-Page Tablet WebUI (`module/`)**: Works on KernelSU / SukiSU / Magisk with separate **Boot** (default) and **Entries** pages, portrait/landscape tablet split layouts, A/B OTA patching, and official GitHub `updateJson` update checks.
- **Pure-Python PC Offline CLI (`tools/piano_multiboot_offline.py`)**: Zero third-party dependencies, strictly file-to-file (no device I/O), verified **100% byte-identical** to the C `piano-multiboot-repack` output across all 96 MiB.

---

## Quick Start

### Option A: Android Module (KernelSU / SukiSU / Magisk)

Download assets from [Releases](https://github.com/SKI-NIGHT/piano-multiboot/releases):

| Asset | Contents |
| --- | --- |
| **`Piano-MultiBoot-Lite-v2.0.0.zip`** | Android module (source-built Selector, static ARM64 CLI, WN8030 keyboard firmware; no third-party OS payloads). |
| **`piano-multiboot-offline-pc-v2.0.0.zip`** | PC pure-Python offline bundle (`payload/` + Linux x86_64 C CLI). |
| **`piano-multiboot-cli-arm64-v2.0.0.tar.gz`** | Static Android ARM64 CLI + `payload/`. |
| `SHA256SUMS.txt` / `update.json` | Checksums and manager auto-update metadata. |

1. Flash `Piano-MultiBoot-Lite-v2.0.0.zip` in KernelSU / SukiSU / Magisk (**flashing never modifies `boot`**).
2. Reboot Android once and open the **WebUI**:
   - **Fresh install**: switch to **Entries**, tap `+ Add` to import images, then tap **Install Now**;
   - **Upgrade from official SunUEFI**: on `SUNUEFI-SPLITv1` (with `SUNUEFI-RSTRv1`), tap **Upgrade Now** directly — the embedded `LINUX` entry is preserved automatically;
   - **Restore stock**: tap **Restore Stock BOOT** on the Entries page or uninstall the module.

> [!NOTE]
> Early transition formats (`PIANO-MULTIv1` / `PIANO-DUALv1`) are no longer supported — flash the matching stock `boot` first before installing `v2.0.0`.

### Option B: PC Pure-Python Offline Tool (Zero Device I/O)

Requires Python 3.8+ (drop the `tools/` prefix when running from the extracted PC bundle):

```bash
# Inspect any 96 MiB boot.img (stock, MultiBoot v2, or SunUEFI combined)
python3 tools/piano_multiboot_offline.py status boot_stock.img

# Pack with your own payloads (--entry format: "NAME|ICON|ACCENT|PATH")
python3 tools/piano_multiboot_offline.py install -i boot_stock.img -o boot_mb.img --payload-dir payload \
  --entry "WINDOWS|windows||AuxiliaryOS.img" \
  --entry "LINUX|linux||SunUEFI-UEFI-Fastboot.img"

# Add, upgrade, switch target/HiddenMask, remove, export, or restore
python3 tools/piano_multiboot_offline.py add -i boot_mb.img -o boot_3os.img -f ProjectMu.img --name "UEFI" --icon uefi
python3 tools/piano_multiboot_offline.py upgrade -i boot_3os.img -o boot_upg.img -e windows -f AuxiliaryOS_new.img
python3 tools/piano_multiboot_offline.py switch -i boot_upg.img -o boot_win.img --target windows --hide uefi
python3 tools/piano_multiboot_offline.py remove -i boot_win.img -o boot_2os.img -e uefi
python3 tools/piano_multiboot_offline.py restore -i boot_mb.img -o boot_restored_stock.img
```

### AuxiliaryOS Windows Direct Boot

- Configure automatic Windows startup and menu countdown (`0` = skip menu, `1–60` s countdown; requires a unique Windows Boot Manager) during import/upgrade or via the `⚙` button in WebUI.
- Or edit an existing BOOT image offline without re-importing:

```bash
python3 tools/piano_multiboot_offline.py windows-direct -i boot_mb.img -o boot_direct.img -e windows --direct-windows 1 --windows-menu-seconds 0
```

> Entry naming rules (enforced across all layers): `1..15` ASCII chars (`A-Z`, `0-9`, space, `-`, `_`, `.`, `+`, at least one alphanumeric); `ANDROID` is reserved; duplicates are rejected.

---

## Building & Testing

```bash
bash build_all.sh          # Build selector + CLI + pogo_fw.lz4 + release artifacts into build/release-dist/
bash tests/run_tests.sh    # 12-stage self-contained verification (optional PIANO_REAL_IMAGES_DIR for real-image parity)
```

**Third-party firmware notice**: Release assets include the pinned OEM WN8030 keyboard firmware (`pogo_fw.lz4`), which is not covered by the BSD source license; see [vendor/sunuefi/README.md](vendor/sunuefi/README.md). Source builds fetch and verify it via `python3 tools/prepare_pogo.py --download -o build/pogo_fw.lz4`.

---

## Credits & License

- **[Project SunUEFI](https://github.com/slwyts/Project-SunUEFI)** (`@slwyts` & contributors): Combined BOOT architecture, lossless `RSTRv1` design, `piano` EDK2 / SimpleInit ecosystem, and WN8030 keyboard firmware research.
- **[UniXNU](https://github.com/UniXNU/UniXNU)** / **AuxiliaryOS** / **EDK2 (`mu_basecore`)** / **[KernelSU](https://github.com/tiann/KernelSU)** / **SukiSU** / **Magisk**.

Licensed under **[BSD-2-Clause-Patent](LICENSE)**. Preserve original copyright headers and upstream attribution links when redistributing.
