/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Bare-metal AuxiliaryOS kernel/initrd/DTB loader for unified MultiBoot selector. */
#include "BootSelect.h"
#include "libfdt.h"

void *memmove(void *Dst, const void *Src, size_t N) {
  unsigned char *D = (unsigned char *)Dst;
  const unsigned char *S = (const unsigned char *)Src;
  if (D < S) {
    for (size_t I = 0; I < N; ++I) D[I] = S[I];
  } else if (D > S) {
    for (size_t I = N; I > 0; --I) D[I - 1] = S[I - 1];
  }
  return Dst;
}

int memcmp(const void *A, const void *B, size_t N) {
  const unsigned char *P = (const unsigned char *)A;
  const unsigned char *Q = (const unsigned char *)B;
  for (size_t I = 0; I < N; ++I) {
    if (P[I] != Q[I]) return (int)P[I] - (int)Q[I];
  }
  return 0;
}

void *memchr(const void *S, int C, size_t N) {
  const unsigned char *P = (const unsigned char *)S;
  unsigned char Target = (unsigned char)C;
  for (size_t I = 0; I < N; ++I) {
    if (P[I] == Target) return (void *)(P + I);
  }
  return NULL;
}

size_t strlen(const char *S) {
  size_t N = 0;
  while (S[N]) ++N;
  return N;
}

size_t strnlen(const char *S, size_t MaxLen) {
  size_t N = 0;
  while (N < MaxLen && S[N]) ++N;
  return N;
}

char *strchr(const char *S, int C) {
  unsigned char Target = (unsigned char)C;
  for (;;) {
    if ((unsigned char)*S == Target) return (char *)S;
    if (!*S) return NULL;
    ++S;
  }
}

char *strrchr(const char *S, int C) {
  unsigned char Target = (unsigned char)C;
  const char *Last = NULL;
  for (;;) {
    if ((unsigned char)*S == Target) Last = S;
    if (!*S) return (char *)Last;
    ++S;
  }
}

static int FindMemoryNode(const void *Fdt) {
  int Node = -1;
  while ((Node = fdt_next_node(Fdt, Node, NULL)) >= 0) {
    int Len = 0;
    const char *Dt = (const char *)fdt_getprop(Fdt, Node, "device_type", &Len);
    if (Dt && Len >= 7 && memcmp(Dt, "memory", 7) == 0) return Node;
  }
  return -FDT_ERR_NOTFOUND;
}

static void CopyOptionalProp(const void *SrcFdt, int SrcNode, void *DstFdt, int DstNode, const char *Prop) {
  int Len = 0;
  const void *Val = fdt_getprop(SrcFdt, SrcNode, Prop, &Len);
  if (Val && Len > 0) {
    (void)fdt_setprop(DstFdt, DstNode, Prop, Val, Len);
  }
}

static int StartsWith(const char *Tok, size_t TokLen, const char *Prefix) {
  size_t PLen = strlen(Prefix);
  return TokLen >= PLen && memcmp(Tok, Prefix, PLen) == 0;
}

static void DisableRamoopsProbe(void *DstDtb) {
  int Rsv = fdt_path_offset(DstDtb, "/reserved-memory");
  if (Rsv < 0) return;
  for (int Node = fdt_first_subnode(DstDtb, Rsv); Node >= 0; Node = fdt_next_subnode(DstDtb, Node)) {
    int Len = 0;
    const char *Compat = (const char *)fdt_getprop(DstDtb, Node, "compatible", &Len);
    if (!Compat || Len < 8) continue;
    int Matched = 0;
    int Pos = 0;
    while (Pos < Len) {
      size_t SegLen = strnlen(Compat + Pos, (size_t)(Len - Pos));
      if ((SegLen == 7U && memcmp(Compat + Pos, "ramoops", 7U) == 0) ||
          (SegLen == 12U && memcmp(Compat + Pos, "qcom,ramoops", 12U) == 0)) {
        Matched = 1;
        break;
      }
      Pos += (int)SegLen + 1;
    }
    if (!Matched) continue;
    (void)fdt_delprop(DstDtb, Node, "compatible");
  }
}

