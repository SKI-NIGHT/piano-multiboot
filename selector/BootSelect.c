/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Unified Entry-Table MultiBoot Pre-UEFI Selector (PIANO-MULTIv2, 1..6 OS entries)
 * for Xiaomi Pad 8 Pro (piano) */
#include "BootSelect.h"
#include "BootRequest.h"
#include "EarlyKeys.h"
#include "EarlyTrace.h"

#define KERNEL_FIRST 0xA8000000ULL
#define KERNEL_END   0xB8000000ULL
#define MAX_IMAGE    0x08000000ULL

static void Trace(unsigned Stage, uint64_t Base, uint64_t Dtb) {
#if defined(__aarch64__)
  uint64_t El;
  __asm__ volatile("mrs %0, CurrentEL" : "=r"(El));
  if (El != 4) return;
#endif
  PianoBootSelectTrace(Stage, Base, Dtb);
}

typedef struct {
  int Valid, Splash, StockRecovery, StockCharging, ColdUsbCharge, Keys;
  uint32_t Total;
  uint32_t InitrdEndOff, InitrdEndWidth;
  uint64_t Initrd, InitrdBytes;
} FDT_RESULT;

static uint32_t Be32(const uint8_t *P) {
  return ((uint32_t)P[0] << 24) | ((uint32_t)P[1] << 16) | ((uint32_t)P[2] << 8) | P[3];
}
static uint64_t Be64(const uint8_t *P) { return ((uint64_t)Be32(P) << 32) | Be32(P + 4); }
static void PutBe32(uint8_t *P, uint32_t V) {
  P[0] = (uint8_t)(V >> 24); P[1] = (uint8_t)(V >> 16); P[2] = (uint8_t)(V >> 8); P[3] = (uint8_t)V;
}
static void PutBe64(uint8_t *P, uint64_t V) {
  PutBe32(P, (uint32_t)(V >> 32)); PutBe32(P + 4, (uint32_t)V);
}
static uint32_t Le32(const uint8_t *P) {
  return (uint32_t)P[0] | ((uint32_t)P[1] << 8) | ((uint32_t)P[2] << 16) | ((uint32_t)P[3] << 24);
}
static void PutLe32(uint8_t *P, uint32_t V) {
  P[0] = (uint8_t)V; P[1] = (uint8_t)(V >> 8); P[2] = (uint8_t)(V >> 16); P[3] = (uint8_t)(V >> 24);
}
static int Equal(const uint8_t *P, size_t N, const char *Text) {
  size_t I = 0;
  while (Text[I]) { if (I >= N || P[I] != (uint8_t)Text[I]) return 0; ++I; }
  return I == N;
}
static int ParseHexU32(const uint8_t *P, size_t N, uint32_t *Out) {
  size_t I = 0;
  uint32_t V = 0;
  if (N >= 2U && P[0] == '0' && (P[1] == 'x' || P[1] == 'X')) I = 2U;
  if (I >= N || N - I > 8U) return 0;
  for (; I < N; ++I) {
    uint8_t C = P[I];
    uint32_t D;
    if (C >= '0' && C <= '9') D = (uint32_t)(C - '0');
    else if (C >= 'a' && C <= 'f') D = (uint32_t)(C - 'a' + 10);
    else if (C >= 'A' && C <= 'F') D = (uint32_t)(C - 'A' + 10);
    else return 0;
    V = (V << 4) | D;
  }
  *Out = V;
  return 1;
}
static int Range(uint64_t First, uint64_t Bytes, uint64_t End) {
  return Bytes && First <= End && Bytes <= End - First;
}
static int Overlap(uint64_t A, uint64_t N, uint64_t B, uint64_t M) {
  return N && M && A < B + M && B < A + N;
}
static int Space(uint8_t C) { return C == ' ' || C == '\t' || C == '\n' || C == '\r'; }

