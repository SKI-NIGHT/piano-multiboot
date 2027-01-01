/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Non-blocking pre-UEFI Nanosic WN8030 magnetic keyboard cover driver for selector4. */
#include "EarlyPogo.h"
#include "BootSelect.h"
#include "EarlyKeys.h"

#define WN8030_ADDR    0x4CU
#define WN8030_REG_ROM 0x5CU
#define WN8030_REG_RUN 0x4CU
#define WN8030_BOOT_ID 0xC8U

#define CMD_TOUCHPAD       0x21U
#define CMD_KEYBOARD_POWER 0x25U
#define CMD_HALL_STATE     0xA1U

static uint16_t RdLe16(const uint8_t *P) {
  return (uint16_t)((uint16_t)P[0] | ((uint16_t)P[1] << 8));
}
static uint32_t RdLe32(const uint8_t *P) {
  return (uint32_t)RdLe16(P) | ((uint32_t)RdLe16(P + 2) << 16);
}
static void WrLe16(uint8_t *P, uint16_t V) { P[0] = (uint8_t)V; P[1] = (uint8_t)(V >> 8); }
static void WrLe32(uint8_t *P, uint32_t V) {
  P[0] = (uint8_t)V; P[1] = (uint8_t)(V >> 8); P[2] = (uint8_t)(V >> 16); P[3] = (uint8_t)(V >> 24);
}
static void WrBe32(uint8_t *P, uint32_t V) {
  P[0] = (uint8_t)(V >> 24); P[1] = (uint8_t)(V >> 16); P[2] = (uint8_t)(V >> 8); P[3] = (uint8_t)V;
}
static uint8_t Sum8(const uint8_t *P, size_t N) {
  uint8_t S = 0;
  for (size_t I = 0; I < N; ++I) S = (uint8_t)(S + P[I]);
  return S;
}
static void ZeroBuf(uint8_t *P, size_t N) {
  for (size_t I = 0; I < N; ++I) P[I] = 0;
}

/* ============================================================================
 * Host-Testable Protocol & Codec Functions
 * ============================================================================ */
int PianoPogoFindCmdDb(const uint8_t *Db, size_t Bytes, const char *Name, uint32_t *OutAddr) {
  if (!Db || !Name || !OutAddr || Bytes < 144U) return -1;
  if (RdLe32(Db + 4) != 0x0C0330DBU) return -1;
  uint8_t Id[8];
  ZeroBuf(Id, 8);
  for (unsigned I = 0; I < 8U && Name[I]; ++I) Id[I] = (uint8_t)Name[I];
  for (unsigned S = 0; S < 8U; ++S) {
    const uint8_t *Slv = Db + 8U + 16U * S;
    if (!RdLe16(Slv)) break;
    size_t Heads = 144U + (size_t)RdLe16(Slv + 2);
    size_t Count = (size_t)RdLe16(Slv + 6);
    if (Heads > Bytes || Count > (Bytes - Heads) / 24U) return -3;
    for (size_t E = 0; E < Count; ++E) {
      const uint8_t *Ent = Db + Heads + 24U * E;
      int Same = 1;
      for (unsigned I = 0; I < 8U; ++I) if (Ent[I] != Id[I]) { Same = 0; break; }
      if (!Same) continue;
      uint32_t Addr = RdLe32(Ent + 16);
      if (!Addr) return -3;
      *OutAddr = Addr;
      return 0;
    }
  }
  return -2;
}

int PianoPogoBuildHeader(const uint8_t *FwHdr64, const uint8_t *Code, uint32_t CodeBytes,
                         uint8_t Wire[PIANO_POGO_HDR_WIRE]) {
  static const uint8_t Magic[7] = { 'N', 'A', 'N', 'O', ' ', 'I', 'C' };
  if (!FwHdr64 || !Code || !Wire) return -1;
  for (unsigned I = 0; I < 7U; ++I) if (FwHdr64[I] != Magic[I]) return -2;
  uint32_t HdrCodeSize = RdLe32(FwHdr64 + 48);
  if (HdrCodeSize != CodeBytes || !CodeBytes || CodeBytes > 0x10000U || (CodeBytes & 3U)) return -3;

  /* Verify header byte sum over Code */
  uint32_t ByteSum = 0;
  for (uint32_t I = 0; I < CodeBytes; ++I) ByteSum += Code[I];
  if (ByteSum != RdLe32(FwHdr64 + 52)) return -4;

  ZeroBuf(Wire, PIANO_POGO_HDR_WIRE);
  Wire[0] = WN8030_REG_ROM;
  uint8_t *H = Wire + 1;
  H[0] = 0x06U;
  for (unsigned I = 0; I < 7U; ++I) H[1 + I] = FwHdr64[I];
  WrLe16(H + 8, 0x8140U);
  WrLe32(H + 10, 0x2345U);
  WrLe32(H + 14, 0x40U);
  WrLe32(H + 18, CodeBytes);
  for (unsigned I = 0; I < 4U; ++I) H[22 + I] = FwHdr64[21 + I];
  for (unsigned I = 0; I < 4U; ++I) H[26 + I] = FwHdr64[25 + I];
  H[30] = FwHdr64[29];
  H[31] = FwHdr64[30];
  uint32_t WordSum = 0;
  for (uint32_t I = 0; I < CodeBytes; I += 4U) WordSum += RdLe32(Code + I);
  WrLe32(H + 53, WordSum);
  H[64] = Sum8(H + 1, 63);
  return 0;
}

uint32_t PianoPogoBuildData(const uint8_t *Code, uint32_t CodeBytes, uint32_t Offset,
                            uint8_t Wire[PIANO_POGO_DATA_WIRE]) {
  if (!Code || !Wire || Offset >= CodeBytes) return 0;
  uint32_t N = CodeBytes - Offset;
  if (N > PIANO_POGO_DATA_CHUNK) N = PIANO_POGO_DATA_CHUNK;
  ZeroBuf(Wire, PIANO_POGO_DATA_WIRE);
  Wire[0] = WN8030_REG_ROM;
  Wire[1] = 0x07U;
  WrBe32(Wire + 2, Offset);
  WrBe32(Wire + 6, N);
  for (uint32_t I = 0; I < N; ++I) Wire[10 + I] = Code[Offset + I];
  return N;
}

void PianoPogoBuildRuntimeCmd(uint8_t Cmd, uint8_t Val, uint8_t Wire[PIANO_POGO_CMD_WIRE]) {
  ZeroBuf(Wire, PIANO_POGO_CMD_WIRE);
  Wire[0] = WN8030_REG_RUN;
  uint8_t *B = Wire + 1;
  B[0] = 0x32U; B[2] = 0x4EU; B[3] = 0x31U; B[4] = 0x80U; B[5] = 0x38U;
  B[6] = Cmd; B[7] = 0x01U; B[8] = Val;
  B[9] = Sum8(B + 2, 7);
}