static int KeepAblBootargToken(const char *Tok, size_t TokLen) {
  if (TokLen == 0) return 0;
  if (StartsWith(Tok, TokLen, "msm_drm.")) return 1;
  if (StartsWith(Tok, TokLen, "hwid.")) return 1;
  if (StartsWith(Tok, TokLen, "bootinfo.")) return 1;
  if (StartsWith(Tok, TokLen, "boottime.")) return 1;
  if (StartsWith(Tok, TokLen, "mca_log.")) return 1;
  if (StartsWith(Tok, TokLen, "androidboot.")) {
    if (StartsWith(Tok, TokLen, "androidboot.slot_suffix=")) return 0;
    if (StartsWith(Tok, TokLen, "androidboot.bootdevice=")) return 0;
    if (StartsWith(Tok, TokLen, "androidboot.boot_devices=")) return 0;
    return 1;
  }
  return 0;
}

int PianoAuxPrepareBuffers(
  const uint8_t *KernelLz4, size_t KernelLz4Bytes, size_t ExpectKernelRawBytes,
  const uint8_t *SrcAuxDtb, size_t SrcAuxDtbBytes,
  const uint8_t *SrcInitrd, size_t SrcInitrdBytes,
  const void *AblFdt,
  uint8_t *DstKernel, size_t DstKernelCap,
  uint8_t *DstInitrd, uint64_t InitrdPhysAddr,
  void *DstDtb, size_t DstDtbCap,
  void *ScratchBuf
) {
  static const char AuxCmdlinePrefix[] =
    "loglevel=6 panic=10 panic_reboot_reason=bootloader reboot_timeout_reason=bootloader "
    "qcom_scm.download_mode=0 usb_gadget_functions=adb init.core_wait=0 "
    "androidboot.slot_suffix=_a androidboot.bootdevice=1d84000.ufshc "
    "androidboot.boot_devices=soc/1d84000.ufshc";

  if (!KernelLz4 || !SrcAuxDtb || !SrcInitrd || !AblFdt || !DstKernel || !DstInitrd || !DstDtb || !ScratchBuf)
    return -1;
  if (fdt_check_header(AblFdt) != 0) return -2;
  if (SrcAuxDtbBytes < 40 || fdt_check_header(SrcAuxDtb) != 0) return -3;

  size_t OutKernelBytes = 0;
  int DecRes = PianoLz4Decompress(KernelLz4, KernelLz4Bytes, DstKernel, DstKernelCap, &OutKernelBytes, NULL);
  if (DecRes != 0 || OutKernelBytes != ExpectKernelRawBytes || OutKernelBytes < 64) return -4;
  if (DstKernel[56] != 'A' || DstKernel[57] != 'R' || DstKernel[58] != 'M' || DstKernel[59] != 0x64)
    return -5;

  memcpy(DstInitrd, SrcInitrd, SrcInitrdBytes);
  if (fdt_open_into(SrcAuxDtb, DstDtb, (int)DstDtbCap) != 0) return -6;

  int AblMem = FindMemoryNode(AblFdt);
  int AuxMem = FindMemoryNode(DstDtb);
  if (AblMem < 0 || AuxMem < 0) return -7;
  int MemRegLen = 0;
  const void *MemReg = fdt_getprop(AblFdt, AblMem, "reg", &MemRegLen);
  if (!MemReg || MemRegLen < 16 || (MemRegLen & 7) != 0) return -8;
  if (fdt_setprop(DstDtb, AuxMem, "reg", MemReg, MemRegLen) != 0) return -9;

  int AblChosen = fdt_path_offset(AblFdt, "/chosen");
  int AuxChosen = fdt_path_offset(DstDtb, "/chosen");
  if (AuxChosen < 0) AuxChosen = fdt_add_subnode(DstDtb, 0, "chosen");
  if (AuxChosen < 0) return -10;

  char *CmdBuf = (char *)ScratchBuf;
  const size_t CmdCap = 16384U;
  size_t PrefixLen = sizeof(AuxCmdlinePrefix) - 1U;
  memcpy(CmdBuf, AuxCmdlinePrefix, PrefixLen);
  size_t CmdLen = PrefixLen;
  if (AblChosen >= 0) {
    int AblArgsLen = 0;
    const char *AblArgs = (const char *)fdt_getprop(AblFdt, AblChosen, "bootargs", &AblArgsLen);
    if (AblArgs && AblArgsLen > 0) {
      size_t ActualAblLen = strnlen(AblArgs, (size_t)AblArgsLen);
      size_t Pos = 0;
      while (Pos < ActualAblLen) {
        while (Pos < ActualAblLen && (AblArgs[Pos] == ' ' || AblArgs[Pos] == '\t')) ++Pos;
        size_t Start = Pos;
        while (Pos < ActualAblLen && AblArgs[Pos] != ' ' && AblArgs[Pos] != '\t') ++Pos;
        size_t TokLen = Pos - Start;
        if (KeepAblBootargToken(AblArgs + Start, TokLen)) {
          if (CmdLen + 1U + TokLen + 1U <= CmdCap) {
            CmdBuf[CmdLen++] = ' ';
            memcpy(CmdBuf + CmdLen, AblArgs + Start, TokLen);
            CmdLen += TokLen;
          }
        }
      }
    }
  }
  CmdBuf[CmdLen] = '\0';
  if (fdt_setprop(DstDtb, AuxChosen, "bootargs", CmdBuf, (int)(CmdLen + 1U)) != 0) return -11;

  if (fdt_setprop_u64(DstDtb, AuxChosen, "linux,initrd-start", InitrdPhysAddr) != 0) return -12;
  if (fdt_setprop_u64(DstDtb, AuxChosen, "linux,initrd-end", InitrdPhysAddr + (uint64_t)SrcInitrdBytes) != 0)
    return -13;

  if (AblChosen >= 0) {
    CopyOptionalProp(AblFdt, AblChosen, DstDtb, AuxChosen, "kaslr-seed");
    CopyOptionalProp(AblFdt, AblChosen, DstDtb, AuxChosen, "rng-seed");
  }
  CopyOptionalProp(AblFdt, 0, DstDtb, 0, "serial-number");

  DisableRamoopsProbe(DstDtb);

  if (fdt_pack(DstDtb) != 0) return -14;
  if (fdt_totalsize(DstDtb) > PIANO_SELECT_MAX_FDT) return -15;
  return 0;
}