static void ParseBootArgs(const uint8_t *P, uint32_t N, int *StockRecovery, int *StockCharging,
                          int *ColdUsbCharge) {
  static const char StockKey[] = "bootmonitor.bootmode";
  static const char PuKey[] = "bootinfo.pureason";
  uint32_t I = 0, StockSeen = 0, PuSeen = 0;
  int StockValue = 0, ChargingValue = 0, ColdUsbValue = 0;
  *StockRecovery = 0;
  *StockCharging = 0;
  *ColdUsbCharge = 0;
  if (!N || N > 16384 || P[N - 1]) return;
  for (I = 0; I + 1 < N; ++I) if (!P[I]) return;
  I = 0;
  while (I + 1 < N) {
    uint32_t Start, Length, K = sizeof(StockKey) - 1, PK = sizeof(PuKey) - 1;
    while (I + 1 < N && Space(P[I])) ++I;
    Start = I;
    while (I + 1 < N && !Space(P[I])) ++I;
    Length = I - Start;
    if (Length >= K && Equal(P + Start, K, StockKey) && (Length == K || P[Start + K] == '=')) {
      ++StockSeen;
      StockValue = Length == K + 9 && P[Start + K] == '=' && Equal(P + Start + K + 1, 8, "recovery");
      ChargingValue = Length == K + 12 && P[Start + K] == '=' && Equal(P + Start + K + 1, 11, "poweroff_cg");
    } else if (Length > PK + 1U && Equal(P + Start, PK, PuKey) && P[Start + PK] == '=') {
      uint32_t Pu = 0;
      ++PuSeen;
      /* Matches piano ABL TargetPauseForBatteryCharge: cold_boot (0x80000) + USB/DC chg (0x30),
       * with power-key / hard-reset bits (0x81) clear. */
      ColdUsbValue = ParseHexU32(P + Start + PK + 1U, Length - (PK + 1U), &Pu) &&
                     ((Pu & 0x80000U) != 0U) && ((Pu & 0x30U) != 0U) && ((Pu & 0x81U) == 0U);
    }
  }
  *StockRecovery = StockSeen == 1 && StockValue;
  *StockCharging = StockSeen == 1 && ChargingValue;
  *ColdUsbCharge = PuSeen == 1 && ColdUsbValue;
}

