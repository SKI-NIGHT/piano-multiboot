# SunUEFI BootShim

Unmodified source: https://github.com/slwyts/Project-SunUEFI/blob/1b737c15e27a26dc73017279d96219b3bc78f8b5/uefi/handoff/bootshim/BootShim.S

SPDX-License-Identifier: BSD-2-Clause-Patent. See the root LICENSE and upstream LICENSE.md. Product build parameters (upstream tools/build_stage0.sh): FD_BASE=0xA7100000, FD_SIZE=0x300000. Not a universal loader. No OEM MCU firmware is vendored.

## WN8030 OEM firmware

The Lite and PC release builds fetch and convert the following pinned upstream binary into pogo_fw.lz4:

- Source: https://github.com/slwyts/Project-SunUEFI/blob/1b737c15e27a26dc73017279d96219b3bc78f8b5/vendor/firmware/piano-keyboard/MCU_Upgrade.bin
- Manifest: https://github.com/slwyts/Project-SunUEFI/blob/1b737c15e27a26dc73017279d96219b3bc78f8b5/vendor/firmware/piano-keyboard/manifest.json
- Original ROM: OS4.0.6.0.XPYCNXM, stock ODM firmware
- Input: 83436 bytes; SHA-256 c03d6b650cb85a983359c6686d831875df10ee1206fd31afc1403baefeb7e407
- Conversion: validate NANO IC header and MCU code checksum; retain header and code in LZ4 frame.

This is proprietary OEM firmware, not covered by the project's BSD source license. Upstream redistribution rights are not independently established (see upstream THIRD_PARTY.md). No raw OEM binary is checked into this repository. Lite contains no third-party operating-system payload.
