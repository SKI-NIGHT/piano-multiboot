# Third-party material

## WN8030 OEM keyboard firmware

The Lite module, the PC offline bundle and the ARM64 CLI bundle ship `pogo_fw.lz4`, converted from the following pinned upstream binary:

- Source: https://github.com/slwyts/Project-SunUEFI/blob/1b737c15e27a26dc73017279d96219b3bc78f8b5/vendor/firmware/piano-keyboard/MCU_Upgrade.bin
- Manifest: https://github.com/slwyts/Project-SunUEFI/blob/1b737c15e27a26dc73017279d96219b3bc78f8b5/vendor/firmware/piano-keyboard/manifest.json
- Original ROM: OS4.0.6.0.XPYCNXM, stock ODM firmware
- Input: 83436 bytes; SHA-256 c03d6b650cb85a983359c6686d831875df10ee1206fd31afc1403baefeb7e407
- Conversion (`tools/prepare_pogo.py`): validate NANO IC header and MCU code checksum; retain header and code in an LZ4 frame.

This is proprietary OEM firmware, not covered by the project's BSD source license. Upstream redistribution rights are not independently established (see upstream THIRD_PARTY.md). No raw OEM binary is checked into this repository. No third-party operating-system or UEFI payload is included in any release bundle.

## BootShim

Piano MultiBoot no longer builds or ships a BootShim. Imported UEFI images must carry their own BootShim matching their FD_BASE / FD_SIZE (as official SunUEFI, Project Mu, EDK2 and UniXNU releases do).