static FDT_RESULT Walk(const void *Pointer, size_t Available) {
  FDT_RESULT R = {0};
  const uint8_t *P = Pointer;
  uint32_t Total, Structure, Strings, Reserve, StringBytes, StructureBytes, Cursor, End;
  uint32_t Depth = 0, RootSeen = 0, Chosen = 0, Args = 0, StartSeen = 0, EndSeen = 0;
  uint32_t Reserved = 0, SplashNodes = 0, SplashRegs = 0;
  uint32_t Controllers = 0, ControllerRegs = 0, Ees = 0, Buses = 0;
  uint64_t InitrdStart = 0, InitrdEnd = 0;
  uint32_t InitrdEndOff = 0, InitrdEndWidth = 0;
  uint8_t Kind[64];
  int SplashReg = 0, ControllerReg = 0, Ee = 0, Bus = 0;
  int Finished = 0, StockRecovery = 0, StockCharging = 0, ColdUsbCharge = 0;
  if (!P || Available < 40 || Be32(P) != 0xD00DFEEDU) return R;
  Total = Be32(P + 4); Structure = Be32(P + 8); Strings = Be32(P + 12); Reserve = Be32(P + 16);
  StringBytes = Be32(P + 32); StructureBytes = Be32(P + 36);
  if (Total < 40 || Total > Available || Total > PIANO_SELECT_MAX_FDT || Be32(P + 20) < 17 || Be32(P + 24) > 17 ||
      (Structure & 3) || (Reserve & 7) || Structure < 40 || Strings < 40 || Reserve < 40 ||
      !Range(Structure, StructureBytes, Total) || StringBytes > Total - Strings || Strings > Total ||
      Overlap(Structure, StructureBytes, Strings, StringBytes)) return R;
  Cursor = Reserve;
  for (;;) {
    if (!Range(Cursor, 16, Total)) return R;
    if (!Be64(P + Cursor) && !Be64(P + Cursor + 8)) { Cursor += 16; break; }
    Cursor += 16;
  }
  if (Overlap(Reserve, Cursor - Reserve, Structure, StructureBytes) ||
      Overlap(Reserve, Cursor - Reserve, Strings, StringBytes)) return R;
  Cursor = Structure; End = Structure + StructureBytes;
  while (Range(Cursor, 4, End)) {
    uint32_t Token = Be32(P + Cursor); Cursor += 4;
    if (Token == 1) {
      uint32_t Start = Cursor, NameBytes;
      while (Cursor < End && P[Cursor]) ++Cursor;
      if (Cursor == End || Depth == sizeof(Kind)) return R;
      NameBytes = Cursor - Start;
      if (NameBytes > 255) return R;
      Kind[Depth] = 0;
      if (!Depth) { if (RootSeen || NameBytes) return R; RootSeen = 1; }
      else if (Depth == 1 && Equal(P + Start, NameBytes, "chosen")) { Kind[Depth] = 1; ++Chosen; }
      else if (Depth == 1 && Equal(P + Start, NameBytes, "reserved-memory")) { Kind[Depth] = 2; ++Reserved; }
      else if (Depth == 2 && Kind[1] == 2 && Equal(P + Start, NameBytes, "splash_region")) { Kind[Depth] = 3; ++SplashNodes; }
      else if (Depth == 1 && Equal(P + Start, NameBytes, "soc")) Kind[Depth] = 4;
      else if (Depth == 2 && Kind[1] == 4 && Equal(P + Start, NameBytes, "qcom,spmi@c42d000")) { Kind[Depth] = 5; ++Controllers; }
      ++Depth; Cursor = (Cursor + 4) & ~3U;
      if (Cursor > End) return R;
    } else if (Token == 2) {
      if (!Depth) return R;
      --Depth;
    } else if (Token == 3) {
      uint32_t Bytes, NameOffset, NameEnd;
      const uint8_t *Value, *Name;
      if (!Depth || !Range(Cursor, 8, End)) return R;
      Bytes = Be32(P + Cursor); NameOffset = Be32(P + Cursor + 4); Cursor += 8;
      if (NameOffset >= StringBytes || Bytes > End - Cursor) return R;
      NameEnd = NameOffset;
      while (NameEnd < StringBytes && P[Strings + NameEnd]) ++NameEnd;
      if (NameEnd == StringBytes) return R;
      Name = P + Strings + NameOffset; Value = P + Cursor;
      if (Depth == 2 && Kind[1] == 1) {
        if (Equal(Name, NameEnd - NameOffset, "bootargs")) {
          ++Args;
          ParseBootArgs(Value, Bytes, &StockRecovery, &StockCharging, &ColdUsbCharge);
        } else if (Equal(Name, NameEnd - NameOffset, "linux,initrd-start")) {
          if ((Bytes != 4 && Bytes != 8) || StartSeen++) return R;
          InitrdStart = Bytes == 8 ? Be64(Value) : Be32(Value);
        } else if (Equal(Name, NameEnd - NameOffset, "linux,initrd-end")) {
          if ((Bytes != 4 && Bytes != 8) || EndSeen++) return R;
          InitrdEnd = Bytes == 8 ? Be64(Value) : Be32(Value);
          InitrdEndOff = Cursor;
          InitrdEndWidth = Bytes;
        }
      } else if (Depth == 3 && Kind[2] == 3 && Equal(Name, NameEnd - NameOffset, "reg")) {
        ++SplashRegs;
        SplashReg = Bytes == 16 && Be64(Value) == 0xFC800000ULL && Be64(Value + 8) == 0x02B00000ULL;
      } else if (Depth == 3 && Kind[2] == 5) {
        if (Equal(Name, NameEnd - NameOffset, "reg")) {
          static const uint32_t Expected[] = {0x0C42D000,0x4000,0x0C400000,0x3000,
            0x0C500000,0x400000,0x0C440000,0x80000,0x0C4C0000,0x10000};
          ++ControllerRegs; ControllerReg = Bytes == sizeof(Expected);
          if (ControllerReg) for (unsigned I = 0; I < sizeof(Expected)/sizeof(Expected[0]); ++I)
            if (Be32(Value + 4*I) != Expected[I]) ControllerReg = 0;
        } else if (Equal(Name, NameEnd - NameOffset, "qcom,ee")) {
          ++Ees; Ee = Bytes == 4 && Be32(Value) == 0;
        } else if (Equal(Name, NameEnd - NameOffset, "qcom,bus-id")) {
          ++Buses; Bus = Bytes == 4 && Be32(Value) == 0;
        }
      }
      Cursor += Bytes;
      if (Cursor > End - (3U & (0U - Cursor))) return R;
      Cursor = (Cursor + 3U) & ~3U;
    } else if (Token == 9) {
      if (!RootSeen || Depth) return R;
      Finished = 1; break;
    } else if (Token != 4) return R;
  }
  if (!Finished || StartSeen != EndSeen || (StartSeen && (InitrdEnd <= InitrdStart))) return R;
  R.Valid = 1;
  R.Total = Total;
  R.Initrd = InitrdStart;
  R.InitrdBytes = StartSeen ? InitrdEnd - InitrdStart : 0;
  R.InitrdEndOff = InitrdEndOff;
  R.InitrdEndWidth = InitrdEndWidth;
  R.StockRecovery = Chosen == 1 && Args == 1 && StockRecovery;
  R.StockCharging = Chosen == 1 && Args == 1 && StockCharging;
  R.ColdUsbCharge = Chosen == 1 && Args == 1 && ColdUsbCharge;
  R.Splash = Reserved == 1 && SplashNodes == 1 && SplashRegs == 1 && SplashReg;
  R.Keys = Controllers == 1 && ControllerRegs == 1 && Ees == 1 && Buses == 1 && ControllerReg && Ee && Bus;
  return R;
}

static int HasBootconfigModeKey(const uint8_t *Data, uint32_t Bytes) {
  static const char Key[] = "androidboot.mode";
  const uint32_t KeyLen = sizeof(Key) - 1U;
  uint32_t I = 0;
  while (I < Bytes && Data[I] != 0U) {
    while (I < Bytes && (Data[I] == ' ' || Data[I] == '\t' || Data[I] == '\r')) ++I;
    uint32_t Start = I;
    while (I < Bytes && Data[I] != '\n' && Data[I] != 0U) ++I;
    uint32_t LineLen = I - Start;
    if (LineLen > KeyLen && Equal(Data + Start, KeyLen, Key)) {
      uint8_t Next = Data[Start + KeyLen];
      if (Next == '=' || Next == ' ' || Next == '\t') return 1;
    }
    if (I < Bytes && Data[I] == '\n') ++I;
  }
  return 0;
}

