# Changelog

## v1.1.0 (2026-12-08)

### Highlights
- **Unified Entry-Table Protocol (`PIANO-MULTIv2` + `PIANO-UEFIv1` + `PIANO-NEXTv1` v2)** supporting 1–6 dynamic OS/UEFI entries (fixed Entry 0 stock Android + up to 5 addable/removable/upgradeable entries).
- **Pure-Python PC Offline Manager (`tools/piano_multiboot_offline.py`)**: Zero third-party dependencies, strictly file-to-file offline operations (`status`, `install`, `add`, `remove`, `upgrade`, `rename`, `switch`, `restore`, `inspect-uefi`, `pack-uefi`, `extract-entries`), 100% byte-identical 96 MiB output to C `piano-multiboot-repack`.
- **Android WebUI Upgrades**:
  - Non-blocking background job runner (`start-op` / `poll-op`) with live progress bar and streaming log viewer; eliminated post-98% stall and redundant post-op refresh lag.
  - Two-stage progressive loading (`fast-status` + background `quick-status`).
  - Assistant-only clean-install staging mode (defaults to 0 preselected built-in payloads; edit queue freely without writing BOOT until "Install Now").
  - Boot-mode list strictly bound to actually installed BOOT entries; clean distinction between `not_installed` and `post_reboot_ota`.
- **Unified Entry Name Validation Across All 4 Layers**: Strict `1..15` ASCII (`A-Z 0-9 space - _ . +`), reserved `ANDROID` & duplicate name rejection across WebUI, `manager.sh`, C CLI, Python offline CLI, and Pre-UEFI selector (added missing `_` vector glyph in `EarlySplash.c`).
- **Expanded Verification Suite**: 13-stage automated test harness (`tests/run_tests.sh`), including 5,000+ fast-EFI v3 unit tests, legacy migration tests (`MULTIv1` / `DUALv1` / `SUNUEFI-SPLITv1`), strict name checks, and Python ↔ C 96 MiB parity checks.

## v1.0.0

- Initial unified MultiBoot architecture combining Dual-OS (`Android + Windows`) and Quad-OS (`Android + Linux + macOS + Windows`) profiles with bare-metal 60fps Dark Dock Pre-UEFI selector, Nanosic WN8030 magnetic keyboard driver, and lossless `RSTRv1` restoration.
