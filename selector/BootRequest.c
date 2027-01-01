/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#include "BootRequest.h"

static uint32_t Le32(const uint8_t *P) {
  return (uint32_t)P[0] | ((uint32_t)P[1] << 8) | ((uint32_t)P[2] << 16) | ((uint32_t)P[3] << 24);
}
static uint64_t Le64(const uint8_t *P) { return Le32(P) | ((uint64_t)Le32(P + 4) << 32); }

uint32_t PianoBootRequestCrc32(const void *Record) {
  const uint8_t *P = Record;
  uint32_t Crc = UINT32_MAX;
  unsigned I, Bit;
  if (!P) return 0;
  for (I = 0; I < PIANO_BOOT_REQUEST_RECORD_BYTES; ++I) {
    Crc ^= (I >= 36 && I < 40) ? 0U : P[I];
    for (Bit = 0; Bit < 8; ++Bit) Crc = (Crc >> 1) ^ (0xEDB88320U & (0U - (Crc & 1U)));
  }
  return ~Crc;
}

int PianoBootRequestFlagsValid(uint32_t Flags) {
  if ((Flags & ~PIANO_BOOT_REQ_FLAG_MASK) != 0U) return 0;
  if (Flags & PIANO_BOOT_REQ_FLAG_TIMEOUT_SET) {
    uint32_t Sec = (Flags & PIANO_BOOT_REQ_TIMEOUT_MASK) >> PIANO_BOOT_REQ_TIMEOUT_SHIFT;
    if (Sec > PIANO_BOOT_TIMEOUT_MAX_SEC) return 0;
  } else {
    if ((Flags & PIANO_BOOT_REQ_TIMEOUT_MASK) != 0U) return 0;
  }
  return 1;
}

unsigned PianoBootRequestDefaultEntry(unsigned Target, unsigned EntryCount) {
  unsigned MaxTarget = (EntryCount >= 1U && EntryCount <= PIANO_BOOT_REQUEST_MAX)
                         ? EntryCount : PIANO_BOOT_REQUEST_MAX;
  if (Target >= PIANO_BOOT_REQUEST_ENTRY_BASE && Target <= MaxTarget) {
    return Target - PIANO_BOOT_REQUEST_ENTRY_BASE;
  }
  return 0U;
}

unsigned PianoBootRequestTimeoutSec(unsigned Target, uint32_t Flags) {
  if (Flags & PIANO_BOOT_REQ_FLAG_TIMEOUT_SET) {
    uint32_t Sec = (Flags & PIANO_BOOT_REQ_TIMEOUT_MASK) >> PIANO_BOOT_REQ_TIMEOUT_SHIFT;
    return (Sec <= PIANO_BOOT_TIMEOUT_MAX_SEC) ? (unsigned)Sec : PIANO_BOOT_TIMEOUT_DEFAULT_SEC;
  }
  return (Target == PIANO_BOOT_REQUEST_MENU) ? PIANO_BOOT_TIMEOUT_DEFAULT_SEC : 0U;
}

void PianoBootRequestNormalize(unsigned DefaultEntryIdx, unsigned TimeoutSec,
                               uint32_t BaseFlags,
                               unsigned *TargetOut, uint32_t *FlagsOut) {
  uint32_t CleanBase = BaseFlags & PIANO_BOOT_REQ_FLAG_USB_CHARGER;
  if (TimeoutSec > PIANO_BOOT_TIMEOUT_MAX_SEC) TimeoutSec = PIANO_BOOT_TIMEOUT_DEFAULT_SEC;
  if (TimeoutSec == 0U) {
    if (TargetOut) *TargetOut = DefaultEntryIdx + PIANO_BOOT_REQUEST_ENTRY_BASE;
    if (FlagsOut) *FlagsOut = CleanBase;
  } else if (DefaultEntryIdx == 0U && TimeoutSec == PIANO_BOOT_TIMEOUT_DEFAULT_SEC) {
    if (TargetOut) *TargetOut = PIANO_BOOT_REQUEST_MENU;
    if (FlagsOut) *FlagsOut = CleanBase;
  } else {
    if (TargetOut) *TargetOut = DefaultEntryIdx + PIANO_BOOT_REQUEST_ENTRY_BASE;
    if (FlagsOut) {
      *FlagsOut = CleanBase | PIANO_BOOT_REQ_FLAG_TIMEOUT_SET |
                  (((uint32_t)TimeoutSec << PIANO_BOOT_REQ_TIMEOUT_SHIFT) & PIANO_BOOT_REQ_TIMEOUT_MASK);
    }
  }
}