void PianoPogoBuildVersionCmd(uint8_t Wire[PIANO_POGO_CMD_WIRE]) {
  ZeroBuf(Wire, PIANO_POGO_CMD_WIRE);
  Wire[0] = WN8030_REG_RUN;
  uint8_t *B = Wire + 1;
  B[0] = 0x32U; B[2] = 0x4FU; B[3] = 0x30U; B[4] = 0x80U; B[5] = 0x18U; B[6] = 0x01U;
  B[8] = Sum8(B + 2, 6);
}

static unsigned MapHidUsageToEvent(uint8_t U) {
  switch (U) {
    case 0x50U: case 0x52U: case 0x04U: return PIANO_POGO_EV_PREV;    /* Left / Up / A */
    case 0x4FU: case 0x51U: case 0x2BU: case 0x07U: return PIANO_POGO_EV_NEXT; /* Right / Down / Tab / D */
    case 0x28U: case 0x58U: case 0x2CU: return PIANO_POGO_EV_CONFIRM; /* Enter / KP Enter / Space */
    case 0x29U: case 0x13U: return PIANO_POGO_EV_PAUSE;               /* Esc / P */
    case 0x1EU: case 0x59U: return PIANO_POGO_EV_SLOT0;               /* 1 */
    case 0x1FU: case 0x5AU: return PIANO_POGO_EV_SLOT1;               /* 2 */
    case 0x20U: case 0x5BU: return PIANO_POGO_EV_SLOT2;               /* 3 */
    case 0x21U: case 0x5CU: return PIANO_POGO_EV_SLOT3;               /* 4 */
    case 0x22U: case 0x5DU: return PIANO_POGO_EV_SLOT4;               /* 5 */
    case 0x23U: case 0x5EU: return PIANO_POGO_EV_SLOT5;               /* 6 */
    default: return PIANO_POGO_EV_NONE;
  }
}

unsigned PianoPogoParseFrame(PIANO_EARLY_POGO *P, const uint8_t Frame[PIANO_POGO_FRAME_BYTES]) {
  if (!P || !Frame) return PIANO_POGO_EV_NONE;
  if ((Frame[0] & 0x7FU) != 0x57U) return PIANO_POGO_EV_NONE;
  uint8_t Ftype = Frame[2];
  if (Ftype != 0x39U && Ftype != 0x4AU && Ftype != 0x5BU && Ftype != 0x6CU) return PIANO_POGO_EV_NONE;

  unsigned Event = PIANO_POGO_EV_NONE;
  size_t Pos = 3U;
  while (Pos < PIANO_POGO_FRAME_BYTES) {
    uint8_t Id = Frame[Pos];
    if (Id == 0U) break;
    size_t Len = 0;
    if (Id == 0x02U) Len = 8U;
    else if (Id == 0x05U) Len = 9U;
    else if (Id == 0x06U) Len = 5U;
    else if (Id == 0x19U) Len = 27U;
    else if (Id == 0x22U) Len = 16U;
    else if (Id == 0x23U) Len = 32U;
    else if (Id == 0x24U || Id == 0x26U) Len = PIANO_POGO_FRAME_BYTES - Pos;
    else break;
    if (Pos + Len > PIANO_POGO_FRAME_BYTES) break;

    const uint8_t *Rep = Frame + Pos;
    if (Id == 0x05U) {
      /* Any valid keyboard HID report proves cover is attached & active */
      if (!P->Attached) {
        P->AttachKnown = 1;
        P->Attached = 1;
        P->State = PIANO_POGO_STATE_READY;
        P->JustAttached = 1;
      }
      /* Keyboard report: {0x05, mods, 0, k0..k5}. Ignore ErrorRollOver (1..3). */
      int Rollover = 0;
      for (unsigned I = 3U; I < 9U; ++I) if (Rep[I] >= 1U && Rep[I] <= 3U) Rollover = 1;
      if (!Rollover) {
        for (unsigned I = 3U; I < 9U; ++I) {
          uint8_t U = Rep[I];
          if (!U) continue;
          int WasDown = 0;
          for (unsigned J = 0; J < 6U; ++J) if (P->PrevKeys[J] == U) { WasDown = 1; break; }
          if (!WasDown && Event == PIANO_POGO_EV_NONE) {
            Event = MapHidUsageToEvent(U);
          }
        }
        for (unsigned I = 0; I < 6U; ++I) P->PrevKeys[I] = Rep[3U + I];
      }
    } else if ((Id == 0x22U || Id == 0x23U || Id == 0x24U || Id == 0x26U) &&
               Len >= 12U && Rep[2] == 0x38U && Rep[3] == 0x80U) {
      if (Rep[4] == 0xA2U) {
        int NowAttached = (Rep[9] & 1U) != 0;
        if (!P->AttachKnown || P->Attached != NowAttached) {
          P->AttachKnown = 1;
          P->Attached = NowAttached;
          if (NowAttached) {
            P->State = PIANO_POGO_STATE_READY;
            P->JustAttached = 1;
          } else {
            P->State = PIANO_POGO_STATE_OFF;
            for (unsigned I = 0; I < 6U; ++I) P->PrevKeys[I] = 0;
          }
        }
      }
    }
    Pos += Len;
  }
  return Event;
}

/* ============================================================================
 * Bare-Metal EL1 Hardware Transport (TLMM Bit-Bang I2C + cmd-db + apps_rsc)
 * ============================================================================ */
#if defined(__aarch64__) && !defined(PIANO_HOST_TEST)

int PianoEarlyRead32(uint64_t Address, uint32_t *Value);
int PianoEarlyWrite32(uint64_t Address, const uint32_t *Value);

#define TLMM_BASE     0x0F100000ULL
#define TLMM_CTL(G)   (TLMM_BASE + (uint64_t)(G) * 0x1000ULL)
#define TLMM_IO(G)    (TLMM_CTL(G) + 4ULL)
#define TLMM_ICFG(G)  (TLMM_CTL(G) + 8ULL)
#define TLMM_ISTAT(G) (TLMM_CTL(G) + 0xCULL)
#define CTL_FIELDS    0x3FFU
#define CTL_PULL_DN   1U
#define CTL_PULL_UP   3U
#define CTL_OE        (1U << 9)
#define CTL_EGPIO_PR  (1U << 11)
#define CTL_EGPIO_EN  (1U << 12)

#define CMD_DB_BASE   0x81C60000ULL
#define CMD_DB_BYTES  0x20000U
#define RSC_DRV2_BASE 0x16520000ULL
#define RSC_TCS_OFF   0xD00U
#define RSC_AMC_EN    (1U << 16)
#define RSC_AMC_TRIG  (1U << 24)
#define RSC_MSGID_WR  (8U | (1U << 8) | (1U << 16))
#define RSC_CMD_DONE  (1U << 16)

