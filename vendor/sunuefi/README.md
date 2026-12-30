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

## rEFInd Minimal

Adapted from [rEFInd-minimal](https://github.com/evanpurkhiser/rEFInd-minimal/tree/99ec0f10057c4133cc47f4ec57b3cf537fbd22bc). The wallpaper color grid is derived from Minimalist Wallpaper by LeonardoAIanB. The Linux, macOS, Windows and generic masks are derived from Lightness for burg by SWOriginal, as credited in the linked project. Piano supplies its own Android glyph, pointer and countdown ring. The rEFInd boot manager is not included.

The MIT License (MIT)

Copyright (c) 2013 Evan Purkhiser

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
