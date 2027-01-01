/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#ifndef PIANO_BOOT_SELECT_H
#define PIANO_BOOT_SELECT_H
#include <stddef.h>
#include <stdint.h>
#include "EarlyKeys.h"
#include "EarlyPogo.h"

#define PIANO_MAX_ENTRIES             6U /* Entry 0 = Stock Android, Entries 1..5 = dynamic UEFI/AuxOS */
#define PIANO_SELECT_INVALID_METADATA (-1)
#define PIANO_SELECT_MAX_FDT          0x200000U

/* Uniform Boot Entry Kinds */
#define PIANO_ENTRY_KIND_NONE         0U
#define PIANO_ENTRY_KIND_ANDROID      1U /* Stock Android GKI in-place */
#define PIANO_ENTRY_KIND_UEFI_SUNUEFI 2U /* SunUEFI BootShim + FD + SimpleInit APPv1 */
#define PIANO_ENTRY_KIND_UEFI_RAW     3U /* Generic BootShim + UEFI FD (+ optional DTB): UniXNU, EDK2 WoA, Shell */
#define PIANO_ENTRY_KIND_AUXOS        4U /* AuxiliaryOS LZ4 kernel + DTB + initrd -> Windows 11 */

/* Uniform Card Icon Kinds */
#define PIANO_ICON_ANDROID            0U
#define PIANO_ICON_LINUX              1U
#define PIANO_ICON_MACOS              2U
#define PIANO_ICON_WINDOWS            3U
#define PIANO_ICON_UEFI               4U

/* Entry Flags */
#define PIANO_EF_PRESENT              (1U << 0)
#define PIANO_EF_HIDDEN               (1U << 1)
#define PIANO_EF_ZERO_X0              (1U << 2) /* Pass x0=0 on UEFI_RAW jump (UniXNU skips GKI ramdisk) */

/* Temporary staging buffers in 0x0bd980000 - 0x0d4e23000 (372 MiB free low RAM). */
#define PIANO_AUX_STAGE_KERNEL_ADDR 0xC0000000ULL
#define PIANO_AUX_STAGE_INITRD_ADDR 0xC3000000ULL
#define PIANO_AUX_STAGE_DTB_ADDR    0xC3100000ULL
#define PIANO_AUX_DTB_CAPACITY      0x00080000U /* 512 KiB */
#define PIANO_AUX_TRAMP_ADDR        0xC3200000ULL
#define PIANO_AUX_SCRATCH_ADDR      0xC3210000ULL
#define PIANO_AUX_HANDOFF_ADDR      0xC3220000ULL
#define PIANO_UI_BACKBUF_ADDR       0xC0000000ULL /* 27.34 MiB offscreen WBWA framebuffer */
#define PIANO_UI_SPRITES_ADDR       0xC1B00000ULL /* Up to 21.43 MiB cached 2..6x2 dock card sprites */
#define PIANO_UI_POGO_FW_ADDR       0xC3240000ULL /* 64 KiB decompressed WN8030 hdr+code */
#define PIANO_UI_MASK_ADDR          0xC3260000ULL /* 64 KiB SDF glyph/icon union mask */
#define PIANO_AUX_PTABLE_ADDR       0xC3280000ULL /* 4 KiB L1 identity page table */
#define PIANO_UI_CLEAN_START        0xC0000000ULL
#define PIANO_UI_CLEAN_BYTES        0x03284000ULL /* 0xC0000000..0xC3284000 */

typedef struct {
  uint64_t OrigSctlr;
  uint64_t OrigTcr;
  uint64_t OrigMair;
  uint64_t OrigTtbr0;
  uint64_t Enabled;
} PIANO_EARLY_MMU_STATE;

/* Final physical targets matching baseline fastboot boot AuxiliaryOS layout. */
#define PIANO_AUX_FINAL_KERNEL_ADDR 0xA8080000ULL
#define PIANO_AUX_FINAL_DTB_ADDR    0xB7D80000ULL
#define PIANO_AUX_FINAL_INITRD_ADDR 0xB7F80000ULL

typedef struct {
  uint64_t StageKernel;
  uint64_t FinalKernel;
  uint64_t KernelBytes;
  uint64_t StageDtb;
  uint64_t FinalDtb;
  uint64_t DtbBytes;
  uint64_t StageInitrd;
  uint64_t FinalInitrd;
  uint64_t InitrdBytes;
  uint64_t SelectorStart;
  uint64_t SelectorBytes;
  uint64_t OrigSctlr;
  uint64_t OrigTcr;
  uint64_t OrigMair;
  uint64_t OrigTtbr0;
  uint64_t MmuEnabled;
} PIANO_AUX_HANDOFF;