#define PIN_SDA   0
#define PIN_SCL   1
#define PIN_RESET 2
#define PIN_SLEEP 3
#define PIN_IRQ   4

enum {
  STEP_OFF = 0,
  STEP_RESET_RELEASE,
  STEP_BOOTROM_WAIT,
  STEP_WAKE_WAIT,
  STEP_BOOT_ID,
  STEP_BOOT_ID_RD,
  STEP_BOOT_STATE_RD,
  STEP_HDR_STATE_CMD,
  STEP_HDR_STATE_RD,
  STEP_DATA,
  STEP_VERIFY_CMD,
  STEP_VERIFY_STATE_CMD,
  STEP_VERIFY_STATE_RD,
  STEP_START_IRQ,
  STEP_START_VER,
  STEP_START_PWR,
  STEP_START_HALL,
  STEP_RUNTIME
};

#define RUNTIME_PEND_HALL   (1U << 0)
#define RUNTIME_PEND_ATTACH (1U << 1)

static void DelayUs(uint64_t Freq, uint32_t Us) {
  uint64_t Ticks = (Freq * (uint64_t)Us + 999999ULL) / 1000000ULL;
  if (!Ticks) Ticks = 1;
  uint64_t Start = PianoEarlyCounter();
  while (PianoEarlyCounter() - Start < Ticks) __asm__ volatile("yield");
}

static uint64_t UsToTicks(uint64_t Freq, uint32_t Us) {
  return (Freq * (uint64_t)Us) / 1000000ULL;
}

static int Rd32(uint64_t Addr, uint32_t *V) { return PianoEarlyRead32(Addr, V); }
static int Wr32(uint64_t Addr, uint32_t V)  { return PianoEarlyWrite32(Addr, &V); }

/* Read cmd-db safely via guarded 32-bit loads directly (handles full 128 KiB cmd-db, zero scratch overlap). */
static int LookupCmdDbPhys(const char *Name, uint32_t *OutAddr) {
  uint8_t Hdr[144];
  for (uint32_t Off = 0; Off < 144U; Off += 4U) {
    uint32_t W = 0;
    if (!Rd32(CMD_DB_BASE + Off, &W)) return -1;
    WrLe32(Hdr + Off, W);
  }
  if (RdLe32(Hdr + 4) != 0x0C0330DBU) return -1;
  uint8_t Id[8];
  ZeroBuf(Id, 8);
  for (unsigned I = 0; I < 8U && Name[I]; ++I) Id[I] = (uint8_t)Name[I];
  for (unsigned S = 0; S < 8U; ++S) {
    const uint8_t *Slv = Hdr + 8U + 16U * S;
    if (!RdLe16(Slv)) break;
    size_t Heads = 144U + (size_t)RdLe16(Slv + 2);
    size_t Count = (size_t)RdLe16(Slv + 6);
    if (Heads >= CMD_DB_BYTES || Count > (CMD_DB_BYTES - Heads) / 24U) return -3;
    for (size_t E = 0; E < Count; ++E) {
      uint64_t EntOff = (uint64_t)(Heads + 24U * E);
      uint8_t Ent[24];
      for (uint32_t K = 0; K < 24U; K += 4U) {
        uint32_t W = 0;
        if (!Rd32(CMD_DB_BASE + EntOff + K, &W)) return -1;
        WrLe32(Ent + K, W);
      }
      int Same = 1;
      for (unsigned I = 0; I < 8U; ++I) if (Ent[I] != Id[I]) { Same = 0; break; }
      if (!Same) continue;
      uint32_t Addr = RdLe32(Ent + 16);
      if (!Addr) return -3;
      *OutAddr = Addr;
      return 0;
    }
  }
  return -2;
}

/* RPMh DRV-2 active TCS vote (mode, mV, enable), matching Sm8750Rpmh.c */
static int RpmhVoteRail(uint32_t RscVer, uint64_t Freq, uint32_t VrmAddr,
                        uint32_t Mv, uint32_t Enable, uint32_t Mode) {
  int V3 = (((RscVer >> 16) & 0xFFU) >= 3U);
  uint32_t TcsStride  = 672U;
  uint32_t CmdStride  = V3 ? 24U : 20U;
  uint32_t IrqStatus  = 0x04U;
  uint32_t IrqClear   = 0x08U;
  uint32_t WaitCmpl   = V3 ? 0x20U : 0x10U;
  uint32_t Control    = V3 ? 0x24U : 0x14U;
  uint32_t Status     = V3 ? 0x28U : 0x18U;
  uint32_t CmdEnable  = V3 ? 0x2CU : 0x1CU;
  uint32_t CmdMsgid   = V3 ? 0x34U : 0x30U;
  uint32_t CmdAddr    = V3 ? 0x38U : 0x34U;
  uint32_t CmdData    = V3 ? 0x3CU : 0x38U;
  uint64_t TcsRoot    = RSC_DRV2_BASE + RSC_TCS_OFF;

  int Tcs = -1;
  uint32_t IrqSt = 0;
  if (!Rd32(TcsRoot + IrqStatus, &IrqSt)) return 0;
  for (int Try = 0; Try < 3; ++Try) {
    uint32_t B = TcsStride * (uint32_t)Try;
    uint32_t Ctl = 0, En = 0, Wt = 0, St = 0;
    if (!Rd32(TcsRoot + B + Control, &Ctl) || !Rd32(TcsRoot + B + CmdEnable, &En) ||
        !Rd32(TcsRoot + B + WaitCmpl, &Wt) || !Rd32(TcsRoot + B + Status, &St)) return 0;
    if (!Ctl && !En && !Wt && !(IrqSt & (1U << (uint32_t)Try)) && St == 1U) { Tcs = Try; break; }
  }
  if (Tcs < 0) return 0;

  uint32_t Base = TcsStride * (uint32_t)Tcs;
  uint32_t Bit = 1U << (uint32_t)Tcs;
  uint32_t IrqEn = 0;
  if (!Rd32(TcsRoot, &IrqEn)) return 0;
  /* Mask this TCS IRQ bit during AMC polling, matching Sm8750Rpmh.c */
  if (!Wr32(TcsRoot, IrqEn & ~Bit)) return 0;

  uint32_t Addrs[3] = { VrmAddr + 8U, VrmAddr, VrmAddr + 4U };
  uint32_t Vals[3]  = { Mode, Mv, Enable };
  for (unsigned C = 0; C < 3U; ++C) {
    uint32_t Cmd = Base + CmdStride * C;
    if (!Wr32(TcsRoot + Cmd + CmdMsgid, RSC_MSGID_WR) ||
        !Wr32(TcsRoot + Cmd + CmdAddr, Addrs[C]) ||
        !Wr32(TcsRoot + Cmd + CmdData, Vals[C])) { (void)Wr32(TcsRoot, IrqEn); return 0; }
  }
  if (!Wr32(TcsRoot + Base + WaitCmpl, 7U) ||
      !Wr32(TcsRoot + Base + CmdEnable, 7U) ||
      !Wr32(TcsRoot + Base + Control, RSC_AMC_EN) ||
      !Wr32(TcsRoot + Base + Control, RSC_AMC_EN | RSC_AMC_TRIG)) { (void)Wr32(TcsRoot, IrqEn); return 0; }

  int Done = 0;
  uint64_t Deadline = PianoEarlyCounter() + UsToTicks(Freq, 100000U);
  while (!Done) {
    uint32_t St = 0, S0 = 0, S1 = 0, S2 = 0;
    (void)Rd32(TcsRoot + Base + Status, &St);
    (void)Rd32(TcsRoot + Base + CmdStride * 0U + CmdData + 4U, &S0);
    (void)Rd32(TcsRoot + Base + CmdStride * 1U + CmdData + 4U, &S1);
    (void)Rd32(TcsRoot + Base + CmdStride * 2U + CmdData + 4U, &S2);
    if (St == 1U &&
        (S0 & 0x00010100U) == 0x00010100U &&
        (S1 & 0x00010100U) == 0x00010100U &&
        (S2 & 0x00010100U) == 0x00010100U) {
      Done = 1;
      break;
    }
    if (PianoEarlyCounter() >= Deadline) break;
    DelayUs(Freq, 100U);
  }
  if (Done) {
    (void)Wr32(TcsRoot + Base + Control, RSC_AMC_EN);
    (void)Wr32(TcsRoot + Base + Control, 0U);
    (void)Wr32(TcsRoot + Base + CmdEnable, 0U);
    (void)Wr32(TcsRoot + Base + WaitCmpl, 0U);
    (void)Wr32(TcsRoot + IrqClear, Bit);
    (void)Wr32(TcsRoot, IrqEn);
  }
  return Done;
}