static int InjectChargerIntoBootconfig(void *Fdt, const FDT_RESULT *R,
                                       uint8_t *InitrdBuf, uint64_t InitrdPhys,
                                       uint64_t InitrdCap,
                                       uint64_t ProtectBase, uint64_t ProtectBytes) {
  static const char Magic[] = "#BOOTCONFIG\n";
  static const char Line[] = "androidboot.mode = \"charger\"\n";
  const uint32_t LineLen = sizeof(Line) - 1U;
  if (!Fdt || !R || !R->Valid || !InitrdBuf || R->InitrdBytes < 20ULL || R->InitrdBytes > InitrdCap)
    return 0;
  if ((R->InitrdEndWidth != 4U && R->InitrdEndWidth != 8U) ||
      !Range(R->InitrdEndOff, R->InitrdEndWidth, R->Total))
    return 0;

  uint8_t *End = InitrdBuf + R->InitrdBytes;
  for (unsigned I = 0; I < 12U; ++I) {
    if (End[-12 + (int)I] != (uint8_t)Magic[I]) return 0;
  }
  uint32_t OldSize = Le32(End - 20);
  uint32_t OldCsum = Le32(End - 16);
  /* Qualcomm ABL aligns the trailer *end* address to 4 bytes (x20 = ALIGN4(x19 + len))
   * rather than bootconfig start, so OldSize = x20 - x19 need not be a multiple of 4
   * when the preceding ramdisk length is not 4-byte aligned (e.g. piano vendor_boot). */
  if (!OldSize || OldSize > 32768U || (uint64_t)OldSize + 20ULL > R->InitrdBytes)
    return 0;

  uint8_t *Data = End - 20 - OldSize;
  uint32_t CheckSum = 0U;
  for (uint32_t I = 0; I < OldSize; ++I) CheckSum += Data[I];
  if (CheckSum != OldCsum) return 0;

  /* Already has androidboot.mode=... -> keep intact and let Android handle it. */
  if (HasBootconfigModeKey(Data, OldSize)) return 1;

  uint32_t TextLen = OldSize;
  while (TextLen > 0U && Data[TextLen - 1U] == 0U) --TextLen;
  uint32_t NeedNl = (TextLen > 0U && Data[TextLen - 1U] != '\n') ? 1U : 0U;
  uint32_t NewTextLen = TextLen + NeedNl + LineLen;
  uint64_t DataOff = R->InitrdBytes - 20ULL - (uint64_t)OldSize;
  if (InitrdPhys > UINT64_MAX - DataOff) return 0;
  uint64_t DataPhys = InitrdPhys + DataOff;
  if (DataPhys > UINT64_MAX - (uint64_t)NewTextLen - 3ULL) return 0;
  uint64_t AlignedTrailerPhys = (DataPhys + (uint64_t)NewTextLen + 3ULL) & ~3ULL;
  uint32_t NewSize = (uint32_t)(AlignedTrailerPhys - DataPhys);
  if (NewSize > 32768U) return 0;

  uint64_t NewInitrdBytes = (R->InitrdBytes - (uint64_t)OldSize) + (uint64_t)NewSize;
  if (NewInitrdBytes > InitrdCap) return 0;
  if (InitrdPhys > UINT64_MAX - NewInitrdBytes) return 0;
  uint64_t NewEndAddr = InitrdPhys + NewInitrdBytes;
  if (R->InitrdEndWidth == 4U && NewEndAddr > UINT32_MAX) return 0;
  if (ProtectBytes && Overlap(InitrdPhys, NewInitrdBytes, ProtectBase, ProtectBytes)) return 0;
#if defined(__aarch64__) && !defined(PIANO_HOST_TEST)
  if (!Range(InitrdPhys, NewInitrdBytes, KERNEL_END)) return 0;
  if (Overlap(InitrdPhys, NewInitrdBytes, (uint64_t)(uintptr_t)Fdt, R->Total)) return 0;
#endif

  uint32_t Pos = TextLen;
  if (NeedNl) Data[Pos++] = '\n';
  for (uint32_t I = 0; I < LineLen; ++I) Data[Pos++] = (uint8_t)Line[I];
  while (Pos < NewSize) Data[Pos++] = 0U;

  uint32_t NewCsum = 0U;
  for (uint32_t I = 0; I < NewSize; ++I) NewCsum += Data[I];
  PutLe32(Data + NewSize, NewSize);
  PutLe32(Data + NewSize + 4U, NewCsum);
  for (unsigned I = 0; I < 12U; ++I) Data[NewSize + 8U + I] = (uint8_t)Magic[I];

  uint8_t *EndProp = (uint8_t *)Fdt + R->InitrdEndOff;
  if (R->InitrdEndWidth == 8U) PutBe64(EndProp, NewEndAddr);
  else PutBe32(EndProp, (uint32_t)NewEndAddr);

#if defined(__aarch64__) && !defined(PIANO_HOST_TEST)
  PianoBootSelectCleanPoC(Data + TextLen, (uint64_t)(NewSize - TextLen) + 20ULL);
  PianoBootSelectCleanPoC(EndProp, R->InitrdEndWidth);
#endif
  return 1;
}