#if defined(__aarch64__) && !defined(PIANO_HOST_TEST)
static void PianoAuxTryEnableMmu(PIANO_AUX_HANDOFF *H, uint64_t AblFdtAddr, uint64_t ImageBase) {
  H->MmuEnabled = 0;
  uint64_t CurEl = 0;
  __asm__ volatile("mrs %0, CurrentEL" : "=r"(CurEl));
  if (CurEl != 4ULL) return;
  uint64_t Sctlr = 0;
  __asm__ volatile("mrs %0, sctlr_el1" : "=r"(Sctlr));
  if (Sctlr & 1ULL) return;
  if (AblFdtAddr >= 0x100000000ULL || ImageBase >= 0x100000000ULL) return;

  uint64_t Tcr = 0, Mair = 0, Ttbr0 = 0, Mmfr0 = 0;
  __asm__ volatile("mrs %0, tcr_el1" : "=r"(Tcr));
  __asm__ volatile("mrs %0, mair_el1" : "=r"(Mair));
  __asm__ volatile("mrs %0, ttbr0_el1" : "=r"(Ttbr0));
  __asm__ volatile("mrs %0, id_aa64mmfr0_el1" : "=r"(Mmfr0));
  H->OrigSctlr = Sctlr;
  H->OrigTcr = Tcr;
  H->OrigMair = Mair;
  H->OrigTtbr0 = Ttbr0;

  volatile uint64_t *Pt = (volatile uint64_t *)(uintptr_t)PIANO_AUX_PTABLE_ADDR;
  for (size_t I = 0; I < 512U; ++I) Pt[I] = 0ULL;
  Pt[0] = 0x00000000ULL | 0x0060000000000401ULL;
  Pt[1] = 0x40000000ULL | 0x0060000000000401ULL;
  Pt[2] = 0x80000000ULL | 0x0000000000000705ULL;
  Pt[3] = 0xC0000000ULL | 0x0000000000000705ULL;

  uint64_t Ips = Mmfr0 & 0x7ULL;
  if (Ips > 5ULL) Ips = 5ULL;
  uint64_t NewMair = 0x000000000000FF00ULL;
  uint64_t NewTcr  = 0x0000000000803519ULL | (Ips << 32);
  uint64_t NewSctlr = (Sctlr & ~(1ULL << 1)) | (1ULL << 0) | (1ULL << 2) | (1ULL << 12);

  __asm__ volatile(
    "dsb sy\n"
    "msr mair_el1, %0\n"
    "msr tcr_el1, %1\n"
    "msr ttbr0_el1, %2\n"
    "isb\n"
    "tlbi vmalle1\n"
    "dsb sy\n"
    "isb\n"
    "msr sctlr_el1, %3\n"
    "isb\n"
    :
    : "r"(NewMair), "r"(NewTcr), "r"((uint64_t)PIANO_AUX_PTABLE_ADDR), "r"(NewSctlr)
    : "memory"
  );
  H->MmuEnabled = 1;
}