static int SavePin(PIANO_EARLY_POGO *P, unsigned Idx, uint32_t Gpio) {
  PIANO_POGO_PIN_SAVE *S = &P->Pins[Idx];
  S->Gpio = Gpio;
  if (!Rd32(TLMM_CTL(Gpio), &S->Ctl) ||
      !Rd32(TLMM_IO(Gpio), &S->Io) ||
      !Rd32(TLMM_ICFG(Gpio), &S->IntrCfg)) return 0;
  S->Saved = 1;
  S->Changed = 0;
  return 1;
}

static uint32_t MakePinCtl(const PIANO_POGO_PIN_SAVE *S, uint32_t Pull, int Out) {
  uint32_t V = (S->Ctl & ~(CTL_FIELDS | CTL_EGPIO_EN)) | Pull | (Out ? CTL_OE : 0U);
  if (S->Ctl & CTL_EGPIO_PR) V |= CTL_EGPIO_EN;
  return V;
}

static int SetPin(PIANO_EARLY_POGO *P, unsigned Idx, uint32_t Pull, int Out) {
  PIANO_POGO_PIN_SAVE *S = &P->Pins[Idx];
  S->Changed = 1;
  return Wr32(TLMM_CTL(S->Gpio), MakePinCtl(S, Pull, Out));
}

static int DrivePin(PIANO_EARLY_POGO *P, unsigned Idx, int High) {
  return Wr32(TLMM_IO(P->Pins[Idx].Gpio), High ? 2U : 0U);
}

/* Fast direct Device-nGnRnE TLMM open-drain bit-bang I2C on GPIO56/57 (~850-900 kHz,
 * compliant with I2C Fm+ 1 MHz spec: t_HIGH >= 260ns, t_LOW >= 500ns, t_SU;DAT >= 50ns).
 * Pin access is pre-validated via guarded SavePin(). */
#define I2C_STRETCH_US 20000U

static inline void DelayTicks(uint64_t Ticks) {
  uint64_t Start = PianoEarlyCounter();
  while (PianoEarlyCounter() - Start < Ticks) __asm__ volatile("yield");
}
static inline int FastPinIn(const PIANO_EARLY_POGO *P, unsigned Idx) {
  return (int)(*(volatile uint32_t *)(uintptr_t)TLMM_IO(P->Pins[Idx].Gpio) & 1U);
}

static inline void I2cSda(PIANO_EARLY_POGO *P, int Release) {
  *(volatile uint32_t *)(uintptr_t)TLMM_CTL(56U) = Release ? P->SdaRelCtl : P->SdaLowCtl;
  __asm__ volatile("dsb st" ::: "memory");
}
static inline void I2cScl(PIANO_EARLY_POGO *P, int Release) {
  *(volatile uint32_t *)(uintptr_t)TLMM_CTL(57U) = Release ? P->SclRelCtl : P->SclLowCtl;
  __asm__ volatile("dsb st" ::: "memory");
}

static int I2cSclHigh(PIANO_EARLY_POGO *P) {
  I2cScl(P, 1);
  if (FastPinIn(P, PIN_SCL)) return 1;
  uint64_t Deadline = PianoEarlyCounter() + UsToTicks(P->Freq, I2C_STRETCH_US);
  while (!FastPinIn(P, PIN_SCL)) {
    if (PianoEarlyCounter() >= Deadline) return 0;
    DelayUs(P->Freq, 5U);
  }
  return 1;
}

static void I2cStop(PIANO_EARLY_POGO *P) {
  uint64_t Half = P->Freq / 2400000ULL;
  if (!Half) Half = 1ULL;
  I2cSda(P, 0); DelayTicks(Half);
  (void)I2cSclHigh(P); DelayTicks(Half);
  I2cSda(P, 1); DelayTicks(Half);
}

static int I2cRecover(PIANO_EARLY_POGO *P) {
  uint64_t Half = P->Freq / 1200000ULL;
  if (!Half) Half = 1ULL;
  I2cSda(P, 1);
  for (unsigned I = 0; I < 9U && !FastPinIn(P, PIN_SDA); ++I) {
    I2cScl(P, 0); DelayTicks(Half);
    if (!I2cSclHigh(P)) return 0;
    DelayTicks(Half);
  }
  I2cStop(P);
  return FastPinIn(P, PIN_SDA) && FastPinIn(P, PIN_SCL);
}

