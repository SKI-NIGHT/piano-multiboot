/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Minimal freestanding LZ4 Frame decompressor (zero globals, zero relocations, strict-align safe for MMU-OFF). */
#include "BootSelect.h"

static uint16_t Rd16(const uint8_t *P) {
  return (uint16_t)P[0] | ((uint16_t)P[1] << 8);
}

static uint32_t Rd32(const uint8_t *P) {
  return (uint32_t)P[0] | ((uint32_t)P[1] << 8) | ((uint32_t)P[2] << 16) | ((uint32_t)P[3] << 24);
}

static void CopyNonOverlap(uint8_t *Dst, const uint8_t *Src, size_t Len) {
  /* Use 64-bit transfers whenever both pointers share 8-byte alignment (safe with MMU OFF). */
  if (Len >= 16U && ((((uintptr_t)Dst ^ (uintptr_t)Src) & 7U) == 0U)) {
    while (Len && (((uintptr_t)Dst & 7U) != 0U)) { *Dst++ = *Src++; --Len; }
    uint64_t *D64 = (uint64_t *)Dst;
    const uint64_t *S64 = (const uint64_t *)Src;
    while (Len >= 8U) { *D64++ = *S64++; Len -= 8U; }
    Dst = (uint8_t *)D64;
    Src = (const uint8_t *)S64;
  }
  while (Len--) *Dst++ = *Src++;
}

static int DecodeLz4Block(const uint8_t *Src, size_t SrcLen, uint8_t *Dst, size_t DstCap, size_t *OutLen) {
  const uint8_t *S = Src;
  const uint8_t *SEnd = Src + SrcLen;
  uint8_t *D = Dst;
  uint8_t *DEnd = Dst + DstCap;

  while (S < SEnd) {
    uint8_t Token = *S++;
    size_t LitLen = (size_t)(Token >> 4);
    if (LitLen == 15U) {
      uint8_t Extra;
      do {
        if (S >= SEnd) return -1;
        Extra = *S++;
        LitLen += Extra;
      } while (Extra == 255U);
    }
    if ((size_t)(SEnd - S) < LitLen || (size_t)(DEnd - D) < LitLen) return -2;
    CopyNonOverlap(D, S, LitLen);
    S += LitLen;
    D += LitLen;
    if (S >= SEnd) break;

    if ((size_t)(SEnd - S) < 2U) return -3;
    uint16_t Offset = Rd16(S);
    S += 2U;
    if (Offset == 0U || (size_t)(D - Dst) < Offset) return -4;

    size_t MatchLen = (size_t)(Token & 0x0FU) + 4U;
    if ((Token & 0x0FU) == 15U) {
      uint8_t Extra;
      do {
        if (S >= SEnd) return -5;
        Extra = *S++;
        MatchLen += Extra;
      } while (Extra == 255U);
    }
    if ((size_t)(DEnd - D) < MatchLen) return -6;

    const uint8_t *M = D - Offset;
    if (Offset >= 8U && Offset >= MatchLen) {
      CopyNonOverlap(D, M, MatchLen);
      D += MatchLen;
    } else {
      while (MatchLen--) *D++ = *M++;
    }
  }
  *OutLen = (size_t)(D - Dst);
  return 0;
}

int PianoLz4Decompress(const uint8_t *Src, size_t SrcLen, uint8_t *Dst, size_t DstCap,
  size_t *OutLen, void (*ProgressFn)(unsigned Pct)) {
  if (!Src || !Dst || !OutLen || SrcLen < 11U) return -100;
  if (Rd32(Src) != 0x184D2204U) return -101;
  uint8_t Flg = Src[4];
  if ((Flg & 0xC0U) != 0x40U) return -102; /* LZ4 frame version 01 */
  int HasBlockChecksum = (Flg & 0x10U) != 0;
  int HasContentSize = (Flg & 0x08U) != 0;
  int HasDictId = (Flg & 0x01U) != 0;
  size_t Pos = 6U + (HasContentSize ? 8U : 0U) + (HasDictId ? 4U : 0U) + 1U;
  if (Pos + 4U > SrcLen) return -103;

  size_t DstPos = 0;
  unsigned LastPct = 0;
  for (;;) {
    if (Pos + 4U > SrcLen) return -104;
    uint32_t BlkHdr = Rd32(Src + Pos);
    Pos += 4U;
    if (BlkHdr == 0U) break; /* EndMark */
    int Uncomp = (BlkHdr & 0x80000000U) != 0;
    size_t BlkSize = (size_t)(BlkHdr & 0x7FFFFFFFU);
    if (Pos + BlkSize > SrcLen) return -105;
    if (Uncomp) {
      if (DstPos + BlkSize > DstCap) return -106;
      CopyNonOverlap(Dst + DstPos, Src + Pos, BlkSize);
      DstPos += BlkSize;
    } else {
      size_t BlkOut = 0;
      int R = DecodeLz4Block(Src + Pos, BlkSize, Dst + DstPos, DstCap - DstPos, &BlkOut);
      if (R != 0) return R;
      DstPos += BlkOut;
    }
    Pos += BlkSize;
    if (HasBlockChecksum) {
      if (Pos + 4U > SrcLen) return -107;
      Pos += 4U;
    }
    if (ProgressFn && SrcLen > 0) {
      unsigned Pct = (unsigned)((Pos * 100ULL) / SrcLen);
      if (Pct > 100U) Pct = 100U;
      if (Pct >= LastPct + 5U || Pct == 100U) {
        LastPct = Pct;
        ProgressFn(Pct);
      }
    }
  }
  *OutLen = DstPos;
  return 0;
}