/* Uniform 128-byte OS / UEFI boot entry */
typedef struct {
  uint32_t EntryId;          /* offset   0: 0..5 */
  uint32_t Kind;             /* offset   4: PIANO_ENTRY_KIND_* (matches Entry.S [x21, #4]) */
  uint32_t Flags;            /* offset   8: PIANO_EF_* (matches Entry.S [x21, #8]) */
  uint32_t IconKind;         /* offset  12: PIANO_ICON_* */
  uint32_t AccentRgb;        /* offset  16: 0xRRGGBB */
  uint32_t Reserved0;        /* offset  20: 0 */
  char     Name[16];         /* offset  24: NUL-terminated ASCII label */
  uint64_t PayloadOff;       /* offset  40: container offset in boot_a */
  uint64_t PayloadBytes;     /* offset  48: container total bytes */
  uint64_t Param0;           /* offset  56: BootShimOff / EntryOff / KernelLz4Off */
  uint64_t Param1;           /* offset  64: BootShimBytes / EntryBytes / KernelLz4Bytes */
  uint64_t Param2;           /* offset  72: FdBytes / 0 / KernelRawBytes */
  uint64_t Param3;           /* offset  80: AppOff / 0 / DtbOff */
  uint64_t Param4;           /* offset  88: AppBytes / 0 / DtbBytes */
  uint64_t Param5;           /* offset  96: 0 / 0 / InitrdOff */
  uint64_t Param6;           /* offset 104: 0 / 0 / InitrdBytes */
  uint64_t Reserved1;        /* offset 112: 0 */
  uint64_t Reserved2;        /* offset 120: 0 */
} PIANO_BOOT_ENTRY;

/* Unified 1024-byte MultiBoot v2 metadata embedded in selector .text.meta */
typedef struct {
  char             Magic[16];                 /* offset   0: "PIANO-MULTIv2\0\0\0" */
  uint32_t         Version;                   /* offset  16: 2 */
  uint32_t         Size;                      /* offset  20: 1024 */
  uint64_t         SelectorOffset;            /* offset  24: matches Entry.S ldr x9, [x20, #24] */
  uint64_t         OriginalImageSize;         /* offset  32 */
  uint32_t         OriginalCode0;             /* offset  40 */
  uint32_t         OriginalCode1;             /* offset  44: matches Entry.S ldr w8, [x20, #44] */
  uint32_t         EntryCount;                /* offset  48: 1..6 */
  uint32_t         Flags;                     /* offset  52: 0 */
  uint64_t         ContainerBytes;            /* offset  56: matches Entry.S [x20, #56] */
  uint64_t         PogoFwOff;                 /* offset  64 */
  uint64_t         PogoFwBytes;               /* offset  72 */
  uint8_t          BundleSha256[32];          /* offset  80: first 16B = PIANO-NEXTv1 generation */
  uint8_t          Reserved[144];             /* offset 112..256 (0) */
  PIANO_BOOT_ENTRY Entries[PIANO_MAX_ENTRIES];/* offset 256..1024 (6 * 128 = 768 B) */
} PIANO_MULTI_META;

_Static_assert(sizeof(PIANO_BOOT_ENTRY) == 128, "boot entry ABI size");
_Static_assert(offsetof(PIANO_BOOT_ENTRY, Kind) == 4, "Entry.Kind ABI");
_Static_assert(offsetof(PIANO_BOOT_ENTRY, Flags) == 8, "Entry.Flags ABI");
_Static_assert(offsetof(PIANO_BOOT_ENTRY, Param0) == 56, "Entry.Param0 ABI");
_Static_assert(offsetof(PIANO_BOOT_ENTRY, Param3) == 80, "Entry.Param3 ABI");
_Static_assert(offsetof(PIANO_BOOT_ENTRY, Param4) == 88, "Entry.Param4 ABI");
_Static_assert(sizeof(PIANO_MULTI_META) == 1024, "multiboot v2 metadata ABI size");
_Static_assert(offsetof(PIANO_MULTI_META, SelectorOffset) == 24, "SelectorOffset ABI");
_Static_assert(offsetof(PIANO_MULTI_META, OriginalCode1) == 44, "OriginalCode1 ABI");
_Static_assert(offsetof(PIANO_MULTI_META, ContainerBytes) == 56, "ContainerBytes ABI");
_Static_assert(offsetof(PIANO_MULTI_META, BundleSha256) == 80, "BundleSha256 ABI");
_Static_assert(offsetof(PIANO_MULTI_META, Entries) == 256, "Entries ABI");