static int I2cStart(PIANO_EARLY_POGO *P) {
  uint64_t Half = P->Freq / 2400000ULL;
  if (!Half) Half = 1ULL;
  I2cSda(P, 1); DelayTicks(Half);
  if (!I2cSclHigh(P)) return 0;
  DelayTicks(Half);
  if (!FastPinIn(P, PIN_SDA)) return 0;
  I2cSda(P, 0); DelayTicks(Half);
  I2cScl(P, 0); DelayTicks(Half);
  return 1;
}

static int I2cWriteBit(PIANO_EARLY_POGO *P, int Release) {
  uint64_t Setup = P->Freq / 6400000ULL;
  uint64_t High  = P->Freq / 3800000ULL;
  if (!Setup) Setup = 1ULL;
  if (!High) High = 1ULL;
  I2cSda(P, Release);
  DelayTicks(Setup);
  if (!I2cSclHigh(P)) return 0;
  DelayTicks(High);
  I2cScl(P, 0);
  DelayTicks(Setup);
  return 1;
}

static int I2cReadBit(PIANO_EARLY_POGO *P, int Release, int *OutBit) {
  uint64_t Setup = P->Freq / 6400000ULL;
  uint64_t High  = P->Freq / 3800000ULL;
  if (!Setup) Setup = 1ULL;
  if (!High) High = 1ULL;
  I2cSda(P, Release);
  DelayTicks(Setup);
  if (!I2cSclHigh(P)) return 0;
  DelayTicks(High);
  *OutBit = FastPinIn(P, PIN_SDA);
  I2cScl(P, 0);
  DelayTicks(Setup);
  return 1;
}

static int I2cWriteByte(PIANO_EARLY_POGO *P, uint8_t B) {
  int Nack = 1;
  for (int I = 7; I >= 0; --I) {
    if (!I2cWriteBit(P, (B >> I) & 1)) return 0;
  }
  if (!I2cReadBit(P, 1, &Nack)) return 0;
  return !Nack;
}

static int I2cReadByte(PIANO_EARLY_POGO *P, uint8_t *Out, int Ack) {
  uint8_t V = 0;
  int Bit = 0;
  for (unsigned I = 0; I < 8U; ++I) {
    if (!I2cReadBit(P, 1, &Bit)) return 0;
    V = (uint8_t)((V << 1) | (uint8_t)(Bit & 1));
  }
  if (!I2cWriteBit(P, !Ack)) return 0;
  *Out = V;
  return 1;
}

static int I2cXfer(PIANO_EARLY_POGO *P, const uint8_t *W, size_t Wn, uint8_t *R, size_t Rn) {
  int Ok = 1;
  if ((!FastPinIn(P, PIN_SDA) || !FastPinIn(P, PIN_SCL)) && !I2cRecover(P)) return 0;
  if (Wn || !Rn) {
    if (!I2cStart(P) || !I2cWriteByte(P, (uint8_t)(WN8030_ADDR << 1))) Ok = 0;
    for (size_t I = 0; Ok && I < Wn; ++I) if (!I2cWriteByte(P, W[I])) Ok = 0;
  }
  if (Ok && Rn) {
    if (!I2cStart(P) || !I2cWriteByte(P, (uint8_t)((WN8030_ADDR << 1) | 1U))) Ok = 0;
    for (size_t I = 0; Ok && I < Rn; ++I) if (!I2cReadByte(P, &R[I], I + 1U < Rn)) Ok = 0;
  }
  I2cStop(P);
  DelayUs(P->Freq, 6U);
  return Ok;
}

static int HallClosed(void) {
  /* GPIO80: Ubuntu/SunUEFI DT switch-lid, active-low (0 = closed). Read-only. */
  uint32_t V = 0;
  if (!Rd32(TLMM_IO(80U), &V)) return 0;
  return (V & 1U) == 0U;
}

static void PogoFailSoft(PIANO_EARLY_POGO *P) {
  int Failed = P->Step;
  PianoEarlyPogoStop(P);
  P->FailStep = Failed ? Failed : 99;
  P->State = PIANO_POGO_STATE_OFF;
  P->Step = STEP_OFF;
}

void PianoEarlyPogoStart(PIANO_EARLY_POGO *P, const uint8_t *FwLz4, size_t FwLz4Bytes, uint64_t Freq) {
  ZeroBuf((uint8_t *)P, sizeof(*P));
  P->State = PIANO_POGO_STATE_OFF;
  P->Step = STEP_OFF;
  P->Freq = Freq;
  if (!FwLz4 || FwLz4Bytes < 64U || Freq < 1000000ULL) { P->FailStep = 91; return; }
  /* If magnetic cover lid is closed, skip WN8030 bring-up completely. */
  if (HallClosed()) { P->FailStep = 90; return; }

  /* 1. Decompress 50.7 KiB WN8030 header+code into free low RAM 0xC3240000 */
  uint8_t *FwDst = (uint8_t *)(uintptr_t)PIANO_UI_POGO_FW_ADDR;
  size_t OutLen = 0;
  if (PianoLz4Decompress(FwLz4, FwLz4Bytes, FwDst, 0x10000U, &OutLen, NULL) != 0 || OutLen < 68U) { P->FailStep = 92; return; }
  uint32_t CodeBytes = RdLe32(FwDst + 48);
  if (64U + (size_t)CodeBytes != OutLen) { P->FailStep = 93; return; }
  uint8_t HdrCheck[PIANO_POGO_HDR_WIRE];
  if (PianoPogoBuildHeader(FwDst, FwDst + 64, CodeBytes, HdrCheck) != 0) { P->FailStep = 94; return; }

  P->FwImg = FwDst;
  P->CodeBytes = CodeBytes;

  /* 2. Resolve ldob11 / ldob14 VRM addresses from cmd-db & verify apps RSC DRV-2 */
  if (LookupCmdDbPhys("ldob11", &P->AddrL11) != 0 || LookupCmdDbPhys("ldob14", &P->AddrL14) != 0) { P->FailStep = 95; return; }
  if (!Rd32(RSC_DRV2_BASE, &P->RscVer) || !P->RscVer) { P->FailStep = 96; return; }

  /* 3. Save TLMM pin states */
  if (!SavePin(P, PIN_SDA, 56U) || !SavePin(P, PIN_SCL, 57U) ||
      !SavePin(P, PIN_RESET, 188U) || !SavePin(P, PIN_SLEEP, 3U) ||
      !SavePin(P, PIN_IRQ, 97U)) { P->FailStep = 97; return; }

  /* 4. Hold RESET & SLEEP asserted (LOW), prepare SDA/SCL output values LOW (open-drain) */
  P->SdaLowCtl = MakePinCtl(&P->Pins[PIN_SDA], CTL_PULL_UP, 1);
  P->SdaRelCtl = MakePinCtl(&P->Pins[PIN_SDA], CTL_PULL_UP, 0);
  P->SclLowCtl = MakePinCtl(&P->Pins[PIN_SCL], CTL_PULL_UP, 1);
  P->SclRelCtl = MakePinCtl(&P->Pins[PIN_SCL], CTL_PULL_UP, 0);
  if (!DrivePin(P, PIN_RESET, 0) || !DrivePin(P, PIN_SLEEP, 0) ||
      !DrivePin(P, PIN_SDA, 0) || !DrivePin(P, PIN_SCL, 0) ||
      !SetPin(P, PIN_RESET, 0U, 1) || !SetPin(P, PIN_SLEEP, CTL_PULL_DN, 1) ||
      !SetPin(P, PIN_SDA, CTL_PULL_UP, 0) || !SetPin(P, PIN_SCL, CTL_PULL_UP, 0)) {
    P->Step = 98;
    PogoFailSoft(P);
    return;
  }

  /* 5. Power up vddio (1.8V ldob11) strictly BEFORE dvdd (3.3V ldob14) */
  if (!RpmhVoteRail(P->RscVer, P->Freq, P->AddrL11, 1800U, 1U, 7U)) {
    P->Step = 81;
    PogoFailSoft(P);
    return;
  }
  P->RailsOn = 1;
  if (!RpmhVoteRail(P->RscVer, P->Freq, P->AddrL14, 3296U, 1U, 7U)) {
    P->Step = 82;
    PogoFailSoft(P);
    return;
  }

  /* 6. Hold RESET low for 5 ms non-blockingly in STEP_RESET_RELEASE, then release RESET
   * and try fast BootROM wake (35 ms) with automatic conservative 500 ms fallback. */
  P->State = PIANO_POGO_STATE_SYNC;
  P->Step = STEP_RESET_RELEASE;
  P->StartTick = PianoEarlyCounter();
  P->NextTick = P->StartTick + UsToTicks(P->Freq, 5000U);
}