int PianoBootSelectColdUsbFromFdt(const void *Fdt, size_t Available) {
  return Walk(Fdt, Available).ColdUsbCharge;
}

int PianoBootSelectInjectChargerInPlace(void *Fdt, size_t FdtAvailable,
                                        uint8_t *InitrdBuf, uint64_t InitrdPhys,
                                        size_t InitrdCap) {
  FDT_RESULT R = Walk(Fdt, FdtAvailable);
  if (!R.Valid) return 0;
  return InjectChargerIntoBootconfig(Fdt, &R, InitrdBuf, InitrdPhys, (uint64_t)InitrdCap, 0ULL, 0ULL);
}

int PianoBootSelectSplashFromFdt(const void *Fdt, size_t Available) {
  return Walk(Fdt, Available).Splash;
}

int PianoEarlySplashAllowed(const void *Fdt) {
  uint64_t Address = (uintptr_t)Fdt;
  if ((Address & 7) || Address < KERNEL_FIRST || !Range(Address, 40, KERNEL_END)) return 0;
  return Walk(Fdt, (size_t)(KERNEL_END - Address < PIANO_SELECT_MAX_FDT ? KERNEL_END - Address : PIANO_SELECT_MAX_FDT)).Splash;
}

int PianoBootSelectKeysFromFdt(const void *Fdt, size_t Available) {
  return Walk(Fdt, Available).Keys;
}

int PianoEarlyKeysAllowed(const void *Fdt) {
  uint64_t Address = (uintptr_t)Fdt;
  if ((Address & 7) || Address < KERNEL_FIRST || !Range(Address, 40, KERNEL_END)) return 0;
  return Walk(Fdt, (size_t)(KERNEL_END - Address < PIANO_SELECT_MAX_FDT ? KERNEL_END - Address : PIANO_SELECT_MAX_FDT)).Keys;
}

static int EntryValid(const PIANO_BOOT_ENTRY *E, unsigned Index, uint64_t Floor, uint64_t Limit) {
  if (E->EntryId != Index || E->Reserved0 || E->Reserved1 || E->Reserved2) return 0;
  if (!(E->Flags & PIANO_EF_PRESENT) || (E->Flags & ~7U)) return 0;
  if (E->IconKind > PIANO_ICON_UEFI || E->Name[0] == '\0' || E->Name[15] != '\0') return 0;

  if (Index == 0U) {
    return E->Kind == PIANO_ENTRY_KIND_ANDROID && !(E->Flags & PIANO_EF_HIDDEN) &&
           !E->PayloadOff && !E->PayloadBytes && !E->Param0 && !E->Param1 &&
           !E->Param2 && !E->Param3 && !E->Param4 && !E->Param5 && !E->Param6;
  }

  if (E->PayloadOff < Floor || (E->PayloadOff & 4095U) ||
      E->PayloadBytes < 4096U || !Range(E->PayloadOff, E->PayloadBytes, Limit)) return 0;
  uint64_t PEnd = E->PayloadOff + E->PayloadBytes;

  if (E->Kind == PIANO_ENTRY_KIND_UEFI_SUNUEFI) {
    /* Param0=BootShimOff, Param1=BootShimBytes, Param2=FdBytes, Param3=AppOff, Param4=AppBytes */
    if (E->Param0 < E->PayloadOff || (E->Param0 & 3U) || !E->Param1 || !E->Param2 ||
        E->Param1 > MAX_IMAGE || E->Param2 > MAX_IMAGE ||
        !Range(E->Param0, E->Param1 + E->Param2, PEnd) ||
        E->Param3 < E->PayloadOff || (E->Param3 & 4095U) || E->Param4 < 64 ||
        !Range(E->Param3, E->Param4, PEnd) ||
        Overlap(E->Param0, E->Param1 + E->Param2, E->Param3, E->Param4) ||
        E->Param5 || E->Param6) return 0;
    return 1;
  }

  if (E->Kind == PIANO_ENTRY_KIND_UEFI_RAW) {
    /* Param0=EntryOff, Param1=EntryBytes */
    if (E->Param0 < E->PayloadOff || (E->Param0 & 4095U) ||
        E->Param1 < 64 || E->Param1 > 0x02000000ULL ||
        !Range(E->Param0, E->Param1, PEnd) ||
        E->Param2 || E->Param3 || E->Param4 || E->Param5 || E->Param6) return 0;
    return 1;
  }

  if (E->Kind == PIANO_ENTRY_KIND_AUXOS) {
    /* Param0=KLz4Off, Param1=KLz4B, Param2=KRawB, Param3=DtbOff, Param4=DtbB, Param5=RdOff, Param6=RdB */
    if ((E->Param0 & 4095U) || E->Param0 < E->PayloadOff || E->Param1 < 64 ||
        E->Param2 < 64 || E->Param2 > 0x03000000ULL || !Range(E->Param0, E->Param1, PEnd) ||
        (E->Param3 & 4095U) || E->Param3 < E->PayloadOff || E->Param4 < 64 ||
        E->Param4 > PIANO_AUX_DTB_CAPACITY || !Range(E->Param3, E->Param4, PEnd) ||
        (E->Param5 & 4095U) || E->Param5 < E->PayloadOff || E->Param6 < 64 ||
        E->Param6 > 0x00100000ULL || !Range(E->Param5, E->Param6, PEnd)) return 0;
    return 1;
  }

  return 0;
}

