# Piano MultiBoot

[简体中文](README.md) | **English**

[![CI & Release](https://github.com/SKI-NIGHT/piano-multiboot/actions/workflows/ci-release.yml/badge.svg)](https://github.com/SKI-NIGHT/piano-multiboot/actions/workflows/ci-release.yml)
[![Device](https://img.shields.io/badge/Device-Xiaomi%20Pad%208%20Pro%20(piano)-38bdf8.svg)](docs/ARCHITECTURE.md)
[![SoC](https://img.shields.io/badge/SoC-Snapdragon%208%20Elite%20(SM8750)-f59e0b.svg)](docs/ARCHITECTURE.md)
[![License](https://img.shields.io/badge/License-BSD--2--Clause--Patent-6366f1.svg)](LICENSE)

A multi-boot menu, tablet WebUI manager, and pure-Python PC offline tool for **Xiaomi Pad 8 Pro (`piano`)**.

It lives inside the standard `boot` partition — **without wiping `dtbo`, without breaking Android or Recovery** — letting you manage **up to 6 systems** (Android always kept, plus Windows, Linux, macOS, or custom UEFI boot images) and **restore original boot in one tap** at any time.

> [!IMPORTANT]
> **Credits — Project SunUEFI**
> The combined `boot` design, lossless stock restoration idea, Xiaomi Pad 8 Pro boot bring-up, and magnetic keyboard firmware integration build upon the pioneering work of **[Project SunUEFI](https://github.com/slwyts/Project-SunUEFI)** (`slwyts/Project-SunUEFI`).

---

## Screenshots

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/boot-menu-4os.png" alt="Multi-Boot Menu" /><br/>
      <sub><b>Multi-Boot Menu</b> (60fps Dark Dock · Magnetic Keyboard &amp; Hardware Keys)</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/power-hold-overlay.png" alt="0s Direct Boot Power-Hold Trigger" /><br/>
      <sub><b>0s Direct Boot · Hold Power for 1.5s</b> (Bottom Progress Bar + Keyboard Pre-Warm)</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/webui-boot-en.png" alt="WebUI Boot Page" /><br/>
      <sub><b>Tablet WebUI · Boot</b> (Default System, Wait Time &amp; Off-Mode Charging)</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/webui-entries-en.png" alt="WebUI Systems Page" /><br/>
      <sub><b>Tablet WebUI · Systems</b> (Add/Hide/Update Systems &amp; One-Tap Stock Restore)</sub>
    </td>
  </tr>
</table>

---

## Highlights

- **Graphical Boot Menu with Magnetic Keyboard Support**: Smooth 60fps boot menu controlled by volume/power buttons or Xiaomi's official magnetic keyboard (arrows, `1..6`, `Enter`, `Esc` to pause).
- **Flexible Wait Time (`0–60` seconds)**:
  - **`1–60` s**: Shows the boot menu with your default system selected and starts it automatically when the countdown ends.
  - **`0` s (Direct Boot)**: Skips the menu on normal startups for zero delay. Whenever you want to switch OS, simply **hold only the power button for ~1.5 s** as the screen turns on (until the bottom bar fills) to open the paused boot menu — the magnetic keyboard warms up in parallel so it's ready right away.
- **Simple Image Import**: Pick your Windows (AuxiliaryOS), Linux (SunUEFI), macOS, or custom UEFI `.img` / `.uefi` boot images directly — format detection is automatic (no third-party OS images are bundled).
- **Hide Entries & Charge-Only When Powered Off**:
  - Hide systems you rarely use from the boot menu (your default system cannot be hidden so you never lock yourself out).
  - Turn on **Charge Only When Plugged In Off** so plugging in a charger after shutting down from any OS shows the stock charging screen instead of auto-booting.
- **Safe System Updates & One-Tap Stock Restore**:
  - Before rebooting for a system update, tap **Adapt** in the WebUI to carry multi-boot over automatically.
  - Every write is verified end-to-end, and you can restore stock `boot` even if `/data` is completely full (uninstalling the module also restores stock boot automatically).
- **PC Offline Tool**: Manage and pack `boot.img` files offline on Windows, Linux, or macOS with [tools/piano_multiboot_offline.py](tools/piano_multiboot_offline.py) (zero third-party Python dependencies, strictly file-only).

---

## Quick Start

### Option A: On-Device Module (Recommended — KernelSU / SukiSU / Magisk)

Download from [Releases](https://github.com/SKI-NIGHT/piano-multiboot/releases):

| File | Description |
| --- | --- |
| **`Piano-MultiBoot-Lite-v2.2.1.zip`** | Android module for KernelSU / SukiSU / Magisk (no third-party OS images bundled). |
| **`piano-multiboot-offline-pc-v2.2.1.zip`** | Cross-platform pure-Python PC offline bundle. |

1. Flash `Piano-MultiBoot-Lite-v2.2.1.zip` in KernelSU / SukiSU / Magisk and **reboot once**.
   - Fresh installs **never modify `boot`** during flashing;
   - Existing users upgrading the module get their boot components updated automatically while keeping all installed systems — only one reboot needed.
2. Open the module **WebUI**:
   - **First install**: Go to **Systems**, tap `+ Add` to pick your Windows / Linux / macOS boot images, then tap **Install Now**;
   - **Upgrading from SunUEFI**: Tap **Upgrade Now** directly to keep your existing Linux automatically;
   - **Daily use**: On **Boot**, pick your default system, choose the wait time (`0–60` s), toggle off-mode charging, and tap **Save** or **Save & Reboot**;
   - **Back to stock**: Tap **Restore Stock Boot** on the Systems page or uninstall the module.

> [!NOTE]
> If your device still uses an early v1.x test format, flash the matching official stock `boot` first before installing `v2.2.1`.

### Option B: PC Offline Tool

Requires Python 3.8+ (drop the `tools/` prefix when running from the extracted PC zip):

```bash
# Check any 96 MiB boot.img
python3 tools/piano_multiboot_offline.py status boot_stock.img

# Pack Windows / Linux boot images into stock boot.img (writes a new file, never overwrites input)
python3 tools/piano_multiboot_offline.py install -i boot_stock.img -o boot_mb.img --payload-dir payload \
  --entry "WINDOWS|windows||AuxiliaryOS.img" \
  --entry "LINUX|linux||SunUEFI-UEFI-Fastboot.img"

# Add, update, switch default system / wait time / visibility / off-mode charging, or remove
python3 tools/piano_multiboot_offline.py add -i boot_mb.img -o boot_3os.img -f ProjectMu.img --name "UEFI" --icon uefi
python3 tools/piano_multiboot_offline.py upgrade -i boot_3os.img -o boot_upg.img -e windows -f AuxiliaryOS_new.img
python3 tools/piano_multiboot_offline.py switch -i boot_upg.img -o boot_win.img --target windows --timeout 3 --hide uefi --usb-charger 1
python3 tools/piano_multiboot_offline.py remove -i boot_win.img -o boot_2os.img -e uefi

# Export installed images or restore exact stock boot.img
python3 tools/piano_multiboot_offline.py extract-entries -i boot_mb.img -d ./exported_uefi
python3 tools/piano_multiboot_offline.py restore -i boot_mb.img -o boot_restored_stock.img
```

### Windows Auto-Boot (AuxiliaryOS)

- Configure whether to skip the AuxiliaryOS menu and boot straight into Windows (`0` s = skip, `1–60` s = countdown) when adding/updating Windows or via the `⚙` icon in the WebUI.
- Or adjust an existing `boot.img` offline:

```bash
python3 tools/piano_multiboot_offline.py windows-direct -i boot_mb.img -o boot_direct.img -e windows --direct-windows 1 --windows-menu-seconds 0
```

> Boot menu labels support `1–15` ASCII characters (`A-Z`, `0-9`, space, `-`, `_`, `.`, `+`); `ANDROID` is reserved and duplicate names are not allowed.

---

## Developer Docs & Building from Source

See **[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)** for binary partition layouts, metadata headers, and low-level protocols.

```bash
# Dependencies: clang/lld/llvm-objcopy + libfdt, aarch64-linux-gnu-gcc + gcc, python3 >= 3.8, zip, node
bash build_all.sh          # Build all binaries and release zips into build/release-dist/
bash tests/run_tests.sh    # Run the 12-stage self-contained verification suite
```

- **Layout**: `selector/` (bare-metal boot menu), `android-tools/` (static ARM64/host CLI), `aux-fastefi/` (AuxiliaryOS boot acceleration patches), `module/` (Android module & WebUI), `tools/` (PC Python CLI & build scripts), `tests/` (test suite), `vendor/sunuefi/` (third-party firmware notice).
- **Third-party firmware notice**: Release zips bundle the verified OEM magnetic keyboard firmware (`pogo_fw.lz4`), which is outside this project's BSD source license; see [vendor/sunuefi/README.md](vendor/sunuefi/README.md). Source builds can fetch it via `python3 tools/prepare_pogo.py --download -o build/pogo_fw.lz4`.

---

## Credits & License

- **[Project SunUEFI](https://github.com/slwyts/Project-SunUEFI)** (`@slwyts` & contributors)
- **[UniXNU](https://github.com/UniXNU/UniXNU)** / **AuxiliaryOS** / **EDK2 (`mu_basecore`)** / **[KernelSU](https://github.com/tiann/KernelSU)** / **SukiSU** / **Magisk**

Source code is licensed under **[BSD-2-Clause-Patent](LICENSE)**. Preserve copyright headers and upstream attribution when redistributing.