static void PogoBootIdRetryOrFallback(PIANO_EARLY_POGO *P) {
  if (P->BootTries < 16U) {
    P->BootTries++;
    P->Step = STEP_WAKE_WAIT;
    P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 15000U);
    return;
  }
  if (!P->FastBootFallback) {
    /* Automatic fallback to exact conservative 500 ms reset + 50 ms wake timing */
    P->FastBootFallback = 1;
    P->BootTries = 0;
    (void)DrivePin(P, PIN_SLEEP, 0);
    (void)DrivePin(P, PIN_RESET, 0);
    P->Step = STEP_RESET_RELEASE;
    P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 5000U);
    return;
  }
  PogoFailSoft(P);
}

unsigned PianoEarlyPogoPoll(PIANO_EARLY_POGO *P, uint64_t NowTicks) {
  if (!P || P->Step == STEP_OFF) return PIANO_POGO_EV_NONE;

  if (P->Step != STEP_RUNTIME) {
    if (NowTicks < P->NextTick) return PIANO_POGO_EV_NONE;
    uint8_t Cmd2[2] = { WN8030_REG_ROM, 0U };
    uint8_t Reg = WN8030_REG_ROM, Val = 0U;
    uint8_t Wire[PIANO_POGO_DATA_WIRE];

    switch (P->Step) {
      case STEP_RESET_RELEASE:
        (void)DrivePin(P, PIN_RESET, 1);
        P->Step = STEP_BOOTROM_WAIT;
        P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, P->FastBootFallback ? 500000U : 35000U);
        return PIANO_POGO_EV_NONE;

      case STEP_BOOTROM_WAIT:
        (void)DrivePin(P, PIN_SLEEP, 1);
        P->Step = STEP_WAKE_WAIT;
        P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, P->FastBootFallback ? 50000U : 15000U);
        return PIANO_POGO_EV_NONE;

      case STEP_WAKE_WAIT:
        Cmd2[1] = 0x04U;
        if (!I2cXfer(P, Cmd2, 2U, NULL, 0U)) { PogoBootIdRetryOrFallback(P); return PIANO_POGO_EV_NONE; }
        P->Step = STEP_BOOT_ID_RD;
        P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 2000U);
        return PIANO_POGO_EV_NONE;

      case STEP_BOOT_ID_RD:
        if (!I2cXfer(P, &Reg, 1U, &Val, 1U) || Val != WN8030_BOOT_ID) {
          PogoBootIdRetryOrFallback(P);
          return PIANO_POGO_EV_NONE;
        }
        Cmd2[1] = 0x05U;
        if (!I2cXfer(P, Cmd2, 2U, NULL, 0U)) { PogoFailSoft(P); return PIANO_POGO_EV_NONE; }
        P->Step = STEP_BOOT_STATE_RD;
        P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 2000U);
        return PIANO_POGO_EV_NONE;

      case STEP_BOOT_STATE_RD:
        if (!I2cXfer(P, &Reg, 1U, &Val, 1U) || Val != 0U) { PogoFailSoft(P); return PIANO_POGO_EV_NONE; }
        if (PianoPogoBuildHeader(P->FwImg, P->FwImg + 64, P->CodeBytes, Wire) != 0 ||
            !I2cXfer(P, Wire, PIANO_POGO_HDR_WIRE, NULL, 0U)) { PogoFailSoft(P); return PIANO_POGO_EV_NONE; }
        P->Step = STEP_HDR_STATE_CMD;
        P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 2000U);
        return PIANO_POGO_EV_NONE;

      case STEP_HDR_STATE_CMD:
        Cmd2[1] = 0x05U;
        if (!I2cXfer(P, Cmd2, 2U, NULL, 0U)) { PogoFailSoft(P); return PIANO_POGO_EV_NONE; }
        P->Step = STEP_HDR_STATE_RD;
        P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 2000U);
        return PIANO_POGO_EV_NONE;

      case STEP_HDR_STATE_RD:
        if (!I2cXfer(P, &Reg, 1U, &Val, 1U) || Val != 1U) { PogoFailSoft(P); return PIANO_POGO_EV_NONE; }
        P->Offset = 0;
        P->DataRetries = 0;
        P->Step = STEP_DATA;
        P->NextTick = PianoEarlyCounter();
        return PIANO_POGO_EV_NONE;

      case STEP_DATA: {
        uint32_t Chunk = PianoPogoBuildData(P->FwImg + 64, P->CodeBytes, P->Offset, Wire);
        if (!Chunk) { PogoFailSoft(P); return PIANO_POGO_EV_NONE; }
        if (!I2cXfer(P, Wire, PIANO_POGO_DATA_WIRE, NULL, 0U)) {
          if (P->DataRetries < 4U) {
            P->DataRetries++;
            P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 3000U);
            return PIANO_POGO_EV_NONE;
          }
          PogoFailSoft(P);
          return PIANO_POGO_EV_NONE;
        }
        P->DataRetries = 0;
        P->Offset += Chunk;
        if (P->Offset >= P->CodeBytes) P->Step = STEP_VERIFY_CMD;
        P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 500U);
        return PIANO_POGO_EV_NONE;
      }

      case STEP_VERIFY_CMD:
        Cmd2[1] = 0x08U;
        if (!I2cXfer(P, Cmd2, 2U, NULL, 0U)) { PogoFailSoft(P); return PIANO_POGO_EV_NONE; }
        P->VerifyTries = 0;
        P->Step = STEP_VERIFY_STATE_CMD;
        P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 10000U);
        return PIANO_POGO_EV_NONE;

      case STEP_VERIFY_STATE_CMD:
        Cmd2[1] = 0x05U;
        if (!I2cXfer(P, Cmd2, 2U, NULL, 0U)) {
          if (P->VerifyTries < 25U) {
            P->VerifyTries++;
            P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 10000U);
            return PIANO_POGO_EV_NONE;
          }
          PogoFailSoft(P);
          return PIANO_POGO_EV_NONE;
        }
        P->Step = STEP_VERIFY_STATE_RD;
        P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 2000U);
        return PIANO_POGO_EV_NONE;

      case STEP_VERIFY_STATE_RD:
        if (!I2cXfer(P, &Reg, 1U, &Val, 1U) || Val != 3U) {
          if (P->VerifyTries < 25U) {
            P->VerifyTries++;
            P->Step = STEP_VERIFY_STATE_CMD;
            P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 10000U);
            return PIANO_POGO_EV_NONE;
          }
          PogoFailSoft(P);
          return PIANO_POGO_EV_NONE;
        }
        Cmd2[1] = 0x09U;
        if (!I2cXfer(P, Cmd2, 2U, NULL, 0U)) { PogoFailSoft(P); return PIANO_POGO_EV_NONE; }
        P->Step = STEP_START_IRQ;
        P->StartTries = 0;
        P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 45000U);
        return PIANO_POGO_EV_NONE;

      case STEP_START_IRQ: {
        /* Arm GPIO97 rising-edge latch in TLMM (interrupt masked, no GIC delivery) */
        (void)SetPin(P, PIN_IRQ, P->Pins[PIN_IRQ].Ctl & 3U, 0);
        uint32_t Cfg = (P->Pins[PIN_IRQ].IntrCfg & ~(0x1FU | (7U << 8))) | (1U << 4) | (1U << 2) | (1U << 1) | (3U << 8);
        (void)Wr32(TLMM_ICFG(97U), Cfg);
        (void)Wr32(TLMM_ISTAT(97U), 0U);
        P->IrqArmed = 1;
        P->StartTries = 0;
        P->Step = STEP_START_VER;
        P->NextTick = PianoEarlyCounter();
        return PIANO_POGO_EV_NONE;
      }

      case STEP_START_VER:
        PianoPogoBuildVersionCmd(Wire);
        if (!I2cXfer(P, Wire, PIANO_POGO_CMD_WIRE, NULL, 0U)) {
          if (P->StartTries < 2U) {
            P->StartTries++;
            P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 8000U);
            return PIANO_POGO_EV_NONE;
          }
          P->RunErrs++;
        }
        P->StartTries = 0;
        P->Step = STEP_START_PWR;
        P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 2000U);
        return PIANO_POGO_EV_NONE;

      case STEP_START_PWR:
        PianoPogoBuildRuntimeCmd(CMD_KEYBOARD_POWER, 1U, Wire);
        if (!I2cXfer(P, Wire, PIANO_POGO_CMD_WIRE, NULL, 0U)) {
          if (P->StartTries < 2U) {
            P->StartTries++;
            P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 8000U);
            return PIANO_POGO_EV_NONE;
          }
          P->RunErrs++;
        }
        P->StartTries = 0;
        P->Step = STEP_START_HALL;
        P->NextTick = PianoEarlyCounter() + UsToTicks(P->Freq, 2000U);
        return PIANO_POGO_EV_NONE;

      case STEP_START_HALL:
        PianoPogoBuildRuntimeCmd(CMD_HALL_STATE, 1U, Wire);
        (void)I2cXfer(P, Wire, PIANO_POGO_CMD_WIRE, NULL, 0U);
        P->Step = STEP_RUNTIME;
        P->RuntimeStartTick = PianoEarlyCounter();
        P->LastReadTick = P->RuntimeStartTick - UsToTicks(P->Freq, 50000U);
        P->KeepaliveTick = P->RuntimeStartTick + UsToTicks(P->Freq, 12000000U);
        P->CmdRetryTick = P->RuntimeStartTick + UsToTicks(P->Freq, 140000U);
        P->CmdRetries = 0;
        P->RuntimePending = 0;
        return PIANO_POGO_EV_NONE;

      default:
        PogoFailSoft(P);
        return PIANO_POGO_EV_NONE;
    }
  }

  /* STEP_RUNTIME: if no keyboard attaches within 300 ms, mark detached (VOL / PWR KEYS)
   * while keeping lightweight IRQ watch so hot-attaching mid-menu still works. */
  if (P->State == PIANO_POGO_STATE_SYNC && !P->Attached &&
      (NowTicks - P->RuntimeStartTick) >= UsToTicks(P->Freq, 300000U)) {
    P->State = PIANO_POGO_STATE_OFF;
  }

  /* Flush any deferred non-blocking paired runtime command without sleeping */
  if (P->RuntimePending && NowTicks >= P->PendingTick) {
    uint8_t Wire[PIANO_POGO_CMD_WIRE];
    if (P->RuntimePending & RUNTIME_PEND_ATTACH) {
      P->RuntimePending &= (uint8_t)~RUNTIME_PEND_ATTACH;
      PianoPogoBuildRuntimeCmd(CMD_KEYBOARD_POWER, 1U, Wire);
      (void)I2cXfer(P, Wire, PIANO_POGO_CMD_WIRE, NULL, 0U);
      P->KeepaliveTick = NowTicks + UsToTicks(P->Freq, 12000000U);
      if (P->RuntimePending) P->PendingTick = NowTicks + UsToTicks(P->Freq, 2000U);
    } else if (P->RuntimePending & RUNTIME_PEND_HALL) {
      P->RuntimePending &= (uint8_t)~RUNTIME_PEND_HALL;
      PianoPogoBuildRuntimeCmd(CMD_HALL_STATE, 1U, Wire);
      (void)I2cXfer(P, Wire, PIANO_POGO_CMD_WIRE, NULL, 0U);
    }
  }

  /* Retry cover power briefly while syncing; keepalive once attached */
  if (!P->AttachKnown && P->State == PIANO_POGO_STATE_SYNC &&
      P->CmdRetries < 2U && NowTicks >= P->CmdRetryTick) {
    uint8_t Wire[PIANO_POGO_CMD_WIRE];
    PianoPogoBuildRuntimeCmd(CMD_KEYBOARD_POWER, 1U, Wire);
    if (!I2cXfer(P, Wire, PIANO_POGO_CMD_WIRE, NULL, 0U)) P->RunErrs++;
    P->RuntimePending |= RUNTIME_PEND_HALL;
    P->PendingTick = NowTicks + UsToTicks(P->Freq, 2000U);
    P->CmdRetries++;
    P->CmdRetryTick = NowTicks + UsToTicks(P->Freq, 140000U);
  }
  if (P->Attached && NowTicks >= P->KeepaliveTick) {
    uint8_t Wire[PIANO_POGO_CMD_WIRE];
    PianoPogoBuildRuntimeCmd(CMD_KEYBOARD_POWER, 1U, Wire);
    (void)I2cXfer(P, Wire, PIANO_POGO_CMD_WIRE, NULL, 0U);
    P->KeepaliveTick = NowTicks + UsToTicks(P->Freq, 12000000U);
  }

  uint32_t Ist = 0;
  int Edge = (P->IrqArmed && Rd32(TLMM_ISTAT(97U), &Ist) && (Ist & 1U));
  if (Edge) {
    (void)Wr32(TLMM_ISTAT(97U), 0U);
    P->EdgeSeen = 1;
  }
  uint32_t PollUs = (P->State == PIANO_POGO_STATE_SYNC) ? 20000U
                  : (P->State == PIANO_POGO_STATE_OFF)  ? 250000U : 50000U;
  int Fallback = (!P->EdgeSeen || !P->AttachKnown) && (NowTicks - P->LastReadTick >= UsToTicks(P->Freq, PollUs));
  int DoRead = Edge || P->ReadAgain || Fallback;
  if (!DoRead) return PIANO_POGO_EV_NONE;

  P->ReadAgain = 0;
  P->LastReadTick = NowTicks;
  uint8_t RunReg = WN8030_REG_RUN;
  uint8_t Frame[PIANO_POGO_FRAME_BYTES];
  if (!I2cXfer(P, &RunReg, 1U, Frame, PIANO_POGO_FRAME_BYTES)) {
    P->RunErrs++;
    if (++P->ReadErrors >= 32U) PogoFailSoft(P);
    else if (P->ReadErrors <= 3U) P->ReadAgain = 1;
    return PIANO_POGO_EV_NONE;
  }
  P->ReadErrors = 0;
  P->RunReads++;
  P->LastHdr[0] = Frame[0];
  P->LastHdr[1] = Frame[2];
  P->LastHdr[2] = Frame[3];
  P->LastHdr[3] = Frame[7];

  int ValidHdr = ((Frame[0] & 0x7FU) == 0x57U) &&
                 (Frame[2] == 0x39U || Frame[2] == 0x4AU || Frame[2] == 0x5BU || Frame[2] == 0x6CU);
  if (!ValidHdr) return PIANO_POGO_EV_NONE;

  /* Deduplicate speculative polls */
  if (!Edge) {
    int Same = 1;
    for (unsigned I = 0; I < PIANO_POGO_FRAME_BYTES; ++I) if (Frame[I] != P->LastFrame[I]) { Same = 0; break; }
    if (Same) return PIANO_POGO_EV_NONE;
  }
  for (unsigned I = 0; I < PIANO_POGO_FRAME_BYTES; ++I) P->LastFrame[I] = Frame[I];
  P->RunValid++;
  P->ReadAgain = 1;

  int WasAttached = P->Attached;
  unsigned Ev = PianoPogoParseFrame(P, Frame);
  if (!WasAttached && P->Attached) {
    /* Linux / SunUEFI attach handling: touchpad on, then keyboard power on after 3 ms non-blockingly */
    uint8_t Wire[PIANO_POGO_CMD_WIRE];
    PianoPogoBuildRuntimeCmd(CMD_TOUCHPAD, 1U, Wire);
    (void)I2cXfer(P, Wire, PIANO_POGO_CMD_WIRE, NULL, 0U);
    P->RuntimePending |= RUNTIME_PEND_ATTACH;
    P->PendingTick = NowTicks + UsToTicks(P->Freq, 3000U);
  }
  if (HallClosed()) return PIANO_POGO_EV_NONE;
  return Ev;
}