static int EntryZeroed(const PIANO_BOOT_ENTRY *E) {
  const uint8_t *P = (const uint8_t *)E;
  for (size_t I = 0; I < sizeof(*E); ++I) if (P[I]) return 0;
  return 1;
}

int PianoBootSelectMetadataValid(const PIANO_MULTI_META *M, uint64_t SelectorBytes) {
  static const char Magic[16] = "PIANO-MULTIv2\0\0";
  unsigned I;
  int64_t Target;
  if (!M || M->Version != 2U || M->Size != sizeof(*M) || M->Flags != 0U) return 0;
  for (I = 0; I < 16U; ++I) if (M->Magic[I] != Magic[I]) return 0;
  for (I = 0; I < sizeof(M->Reserved); ++I) if (M->Reserved[I] != 0U) return 0;
  if (M->EntryCount < 1U || M->EntryCount > PIANO_MAX_ENTRIES) return 0;

  if (M->OriginalImageSize < 64 || M->OriginalImageSize > MAX_IMAGE ||
      M->SelectorOffset < M->OriginalImageSize || (M->SelectorOffset & 4095U) ||
      !SelectorBytes || !Range(M->SelectorOffset, SelectorBytes, M->ContainerBytes) ||
      M->ContainerBytes > MAX_IMAGE ||
      ((M->OriginalCode0 & 0xFFFFU) != 0x5A4DU && M->OriginalCode0 != 0xD503201FU) ||
      (M->OriginalCode1 >> 26) != 5U) return 0;

  uint64_t Floor = M->SelectorOffset + SelectorBytes;
  for (I = 0; I < M->EntryCount; ++I) {
    if (!EntryValid(&M->Entries[I], I, Floor, M->ContainerBytes)) return 0;
  }
  for (I = M->EntryCount; I < PIANO_MAX_ENTRIES; ++I) {
    if (!EntryZeroed(&M->Entries[I])) return 0;
  }

  if (M->PogoFwOff || M->PogoFwBytes) {
    if (M->PogoFwOff < Floor || (M->PogoFwOff & 4095U) ||
        M->PogoFwBytes < 64 || M->PogoFwBytes > 0x20000U ||
        !Range(M->PogoFwOff, M->PogoFwBytes, M->ContainerBytes))
      return 0;
  }

  Target = 4 + ((int64_t)(int32_t)(M->OriginalCode1 << 6) >> 4);
  return Target >= 64 && (uint64_t)Target < M->OriginalImageSize;
}

int PianoBootSelectLayoutValid(const PIANO_MULTI_META *M, uint64_t Base,
  uint64_t SelectorBytes, uint64_t Dtb, uint64_t DtbBytes, uint64_t Initrd, uint64_t InitrdBytes) {
  if (!PianoBootSelectMetadataValid(M, SelectorBytes) || (Base & 0x1FFFFF) || Base < KERNEL_FIRST ||
      !Range(Base, M->ContainerBytes, KERNEL_END) || Dtb < KERNEL_FIRST || DtbBytes > PIANO_SELECT_MAX_FDT ||
      !Range(Dtb, DtbBytes, KERNEL_END) || Overlap(Base, M->ContainerBytes, Dtb, DtbBytes)) return 0;
  if (InitrdBytes && (Initrd < KERNEL_FIRST || !Range(Initrd, InitrdBytes, KERNEL_END) ||
      Overlap(Base, M->ContainerBytes, Initrd, InitrdBytes) || Overlap(Dtb, DtbBytes, Initrd, InitrdBytes))) return 0;
  return 1;
}

static unsigned CountVisible(const PIANO_MULTI_META *M, uint32_t HiddenMask) {
  unsigned N = 0U;
  for (unsigned I = 0; I < M->EntryCount; ++I) {
    if (I == 0U) { ++N; continue; }
    if ((M->Entries[I].Flags & PIANO_EF_HIDDEN) || (HiddenMask & (1U << I))) continue;
    ++N;
  }
  return N;
}

