/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Non-blocking pre-UEFI Nanosic WN8030 magnetic keyboard cover driver for selector4.
 * Uses TLMM bit-bang I2C on GPIO56/57 (zero QUP/GCC clock writes) + cmd-db/apps_rsc
 * DRV-2 active TCS votes for ldob11 (1.8V) & ldob14 (3.3V), with full clean teardown. */
#ifndef PIANO_EARLY_POGO_H
#define PIANO_EARLY_POGO_H

#include <stddef.h>
#include <stdint.h>

#define PIANO_POGO_STATE_OFF   0
#define PIANO_POGO_STATE_SYNC  1
#define PIANO_POGO_STATE_READY 2

#define PIANO_POGO_EV_NONE    0U
#define PIANO_POGO_EV_PREV    1U
#define PIANO_POGO_EV_NEXT    2U
#define PIANO_POGO_EV_CONFIRM 3U
#define PIANO_POGO_EV_PAUSE   4U
#define PIANO_POGO_EV_SLOT0   5U
#define PIANO_POGO_EV_SLOT1   6U
#define PIANO_POGO_EV_SLOT2   7U
#define PIANO_POGO_EV_SLOT3   8U
#define PIANO_POGO_EV_SLOT4   9U
#define PIANO_POGO_EV_SLOT5   10U

#define PIANO_POGO_FRAME_BYTES 68U
#define PIANO_POGO_HDR_WIRE    66U
#define PIANO_POGO_DATA_WIRE   513U
#define PIANO_POGO_CMD_WIRE    67U
#define PIANO_POGO_DATA_CHUNK  503U

typedef struct {
  uint32_t Gpio;
  uint32_t Ctl, Io, IntrCfg;
  uint8_t Saved, Changed;
} PIANO_POGO_PIN_SAVE;

typedef struct {
  int State;           /* PIANO_POGO_STATE_OFF / SYNC / READY */
  int Step;
  int FailStep;        /* Non-zero diagnostic step if bring-up failed */
  int Attached;
  int AttachKnown;
  int JustAttached;    /* Set once when cover attaches (caller clears) */
  int IrqArmed;
  int EdgeSeen;
  int RailsOn;
  int ReadAgain;
  uint32_t AddrL11, AddrL14;
  uint32_t RscVer;
  uint32_t CodeBytes;
  uint32_t Offset;
  uint32_t ReadErrors;
  uint32_t RunReads;
  uint32_t RunValid;
  uint32_t RunErrs;
  uint32_t SdaLowCtl, SdaRelCtl, SclLowCtl, SclRelCtl;
  uint64_t Freq;
  uint64_t StartTick;
  uint64_t RuntimeStartTick;
  uint64_t NextTick;
  uint64_t LastReadTick;
  uint64_t KeepaliveTick;
  uint64_t CmdRetryTick;
  uint64_t PendingTick;
  uint8_t  CmdRetries;
  uint8_t  BootTries;
  uint8_t  FastBootFallback;
  uint8_t  DataRetries;
  uint8_t  VerifyTries;
  uint8_t  StartTries;
  uint8_t  RuntimePending;
  uint8_t  LastHdr[4];
  const uint8_t *FwImg; /* 64-byte header at +0, CodeBytes at +64 */
  uint8_t PrevKeys[6];
  uint8_t LastFrame[PIANO_POGO_FRAME_BYTES];
  PIANO_POGO_PIN_SAVE Pins[5]; /* SDA=56, SCL=57, RESET=188, SLEEP=3, IRQ=97 */
} PIANO_EARLY_POGO;

/* Host-testable protocol & codec helpers */
int PianoPogoFindCmdDb(const uint8_t *Db, size_t Bytes, const char *Name, uint32_t *OutAddr);
int PianoPogoBuildHeader(const uint8_t *FwHdr64, const uint8_t *Code, uint32_t CodeBytes,
                         uint8_t Wire[PIANO_POGO_HDR_WIRE]);
uint32_t PianoPogoBuildData(const uint8_t *Code, uint32_t CodeBytes, uint32_t Offset,
                            uint8_t Wire[PIANO_POGO_DATA_WIRE]);
void PianoPogoBuildRuntimeCmd(uint8_t Cmd, uint8_t Val, uint8_t Wire[PIANO_POGO_CMD_WIRE]);
void PianoPogoBuildVersionCmd(uint8_t Wire[PIANO_POGO_CMD_WIRE]);
unsigned PianoPogoParseFrame(PIANO_EARLY_POGO *P, const uint8_t Frame[PIANO_POGO_FRAME_BYTES]);

/* Bare-metal lifecycle (safe no-ops on host or when firmware is NULL) */
void PianoEarlyPogoStart(PIANO_EARLY_POGO *P, const uint8_t *FwLz4, size_t FwLz4Bytes, uint64_t Freq);
unsigned PianoEarlyPogoPoll(PIANO_EARLY_POGO *P, uint64_t NowTicks);
void PianoEarlyPogoStop(PIANO_EARLY_POGO *P);

#endif
