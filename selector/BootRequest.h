/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#ifndef PIANO_BOOT_REQUEST_H
#define PIANO_BOOT_REQUEST_H
#include <stdint.h>

#define PIANO_BOOT_REQUEST_RECORD_BYTES 64U
#define PIANO_BOOT_REQUEST_PAGE_BYTES   4096U
#define PIANO_BOOT_REQUEST_PAGES_BYTES  8192U

/* Unified MultiBoot Entry-Table request targets (PIANO-NEXTv1 v1/v2/v3):
 *   0      = MENU (show interactive MultiBoot chooser with Android as default, 5s timeout)
 *   1..6   = Default EntryIndex = Target - 1 (1 = Entry[0] Android, 2..6 = Entry[1..5])
 *            Without PIANO_BOOT_REQ_FLAG_TIMEOUT_SET, Target 1..6 means 0s direct boot.
 *
 * Version 2 adds uint32_t HiddenMask at record offset 56..60 (bit i hides Entry[i] in menu;
 * bit 0 is always cleared so Android is never hidden). Version 1 implies HiddenMask = 0.
 *
 * Version 3 adds uint32_t RequestFlags at record offset 60..64:
 *   bit 0 (PIANO_BOOT_REQ_FLAG_USB_CHARGER): force off-mode Android charging when ABL
 *          wakes from shutdown via USB/DC charger (bootinfo.pureason cold + USB/DC bit,
 *          no power-key bit) without ABL setting bootmonitor.bootmode=poweroff_cg.
 *   bit 1 (PIANO_BOOT_REQ_FLAG_TIMEOUT_SET): when set, bits 8..15 carry the explicit
 *          boot menu timeout in seconds (0..60). 0 = skip menu (direct boot);
 *          1..60 = show menu highlighting DefaultEntry and auto-boot after timeout.
 * Versions 1 and 2 imply RequestFlags = 0. */
#define PIANO_BOOT_REQUEST_MENU       0U
#define PIANO_BOOT_REQUEST_ENTRY_BASE 1U
#define PIANO_BOOT_REQUEST_MAX        6U

#define PIANO_BOOT_TIMEOUT_DEFAULT_SEC  5U
#define PIANO_BOOT_TIMEOUT_MAX_SEC      60U

#define PIANO_BOOT_REQ_FLAG_USB_CHARGER (1U << 0)
#define PIANO_BOOT_REQ_FLAG_TIMEOUT_SET (1U << 1)
#define PIANO_BOOT_REQ_TIMEOUT_SHIFT    8U
#define PIANO_BOOT_REQ_TIMEOUT_MASK     (0xFFU << PIANO_BOOT_REQ_TIMEOUT_SHIFT)
#define PIANO_BOOT_REQ_FLAG_MASK        (PIANO_BOOT_REQ_FLAG_USB_CHARGER | \
                                         PIANO_BOOT_REQ_FLAG_TIMEOUT_SET | \
                                         PIANO_BOOT_REQ_TIMEOUT_MASK)

/* Returns non-zero if a v3 RequestFlags word has only supported bits and timeout <= 60. */
int PianoBootRequestFlagsValid(uint32_t Flags);
/* Decodes 0-indexed default entry (0..EntryCount-1) from stored Target. */
unsigned PianoBootRequestDefaultEntry(unsigned Target, unsigned EntryCount);
/* Decodes effective menu timeout seconds (0..60) from stored Target + Flags. */
unsigned PianoBootRequestTimeoutSec(unsigned Target, uint32_t Flags);
/* Encodes (DefaultEntryIdx, TimeoutSec, BaseFlags) into canonical (Target, Flags). */
void PianoBootRequestNormalize(unsigned DefaultEntryIdx, unsigned TimeoutSec,
                               uint32_t BaseFlags,
                               unsigned *TargetOut, uint32_t *FlagsOut);

/* Reads one 64-byte record; its stored CRC field at 36 is treated as zero. */
uint32_t PianoBootRequestCrc32(const void *Record);
/* Reads target, hidden_mask and request_flags from the 8 KiB ping-pong pages,
 * rejecting any page whose target exceeds EntryCount (1..PIANO_BOOT_REQUEST_MAX)
 * so a corrupted/stale page never shadows the other valid ping-pong page. */
void PianoBootRequestReadFull(const void *Pages, const uint8_t Generation[16],
                              unsigned EntryCount,
                              unsigned *TargetOut, uint32_t *HiddenMaskOut,
                              uint32_t *FlagsOut);
/* Reads both target and hidden_mask from the 8 KiB ping-pong pages,
 * rejecting any page whose target exceeds EntryCount (1..PIANO_BOOT_REQUEST_MAX). */
void PianoBootRequestReadForCount(const void *Pages, const uint8_t Generation[16],
                                  unsigned EntryCount,
                                  unsigned *TargetOut, uint32_t *HiddenMaskOut);
/* Reads both target and hidden_mask from the 8 KiB ping-pong pages. */
void PianoBootRequestRead(const void *Pages, const uint8_t Generation[16],
                          unsigned *TargetOut, uint32_t *HiddenMaskOut);
/* Convenience wrapper returning only target. */
unsigned PianoBootRequestSelect(const void *Pages, const uint8_t Generation[16]);
#endif