static int Valid(const uint8_t *P, const uint8_t Generation[16], unsigned MaxTarget,
                 uint64_t *Sequence, unsigned *Target, uint32_t *HiddenMask, uint32_t *Flags) {
  static const uint8_t Magic[16] = "PIANO-NEXTv1\0\0\0";
  unsigned I, Nonzero = 0;
  for (I = 0; I < 16; ++I) {
    if (P[I] != Magic[I] || P[40 + I] != Generation[I]) return 0;
    Nonzero |= Generation[I];
  }
  uint32_t Ver = Le32(P + 16);
  if (!Nonzero || (Ver != 1U && Ver != 2U && Ver != 3U) ||
      Le32(P + 20) != PIANO_BOOT_REQUEST_RECORD_BYTES ||
      Le32(P + 32) > MaxTarget || Le32(P + 36) != PianoBootRequestCrc32(P)) return 0;
  uint32_t HMask = 0U, RFlags = 0U;
  if (Ver == 1U) {
    for (I = 56; I < 64; ++I) if (P[I]) return 0;
  } else if (Ver == 2U) {
    HMask = Le32(P + 56) & ~1U; /* Bit 0 (Android) can never be hidden */
    if (Le32(P + 60) != 0U) return 0;
  } else {
    HMask = Le32(P + 56) & ~1U;
    RFlags = Le32(P + 60);
    if (!PianoBootRequestFlagsValid(RFlags)) return 0;
  }
  *Sequence = Le64(P + 24);
  *Target = Le32(P + 32);
  *HiddenMask = HMask;
  *Flags = RFlags;
  return *Sequence || (*Target == PIANO_BOOT_REQUEST_MENU && HMask == 0U && RFlags == 0U);
}

void PianoBootRequestReadFull(const void *Pages, const uint8_t Generation[16],
                              unsigned EntryCount,
                              unsigned *TargetOut, uint32_t *HiddenMaskOut,
                              uint32_t *FlagsOut) {
  const uint8_t *P = Pages;
  uint64_t Sequence[2] = {0, 0};
  unsigned Target[2] = {0, 0};
  uint32_t Hidden[2] = {0, 0};
  uint32_t Flags[2] = {0, 0};
  unsigned MaxTarget = (EntryCount >= 1U && EntryCount <= PIANO_BOOT_REQUEST_MAX)
                         ? EntryCount : PIANO_BOOT_REQUEST_MAX;
  uint32_t ValidMask = (((1U << MaxTarget) - 1U) & ~1U);
  int First, Second;
  if (TargetOut) *TargetOut = PIANO_BOOT_REQUEST_MENU;
  if (HiddenMaskOut) *HiddenMaskOut = 0U;
  if (FlagsOut) *FlagsOut = 0U;
  if (!P || !Generation) return;
  First = Valid(P, Generation, MaxTarget, &Sequence[0], &Target[0], &Hidden[0], &Flags[0]);
  Second = Valid(P + PIANO_BOOT_REQUEST_PAGE_BYTES, Generation, MaxTarget, &Sequence[1], &Target[1], &Hidden[1], &Flags[1]);
  unsigned Pick = 0U;
  if (!First && !Second) return;
  if (!First) Pick = 1U;
  else if (!Second) Pick = 0U;
  else if (Sequence[0] == Sequence[1]) {
    if (Target[0] != Target[1] ||
        (Hidden[0] & ValidMask) != (Hidden[1] & ValidMask) ||
        Flags[0] != Flags[1]) return;
    Pick = 0U;
  } else {
    Pick = (Sequence[1] > Sequence[0]) ? 1U : 0U;
  }
  if (TargetOut) *TargetOut = Target[Pick];
  if (HiddenMaskOut) *HiddenMaskOut = Hidden[Pick] & ValidMask;
  if (FlagsOut) *FlagsOut = Flags[Pick] & PIANO_BOOT_REQ_FLAG_MASK;
}

void PianoBootRequestReadForCount(const void *Pages, const uint8_t Generation[16],
                                  unsigned EntryCount,
                                  unsigned *TargetOut, uint32_t *HiddenMaskOut) {
  PianoBootRequestReadFull(Pages, Generation, EntryCount, TargetOut, HiddenMaskOut, 0);
}

void PianoBootRequestRead(const void *Pages, const uint8_t Generation[16],
                          unsigned *TargetOut, uint32_t *HiddenMaskOut) {
  PianoBootRequestReadForCount(Pages, Generation, PIANO_BOOT_REQUEST_MAX, TargetOut, HiddenMaskOut);
}

unsigned PianoBootRequestSelect(const void *Pages, const uint8_t Generation[16]) {
  unsigned T = PIANO_BOOT_REQUEST_MENU;
  PianoBootRequestRead(Pages, Generation, &T, 0);
  return T;
}