int PianoBootSelectMetadataValid(const PIANO_MULTI_META *Meta, uint64_t SelectorBytes);
int PianoBootSelectLayoutValid(const PIANO_MULTI_META *Meta, uint64_t ImageBase,
  uint64_t SelectorBytes, uint64_t Dtb, uint64_t DtbBytes, uint64_t Initrd, uint64_t InitrdBytes);
/* Returns chosen EntryIndex (0..EntryCount-1), or PIANO_SELECT_INVALID_METADATA (-1). */
int PianoBootSelectEntry(const PIANO_MULTI_META *Meta, const void *Fdt,
  uint64_t ImageBase, uint64_t SelectorBytes);
int PianoEarlySplashAllowed(const void *Fdt);
int PianoBootSelectSplashFromFdt(const void *Fdt, size_t Available);
int PianoBootSelectKeysFromFdt(const void *Fdt, size_t Available);
int PianoBootSelectColdUsbFromFdt(const void *Fdt, size_t Available);
int PianoBootSelectInjectChargerInPlace(void *Fdt, size_t FdtAvailable,
  uint8_t *InitrdBuf, uint64_t InitrdPhys, size_t InitrdCap);
int PianoEarlyKeysAllowed(const void *Fdt);
#define PIANO_HOLD_SILENT  0
#define PIANO_HOLD_DRAW    1
#define PIANO_HOLD_ABORT   2
#define PIANO_HOLD_CONFIRM 3

typedef struct {
  uint8_t BadKeyStreak;
  uint8_t ReadFailStreak;
  uint8_t Drawing;
} PIANO_POWER_HOLD_SM;

int PianoPowerHoldStep(PIANO_POWER_HOLD_SM *Sm, uint64_t ElapsedTicks,
  uint64_t DebounceTicks, uint64_t TotalTicks,
  int SampleOk, uint8_t KeyBits, unsigned *OutPermille);

void PianoEarlyDrawSplash(const void *Fdt);
void PianoEarlyShowError(const char *Message);
void PianoEarlyStatus(const char *Message, unsigned Percent);
int PianoEarlyConfirmPowerHold(const void *Fdt, uint64_t SelectorStart, uint64_t SelectorBytes,
  const uint8_t *PogoFwLz4, size_t PogoFwLz4Bytes, PIANO_EARLY_POGO *PogoOut,
  PIANO_EARLY_MMU_STATE *MmuOut, const PIANO_EARLY_KEYS *PreinitKeys);
unsigned PianoEarlyChoose(const void *Fdt, const PIANO_MULTI_META *Meta,
  uint32_t HiddenMask, unsigned DefaultEntryIdx,
  unsigned TimeoutSec, int StartPaused,
  uint64_t SelectorStart, uint64_t SelectorBytes,
  const uint8_t *PogoFwLz4, size_t PogoFwLz4Bytes,
  PIANO_EARLY_POGO *PreinitPogo, PIANO_EARLY_MMU_STATE *PreinitMmu,
  const PIANO_EARLY_KEYS *PreinitKeys);
void PianoBootSelectCleanPoC(void *Start, uint64_t Bytes);
void PianoBootSelectCleanInvalPoC(void *Start, uint64_t Bytes);
void PianoEarlyMmuDisable(const PIANO_EARLY_MMU_STATE *State,
  uint64_t CleanA, uint64_t BytesA, uint64_t CleanB, uint64_t BytesB);
void PianoEarlyBlitRect64(uint32_t *Dst, const uint32_t *Src,
  uint32_t DstStridePx, uint32_t SrcStridePx, uint32_t WidthPx, uint32_t HeightPx);

uint64_t PianoAuxPrepare(const PIANO_BOOT_ENTRY *Entry, const void *AblFdt,
  uint64_t ImageBase, uint64_t SelectorStart, uint64_t SelectorBytes);

extern const uint8_t PianoAuxRelocTrampoline[] __attribute__((visibility("hidden")));
extern const uint8_t PianoAuxRelocTrampolineEnd[] __attribute__((visibility("hidden")));

int PianoLz4Decompress(const uint8_t *Src, size_t SrcLen, uint8_t *Dst, size_t DstCap,
  size_t *OutLen, void (*ProgressFn)(unsigned Pct));
#endif