static void PianoAuxDisableMmuOnError(const PIANO_AUX_HANDOFF *H, uint64_t SelectorStart, uint64_t SelectorBytes) {
  if (!H->MmuEnabled) return;
  PianoBootSelectCleanInvalPoC((void *)(uintptr_t)SelectorStart, SelectorBytes);
  PianoBootSelectCleanInvalPoC((void *)(uintptr_t)PIANO_AUX_SCRATCH_ADDR, 0x80000U);
  __asm__ volatile(
    "dsb sy\n"
    "msr sctlr_el1, %0\n"
    "isb\n"
    "msr tcr_el1, %1\n"
    "msr mair_el1, %2\n"
    "msr ttbr0_el1, %3\n"
    "tlbi vmalle1\n"
    "dsb sy\n"
    "isb\n"
    :
    : "r"(H->OrigSctlr), "r"(H->OrigTcr), "r"(H->OrigMair), "r"(H->OrigTtbr0)
    : "memory"
  );
}

uint64_t PianoAuxPrepare(const PIANO_BOOT_ENTRY *Entry, const void *AblFdt,
  uint64_t ImageBase, uint64_t SelectorStart, uint64_t SelectorBytes) {
  const uint8_t *KernelLz4 = (const uint8_t *)(uintptr_t)(ImageBase + Entry->Param0);
  const uint8_t *SrcDtb    = (const uint8_t *)(uintptr_t)(ImageBase + Entry->Param3);
  const uint8_t *SrcInitrd = (const uint8_t *)(uintptr_t)(ImageBase + Entry->Param5);

  uint8_t *StageKernel = (uint8_t *)(uintptr_t)PIANO_AUX_STAGE_KERNEL_ADDR;
  uint8_t *StageInitrd = (uint8_t *)(uintptr_t)PIANO_AUX_STAGE_INITRD_ADDR;
  void    *StageDtb    = (void *)(uintptr_t)PIANO_AUX_STAGE_DTB_ADDR;
  void    *Scratch     = (void *)(uintptr_t)PIANO_AUX_SCRATCH_ADDR;
  PIANO_AUX_HANDOFF *H = (PIANO_AUX_HANDOFF *)(uintptr_t)PIANO_AUX_HANDOFF_ADDR;

  size_t TrampBytes = (size_t)(PianoAuxRelocTrampolineEnd - PianoAuxRelocTrampoline);
  memcpy((void *)(uintptr_t)PIANO_AUX_TRAMP_ADDR, PianoAuxRelocTrampoline, TrampBytes);
  PianoBootSelectCleanPoC((void *)(uintptr_t)PIANO_AUX_TRAMP_ADDR, TrampBytes);

  PianoAuxTryEnableMmu(H, (uint64_t)(uintptr_t)AblFdt, ImageBase);

  PianoEarlyStatus("STARTING WINDOWS", 100);

  int Rc = PianoAuxPrepareBuffers(
    KernelLz4, (size_t)Entry->Param1, (size_t)Entry->Param2,
    SrcDtb, (size_t)Entry->Param4,
    SrcInitrd, (size_t)Entry->Param6,
    AblFdt,
    StageKernel, 0x03000000U,
    StageInitrd, PIANO_AUX_FINAL_INITRD_ADDR,
    StageDtb, PIANO_AUX_DTB_CAPACITY,
    Scratch
  );
  if (Rc != 0) {
    PianoAuxDisableMmuOnError(H, SelectorStart, SelectorBytes);
    PianoEarlyShowError("WINDOWS LOAD FAILED");
    return 0;
  }

  H->StageKernel   = PIANO_AUX_STAGE_KERNEL_ADDR;
  H->FinalKernel   = PIANO_AUX_FINAL_KERNEL_ADDR;
  H->KernelBytes   = Entry->Param2;
  H->StageDtb      = PIANO_AUX_STAGE_DTB_ADDR;
  H->FinalDtb      = PIANO_AUX_FINAL_DTB_ADDR;
  H->DtbBytes      = (uint64_t)fdt_totalsize(StageDtb);
  H->StageInitrd   = PIANO_AUX_STAGE_INITRD_ADDR;
  H->FinalInitrd   = PIANO_AUX_FINAL_INITRD_ADDR;
  H->InitrdBytes   = Entry->Param6;
  H->SelectorStart = SelectorStart;
  H->SelectorBytes = SelectorBytes;

  __asm__ volatile("dsb sy\n ic iallu\n dsb sy\n isb\n" ::: "memory");
  return PIANO_AUX_HANDOFF_ADDR;
}
#endif