void PianoEarlyPogoStop(PIANO_EARLY_POGO *P) {
  if (!P) return;
  /* Linux / SunUEFI clean power-off order: sleep, reset, 10 ms, ldob14 off, ldob11 off, restore TLMM */
  if (P->Pins[PIN_SLEEP].Saved && P->Pins[PIN_RESET].Saved && P->RailsOn) {
    (void)DrivePin(P, PIN_SLEEP, 0);
    (void)DrivePin(P, PIN_RESET, 0);
    DelayUs(P->Freq, 10000U);
  }
  if (P->RailsOn) {
    if (P->AddrL14) (void)RpmhVoteRail(P->RscVer, P->Freq, P->AddrL14, 0U, 0U, 0U);
    if (P->AddrL11) (void)RpmhVoteRail(P->RscVer, P->Freq, P->AddrL11, 0U, 0U, 0U);
    P->RailsOn = 0;
  }
  if (P->IrqArmed && P->Pins[PIN_IRQ].Saved) {
    (void)Wr32(TLMM_ICFG(97U), P->Pins[PIN_IRQ].IntrCfg);
    (void)Wr32(TLMM_ISTAT(97U), 0U);
    P->IrqArmed = 0;
  }
  for (int I = 4; I >= 0; --I) {
    if (P->Pins[I].Saved && P->Pins[I].Changed) {
      (void)Wr32(TLMM_IO(P->Pins[I].Gpio), P->Pins[I].Io & 2U);
      (void)Wr32(TLMM_CTL(P->Pins[I].Gpio), P->Pins[I].Ctl);
      P->Pins[I].Changed = 0;
    }
  }
  P->Step = STEP_OFF;
  P->State = PIANO_POGO_STATE_OFF;
}

#else

void PianoEarlyPogoStart(PIANO_EARLY_POGO *P, const uint8_t *FwLz4, size_t FwLz4Bytes, uint64_t Freq) {
  (void)FwLz4; (void)FwLz4Bytes; (void)Freq;
  if (P) ZeroBuf((uint8_t *)P, sizeof(*P));
}
unsigned PianoEarlyPogoPoll(PIANO_EARLY_POGO *P, uint64_t NowTicks) {
  (void)P; (void)NowTicks;
  return PIANO_POGO_EV_NONE;
}
void PianoEarlyPogoStop(PIANO_EARLY_POGO *P) { (void)P; }

#endif