int PianoPowerHoldStep(PIANO_POWER_HOLD_SM *Sm, uint64_t ElapsedTicks,
                       uint64_t DebounceTicks, uint64_t TotalTicks,
                       int SampleOk, uint8_t KeyBits, unsigned *OutPermille) {
  if (OutPermille) *OutPermille = 0U;
  if (!Sm || TotalTicks <= DebounceTicks) return PIANO_HOLD_ABORT;

  if (!SampleOk) {
    if (Sm->ReadFailStreak < 255U) Sm->ReadFailStreak++;
    if (Sm->ReadFailStreak >= 3U) return PIANO_HOLD_ABORT;
  } else {
    Sm->ReadFailStreak = 0;
    if (KeyBits == PIANO_EARLY_KEY_POWER) {
      Sm->BadKeyStreak = 0;
    } else {
      if (Sm->BadKeyStreak < 255U) Sm->BadKeyStreak++;
      if (Sm->BadKeyStreak >= 3U) return PIANO_HOLD_ABORT;
    }
  }

  if (ElapsedTicks >= TotalTicks && Sm->BadKeyStreak == 0U && Sm->ReadFailStreak == 0U) {
    Sm->Drawing = 1U;
    if (OutPermille) *OutPermille = 1000U;
    return PIANO_HOLD_CONFIRM;
  }
  if (ElapsedTicks < DebounceTicks) {
    return PIANO_HOLD_SILENT;
  }
  /* Never flash the first hold frame or power up WN8030 if a release/glitch streak
   * started before 250 ms; stay silent until either Power recovers or streak hits 3. */
  if (!Sm->Drawing && (Sm->BadKeyStreak != 0U || Sm->ReadFailStreak != 0U)) {
    return PIANO_HOLD_SILENT;
  }
  Sm->Drawing = 1U;
  uint64_t VisElap = ElapsedTicks - DebounceTicks;
  uint64_t VisSpan = TotalTicks - DebounceTicks;
  unsigned Permille = (VisElap >= VisSpan) ? 1000U : (unsigned)((VisElap * 1000ULL) / VisSpan);
  if (OutPermille) *OutPermille = Permille;
  return PIANO_HOLD_DRAW;
}

int PianoBootSelectEntry(const PIANO_MULTI_META *M, const void *Fdt, uint64_t Base, uint64_t SelectorBytes) {
  FDT_RESULT R;
  unsigned Requested = PIANO_BOOT_REQUEST_MENU;
  uint32_t HiddenMask = 0U;
  uint32_t RequestFlags = 0U;
  uint64_t Address = (uintptr_t)Fdt;
  if (!PianoBootSelectMetadataValid(M, SelectorBytes) || Base > UINT64_MAX - M->ContainerBytes)
    return PIANO_SELECT_INVALID_METADATA;
  Trace(2, Base, Address);
  if ((Address & 7) || Address < KERNEL_FIRST || !Range(Address, 40, KERNEL_END))
    return 0;
  Trace(3, Base, Address);
  R = Walk(Fdt, (size_t)(KERNEL_END - Address < PIANO_SELECT_MAX_FDT ? KERNEL_END - Address : PIANO_SELECT_MAX_FDT));
  if (!R.Valid || !PianoBootSelectLayoutValid(M, Base, SelectorBytes, Address, R.Total, R.Initrd, R.InitrdBytes))
    return 0;

  if (R.StockCharging || R.StockRecovery) {
    Trace(4, Base, Address);
    return 0;
  }

  uint64_t Pages = (M->OriginalImageSize + 4095U) & ~4095ULL;
  if (Pages <= M->SelectorOffset && PIANO_BOOT_REQUEST_PAGES_BYTES <= M->SelectorOffset - Pages) {
    PianoBootRequestReadFull((const void *)(uintptr_t)(Base + Pages), M->BundleSha256,
                             M->EntryCount, &Requested, &HiddenMask, &RequestFlags);
  }

  /* Optional USB/DC charger cold-boot intercept:
   * When enabled via PIANO-NEXTv1 v3 flag and ABL woke from shutdown due to USB/DC charger
   * without setting bootmonitor.bootmode=poweroff_cg (e.g. after Windows/Linux/macOS shutdown
   * or unplugged Android shutdown), inject androidboot.mode = "charger" into initrd bootconfig
   * and hand off directly to Stock Android GKI so HyperOS runs native off-mode charging.
   * Bypassed if the user is holding ONLY the Power button to wake into the boot menu. */
  PIANO_EARLY_KEYS EarlyKeys = { 0, 0 };
  int HaveEarlyKeys = 0;
  int PowerOnlyHeld = 0;
#if defined(__aarch64__) && defined(PIANO_EARLY_CHOOSER) && !defined(PIANO_HOST_TEST)
  if (R.Keys) {
    uint8_t KeyBits = 0;
    if (PianoEarlyKeysStart(Fdt, &EarlyKeys) || PianoEarlyKeysStart(Fdt, &EarlyKeys)) {
      HaveEarlyKeys = 1;
      int Sampled = 0;
      for (unsigned Try = 0; Try < 3U && !Sampled; ++Try) {
        Sampled = PianoEarlyKeysSample(&EarlyKeys, &KeyBits);
      }
      if (Sampled && KeyBits == PIANO_EARLY_KEY_POWER) PowerOnlyHeld = 1;
    }
  }
#endif

  if (!PowerOnlyHeld && (RequestFlags & PIANO_BOOT_REQ_FLAG_USB_CHARGER) && R.ColdUsbCharge &&
      R.Initrd >= KERNEL_FIRST && R.Initrd < KERNEL_END) {
    if (InjectChargerIntoBootconfig((void *)(uintptr_t)Fdt, &R,
                                    (uint8_t *)(uintptr_t)R.Initrd, R.Initrd,
                                    KERNEL_END - R.Initrd, Base, M->ContainerBytes)) {
      Trace(4, Base, Address);
      return 0;
    }
  }

  unsigned DefaultIdx = PianoBootRequestDefaultEntry(Requested, M->EntryCount);
  unsigned TimeoutSec = PianoBootRequestTimeoutSec(Requested, RequestFlags);
  int DefaultHidden = (DefaultIdx > 0U) &&
    (((M->Entries[DefaultIdx].Flags & PIANO_EF_HIDDEN) != 0U) ||
     ((HiddenMask & (1U << DefaultIdx)) != 0U));

  /* Interlock safety net: a hidden entry must never be auto-booted.
   * If a legacy/crafted record marks the default entry hidden, fall back to Android. */
  if (DefaultHidden) {
    DefaultIdx = 0U;
    if (TimeoutSec == 0U) TimeoutSec = PIANO_BOOT_TIMEOUT_DEFAULT_SEC;
  }

  /* Strictly respect HiddenMask: hidden entries are never shown in the boot menu.
   * If fewer than 2 entries are visible, skip the chooser completely. */
  if (CountVisible(M, HiddenMask) < 2U) {
    Trace(DefaultIdx == 0U ? 4U : 5U, Base, Address);
    return (int)DefaultIdx;
  }

  /* Prepare Pogo firmware pointer early so Power-Hold can pre-warm the magnetic keyboard */
  const uint8_t *PogoFwLz4 = NULL;
  size_t PogoFwLz4Bytes = 0;
  if (M->PogoFwOff && M->PogoFwBytes) {
    PogoFwLz4 = (const uint8_t *)(uintptr_t)(Base + M->PogoFwOff);
    PogoFwLz4Bytes = (size_t)M->PogoFwBytes;
  }

  PIANO_EARLY_POGO PogoState;
  {
    uint8_t *Zp = (uint8_t *)&PogoState;
    for (size_t Zi = 0; Zi < sizeof(PogoState); ++Zi) Zp[Zi] = 0;
  }
  PIANO_EARLY_MMU_STATE MmuState;
  {
    uint8_t *Zm = (uint8_t *)&MmuState;
    for (size_t Zi = 0; Zi < sizeof(MmuState); ++Zi) Zm[Zi] = 0;
  }

  /* In 0s direct-boot mode, support Mac-style continuous Power-key hold (Power only,
   * no Vol+/Vol- combo): 0ms delay if Power is not held; otherwise 250ms silent debounce
   * + 1250ms visual confirmation (1.5s total, overlapping Pogo bring-up) -> paused boot menu. */
  int ForceMenu = 0;
  if (TimeoutSec == 0U) {
#if defined(__aarch64__) && defined(PIANO_EARLY_CHOOSER) && !defined(PIANO_HOST_TEST)
    if (PowerOnlyHeld && R.Keys && R.Splash) {
      ForceMenu = PianoEarlyConfirmPowerHold(Fdt, Base + M->SelectorOffset, SelectorBytes,
                                             PogoFwLz4, PogoFwLz4Bytes, &PogoState, &MmuState,
                                             HaveEarlyKeys ? &EarlyKeys : NULL);
    }
#endif
    if (!ForceMenu) {
      Trace(DefaultIdx == 0U ? 4U : 5U, Base, Address);
      return (int)DefaultIdx;
    }
  }

#if defined(__aarch64__) && defined(PIANO_EARLY_CHOOSER)
  {
    int StartPaused = ForceMenu ? 1 : 0;
    unsigned Chosen = PianoEarlyChoose(Fdt, M, HiddenMask, DefaultIdx,
                                       TimeoutSec, StartPaused,
                                       Base + M->SelectorOffset, SelectorBytes,
                                       PogoFwLz4, PogoFwLz4Bytes, &PogoState, &MmuState,
                                       HaveEarlyKeys ? &EarlyKeys : NULL);
    return (Chosen < M->EntryCount) ? (int)Chosen : 0;
  }
#else
  (void)EarlyKeys; (void)HaveEarlyKeys;
  (void)PogoFwLz4; (void)PogoFwLz4Bytes; (void)PogoState; (void)MmuState;
  return (int)DefaultIdx;
#endif
}
