// SPDX-License-Identifier: BSD-2-Clause-Patent
// Dynamic 2/3/4-card Dark Horizontal Dock pre-UEFI OS chooser
// (ANDROID / LINUX / MACOS / WINDOWS) on inherited Piano 3200x2136 framebuffer
// with EL1 1:1 MMU + WBWA sprite cache + Normal-NC 64-byte burst dirty-rect
// blitting + 60fps Ease-Out animations + Nanosic WN8030 magnetic keyboard.
#include "BootSelect.h"
#include "BootRequest.h"
#include "EarlyKeys.h"
#include "EarlyPogo.h"

#ifndef PIANO_HOST_TEST
void *memset(void *Target, int Value, unsigned long Bytes) {
  volatile unsigned char *P = Target;
  for (unsigned long I = 0; I < Bytes; ++I) P[I] = (unsigned char)Value;
  return Target;
}
void *memcpy(void *Target, const void *Source, unsigned long Bytes) {
  volatile unsigned char *To = Target;
  const unsigned char *From = Source;
  for (unsigned long I = 0; I < Bytes; ++I) To[I] = From[I];
  return Target;
}
#endif

#define FRAME_WIDTH  3200U
#define FRAME_HEIGHT 2136U
#define FRAME_BASE   0xFC800000ULL

#ifdef PIANO_HOST_FRAME_PTR
extern uint32_t *PianoHostFrameBuffer;
static uint32_t gHostBackBuf[FRAME_WIDTH * FRAME_HEIGHT];
static uint32_t gHostSprites[6000000];
static uint8_t  gHostMask[224 * 224];
#define GET_HW_FB()   ((uint32_t *)PianoHostFrameBuffer)
#define GET_BACKBUF() (gHostBackBuf)
#define GET_SPRITES() (gHostSprites)
#define GET_MASK()    (gHostMask)
#else
#define GET_HW_FB()   ((uint32_t *)(uintptr_t)FRAME_BASE)
#define GET_BACKBUF() ((uint32_t *)(uintptr_t)PIANO_UI_BACKBUF_ADDR)
#define GET_SPRITES() ((uint32_t *)(uintptr_t)PIANO_UI_SPRITES_ADDR)
#define GET_MASK()    ((uint8_t  *)(uintptr_t)PIANO_UI_MASK_ADDR)
#endif

#define MAX_CARDS  PIANO_MAX_ENTRIES
#define MASK_MAX   224
#define CARD_LIFT  36
#define CARD_EXH   24
#define SPR_PAD    38
#define BOOT_TIMEOUT_SEC 5U

typedef struct {
  uint32_t EntryIdx;
  uint32_t IconKind;
  uint32_t AccentRgb;
  char     Name[16];
} UI_CARD_ITEM;

typedef struct {
  uint32_t     CardCount;
  UI_CARD_ITEM Cards[MAX_CARDS];
  int32_t      CardW;
  int32_t      CardH;
  int32_t      CardGap;
  int32_t      CardX0;
  int32_t      CardYIdl;
  int32_t      SprW;
  int32_t      SprH;
  int32_t      IconBox;
  int32_t      IconY;
  int32_t      TitleY;
  int32_t      TitleH;
  int32_t      BadgeCompact;
} UI_LAYOUT;

/* Non-zero initialized in .data so ELF has zero .bss and zero GOT/relocations */
static UI_LAYOUT gLayout = {
  2U,
  {
    { 0U, PIANO_ICON_ANDROID, 0x3DDC84U, "ANDROID" },
    { 1U, PIANO_ICON_WINDOWS, 0x38BDF8U, "WINDOWS" },
    { 0U, PIANO_ICON_UEFI,    0xA855F7U, "UEFI"    },
    { 0U, PIANO_ICON_UEFI,    0xA855F7U, "UEFI"    },
    { 0U, PIANO_ICON_UEFI,    0xA855F7U, "UEFI"    },
    { 0U, PIANO_ICON_UEFI,    0xA855F7U, "UEFI"    }
  },
  860, 840, 120, 680, 636, 936, 940,
  216, 206, 520, 56, 0
};

#define CARD_COUNT    (gLayout.CardCount)
#define CARD_W        (gLayout.CardW)
#define CARD_H        (gLayout.CardH)
#define CARD_GAP      (gLayout.CardGap)
#define CARD_X0       (gLayout.CardX0)
#define CARD_Y_IDL    (gLayout.CardYIdl)
#define SPR_W         (gLayout.SprW)
#define SPR_H         (gLayout.SprH)
#define ICON_BOX      (gLayout.IconBox)
#define ICON_Y        (gLayout.IconY)
#define TITLE_Y       (gLayout.TitleY)
#define TITLE_H       (gLayout.TitleH)
#define BADGE_COMPACT (gLayout.BadgeCompact)

static void CopyCardName(char Dst[16], const char *Src) {
  unsigned Len = 0U;
  int LastSpace = 1;
  for (unsigned I = 0U; Src[I] && Len < 15U; ++I) {
    char C = Src[I];
    if (C >= 'a' && C <= 'z') C = (char)(C - 'a' + 'A');
    if ((C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9') ||
        C == '-' || C == '_' || C == '.' || C == '+') {
      Dst[Len++] = C;
      LastSpace = 0;
    } else if (C == ' ' && !LastSpace) {
      Dst[Len++] = ' ';
      LastSpace = 1;
    }
  }
  while (Len > 0U && Dst[Len - 1U] == ' ') --Len;
  if (Len == 0U) {
    Dst[0] = 'O'; Dst[1] = 'S'; Len = 2U;
  }
  for (unsigned I = Len; I < 16U; ++I) Dst[I] = '\0';
}

static void ConfigureLayoutFromMeta(const PIANO_MULTI_META *Meta, uint32_t HiddenMask) {
  uint32_t N = 0U;
  uint32_t Count = (Meta && Meta->EntryCount <= PIANO_MAX_ENTRIES) ? Meta->EntryCount : 0U;
  for (uint32_t I = 0U; I < Count && N < MAX_CARDS; ++I) {
    const PIANO_BOOT_ENTRY *E = &Meta->Entries[I];
    if (I > 0U) {
      if (!(E->Flags & PIANO_EF_PRESENT)) continue;
      if (E->Flags & PIANO_EF_HIDDEN) continue;
      if (HiddenMask & (1U << I)) continue;
    }
    UI_CARD_ITEM *C = &gLayout.Cards[N++];
    C->EntryIdx  = I;
    C->IconKind  = E->IconKind;
    C->AccentRgb = (E->AccentRgb & 0xFFFFFFU) ? (E->AccentRgb & 0xFFFFFFU) : 0x38BDF8U;
    CopyCardName(C->Name, E->Name);
  }
  if (N == 0U) {
    gLayout.Cards[0].EntryIdx = 0U;
    gLayout.Cards[0].IconKind = PIANO_ICON_ANDROID;
    gLayout.Cards[0].AccentRgb = 0x3DDC84U;
    CopyCardName(gLayout.Cards[0].Name, "ANDROID");
    N = 1U;
  }
  gLayout.CardCount = N;
  if (N <= 2U) {
    gLayout.CardW = 860; gLayout.CardH = 840; gLayout.CardGap = 120;
    gLayout.CardX0 = (N == 1U) ? ((int32_t)FRAME_WIDTH - 860) / 2 : 680;
    gLayout.CardYIdl = 636;
    gLayout.IconBox = 216; gLayout.IconY = 206; gLayout.TitleY = 520; gLayout.TitleH = 56;
    gLayout.BadgeCompact = 0;
  } else if (N == 3U) {
    gLayout.CardW = 760; gLayout.CardH = 830; gLayout.CardGap = 90;
    gLayout.CardX0 = 370; gLayout.CardYIdl = 642;
    gLayout.IconBox = 216; gLayout.IconY = 206; gLayout.TitleY = 520; gLayout.TitleH = 56;
    gLayout.BadgeCompact = 0;
  } else if (N == 4U) {
    gLayout.CardW = 652; gLayout.CardH = 820; gLayout.CardGap = 64;
    gLayout.CardX0 = 200; gLayout.CardYIdl = 648;
    gLayout.IconBox = 216; gLayout.IconY = 206; gLayout.TitleY = 520; gLayout.TitleH = 56;
    gLayout.BadgeCompact = 0;
  } else if (N == 5U) {
    gLayout.CardW = 528; gLayout.CardH = 760; gLayout.CardGap = 48;
    gLayout.CardX0 = 184; gLayout.CardYIdl = 678;
    gLayout.IconBox = 196; gLayout.IconY = 186; gLayout.TitleY = 480; gLayout.TitleH = 44;
    gLayout.BadgeCompact = 1;
  } else {
    gLayout.CardW = 444; gLayout.CardH = 720; gLayout.CardGap = 36;
    gLayout.CardX0 = 178; gLayout.CardYIdl = 698;
    gLayout.IconBox = 176; gLayout.IconY = 172; gLayout.TitleY = 444; gLayout.TitleH = 36;
    gLayout.BadgeCompact = 2;
  }
  gLayout.SprW = gLayout.CardW + SPR_PAD * 2;
  gLayout.SprH = gLayout.CardH + CARD_EXH + SPR_PAD * 2;
}

/* Non-zero volatile sentinel in .data prevents Clang GlobalOpt bool-shrinking into .bss */
#define CHOOSER_NOT_RENDERED 0x5A5A5A5AU
#define CHOOSER_RENDERED     0xA5A5A5A5U
static volatile uint32_t gChooserRendered = CHOOSER_NOT_RENDERED;

/* ============================================================================
 * Pure Integer Math & ARGB Pixel Compositing (zero float, zero NEON)
 * ============================================================================ */
static inline int32_t IMin(int32_t A, int32_t B) { return A < B ? A : B; }
static inline int32_t IMax(int32_t A, int32_t B) { return A > B ? A : B; }
static inline int32_t IClamp(int32_t V, int32_t Lo, int32_t Hi) {
  return V < Lo ? Lo : (V > Hi ? Hi : V);
}

static uint32_t ISqrt64(uint64_t N) {
  uint64_t Root = 0, Bit = 1ULL << 62;
  while (Bit > N) Bit >>= 2;
  while (Bit) {
    if (N >= Root + Bit) { N -= Root + Bit; Root = (Root >> 1) + Bit; }
    else { Root >>= 1; }
    Bit >>= 2;
  }
  return (uint32_t)Root;
}

static inline uint32_t LerpRgb(uint32_t C0, uint32_t C1, uint32_t T255) {
  if (T255 == 0U) return C0;
  if (T255 >= 255U) return C1;
  uint32_t Inv = 255U - T255;
  uint32_t R = (((C0 >> 16) & 0xFFU) * Inv + ((C1 >> 16) & 0xFFU) * T255 + 127U) / 255U;
  uint32_t G = (((C0 >> 8)  & 0xFFU) * Inv + ((C1 >> 8)  & 0xFFU) * T255 + 127U) / 255U;
  uint32_t B = (( C0        & 0xFFU) * Inv + ( C1        & 0xFFU) * T255 + 127U) / 255U;
  return (R << 16) | (G << 8) | B;
}

/* Porter-Duff source-over into an ARGB (top byte = alpha) canvas */
static inline void CanvasBlendArgb(uint32_t *Buf, int32_t Stride, int32_t W, int32_t H,
                                   int32_t X, int32_t Y, uint32_t Color, uint32_t Sa, int HasAlpha) {
  if (Sa == 0U || X < 0 || Y < 0 || X >= W || Y >= H) return;
  uint32_t *P = &Buf[(uint32_t)Y * (uint32_t)Stride + (uint32_t)X];
  if (!HasAlpha) {
    *P = (Sa >= 255U) ? (Color & 0xFFFFFFU) : LerpRgb(*P, Color, Sa);
    return;
  }
  if (Sa >= 255U) {
    *P = (0xFFU << 24) | (Color & 0xFFFFFFU);
    return;
  }
  uint32_t Dst = *P;
  uint32_t Da = (Dst >> 24) & 0xFFU;
  if (Da == 0U) {
    *P = (Sa << 24) | (Color & 0xFFFFFFU);
    return;
  }
  uint32_t InvSa = 255U - Sa;
  uint32_t OutA = Sa + (Da * InvSa + 127U) / 255U;
  if (OutA == 0U) { *P = 0U; return; }
  uint32_t Sr = (Color >> 16) & 0xFFU, Sg = (Color >> 8) & 0xFFU, Sb = Color & 0xFFU;
  uint32_t Dr = (Dst >> 16) & 0xFFU,   Dg = (Dst >> 8) & 0xFFU,   Db = Dst & 0xFFU;
  uint32_t Wd = (Da * InvSa + 127U) / 255U;
  uint32_t Or = (Sr * Sa + Dr * Wd + OutA / 2U) / OutA;
  uint32_t Og = (Sg * Sa + Dg * Wd + OutA / 2U) / OutA;
  uint32_t Ob = (Sb * Sa + Db * Wd + OutA / 2U) / OutA;
  if (Or > 255U) Or = 255U;
  if (Og > 255U) Og = 255U;
  if (Ob > 255U) Ob = 255U;
  if (OutA > 255U) OutA = 255U;
  *P = (OutA << 24) | (Or << 16) | (Og << 8) | Ob;
}

typedef struct {
  uint32_t *Buf;
  int32_t Stride, W, H;
  int HasAlpha;
} UI_CANVAS;

static inline int32_t SdfRoundedBoxQ4(int32_t Px, int32_t Py,
                                      int32_t X0, int32_t Y0, int32_t X1, int32_t Y1, int32_t R) {
  int32_t Cx2 = X0 + X1, Cy2 = Y0 + Y1;
  int32_t Hw2 = (X1 - X0) - 2 * R, Hh2 = (Y1 - Y0) - 2 * R;
  if (Hw2 < 0) Hw2 = 0;
  if (Hh2 < 0) Hh2 = 0;
  int32_t Dx2 = (2 * Px + 1) - Cx2, Dy2 = (2 * Py + 1) - Cy2;
  if (Dx2 < 0) Dx2 = -Dx2;
  if (Dy2 < 0) Dy2 = -Dy2;
  int32_t Qx2 = Dx2 - Hw2, Qy2 = Dy2 - Hh2;
  if (Qx2 <= 0 && Qy2 <= 0) {
    int32_t M2 = Qx2 > Qy2 ? Qx2 : Qy2;
    return (M2 - 2 * R) * 8;
  }
  int32_t Ox2 = Qx2 > 0 ? Qx2 : 0, Oy2 = Qy2 > 0 ? Qy2 : 0;
  uint64_t Sum = (uint64_t)(int64_t)Ox2 * (uint64_t)(int64_t)Ox2 +
                 (uint64_t)(int64_t)Oy2 * (uint64_t)(int64_t)Oy2;
  return (int32_t)ISqrt64(Sum * 64ULL) - (R * 16);
}

static void DrawRoundedRect(const UI_CANVAS *Cv, int32_t X, int32_t Y, int32_t W, int32_t H, int32_t R,
                            uint32_t FillTop, uint32_t FillBot, uint32_t FillAlpha,
                            int32_t BorderW, uint32_t BorderTop, uint32_t BorderBot, uint32_t BorderAlpha,
                            int32_t GlowR, uint32_t GlowColor, uint32_t GlowMaxAlpha) {
  int32_t X0 = X, Y0 = Y, X1 = X + W, Y1 = Y + H;
  int32_t Pad = GlowR > 2 ? GlowR : 2;
  int32_t Bx0 = IMax(0, X0 - Pad), By0 = IMax(0, Y0 - Pad);
  int32_t Bx1 = IMin(Cv->W, X1 + Pad), By1 = IMin(Cv->H, Y1 + Pad);
  int32_t InX0 = X0 + R + BorderW + 2, InX1 = X1 - R - BorderW - 2;
  int32_t InY0 = Y0 + R + BorderW + 2, InY1 = Y1 - R - BorderW - 2;
  int32_t BwQ4 = BorderW * 16;

  for (int32_t Py = By0; Py < By1; ++Py) {
    uint32_t Ty = (uint32_t)IClamp((Py - Y0) * 255 / (H > 1 ? H - 1 : 1), 0, 255);
    uint32_t RowFill = LerpRgb(FillTop, FillBot, Ty);
    uint32_t RowBrd  = LerpRgb(BorderTop, BorderBot, Ty);
    int InMidY = (Py >= InY0 && Py < InY1);
    uint32_t SolidFill = Cv->HasAlpha ? ((0xFFU << 24) | RowFill) : RowFill;

    for (int32_t Px = Bx0; Px < Bx1; ++Px) {
      if (InMidY && Px >= InX0 && Px < InX1) {
        if (FillAlpha >= 255U) Cv->Buf[(uint32_t)Py * (uint32_t)Cv->Stride + (uint32_t)Px] = SolidFill;
        else if (FillAlpha > 0U) CanvasBlendArgb(Cv->Buf, Cv->Stride, Cv->W, Cv->H, Px, Py, RowFill, FillAlpha, Cv->HasAlpha);
        continue;
      }
      int32_t D = SdfRoundedBoxQ4(Px, Py, X0, Y0, X1, Y1, R);
      if (GlowR > 0 && GlowMaxAlpha > 0U && D > -8 && D < GlowR * 16) {
        int32_t G = D < 0 ? 0 : D;
        int32_t Rem = GlowR * 16 - G;
        uint32_t GA = (uint32_t)(((uint64_t)Rem * (uint64_t)Rem * GlowMaxAlpha) /
                                 ((uint64_t)(GlowR * 16) * (uint64_t)(GlowR * 16)));
        if (GA > 0U) CanvasBlendArgb(Cv->Buf, Cv->Stride, Cv->W, Cv->H, Px, Py, GlowColor, GA, Cv->HasAlpha);
      }
      if (D >= 16) continue;
      uint32_t OutCov = (uint32_t)IClamp(128 - D * 16, 0, 255);
      if (!OutCov) continue;
      if (BorderW > 0 && BorderAlpha > 0U && D > -BwQ4 - 16) {
        uint32_t InCov = (uint32_t)IClamp(128 - (D + BwQ4) * 16, 0, 255);
        uint32_t EdgeCov = OutCov > InCov ? OutCov - InCov : 0U;
        if (InCov > 0U && FillAlpha > 0U)
          CanvasBlendArgb(Cv->Buf, Cv->Stride, Cv->W, Cv->H, Px, Py, RowFill, (InCov * FillAlpha) / 255U, Cv->HasAlpha);
        if (EdgeCov > 0U)
          CanvasBlendArgb(Cv->Buf, Cv->Stride, Cv->W, Cv->H, Px, Py, RowBrd, (EdgeCov * BorderAlpha) / 255U, Cv->HasAlpha);
      } else if (FillAlpha > 0U) {
        CanvasBlendArgb(Cv->Buf, Cv->Stride, Cv->W, Cv->H, Px, Py, RowFill, (OutCov * FillAlpha) / 255U, Cv->HasAlpha);
      }
    }
  }
}

static void DrawPill(const UI_CANVAS *Cv, int32_t X, int32_t Y, int32_t W, int32_t H, int32_t R,
                     uint32_t Fill, uint32_t FillAlpha,
                     int32_t BorderW, uint32_t Border, uint32_t BorderAlpha) {
  DrawRoundedRect(Cv, X, Y, W, H, R, Fill, Fill, FillAlpha, BorderW, Border, Border, BorderAlpha, 0, 0, 0);
}

static void DrawDisc(const UI_CANVAS *Cv, int32_t Cx, int32_t Cy, int32_t R, uint32_t Color, uint32_t Alpha) {
  int32_t X0 = IMax(0, Cx - R - 2), Y0 = IMax(0, Cy - R - 2);
  int32_t X1 = IMin(Cv->W, Cx + R + 3), Y1 = IMin(Cv->H, Cy + R + 3);
  int32_t Rq4 = R * 16;
  for (int32_t Y = Y0; Y < Y1; ++Y) {
    int32_t Dy = (Y - Cy) * 16;
    int64_t Dy2 = (int64_t)Dy * Dy;
    for (int32_t X = X0; X < X1; ++X) {
      int32_t Dx = (X - Cx) * 16;
      int32_t D = (int32_t)ISqrt64((uint64_t)((int64_t)Dx * Dx + Dy2)) - Rq4;
      if (D < 16) {
        uint32_t Cov = (uint32_t)IClamp(128 - D * 16, 0, 255);
        CanvasBlendArgb(Cv->Buf, Cv->Stride, Cv->W, Cv->H, X, Y, Color, (Cov * Alpha) / 255U, Cv->HasAlpha);
      }
    }
  }
}

/* ============================================================================
 * Union-Coverage Mask Canvas for Vector Font & Vector Icons
 * ============================================================================ */
static void MaskClear(int32_t W, int32_t H) {
  uint8_t *M = GET_MASK();
  for (int32_t I = 0; I < W * H; ++I) M[I] = 0;
}
static inline void MaskMax(int32_t X, int32_t Y, int32_t W, int32_t H, uint8_t Cov) {
  if (X >= 0 && Y >= 0 && X < W && Y < H) {
    uint8_t *P = &GET_MASK()[Y * W + X];
    if (Cov > *P) *P = Cov;
  }
}
static void MaskCapsuleQ4(int32_t W, int32_t H,
                          int32_t Ax, int32_t Ay, int32_t Bx, int32_t By, int32_t Rq4) {
  int32_t MinX = IMax(0, (IMin(Ax, Bx) - Rq4 - 24) >> 4);
  int32_t MaxX = IMin(W - 1, (IMax(Ax, Bx) + Rq4 + 24) >> 4);
  int32_t MinY = IMax(0, (IMin(Ay, By) - Rq4 - 24) >> 4);
  int32_t MaxY = IMin(H - 1, (IMax(Ay, By) + Rq4 + 24) >> 4);
  int64_t Vx = Bx - Ax, Vy = By - Ay;
  int64_t Len2 = Vx * Vx + Vy * Vy;
  int64_t MaxD2 = (int64_t)(Rq4 + 16) * (Rq4 + 16);

  for (int32_t Y = MinY; Y <= MaxY; ++Y) {
    int32_t Py = (Y << 4) + 8;
    for (int32_t X = MinX; X <= MaxX; ++X) {
      int32_t Px = (X << 4) + 8;
      int64_t Wx = Px - Ax, Wy = Py - Ay;
      int64_t Dx, Dy;
      if (Len2 == 0) {
        Dx = Wx; Dy = Wy;
      } else {
        int64_t Dot = Wx * Vx + Wy * Vy;
        if (Dot <= 0) { Dx = Wx; Dy = Wy; }
        else if (Dot >= Len2) { Dx = Px - Bx; Dy = Py - By; }
        else {
          int64_t Cx = Ax + (Vx * Dot) / Len2;
          int64_t Cy = Ay + (Vy * Dot) / Len2;
          Dx = Px - Cx; Dy = Py - Cy;
        }
      }
      int64_t D2 = Dx * Dx + Dy * Dy;
      if (D2 < MaxD2) {
        int32_t D = (int32_t)ISqrt64((uint64_t)D2) - Rq4;
        uint8_t Cov = (uint8_t)IClamp(128 - D * 16, 0, 255);
        MaskMax(X, Y, W, H, Cov);
      }
    }
  }
}

static const int16_t kCos32[33] = {
   1000,  981,  924,  831,  707,  556,  383,  195,
      0, -195, -383, -556, -707, -831, -924, -981,
  -1000, -981, -924, -831, -707, -556, -383, -195,
      0,  195,  383,  556,  707,  831,  924,  981, 1000
};
static const int16_t kSin32[33] = {
      0,  195,  383,  556,  707,  831,  924,  981,
   1000,  981,  924,  831,  707,  556,  383,  195,
      0, -195, -383, -556, -707, -831, -924, -981,
  -1000, -981, -924, -831, -707, -556, -383, -195, 0
};

static void MaskArcQ4(int32_t W, int32_t H,
                      int32_t Cx, int32_t Cy, int32_t Rx, int32_t Ry,
                      int32_t A0, int32_t A1, int32_t Rq4) {
  int32_t Step = A1 >= A0 ? 1 : -1;
  int32_t Prev = A0;
  for (int32_t A = A0 + Step; ; A += Step) {
    int32_t I0 = ((Prev % 32) + 32) % 32;
    int32_t I1 = ((A % 32) + 32) % 32;
    MaskCapsuleQ4(W, H,
                  Cx + (Rx * kCos32[I0]) / 1000, Cy + (Ry * kSin32[I0]) / 1000,
                  Cx + (Rx * kCos32[I1]) / 1000, Cy + (Ry * kSin32[I1]) / 1000, Rq4);
    Prev = A;
    if (A == A1) break;
  }
}

static void MaskBlit(const UI_CANVAS *Cv, int32_t DstX, int32_t DstY, int32_t W, int32_t H,
                     uint32_t ColorTop, uint32_t ColorBot, uint32_t Alpha) {
  const uint8_t *Mask = GET_MASK();
  for (int32_t Y = 0; Y < H; ++Y) {
    uint32_t C = (ColorTop == ColorBot) ? ColorTop : LerpRgb(ColorTop, ColorBot, (uint32_t)(Y * 255 / (H > 1 ? H - 1 : 1)));
    for (int32_t X = 0; X < W; ++X) {
      uint8_t M = Mask[Y * W + X];
      if (M) CanvasBlendArgb(Cv->Buf, Cv->Stride, Cv->W, Cv->H, DstX + X, DstY + Y, C, (M * Alpha) / 255U, Cv->HasAlpha);
    }
  }
}

/* ============================================================================
 * Clean Geometric Vector Sans-Serif Font (Zero relocations, razor-sharp AA)
 * ============================================================================ */
static int32_t GlyphAdvancePct(char Ch) {
  if (Ch >= 'a' && Ch <= 'z') Ch = (char)(Ch - 'a' + 'A');
  switch (Ch) {
    case ' ': return 44;
    case 'I': return 28;
    case '1': return 52;
    case 'L': return 64;
    case 'F': case 'E': case 'J': case 'T': return 68;
    case 'M': case 'W': return 94;
    case '.': case ':': return 26;
    case '-': case '+': case '/': return 62;
    case '_': return 68;
    case '<': case '>': case '[': case ']': return 68;
    default:  return 76;
  }
}

#define GX(v) (PadQ4 + ((v) * ScaleQ4) / 100)
#define GY(v) (PadQ4 + ((v) * ScaleQ4) / 100)
#define GLINE(x0,y0,x1,y1) MaskCapsuleQ4(Mw, Mh, GX(x0), GY(y0), GX(x1), GY(y1), StrokeQ4)
#define GARC(cx,cy,rx,ry,a0,a1) MaskArcQ4(Mw, Mh, GX(cx), GY(cy), ((rx)*ScaleQ4)/100, ((ry)*ScaleQ4)/100, a0, a1, StrokeQ4)

static void RenderGlyphMask(char Ch, int32_t Mw, int32_t Mh, int32_t PadQ4, int32_t ScaleQ4, int32_t StrokeQ4) {
  if (Ch >= 'a' && Ch <= 'z') Ch = (char)(Ch - 'a' + 'A');
  switch (Ch) {
    case 'A': GLINE(8,100, 38,0); GLINE(38,0, 68,100); GLINE(18,68, 58,68); break;
    case 'B':
      GLINE(10,0, 10,100); GLINE(10,0, 44,0); GLINE(10,48, 46,48); GLINE(10,100, 46,100);
      GARC(44,24, 24,24, 24,40); GARC(46,74, 26,26, 24,40); break;
    case 'C': GARC(40,36, 32,36, 29,16); GLINE(8,36, 8,64); GARC(40,64, 32,36, 16,3); break;
    case 'D':
      GLINE(10,0, 10,100); GLINE(10,0, 34,0); GLINE(10,100, 34,100);
      GARC(34,36, 36,36, 24,32); GLINE(70,36, 70,64); GARC(34,64, 36,36, 0,8); break;
    case 'E': GLINE(10,0, 10,100); GLINE(10,0, 62,0); GLINE(10,49, 54,49); GLINE(10,100, 62,100); break;
    case 'F': GLINE(10,0, 10,100); GLINE(10,0, 62,0); GLINE(10,50, 52,50); break;
    case 'G':
      GARC(40,36, 32,36, 29,16); GLINE(8,36, 8,64); GARC(40,64, 32,36, 16,0);
      GLINE(72,64, 72,54); GLINE(44,54, 72,54); break;
    case 'H': GLINE(10,0, 10,100); GLINE(66,0, 66,100); GLINE(10,49, 66,49); break;
    case 'I': GLINE(14,0, 14,100); break;
    case 'J': GLINE(54,0, 54,68); GARC(31,68, 23,32, 0,15); break;
    case 'K': GLINE(10,0, 10,100); GLINE(66,0, 12,54); GLINE(28,39, 68,100); break;
    case 'L': GLINE(10,0, 10,100); GLINE(10,100, 58,100); break;
    case 'M': GLINE(10,100, 10,0); GLINE(10,0, 47,66); GLINE(47,66, 84,0); GLINE(84,0, 84,100); break;
    case 'N': GLINE(10,100, 10,0); GLINE(10,0, 66,100); GLINE(66,100, 66,0); break;
    case 'O': GARC(38,35, 30,35, 16,32); GLINE(8,35, 8,65); GLINE(68,35, 68,65); GARC(38,65, 30,35, 0,16); break;
    case 'P': GLINE(10,0, 10,100); GLINE(10,0, 42,0); GLINE(10,54, 42,54); GARC(42,27, 27,27, 24,40); break;
    case 'Q':
      GARC(38,35, 30,35, 16,32); GLINE(8,35, 8,65); GLINE(68,35, 68,65); GARC(38,65, 30,35, 0,16);
      GLINE(46,74, 72,104); break;
    case 'R':
      GLINE(10,0, 10,100); GLINE(10,0, 42,0); GLINE(10,52, 42,52);
      GARC(42,26, 26,26, 24,40); GLINE(42,52, 68,100); break;
    case 'S': GARC(38,25, 29,25, 30,10); GARC(38,75, 29,25, 26,46); break;
    case 'T': GLINE(4,0, 64,0); GLINE(34,0, 34,100); break;
    case 'U': GLINE(10,0, 10,66); GLINE(66,0, 66,66); GARC(38,66, 28,34, 0,16); break;
    case 'V': GLINE(6,0, 38,100); GLINE(38,100, 70,0); break;
    case 'W': GLINE(6,0, 24,100); GLINE(24,100, 47,26); GLINE(47,26, 70,100); GLINE(70,100, 88,0); break;
    case 'X': GLINE(10,0, 66,100); GLINE(66,0, 10,100); break;
    case 'Y': GLINE(8,0, 38,52); GLINE(68,0, 38,52); GLINE(38,52, 38,100); break;
    case 'Z': GLINE(10,0, 66,0); GLINE(66,0, 10,100); GLINE(10,100, 66,100); break;
    case '0': GARC(38,34, 29,34, 16,32); GLINE(9,34, 9,66); GLINE(67,34, 67,66); GARC(38,66, 29,34, 0,16); break;
    case '1': GLINE(14,22, 34,0); GLINE(34,0, 34,100); GLINE(12,100, 52,100); break;
    case '2': GARC(38,27, 28,27, 17,34); GLINE(63,40, 10,100); GLINE(10,100, 68,100); break;
    case '3': GARC(36,24, 27,24, 19,40); GARC(36,74, 29,26, 24,45); break;
    case '4': GLINE(52,100, 52,0); GLINE(52,0, 8,68); GLINE(8,68, 68,68); break;
    case '5': GLINE(62,0, 14,0); GLINE(14,0, 12,46); GARC(37,70, 29,30, 21,44); break;
    case '6': GARC(38,34, 29,34, 29,16); GLINE(9,34, 9,68); GARC(38,68, 29,32, 0,32); break;
    case '7': GLINE(10,0, 66,0); GLINE(66,0, 28,100); break;
    case '8': GARC(38,24, 24,24, 0,32); GARC(38,74, 28,26, 0,32); break;
    case '9': GARC(38,32, 29,32, 0,32); GLINE(67,32, 67,66); GARC(38,66, 29,34, 0,13); break;
    case '&': GARC(34,24, 20,22, 0,32); GLINE(20,38, 66,100); GARC(32,74, 24,26, 12,30); GLINE(64,54, 44,96); break;
    case '-': GLINE(10,52, 52,52); break;
    case '_': GLINE(6,98, 62,98); break;
    case '+': GLINE(10,52, 52,52); GLINE(31,31, 31,73); break;
    case '/': GLINE(14,96, 48,4); break;
    case '.': GLINE(13,94, 13,95); break;
    case ':': GLINE(13,34, 13,35); GLINE(13,78, 13,79); break;
    case '<': GLINE(50,18, 16,52); GLINE(16,52, 50,86); break;
    case '>': GLINE(18,18, 52,52); GLINE(52,52, 18,86); break;
    case '[': GLINE(48,18, 16,52); GLINE(16,52, 48,86); GLINE(16,52, 64,52); break; /* Left arrow */
    case ']': GLINE(22,18, 54,52); GLINE(54,52, 22,86); GLINE(6,52, 54,52); break;  /* Right arrow */
    default: break;
  }
}

#undef GX
#undef GY
#undef GLINE
#undef GARC

static int32_t MeasureTextPx(const char *Str, int32_t CapH, int32_t TrackPct) {
  int32_t Total = 0;
  for (size_t I = 0; Str[I]; ++I) {
    Total += (GlyphAdvancePct(Str[I]) * CapH) / 100;
    if (Str[I + 1]) Total += (TrackPct * CapH) / 100;
  }
  return Total;
}

static void DrawTextAA(const UI_CANVAS *Cv, const char *Str, int32_t X, int32_t Y, int32_t CapH,
                       int32_t StrokePx16, int32_t TrackPct, uint32_t Color, uint32_t Alpha) {
  int32_t PadPx = (StrokePx16 >> 4) + 4;
  int32_t PadQ4 = PadPx * 16, ScaleQ4 = CapH * 16;
  int32_t Mh = CapH + PadPx * 2 + 4;
  if (Mh > MASK_MAX) Mh = MASK_MAX;
  int32_t CurX = X;
  for (size_t I = 0; Str[I]; ++I) {
    int32_t Adv = (GlyphAdvancePct(Str[I]) * CapH) / 100;
    if (Str[I] != ' ') {
      int32_t Mw = Adv + PadPx * 2 + 6;
      if (Mw > MASK_MAX) Mw = MASK_MAX;
      MaskClear(Mw, Mh);
      RenderGlyphMask(Str[I], Mw, Mh, PadQ4, ScaleQ4, StrokePx16);
      MaskBlit(Cv, CurX - PadPx, Y - PadPx, Mw, Mh, Color, Color, Alpha);
    }
    CurX += Adv + (TrackPct * CapH) / 100;
  }
}

static void DrawTextCentered(const UI_CANVAS *Cv, const char *Str, int32_t Cx, int32_t Y, int32_t CapH,
                             int32_t StrokePx16, int32_t TrackPct, uint32_t Color, uint32_t Alpha) {
  int32_t W = MeasureTextPx(Str, CapH, TrackPct);
  DrawTextAA(Cv, Str, Cx - W / 2, Y, CapH, StrokePx16, TrackPct, Color, Alpha);
}

/* Unified Geometric Vector Typography Scale (Consistent Optical Weight Everywhere) */
#define STROKE_SEMIBOLD(h) (((h) * 116) / 100)
#define STROKE_MEDIUM(h)   (((h) * 106) / 100)
#define TRACK_NORMAL       14
#define TRACK_WIDE         18

/* ============================================================================
 * Vector Icons (SunUEFI 6-Spoke Emblem + 4 OS Icons)
 * ============================================================================ */
static void DrawSunUefiMarkAlpha(const UI_CANVAS *Cv, int32_t Cx, int32_t Cy, uint32_t Alpha) {
  if (Alpha == 0U) return;
  /* SunUEFI / TianoCore 6-spoke emblem inside sleek dark glass badge */
  DrawRoundedRect(Cv, Cx - 38, Cy - 38, 76, 76, 20,
                  0x1D283DU, 0x121A2BU, Alpha,
                  2, 0x3A4A68U, 0x24314AU, Alpha, 0, 0, 0);
  const int32_t Sz = 72;
  const int32_t C = Sz / 2;
  MaskClear(Sz, Sz);
  /* 6 spokes at 0, 60, 120, 180, 240, 300 deg (vertical first, matching ProductSplash) */
  static const int16_t Dx6[6] = { 0,  866,  866,    0, -866, -866 };
  static const int16_t Dy6[6] = { -1000, -500, 500, 1000, 500, -500 };
  for (unsigned I = 0; I < 6U; ++I) {
    int32_t Ex = C * 16 + (Dx6[I] * 22 * 16) / 1000;
    int32_t Ey = C * 16 + (Dy6[I] * 22 * 16) / 1000;
    MaskCapsuleQ4(Sz, Sz, C * 16, C * 16, Ex, Ey, 48); /* 3 px radius */
  }
  MaskBlit(Cv, Cx - C, Cy - C, Sz, Sz, 0xFF8A2AU, 0xEA580CU, Alpha);
}

static void DrawIconAndroid(const UI_CANVAS *Cv, int32_t Cx, int32_t Cy, uint32_t Accent, uint32_t CutoutBg) {
  const int32_t Sz = 192, Mc = Sz / 2;
  MaskClear(Sz, Sz);
  int32_t Hcx = Mc, Hcy = Mc + 26, Hr = 64;
  for (int32_t Y = 0; Y < Sz; ++Y) {
    if (Y > Hcy + 4) continue;
    for (int32_t X = 0; X < Sz; ++X) {
      int32_t Dx = (X - Hcx) * 16, Dy = (Y - Hcy) * 16;
      int32_t D = (int32_t)ISqrt64((uint64_t)((int64_t)Dx * Dx + (int64_t)Dy * Dy)) - Hr * 16;
      int32_t BotD = (Y - Hcy) * 16;
      if (BotD > D) D = BotD;
      if (D < 16) MaskMax(X, Y, Sz, Sz, (uint8_t)IClamp(128 - D * 16, 0, 255));
    }
  }
  MaskCapsuleQ4(Sz, Sz, (Hcx - 24) * 16, (Hcy - 48) * 16, (Hcx - 46) * 16, (Hcy - 84) * 16, 72);
  MaskCapsuleQ4(Sz, Sz, (Hcx + 24) * 16, (Hcy - 48) * 16, (Hcx + 46) * 16, (Hcy - 84) * 16, 72);
  MaskBlit(Cv, Cx - Mc, Cy - Mc, Sz, Sz, LerpRgb(Accent, 0xFFFFFFU, 45), Accent, 255U);
  DrawDisc(Cv, Cx - 26, Cy + 2, 7, CutoutBg, 255U);
  DrawDisc(Cv, Cx + 26, Cy + 2, 7, CutoutBg, 255U);
}

static void DrawIconLinux(const UI_CANVAS *Cv, int32_t Cx, int32_t Cy, uint32_t Accent, uint32_t InnerBg) {
  DrawRoundedRect(Cv, Cx - 66, Cy - 52, 132, 104, 22,
                  LerpRgb(InnerBg, Accent, 22), InnerBg, 255U,
                  7, LerpRgb(Accent, 0xFFFFFFU, 55), Accent, 255U, 0, 0, 0);
  const int32_t Sz = 140, C = Sz / 2;
  MaskClear(Sz, Sz);
  MaskCapsuleQ4(Sz, Sz, (C - 34) * 16, (C - 18) * 16, (C - 8) * 16, (C + 2) * 16, 80);
  MaskCapsuleQ4(Sz, Sz, (C - 8) * 16, (C + 2) * 16, (C - 34) * 16, (C + 22) * 16, 80);
  MaskCapsuleQ4(Sz, Sz, (C + 6) * 16, (C + 22) * 16, (C + 36) * 16, (C + 22) * 16, 80);
  MaskBlit(Cv, Cx - C, Cy - C, Sz, Sz, LerpRgb(Accent, 0xFFFFFFU, 70), Accent, 255U);
}

static void DrawIconMacos(const UI_CANVAS *Cv, int32_t Cx, int32_t Cy, uint32_t Accent) {
  const int32_t Sz = 192, C = Sz / 2, D = 34, R = 21, St = 88;
  MaskClear(Sz, Sz);
  MaskArcQ4(Sz, Sz, (C - D) * 16, (C - D) * 16, R * 16, R * 16,  8, 32, St);
  MaskArcQ4(Sz, Sz, (C + D) * 16, (C - D) * 16, R * 16, R * 16, 16, 40, St);
  MaskArcQ4(Sz, Sz, (C + D) * 16, (C + D) * 16, R * 16, R * 16, 24, 48, St);
  MaskArcQ4(Sz, Sz, (C - D) * 16, (C + D) * 16, R * 16, R * 16,  0, 24, St);
  int32_t In = D - R;
  MaskCapsuleQ4(Sz, Sz, (C - D) * 16, (C - In) * 16, (C + D) * 16, (C - In) * 16, St);
  MaskCapsuleQ4(Sz, Sz, (C - D) * 16, (C + In) * 16, (C + D) * 16, (C + In) * 16, St);
  MaskCapsuleQ4(Sz, Sz, (C - In) * 16, (C - D) * 16, (C - In) * 16, (C + D) * 16, St);
  MaskCapsuleQ4(Sz, Sz, (C + In) * 16, (C - D) * 16, (C + In) * 16, (C + D) * 16, St);
  MaskBlit(Cv, Cx - C, Cy - C, Sz, Sz, 0xF8FAFCU, Accent, 255U);
}

static void DrawIconWindows(const UI_CANVAS *Cv, int32_t Cx, int32_t Cy, uint32_t Accent) {
  const int32_t Tile = 56, Gap = 12, R = 8;
  int32_t X0 = Cx - Tile - Gap / 2, X1 = Cx + Gap / 2;
  int32_t Y0 = Cy - Tile - Gap / 2, Y1 = Cy + Gap / 2;
  uint32_t Ctl = LerpRgb(Accent, 0xFFFFFFU, 85);
  uint32_t Ctr = LerpRgb(Accent, 0xFFFFFFU, 45);
  uint32_t Cbl = Accent;
  uint32_t Cbr = LerpRgb(Accent, 0x0369A1U, 90);
  DrawRoundedRect(Cv, X0, Y0, Tile, Tile, R, Ctl, Ctr, 255U, 0, 0, 0, 0, 0, 0, 0);
  DrawRoundedRect(Cv, X1, Y0, Tile, Tile, R, Ctr, Cbl, 255U, 0, 0, 0, 0, 0, 0, 0);
  DrawRoundedRect(Cv, X0, Y1, Tile, Tile, R, Ctr, Cbl, 255U, 0, 0, 0, 0, 0, 0, 0);
  DrawRoundedRect(Cv, X1, Y1, Tile, Tile, R, Cbl, Cbr, 255U, 0, 0, 0, 0, 0, 0, 0);
}

static void DrawIconUefi(const UI_CANVAS *Cv, int32_t Cx, int32_t Cy, uint32_t Accent, uint32_t InnerBg) {
  /* Crisp microchip / firmware emblem for generic UEFI / Shell / custom OS entries */
  DrawRoundedRect(Cv, Cx - 46, Cy - 46, 92, 92, 20,
                  LerpRgb(InnerBg, Accent, 26), InnerBg, 255U,
                  7, LerpRgb(Accent, 0xFFFFFFU, 60), Accent, 255U, 0, 0, 0);
  const int32_t Sz = 160, C = Sz / 2;
  MaskClear(Sz, Sz);
  /* 6-spoke firmware star in center */
  static const int16_t Dx6[6] = { 0,  866,  866,    0, -866, -866 };
  static const int16_t Dy6[6] = { -1000, -500, 500, 1000, 500, -500 };
  for (unsigned I = 0; I < 6U; ++I) {
    int32_t Ex = C * 16 + (Dx6[I] * 24 * 16) / 1000;
    int32_t Ey = C * 16 + (Dy6[I] * 24 * 16) / 1000;
    MaskCapsuleQ4(Sz, Sz, C * 16, C * 16, Ex, Ey, 64);
  }
  /* 3 IC pins on each of the 4 sides */
  for (int32_t K = -1; K <= 1; ++K) {
    int32_t O = K * 22;
    MaskCapsuleQ4(Sz, Sz, (C + O) * 16, (C - 48) * 16, (C + O) * 16, (C - 62) * 16, 48);
    MaskCapsuleQ4(Sz, Sz, (C + O) * 16, (C + 48) * 16, (C + O) * 16, (C + 62) * 16, 48);
    MaskCapsuleQ4(Sz, Sz, (C - 48) * 16, (C + O) * 16, (C - 62) * 16, (C + O) * 16, 48);
    MaskCapsuleQ4(Sz, Sz, (C + 48) * 16, (C + O) * 16, (C + 62) * 16, (C + O) * 16, 48);
  }
  MaskBlit(Cv, Cx - C, Cy - C, Sz, Sz, LerpRgb(Accent, 0xFFFFFFU, 75), Accent, 255U);
}

/* ============================================================================
 * Dynamic Slot Metadata (Zero pointer arrays -> zero ELF relocations)
 * ============================================================================ */
static unsigned EntryIdxToSlot(unsigned EntryIdx) {
  for (unsigned I = 0U; I < CARD_COUNT; ++I) {
    if (gLayout.Cards[I].EntryIdx == EntryIdx) return I;
  }
  return 0U;
}
static unsigned SlotToEntryIdx(unsigned Slot) {
  return (Slot < CARD_COUNT) ? gLayout.Cards[Slot].EntryIdx : 0U;
}
static const char kSlotKeyNums[MAX_CARDS][2] = { "1", "2", "3", "4", "5", "6" };
static const char kKeyRangeLabels[7][4] = { "1-2", "1-2", "1-2", "1-3", "1-4", "1-5", "1-6" };

static const char *SlotLabel(unsigned Slot) {
  return gLayout.Cards[Slot < CARD_COUNT ? Slot : 0U].Name;
}
static const char *SlotKeyNum(unsigned Slot) {
  return kSlotKeyNums[Slot < MAX_CARDS ? Slot : 0U];
}
static uint32_t SlotAccent(unsigned Slot) {
  return gLayout.Cards[Slot < CARD_COUNT ? Slot : 0U].AccentRgb;
}
static uint32_t SlotIconKind(unsigned Slot) {
  return gLayout.Cards[Slot < CARD_COUNT ? Slot : 0U].IconKind;
}

/* ============================================================================
 * Pre-Baked Static Background & Nx2 Card Sprite Cache (60fps Zero-Sqrt Anim!)
 * ============================================================================ */
static inline uint32_t *CardSpritePtr(unsigned Slot, int Active) {
  return GET_SPRITES() + ((size_t)(Slot * 2U + (Active ? 1U : 0U)) * (size_t)SPR_W * (size_t)SPR_H);
}

static void BakeCardSprite(unsigned Slot, int Active) {
  uint32_t *Buf = CardSpritePtr(Slot, Active);
  for (size_t I = 0; I < (size_t)SPR_W * (size_t)SPR_H; ++I) Buf[I] = 0U;

  UI_CANVAS Cv = { Buf, SPR_W, SPR_W, SPR_H, 1 };
  uint32_t Accent = SlotAccent(Slot);
  int32_t CardH = Active ? (CARD_H + CARD_EXH) : CARD_H;
  int32_t Cx = SPR_PAD + CARD_W / 2;

  uint32_t FillTop = Active ? LerpRgb(0x162135U, Accent, 30) : 0x131B2CU;
  uint32_t FillBot = Active ? LerpRgb(0x101829U, Accent, 14) : 0x0E1524U;
  uint32_t BrdTop  = Active ? LerpRgb(Accent, 0xFFFFFFU, 55) : 0x26344DU;
  uint32_t BrdBot  = Active ? LerpRgb(Accent, 0x0F172AU, 70) : 0x1A2438U;

  DrawRoundedRect(&Cv, SPR_PAD, SPR_PAD, CARD_W, CardH, BADGE_COMPACT >= 2 ? 36 : 44,
                  FillTop, FillBot, 255U,
                  Active ? 4 : 2, BrdTop, BrdBot, 255U,
                  Active ? 36 : 0, Accent, Active ? 82U : 0U);

  /* Top-left shortcut badge ('1'..'6') */
  uint32_t KeyFill = Active ? LerpRgb(0x142034U, Accent, 48) : 0x192338U;
  uint32_t KeyBrd  = Active ? Accent : 0x2B3A57U;
  uint32_t KeyTxt  = Active ? 0xF8FAFCU : 0x94A3B8U;
  int32_t KeyPad = BADGE_COMPACT >= 2 ? 32 : 44;
  int32_t KeySz  = BADGE_COMPACT >= 2 ? 48 : 56;
  DrawPill(&Cv, SPR_PAD + KeyPad, SPR_PAD + KeyPad, KeySz, KeySz, 14, KeyFill, 255U, 2, KeyBrd, 255U);
  DrawTextCentered(&Cv, SlotKeyNum(Slot), SPR_PAD + KeyPad + KeySz / 2,
                   SPR_PAD + KeyPad + (KeySz - 22) / 2, 22, STROKE_SEMIBOLD(22), 0, KeyTxt, 255U);

  /* Top-right SELECTED/ACTIVE badge on active card */
  if (Active) {
    uint32_t BadgeFill = LerpRgb(0x0F172AU, Accent, 42);
    if (BADGE_COMPACT >= 2) {
      DrawPill(&Cv, SPR_PAD + CARD_W - 156, SPR_PAD + 35, 124, 42, 21, BadgeFill, 255U, 2, Accent, 195U);
      DrawTextCentered(&Cv, "ACTIVE", SPR_PAD + CARD_W - 94, SPR_PAD + 48, 16, STROKE_MEDIUM(16), TRACK_NORMAL,
                       LerpRgb(Accent, 0xFFFFFFU, 130), 255U);
    } else if (BADGE_COMPACT == 1) {
      DrawPill(&Cv, SPR_PAD + CARD_W - 196, SPR_PAD + 48, 156, 44, 22, BadgeFill, 255U, 2, Accent, 195U);
      DrawTextCentered(&Cv, "SELECTED", SPR_PAD + CARD_W - 118, SPR_PAD + 61, 17, STROKE_MEDIUM(17), TRACK_NORMAL,
                       LerpRgb(Accent, 0xFFFFFFU, 130), 255U);
    } else {
      DrawPill(&Cv, SPR_PAD + CARD_W - 216, SPR_PAD + 48, 172, 48, 24, BadgeFill, 255U, 2, Accent, 195U);
      DrawTextCentered(&Cv, "SELECTED", SPR_PAD + CARD_W - 130, SPR_PAD + 62, 19, STROKE_MEDIUM(19), TRACK_NORMAL,
                       LerpRgb(Accent, 0xFFFFFFU, 130), 255U);
    }
  }

  /* Vertically centered Icon Squircle + OS Title */
  int32_t IconBox = ICON_BOX;
  int32_t IconX = Cx - IconBox / 2;
  int32_t IconY = SPR_PAD + ICON_Y;
  uint32_t SqTop = Active ? LerpRgb(0x1A263CU, Accent, 40) : 0x182236U;
  uint32_t SqBot = Active ? LerpRgb(0x131D30U, Accent, 20) : 0x121A2BU;
  uint32_t SqBrd = Active ? LerpRgb(Accent, 0xFFFFFFU, 30) : 0x25334CU;
  DrawRoundedRect(&Cv, IconX, IconY, IconBox, IconBox, IconBox / 4,
                  SqTop, SqBot, 255U, 2, SqBrd, SqBrd, 255U, 0, 0, 0);

  int32_t Icx = Cx, Icy = IconY + IconBox / 2;
  uint32_t IconCol = Active ? Accent : LerpRgb(Accent, 0x94A3B8U, 95);
  uint32_t CutoutCol = LerpRgb(SqTop, SqBot, 128);
  uint32_t Icon = SlotIconKind(Slot);
  if (Icon == PIANO_ICON_ANDROID)      DrawIconAndroid(&Cv, Icx, Icy, IconCol, CutoutCol);
  else if (Icon == PIANO_ICON_LINUX)   DrawIconLinux(&Cv, Icx, Icy, IconCol, CutoutCol);
  else if (Icon == PIANO_ICON_MACOS)   DrawIconMacos(&Cv, Icx, Icy, IconCol);
  else if (Icon == PIANO_ICON_WINDOWS) DrawIconWindows(&Cv, Icx, Icy, IconCol);
  else                                 DrawIconUefi(&Cv, Icx, Icy, IconCol, CutoutCol);

  /* Crisp OS Title with auto-fit so custom names never overflow narrow cards */
  const char *Label = SlotLabel(Slot);
  int32_t FitH = TITLE_H;
  int32_t MaxW = CARD_W - 64;
  while (FitH > 22 && MeasureTextPx(Label, FitH, TRACK_NORMAL) > MaxW) FitH -= 4;
  DrawTextCentered(&Cv, Label, Cx, SPR_PAD + TITLE_Y + (TITLE_H - FitH) / 2, FitH,
                   STROKE_SEMIBOLD(FitH), TRACK_NORMAL,
                   Active ? 0xFFFFFFU : 0xCBD5E1U, 255U);

  /* Bottom Accent Indicator Pill */
  int32_t BarW = Active ? IMin(192, CARD_W - 140) : 64;
  int32_t BarH = Active ? 8 : 5;
  DrawPill(&Cv, Cx - BarW / 2, SPR_PAD + CardH - 56, BarW, BarH, BarH / 2,
           Active ? Accent : 0x283652U, 255U, 0, 0, 0);
}

static void FillBgGradientRect(uint32_t *Dst, int32_t X, int32_t Y, int32_t W, int32_t H) {
  int32_t X0 = IMax(0, X), Y0 = IMax(0, Y);
  int32_t X1 = IMin((int32_t)FRAME_WIDTH, X + W);
  int32_t Y1 = IMin((int32_t)FRAME_HEIGHT, Y + H);
  if (X1 <= X0 || Y1 <= Y0) return;
  const uint32_t BgTop = 0x080C15U, BgBot = 0x0F1729U;
  for (int32_t Py = Y0; Py < Y1; ++Py) {
    uint32_t C = LerpRgb(BgTop, BgBot, ((uint32_t)Py * 255U) / FRAME_HEIGHT);
    uint32_t *Row = Dst + (size_t)Py * FRAME_WIDTH;
    for (int32_t Px = X0; Px < X1; ++Px) Row[Px] = C;
  }
}

static void DrawHeaderRegionAlpha(uint32_t *Dst, uint32_t Alpha, int PushHw);
static void CopyBufRect(uint32_t *Dst, const uint32_t *Src, int32_t X, int32_t Y, int32_t W, int32_t H);

static void DrawHeaderRegionAlpha(uint32_t *Dst, uint32_t Alpha, int PushHw) {
  FillBgGradientRect(Dst, 180, 108, 820, 104);
  FillBgGradientRect(Dst, 1040, 412, 1120, 64);
  if (Alpha > 0U) {
    UI_CANVAS Cv = { Dst, (int32_t)FRAME_WIDTH, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT, 0 };
    DrawSunUefiMarkAlpha(&Cv, 238, 160, Alpha);
    const char *Brand = (CARD_COUNT == 2U) ? "DUALBOOT" : "MULTIBOOT";
    int32_t SubX = (CARD_COUNT == 2U) ? 648 : 692;
    DrawTextAA(&Cv, Brand, 302, 134, 42, STROKE_SEMIBOLD(42), TRACK_NORMAL, 0xF8FAFCU, Alpha);
    DrawTextAA(&Cv, "PIANO", SubX, 144, 26, STROKE_MEDIUM(26), TRACK_WIDE, 0x7C8EA8U, Alpha);
    DrawTextCentered(&Cv, "SELECT OPERATING SYSTEM", (int32_t)FRAME_WIDTH / 2, 430,
                     26, STROKE_MEDIUM(26), TRACK_WIDE, 0x7C8EA8U, Alpha);
  }
  if (PushHw) {
    CopyBufRect(GET_HW_FB(), Dst, 180, 108, 820, 104);
    CopyBufRect(GET_HW_FB(), Dst, 1040, 412, 1120, 64);
  }
}

static void DrawStaticBackgroundAndHeader(uint32_t *Dst) {
  FillBgGradientRect(Dst, 0, 0, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT);
  DrawHeaderRegionAlpha(Dst, 255U, 0);
}

/* ============================================================================
 * Fast Dirty-Rect Blitting & Sprite Compositing (60fps)
 * ============================================================================ */
static void CopyBufRect(uint32_t *Dst, const uint32_t *Src, int32_t X, int32_t Y, int32_t W, int32_t H) {
  int32_t X0 = IMax(0, X) & ~15;
  int32_t Y0 = IMax(0, Y);
  int32_t X1 = IMin((int32_t)FRAME_WIDTH, (X + W + 15) & ~15);
  int32_t Y1 = IMin((int32_t)FRAME_HEIGHT, Y + H);
  if (X1 <= X0 || Y1 <= Y0) return;
  uint32_t Wp = (uint32_t)(X1 - X0), Hp = (uint32_t)(Y1 - Y0);
  size_t Off = (size_t)Y0 * FRAME_WIDTH + (size_t)X0;
#if defined(__aarch64__) && !defined(PIANO_HOST_FRAME_PTR)
  PianoEarlyBlitRect64(Dst + Off, Src + Off, FRAME_WIDTH, FRAME_WIDTH, Wp, Hp);
  if (Dst == GET_HW_FB()) {
    uint64_t RowBytes = (uint64_t)Wp * 4ULL;
    for (uint32_t R = 0; R < Hp; ++R) {
      PianoBootSelectCleanInvalPoC(Dst + Off + (size_t)R * FRAME_WIDTH, RowBytes);
    }
  }
#else
  for (uint32_t R = 0; R < Hp; ++R) {
    uint32_t *D = Dst + Off + (size_t)R * FRAME_WIDTH;
    const uint32_t *S = Src + Off + (size_t)R * FRAME_WIDTH;
    for (uint32_t C = 0; C < Wp; ++C) D[C] = S[C];
  }
#endif
}

static void BlitSpriteOver(uint32_t *Dst, int32_t DstX, int32_t DstY,
                           const uint32_t *Spr, uint32_t MulAlpha255) {
  if (MulAlpha255 == 0U) return;
  for (int32_t Sy = 0; Sy < SPR_H; ++Sy) {
    int32_t Dy = DstY + Sy;
    if (Dy < 0 || Dy >= (int32_t)FRAME_HEIGHT) continue;
    uint32_t *Drow = Dst + (size_t)Dy * FRAME_WIDTH;
    const uint32_t *Srow = Spr + (size_t)Sy * SPR_W;
    for (int32_t Sx = 0; Sx < SPR_W; ++Sx) {
      uint32_t Px = Srow[Sx];
      uint32_t A = (Px >> 24) & 0xFFU;
      if (!A) continue;
      int32_t Dx = DstX + Sx;
      if (Dx < 0 || Dx >= (int32_t)FRAME_WIDTH) continue;
      if (MulAlpha255 < 255U) A = (A * MulAlpha255 + 127U) / 255U;
      if (A >= 255U) Drow[Dx] = Px & 0xFFFFFFU;
      else if (A > 0U) Drow[Dx] = LerpRgb(Drow[Dx], Px & 0xFFFFFFU, A);
    }
  }
}

/* Composite one Dock card slot with optional entrance slide + opacity (zero sqrt!). */
static void CompositeCardSlotEx(unsigned Slot, uint32_t Focus255, uint32_t Alpha255,
                                int32_t SlideDownPx, int32_t ExtraClearH, int PushHw) {
  int32_t SlotX = CARD_X0 + (int32_t)Slot * (CARD_W + CARD_GAP) - SPR_PAD;
  int32_t SlotY = CARD_Y_IDL - CARD_LIFT - SPR_PAD;
  int32_t SlotW = SPR_W;
  int32_t SlotH = SPR_H + CARD_LIFT + ExtraClearH;
  uint32_t *Back = GET_BACKBUF();
  FillBgGradientRect(Back, SlotX, SlotY, SlotW, SlotH);

  if (Alpha255 > 0U) {
    int32_t Lift = (int32_t)((Focus255 * (uint32_t)CARD_LIFT) / 255U);
    int32_t DrawY = CARD_Y_IDL - Lift - SPR_PAD + SlideDownPx;

    if (Focus255 < 255U) {
      uint32_t A0 = ((255U - Focus255) * Alpha255 + 127U) / 255U;
      BlitSpriteOver(Back, SlotX, DrawY, CardSpritePtr(Slot, 0), A0);
    }
    if (Focus255 > 0U) {
      uint32_t A1 = (Focus255 * Alpha255 + 127U) / 255U;
      BlitSpriteOver(Back, SlotX, DrawY, CardSpritePtr(Slot, 1), A1);
    }
  }
  if (PushHw) CopyBufRect(GET_HW_FB(), Back, SlotX, SlotY, SlotW, SlotH);
}

static void CompositeCardSlot(unsigned Slot, uint32_t Focus255, int PushHw) {
  CompositeCardSlotEx(Slot, Focus255, 255U, 0, 0, PushHw);
}

static void DrawStatusPillAlpha(int KbdState, uint32_t Alpha, int PushHw) {
  int32_t Rx = 2240, Ry = 116, Rw = 780, Rh = 92;
  uint32_t *Back = GET_BACKBUF();
  FillBgGradientRect(Back, Rx, Ry, Rw, Rh);
  if (Alpha > 0U) {
    UI_CANVAS Cv = { Back, (int32_t)FRAME_WIDTH, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT, 0 };

    const char *PillText = (KbdState == PIANO_POGO_STATE_READY) ? "KEYBOARD READY"
                         : (KbdState == PIANO_POGO_STATE_SYNC)  ? "KEYBOARD SYNC"
                         : "VOL / PWR KEYS";
    uint32_t DotCol = (KbdState == PIANO_POGO_STATE_READY) ? 0x34D399U
                    : (KbdState == PIANO_POGO_STATE_SYNC)  ? 0xFBBF24U : 0x60A5FAU;
    uint32_t FillCol = (KbdState == PIANO_POGO_STATE_READY) ? 0x0E2922U
                     : (KbdState == PIANO_POGO_STATE_SYNC)  ? 0x261E10U : 0x141D2FU;
    uint32_t BrdCol  = (KbdState == PIANO_POGO_STATE_READY) ? 0x1E5B49U
                     : (KbdState == PIANO_POGO_STATE_SYNC)  ? 0x5E451BU : 0x26344EU;
    uint32_t TxtCol  = (KbdState == PIANO_POGO_STATE_READY) ? 0x6EE7B7U
                     : (KbdState == PIANO_POGO_STATE_SYNC)  ? 0xFDE68AU : 0xCBD5E1U;

    int32_t Tw = MeasureTextPx(PillText, 22, TRACK_NORMAL);
    int32_t Pw = Tw + 106;
    int32_t Px = 3000 - Pw, Py = 128;
    DrawPill(&Cv, Px, Py, Pw, 64, 32, FillCol, Alpha, 2, BrdCol, Alpha);
    DrawDisc(&Cv, Px + 36, Py + 32, 9, DotCol, Alpha);
    DrawTextAA(&Cv, PillText, Px + 64, Py + 21, 22, STROKE_MEDIUM(22), TRACK_NORMAL, TxtCol, Alpha);
  }
  if (PushHw) CopyBufRect(GET_HW_FB(), Back, Rx, Ry, Rw, Rh);
}

static void DrawStatusPill(int KbdState, int PushHw) {
  DrawStatusPillAlpha(KbdState, 255U, PushHw);
}

static void DrawCountdownTextAlpha(unsigned ActiveSlot, unsigned Seconds, int Paused, int Launching,
                                   uint32_t Alpha, int PushHw) {
  int32_t Rx = 500, Ry = 1636, Rw = 2200, Rh = 76;
  uint32_t *Back = GET_BACKBUF();
  FillBgGradientRect(Back, Rx, Ry, Rw, Rh);
  if (Alpha > 0U) {
    UI_CANVAS Cv = { Back, (int32_t)FRAME_WIDTH, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT, 0 };

    char Buf[64];
    size_t Pos = 0;
    const char *Label = SlotLabel(ActiveSlot);
    if (Launching) {
      const char *Pre = "LAUNCHING ";
      while (*Pre) Buf[Pos++] = *Pre++;
      while (*Label) Buf[Pos++] = *Label++;
      Buf[Pos++] = ' '; Buf[Pos++] = '.'; Buf[Pos++] = '.'; Buf[Pos++] = '.'; Buf[Pos] = '\0';
      DrawTextCentered(&Cv, Buf, (int32_t)FRAME_WIDTH / 2, 1656, 32, STROKE_SEMIBOLD(32), TRACK_NORMAL,
                       LerpRgb(SlotAccent(ActiveSlot), 0xFFFFFFU, 100), Alpha);
    } else if (Paused) {
      DrawTextCentered(&Cv, "AUTO-BOOT PAUSED  -  PRESS ENTER OR POWER TO BOOT",
                       (int32_t)FRAME_WIDTH / 2, 1658, 28, STROKE_MEDIUM(28), TRACK_NORMAL, 0xFBBF24U, Alpha);
    } else {
      const char *Pre = "BOOTING ";
      while (*Pre) Buf[Pos++] = *Pre++;
      while (*Label) Buf[Pos++] = *Label++;
      const char *Mid = " IN ";
      while (*Mid) Buf[Pos++] = *Mid++;
      if (Seconds >= 10U) Buf[Pos++] = (char)('0' + (Seconds / 10U) % 10U);
      Buf[Pos++] = (char)('0' + (Seconds % 10U));
      Buf[Pos++] = 'S';
      Buf[Pos] = '\0';
      DrawTextCentered(&Cv, Buf, (int32_t)FRAME_WIDTH / 2, 1658, 30, STROKE_MEDIUM(30), TRACK_NORMAL, 0xCBD5E1U, Alpha);
    }
  }
  if (PushHw) CopyBufRect(GET_HW_FB(), Back, Rx, Ry, Rw, Rh);
}

static void DrawCountdownText(unsigned ActiveSlot, unsigned Seconds, int Paused, int Launching, int PushHw) {
  DrawCountdownTextAlpha(ActiveSlot, Seconds, Paused, Launching, 255U, PushHw);
}

static void DrawProgressBarAlpha(uint32_t BarColor, unsigned Permille, uint32_t Alpha,
                                 uint32_t Expand255, int PushHw) {
  const int32_t FullW = 1440, TrackH = 12, FullX = ((int32_t)FRAME_WIDTH - FullW) / 2, TrackY = 1746;
  int32_t Rx = FullX - 24, Ry = TrackY - 16, Rw = FullW + 48, Rh = TrackH + 32;
  uint32_t *Back = GET_BACKBUF();
  FillBgGradientRect(Back, Rx, Ry, Rw, Rh);
  if (Alpha > 0U && Expand255 > 0U) {
    UI_CANVAS Cv = { Back, (int32_t)FRAME_WIDTH, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT, 0 };
    int32_t CurW = (int32_t)(((uint32_t)FullW * Expand255) / 255U);
    if (CurW < 24) CurW = 24;
    int32_t CurX = ((int32_t)FRAME_WIDTH - CurW) / 2;

    DrawPill(&Cv, CurX, TrackY, CurW, TrackH, 6, 0x162033U, Alpha, 0, 0, 0);
    if (Permille > 1000U) Permille = 1000U;
    int32_t FillW = (int32_t)((Permille * (uint32_t)CurW) / 1000U);
    if (FillW >= 12) {
      DrawRoundedRect(&Cv, CurX, TrackY, FillW, TrackH, 6,
                      LerpRgb(BarColor, 0xFFFFFFU, 50), BarColor, Alpha,
                      0, 0, 0, 0, 12, BarColor, (90U * Alpha) / 255U);
    }
  }
  if (PushHw) CopyBufRect(GET_HW_FB(), Back, Rx, Ry, Rw, Rh);
}

static void DrawProgressBar(uint32_t BarColor, unsigned Permille, int PushHw) {
  DrawProgressBarAlpha(BarColor, Permille, 255U, 255U, PushHw);
}

static void DrawKeyHintItem(const UI_CANVAS *Cv, int32_t *CurX, int32_t Y,
                            const char *KeyCap, const char *Label, uint32_t Alpha) {
  int32_t Kw = MeasureTextPx(KeyCap, 20, TRACK_NORMAL) + 40;
  DrawPill(Cv, *CurX, Y, Kw, 48, 12, 0x162136U, Alpha, 2, 0x314363U, Alpha);
  DrawTextCentered(Cv, KeyCap, *CurX + Kw / 2, Y + 14, 20, STROKE_MEDIUM(20), TRACK_NORMAL, 0xE2E8F0U, Alpha);
  *CurX += Kw + 18;
  DrawTextAA(Cv, Label, *CurX, Y + 14, 20, STROKE_MEDIUM(20), TRACK_NORMAL, 0x8395AFU, Alpha);
  *CurX += MeasureTextPx(Label, 20, TRACK_NORMAL) + 64;
}

static void DrawFooterHintsAlpha(int KbdReady, int HaveKeys, int Paused, uint32_t Alpha, int PushHw) {
  int32_t Rx = 320, Ry = 1856, Rw = 2560, Rh = 96;
  uint32_t *Back = GET_BACKBUF();
  FillBgGradientRect(Back, Rx, Ry, Rw, Rh);
  if (Alpha > 0U) {
    UI_CANVAS Cv = { Back, (int32_t)FRAME_WIDTH, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT, 0 };

    if (!HaveKeys && !KbdReady) {
      DrawTextCentered(&Cv, "CONTINUING SAVED STARTUP", (int32_t)FRAME_WIDTH / 2, 1890,
                       22, STROKE_MEDIUM(22), TRACK_WIDE, 0x7C8EA8U, Alpha);
    } else {
      const char *K1 = KbdReady ? "[ ] / VOL" : "VOL + / -";
      const char *L1 = "SELECT";
      const char *K2 = kKeyRangeLabels[CARD_COUNT <= 6U ? CARD_COUNT : 6U];
      const char *L2 = "DIRECT";
      const char *K3 = KbdReady ? "ENTER / PWR" : "POWER";
      const char *L3 = "BOOT";
      const char *K4 = KbdReady ? "ESC / VOL+-" : "VOL+ & -";
      const char *L4 = Paused ? "RESUME" : "PAUSE";

      int32_t TotalW = MeasureTextPx(K1, 20, TRACK_NORMAL) + 40 + 18 + MeasureTextPx(L1, 20, TRACK_NORMAL) + 64;
      if (KbdReady) TotalW += MeasureTextPx(K2, 20, TRACK_NORMAL) + 40 + 18 + MeasureTextPx(L2, 20, TRACK_NORMAL) + 64;
      TotalW += MeasureTextPx(K3, 20, TRACK_NORMAL) + 40 + 18 + MeasureTextPx(L3, 20, TRACK_NORMAL) + 64;
      TotalW += MeasureTextPx(K4, 20, TRACK_NORMAL) + 40 + 18 + MeasureTextPx(L4, 20, TRACK_NORMAL);

      int32_t CurX = ((int32_t)FRAME_WIDTH - TotalW) / 2;
      int32_t HintY = 1876;
      DrawKeyHintItem(&Cv, &CurX, HintY, K1, L1, Alpha);
      if (KbdReady) DrawKeyHintItem(&Cv, &CurX, HintY, K2, L2, Alpha);
      DrawKeyHintItem(&Cv, &CurX, HintY, K3, L3, Alpha);
      DrawKeyHintItem(&Cv, &CurX, HintY, K4, L4, Alpha);
    }
  }
  if (PushHw) CopyBufRect(GET_HW_FB(), Back, Rx, Ry, Rw, Rh);
}

static void DrawFooterHints(int KbdReady, int HaveKeys, int Paused, int PushHw) {
  DrawFooterHintsAlpha(KbdReady, HaveKeys, Paused, 255U, PushHw);
}

/* ============================================================================
 * EL1 1:1 Identity MMU Setup (Exact AuxLoader.c Hardware-Verified 4-Entry L1)
 * ============================================================================ */
#if defined(__aarch64__) && !defined(PIANO_HOST_FRAME_PTR)
static void PianoUiTryEnableMmu(PIANO_EARLY_MMU_STATE *S, const void *Fdt, uint64_t SelectorStart) {
  S->Enabled = 0;
  uint64_t CurEl = 0, Sctlr = 0, CurSp = 0;
  __asm__ volatile("mrs %0, CurrentEL" : "=r"(CurEl));
  if (CurEl != 4ULL) return;
  __asm__ volatile("mrs %0, sctlr_el1" : "=r"(Sctlr));
  if (Sctlr & 1ULL) return;
  __asm__ volatile("mov %0, sp" : "=r"(CurSp));
  if (SelectorStart >= 0x100000000ULL || (uintptr_t)Fdt >= 0x100000000ULL || CurSp >= 0x100000000ULL) return;

  uint64_t Tcr = 0, Mair = 0, Ttbr0 = 0, Mmfr0 = 0;
  __asm__ volatile("mrs %0, tcr_el1" : "=r"(Tcr));
  __asm__ volatile("mrs %0, mair_el1" : "=r"(Mair));
  __asm__ volatile("mrs %0, ttbr0_el1" : "=r"(Ttbr0));
  __asm__ volatile("mrs %0, id_aa64mmfr0_el1" : "=r"(Mmfr0));
  S->OrigSctlr = Sctlr;
  S->OrigTcr   = Tcr;
  S->OrigMair  = Mair;
  S->OrigTtbr0 = Ttbr0;

  /* Exact 4-entry 1 GiB L1 identity page table proven on Piano in AuxLoader.c */
  volatile uint64_t *Pt = (volatile uint64_t *)(uintptr_t)PIANO_AUX_PTABLE_ADDR;
  for (size_t I = 0; I < 512U; ++I) Pt[I] = 0ULL;
  /* 0x00000000..0x7FFFFFFF: Device-nGnRnE, PXN|UXN, AF, AttrIndx=0 */
  Pt[0] = 0x00000000ULL | 0x0060000000000401ULL;
  Pt[1] = 0x40000000ULL | 0x0060000000000401ULL;
  /* 0x80000000..0xFFFFFFFF: Normal Inner/Outer WBWA, ISH, RWX, AF, AttrIndx=1 */
  Pt[2] = 0x80000000ULL | 0x0000000000000705ULL;
  Pt[3] = 0xC0000000ULL | 0x0000000000000705ULL;

  uint64_t Ips = Mmfr0 & 0x7ULL;
  if (Ips > 5ULL) Ips = 5ULL;
  uint64_t NewMair  = 0x000000000000FF00ULL;
  uint64_t NewTcr   = 0x0000000000803519ULL | (Ips << 32);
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
  S->Enabled = 1;
}
#endif

static int CanDraw(const void *Fdt) {
#if defined(__aarch64__) && !defined(PIANO_HOST_FRAME_PTR)
  uint64_t El, Sctlr;
  __asm__ volatile("mrs %0, CurrentEL" : "=r"(El));
  if (El != 4ULL) return 0;
  __asm__ volatile("mrs %0, sctlr_el1" : "=r"(Sctlr));
  if (Sctlr & 1ULL) return 0;
#endif
  return PianoEarlySplashAllowed(Fdt);
}

static void DirectFlushBar(void) {
#if defined(__aarch64__) && !defined(PIANO_HOST_FRAME_PTR)
  uint64_t El = 0, Sctlr = 0;
  __asm__ volatile("mrs %0, CurrentEL" : "=r"(El));
  if (El == 4ULL) {
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(Sctlr));
    if (Sctlr & 1ULL) {
      /* MMU + D-cache ON: push status/error strip (Y=1628..1788) to PoC for DPU scanout
       * and clean+invalidate the 64 KiB glyph mask before MMU teardown. */
      PianoBootSelectCleanInvalPoC(
        (void *)(uintptr_t)(FRAME_BASE + 1628ULL * FRAME_WIDTH * 4ULL),
        160ULL * FRAME_WIDTH * 4ULL);
      PianoBootSelectCleanInvalPoC((void *)(uintptr_t)PIANO_UI_MASK_ADDR, 65536ULL);
      return;
    }
  }
  __asm__ volatile("dsb sy" ::: "memory");
#endif
}

/* Unified vector-font fallback for MMU-OFF splash / status / error (zero 5x7 blocks). */
void PianoEarlyDrawSplash(const void *Fdt) {
  if (gChooserRendered == CHOOSER_RENDERED) return;
  if (!CanDraw(Fdt)) return;
  uint32_t *Hw = GET_HW_FB();
  FillBgGradientRect(Hw, 0, 0, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT);
  UI_CANVAS Cv = { Hw, (int32_t)FRAME_WIDTH, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT, 0 };
  DrawSunUefiMarkAlpha(&Cv, (int32_t)FRAME_WIDTH / 2, 920, 255U);
  DrawTextCentered(&Cv, "MULTIBOOT  STARTING", (int32_t)FRAME_WIDTH / 2, 1020,
                   36, STROKE_SEMIBOLD(36), TRACK_WIDE, 0xE2E8F0U, 255U);
  DirectFlushBar();
}

void PianoEarlyShowError(const char *Message) {
  uint32_t *Hw = GET_HW_FB();
  FillBgGradientRect(Hw, 600, 1628, 2000, 150);
  UI_CANVAS Cv = { Hw, (int32_t)FRAME_WIDTH, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT, 0 };
  DrawPill(&Cv, 860, 1636, 1480, 76, 38, 0x261218U, 255U, 2, 0x7F1D1DU, 255U);
  DrawTextCentered(&Cv, Message ? Message : "BOOT LOAD FAILED",
                   (int32_t)FRAME_WIDTH / 2, 1660, 28, STROKE_MEDIUM(28), TRACK_NORMAL, 0xFCA5A5U, 255U);
  DirectFlushBar();
}

void PianoEarlyStatus(const char *Message, unsigned Percent) {
  /* If interactive chooser already displayed the sleek vector LAUNCHING screen, preserve it cleanly. */
  if (gChooserRendered == CHOOSER_RENDERED) return;
  uint32_t *Hw = GET_HW_FB();
  UI_CANVAS Cv = { Hw, (int32_t)FRAME_WIDTH, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT, 0 };
  if (Message) {
    FillBgGradientRect(Hw, 600, 1636, 2000, 76);
    DrawTextCentered(&Cv, Message, (int32_t)FRAME_WIDTH / 2, 1656,
                     32, STROKE_SEMIBOLD(32), TRACK_NORMAL, 0x7DD3FCU, 255U);
  }
  if (Percent > 100U) Percent = 100U;
  FillBgGradientRect(Hw, 856, 1730, 1488, 44);
  DrawPill(&Cv, 880, 1746, 1440, 12, 6, 0x162033U, 255U, 0, 0, 0);
  int32_t FillW = (int32_t)((1440U * Percent) / 100U);
  if (FillW >= 12) DrawPill(&Cv, 880, 1746, FillW, 12, 6, 0x38BDF8U, 255U, 0, 0, 0);
  DirectFlushBar();
}

/* Cubic Ease-Out: T in [0..255] -> [0..255] */
static inline uint32_t EaseOutCubic255(uint32_t T) {
  if (T >= 255U) return 255U;
  uint32_t Inv = 255U - T;
  uint32_t Inv3 = (Inv * Inv * Inv) / (255U * 255U);
  return 255U - Inv3;
}

#if defined(__aarch64__) && !defined(PIANO_HOST_FRAME_PTR)
/* Phase 1 Transition: Fast 64-bit 2-pixel dissolve from live Xiaomi first-screen splash
 * (captured in SplashSrc) into the midnight-slate vertical gradient (#080C15 -> #0F1729). */
static void DissolveXiaomiSplashFrame(const uint32_t *SplashSrc, uint32_t T255) {
  uint32_t *Hw = GET_HW_FB();
  const uint32_t BgTop = 0x080C15U, BgBot = 0x0F1729U;
  for (uint32_t Y = 0; Y < FRAME_HEIGHT; ++Y) {
    uint32_t BgC = LerpRgb(BgTop, BgBot, (Y * 255U) / FRAME_HEIGHT);
    uint32_t BlackBlend = LerpRgb(0x000000U, BgC, T255);
    uint64_t BlackPair = (uint64_t)BlackBlend | ((uint64_t)BlackBlend << 32);
    const uint64_t *Src64 = (const uint64_t *)(const void *)(SplashSrc + (size_t)Y * FRAME_WIDTH);
    uint64_t *Dst64 = (uint64_t *)(void *)(Hw + (size_t)Y * FRAME_WIDTH);
    for (uint32_t X2 = 0; X2 < FRAME_WIDTH / 2U; ++X2) {
      uint64_t Pair = Src64[X2];
      if (Pair == 0ULL) {
        Dst64[X2] = BlackPair;
      } else {
        uint32_t P0 = (uint32_t)(Pair & 0xFFFFFFU);
        uint32_t P1 = (uint32_t)((Pair >> 32) & 0xFFFFFFU);
        uint32_t B0 = (P0 == 0U) ? BlackBlend : LerpRgb(P0, BgC, T255);
        uint32_t B1 = (P1 == 0U) ? BlackBlend : LerpRgb(P1, BgC, T255);
        Dst64[X2] = (uint64_t)B0 | ((uint64_t)B1 << 32);
      }
    }
#if defined(__aarch64__) && !defined(PIANO_HOST_FRAME_PTR)
    PianoBootSelectCleanInvalPoC(Hw + (size_t)Y * FRAME_WIDTH, (uint64_t)FRAME_WIDTH * 4ULL);
#endif
  }
}

#define CARD_ENTER_SLIDE 88

/* Phase 2 Transition: Staggered card rise + header/footer fade-in at ElapMs in [0..260]. */
static void RenderDockEntranceStep(unsigned ActiveSlot, int KbdState, int HaveKeys,
                                   unsigned ShownSec, int StartPaused,
                                   uint32_t ElapMs, int PushHw) {
  /* Header & status pill fade in over 0..150 ms */
  uint32_t HdrRaw = (ElapMs >= 150U) ? 255U : (ElapMs * 255U) / 150U;
  uint32_t HdrA = EaseOutCubic255(HdrRaw);
  DrawHeaderRegionAlpha(GET_BACKBUF(), HdrA, PushHw);
  DrawStatusPillAlpha(KbdState, HdrA, PushHw);

  /* OS Dock cards rise smoothly with 45 ms left-to-right stagger (175 ms each) */
  for (unsigned Slot = 0; Slot < CARD_COUNT; ++Slot) {
    uint32_t Delay = Slot * 45U;
    uint32_t LocalT = 0U;
    if (ElapMs > Delay) {
      uint32_t Dt = ElapMs - Delay;
      LocalT = (Dt >= 175U) ? 255U : (Dt * 255U) / 175U;
    }
    uint32_t E = EaseOutCubic255(LocalT);
    int32_t Slide = (int32_t)(((255U - E) * (uint32_t)CARD_ENTER_SLIDE + 127U) / 255U);
    CompositeCardSlotEx(Slot, (Slot == ActiveSlot) ? 255U : 0U, E, Slide, CARD_ENTER_SLIDE, PushHw);
  }

  /* Bottom countdown, center-expanding progress bar & footer hints over 80..260 ms */
  uint32_t BotRaw = (ElapMs <= 80U) ? 0U : (ElapMs >= 260U ? 255U : ((ElapMs - 80U) * 255U) / 180U);
  uint32_t BotE = EaseOutCubic255(BotRaw);
  DrawCountdownTextAlpha(ActiveSlot, ShownSec, StartPaused, 0, BotE, PushHw);
  DrawProgressBarAlpha(StartPaused ? 0xF59E0BU : SlotAccent(ActiveSlot), 1000U, BotE, BotE, PushHw);
  DrawFooterHintsAlpha(KbdState == PIANO_POGO_STATE_READY, HaveKeys, StartPaused, BotE, PushHw);
}
#endif

/* ============================================================================
 * Mac-Style Continuous Power-Key Hold Overlay (0s Direct Boot Mode)
 * ============================================================================ */
#define HOLD_STRIP_X            640
#define HOLD_STRIP_Y            1620
#define HOLD_STRIP_W            1920
#define HOLD_STRIP_H            192
#define POWER_HOLD_DEBOUNCE_MS  250U
#define POWER_HOLD_TOTAL_MS     1500U
#define POWER_HOLD_VISUAL_MS    (POWER_HOLD_TOTAL_MS - POWER_HOLD_DEBOUNCE_MS)
#define POWER_HOLD_FADE_MS      160U

static void RestoreHoldStripToBack(const uint32_t *SavedStrip) {
  uint32_t *Back = GET_BACKBUF();
  for (int32_t R = 0; R < HOLD_STRIP_H; ++R) {
    uint32_t *D = Back + (size_t)(HOLD_STRIP_Y + R) * FRAME_WIDTH + (size_t)HOLD_STRIP_X;
    const uint32_t *S = SavedStrip + (size_t)R * (size_t)HOLD_STRIP_W;
    for (int32_t C = 0; C < HOLD_STRIP_W; ++C) D[C] = S[C];
  }
}

static void SaveHoldStripFromHw(uint32_t *SavedStrip) {
  const uint32_t *Hw = GET_HW_FB();
  for (int32_t R = 0; R < HOLD_STRIP_H; ++R) {
    const uint32_t *S = Hw + (size_t)(HOLD_STRIP_Y + R) * FRAME_WIDTH + (size_t)HOLD_STRIP_X;
    uint32_t *D = SavedStrip + (size_t)R * (size_t)HOLD_STRIP_W;
    for (int32_t C = 0; C < HOLD_STRIP_W; ++C) D[C] = S[C];
  }
}

static void DrawPowerHoldFrame(const uint32_t *SavedStrip, unsigned Permille,
                               uint32_t Alpha, int Done, int PushHw) {
  RestoreHoldStripToBack(SavedStrip);
  if (Alpha > 0U) {
    UI_CANVAS Cv = { GET_BACKBUF(), (int32_t)FRAME_WIDTH, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT, 0 };
    const char *Msg = Done ? "LOADING BOOT MENU..." : "CONTINUE HOLDING FOR BOOT MENU";
    uint32_t TxtCol = Done ? 0xE0F2FEU : 0xCBD5E1U;
    DrawTextCentered(&Cv, Msg, (int32_t)FRAME_WIDTH / 2, 1662, 28,
                     Done ? STROKE_SEMIBOLD(28) : STROKE_MEDIUM(28), TRACK_NORMAL, TxtCol, Alpha);

    const int32_t BarW = 880, BarH = 8;
    const int32_t BarX = ((int32_t)FRAME_WIDTH - BarW) / 2;
    const int32_t BarY = 1728;
    DrawPill(&Cv, BarX, BarY, BarW, BarH, 4, 0x1E293BU, (215U * Alpha) / 255U, 0, 0, 0);
    if (Permille > 1000U) Permille = 1000U;
    int32_t FillW = (int32_t)((Permille * (uint32_t)BarW) / 1000U);
    if (FillW >= 8) {
      DrawRoundedRect(&Cv, BarX, BarY, FillW, BarH, 4,
                      0x7DD3FCU, 0x38BDF8U, Alpha,
                      0, 0, 0, 0, 10, 0x38BDF8U, (85U * Alpha) / 255U);
    }
  }
  if (PushHw) {
    CopyBufRect(GET_HW_FB(), GET_BACKBUF(), HOLD_STRIP_X, HOLD_STRIP_Y, HOLD_STRIP_W, HOLD_STRIP_H);
  }
}

void PianoEarlyRenderPowerHoldPreview(unsigned Permille, int Done) {
  uint32_t *Saved = GET_SPRITES();
  SaveHoldStripFromHw(Saved);
  DrawPowerHoldFrame(Saved, Permille, 255U, Done, 1);
}

#ifdef PIANO_HOST_FRAME_PTR
void PianoEarlyRestorePowerHoldPreview(void) {
  RestoreHoldStripToBack(GET_SPRITES());
  CopyBufRect(GET_HW_FB(), GET_BACKBUF(), HOLD_STRIP_X, HOLD_STRIP_Y, HOLD_STRIP_W, HOLD_STRIP_H);
}
#endif

#if defined(__aarch64__) && !defined(PIANO_HOST_FRAME_PTR)
static uint32_t PowerHoldFadeAlpha(uint64_t Elap, uint64_t FadeTicks) {
  uint32_t Raw = (Elap >= FadeTicks) ? 255U : (40U + (uint32_t)((Elap * 215ULL) / FadeTicks));
  return EaseOutCubic255(Raw);
}
#endif

int PianoEarlyConfirmPowerHold(const void *Fdt, uint64_t SelectorStart, uint64_t SelectorBytes,
                               const uint8_t *PogoFwLz4, size_t PogoFwLz4Bytes,
                               PIANO_EARLY_POGO *PogoOut, PIANO_EARLY_MMU_STATE *MmuOut,
                               const PIANO_EARLY_KEYS *PreinitKeys) {
#if defined(__aarch64__) && !defined(PIANO_HOST_FRAME_PTR)
  if (PogoOut) memset(PogoOut, 0, sizeof(*PogoOut));
  if (MmuOut) memset(MmuOut, 0, sizeof(*MmuOut));
  if (!CanDraw(Fdt)) return 0;
  PIANO_EARLY_KEYS Keys;
  uint8_t KeyBits = 0;
  if (PreinitKeys) {
    Keys = *PreinitKeys;
  } else if (!PianoEarlyKeysStart(Fdt, &Keys)) {
    return 0;
  }
  if (!PianoEarlyKeysSample(&Keys, &KeyBits) && !PianoEarlyKeysSample(&Keys, &KeyBits)) return 0;
  /* Strict single-key guard: only Power held, neither Vol+ nor Vol- pressed */
  if (KeyBits != PIANO_EARLY_KEY_POWER) return 0;

  uint64_t Freq = PianoEarlyFrequency();
  if (Freq < 1000000ULL || Freq > 2000000000ULL) return 0;

  /* Phase 0 (0..250 ms): silent debounce without touching display, MMU, or Pogo.
   * Filters slow power-button release on cold boot with zero screen flicker. */
  uint64_t StartTick     = PianoEarlyCounter();
  uint64_t DebounceTicks = (Freq * (uint64_t)POWER_HOLD_DEBOUNCE_MS) / 1000ULL;
  uint64_t TotalTicks    = (Freq * (uint64_t)POWER_HOLD_TOTAL_MS) / 1000ULL;
  uint64_t VisualTicks   = TotalTicks - DebounceTicks;
  uint64_t FadeTicks     = (Freq * (uint64_t)POWER_HOLD_FADE_MS) / 1000ULL;
  uint64_t VisStart      = StartTick + DebounceTicks;
  uint64_t FrameStep     = Freq / 60ULL;
  uint64_t LastSample    = StartTick;
  uint64_t SampleStep    = Freq / 100ULL;
  PIANO_POWER_HOLD_SM HoldSm = { 0, 0, 0 };
  unsigned Permille = 0;

  for (;;) {
    uint64_t Now = PianoEarlyCounter();
    int Healthy = (HoldSm.BadKeyStreak == 0U && HoldSm.ReadFailStreak == 0U);
    if (Now - LastSample >= SampleStep || (Healthy && Now - StartTick >= DebounceTicks)) {
      LastSample = Now;
      int Ok = PianoEarlyKeysSample(&Keys, &KeyBits);
      if (!Ok) Ok = PianoEarlyKeysSample(&Keys, &KeyBits);
      int St = PianoPowerHoldStep(&HoldSm, Now - StartTick, DebounceTicks, TotalTicks, Ok, KeyBits, &Permille);
      if (St == PIANO_HOLD_ABORT) return 0;
      if (St == PIANO_HOLD_DRAW || St == PIANO_HOLD_CONFIRM) break;
    }
    __asm__ volatile("yield");
  }

  /* Phase 1 (250..1500 ms): enable 1:1 MMU, immediately push first visible prompt frame
   * (alpha floor 40/255 so the prompt appears right at 250 ms), then start non-blocking
   * WN8030 magnetic keyboard pre-initialization overlapping the anchored 1250 ms hold bar. */
  PIANO_EARLY_MMU_STATE Mmu = {0};
  int Drawing = 0;
  uint32_t *SavedStrip = GET_SPRITES();
  uint64_t LastFrame = 0;
  if (CanDraw(Fdt)) {
    PianoUiTryEnableMmu(&Mmu, Fdt, SelectorStart);
    if (Mmu.Enabled) {
      SaveHoldStripFromHw(SavedStrip);
      Drawing = 1;
      uint64_t Now0 = PianoEarlyCounter();
      uint64_t Elap0 = (Now0 > VisStart) ? (Now0 - VisStart) : 0ULL;
      unsigned P0 = (Elap0 >= VisualTicks) ? 1000U : (unsigned)((Elap0 * 1000ULL) / VisualTicks);
      DrawPowerHoldFrame(SavedStrip, P0, PowerHoldFadeAlpha(Elap0, FadeTicks), 0, 1);
      LastFrame = Now0;
    }
  }

  int PogoStarted = 0;
  if (PogoOut && PogoFwLz4 && PogoFwLz4Bytes) {
    PianoEarlyPogoStart(PogoOut, PogoFwLz4, PogoFwLz4Bytes, Freq);
    PogoStarted = 1;
  }

  int Confirmed = 0;
  for (;;) {
    uint64_t Now = PianoEarlyCounter();
    int Healthy = (HoldSm.BadKeyStreak == 0U && HoldSm.ReadFailStreak == 0U);
    if (Now - LastSample >= SampleStep || (Healthy && Now - StartTick >= TotalTicks)) {
      LastSample = Now;
      int Ok = PianoEarlyKeysSample(&Keys, &KeyBits);
      if (!Ok) Ok = PianoEarlyKeysSample(&Keys, &KeyBits);
      int St = PianoPowerHoldStep(&HoldSm, Now - StartTick, DebounceTicks, TotalTicks, Ok, KeyBits, &Permille);
      if (St == PIANO_HOLD_ABORT) {
        Confirmed = 0;
        break;
      }
      if (St == PIANO_HOLD_CONFIRM) {
        Confirmed = 1;
        break;
      }
    }
    if (PogoStarted) {
      (void)PianoEarlyPogoPoll(PogoOut, Now);
    }
    if (Drawing && (!LastFrame || Now - LastFrame >= FrameStep)) {
      LastFrame = Now;
      uint64_t Elap = (Now > VisStart) ? (Now - VisStart) : 0ULL;
      unsigned BarP = (Elap >= VisualTicks) ? 1000U : (unsigned)((Elap * 1000ULL) / VisualTicks);
      DrawPowerHoldFrame(SavedStrip, BarP, PowerHoldFadeAlpha(Elap, FadeTicks), 0, 1);
    }
    __asm__ volatile("yield");
  }

  if (!Confirmed && PogoStarted) {
    /* User released Power early: cleanly power down WN8030 & restore TLMM before booting */
    PianoEarlyPogoStop(PogoOut);
  }

  if (Drawing) {
    if (Confirmed) {
      /* Instant unmistakable completion cue; keep 1:1 MMU alive across handoff to PianoEarlyChoose */
      DrawPowerHoldFrame(SavedStrip, 1000U, 255U, 1, 1);
      if (MmuOut) {
        *MmuOut = Mmu;
      } else {
        PianoEarlyMmuDisable(&Mmu, SelectorStart, SelectorBytes, PIANO_UI_CLEAN_START, PIANO_UI_CLEAN_BYTES);
      }
    } else {
      /* Released early (or combo key pressed): restore pixel-exact clean Xiaomi splash */
      RestoreHoldStripToBack(SavedStrip);
      CopyBufRect(GET_HW_FB(), GET_BACKBUF(), HOLD_STRIP_X, HOLD_STRIP_Y, HOLD_STRIP_W, HOLD_STRIP_H);
      PianoEarlyMmuDisable(&Mmu, SelectorStart, SelectorBytes, PIANO_UI_CLEAN_START, PIANO_UI_CLEAN_BYTES);
    }
  }
  return Confirmed;
#else
  (void)Fdt; (void)SelectorStart; (void)SelectorBytes;
  (void)PogoFwLz4; (void)PogoFwLz4Bytes; (void)PogoOut; (void)MmuOut; (void)PreinitKeys;
  return 0;
#endif
}

/* ============================================================================
 * Host-Exported Preview Renderers (Exact Same Pipeline as Real Device!)
 * ============================================================================ */
void PianoEarlyRenderPreviewMeta(const PIANO_MULTI_META *Meta, uint32_t HiddenMask,
                                 unsigned DefaultEntryIdx, unsigned Seconds,
                                 unsigned Permille, int KbdState, int Paused, int Launching) {
  ConfigureLayoutFromMeta(Meta, HiddenMask);
  unsigned ActiveSlot = EntryIdxToSlot(DefaultEntryIdx);
  DrawStaticBackgroundAndHeader(GET_BACKBUF());
  for (unsigned I = 0; I < CARD_COUNT; ++I) {
    BakeCardSprite(I, 0);
    BakeCardSprite(I, 1);
  }
  DrawStatusPill(KbdState, 0);
  for (unsigned I = 0; I < CARD_COUNT; ++I) {
    CompositeCardSlot(I, I == ActiveSlot ? 255U : 0U, 0);
  }
  DrawCountdownText(ActiveSlot, Seconds, Paused, Launching, 0);
  DrawProgressBar(Paused ? 0xF59E0BU : SlotAccent(ActiveSlot), Permille, 0);
  DrawFooterHints(KbdState == PIANO_POGO_STATE_READY, 1, Paused, 0);
  CopyBufRect(GET_HW_FB(), GET_BACKBUF(), 0, 0, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT);
}

unsigned PianoEarlyChoose(const void *Fdt, const PIANO_MULTI_META *Meta,
                          uint32_t HiddenMask, unsigned DefaultEntryIdx,
                          unsigned TimeoutSecArg, int StartPaused,
                          uint64_t SelectorStart, uint64_t SelectorBytes,
                          const uint8_t *PogoFwLz4, size_t PogoFwLz4Bytes,
                          PIANO_EARLY_POGO *PreinitPogo,
                          PIANO_EARLY_MMU_STATE *PreinitMmu,
                          const PIANO_EARLY_KEYS *PreinitKeys) {
  ConfigureLayoutFromMeta(Meta, HiddenMask);
  unsigned ActiveSlot = EntryIdxToSlot(DefaultEntryIdx);
  unsigned NormalizedDefault = SlotToEntryIdx(ActiveSlot);
#if defined(__aarch64__) && !defined(PIANO_HOST_FRAME_PTR)
  int HaveLiveMmu = (PreinitMmu && PreinitMmu->Enabled) ? 1 : 0;
  if (!HaveLiveMmu && !CanDraw(Fdt)) {
    if (PreinitPogo && PreinitPogo->RailsOn) PianoEarlyPogoStop(PreinitPogo);
    return NormalizedDefault;
  }
  if (HaveLiveMmu && !PianoEarlySplashAllowed(Fdt)) {
    if (PreinitPogo && PreinitPogo->RailsOn) PianoEarlyPogoStop(PreinitPogo);
    PianoEarlyMmuDisable(PreinitMmu, SelectorStart, SelectorBytes, PIANO_UI_CLEAN_START, PIANO_UI_CLEAN_BYTES);
    PreinitMmu->Enabled = 0;
    return NormalizedDefault;
  }
  uint64_t Freq = PianoEarlyFrequency();
  if (Freq < 1000000ULL || Freq > 2000000000ULL) {
    if (PreinitPogo && PreinitPogo->RailsOn) PianoEarlyPogoStop(PreinitPogo);
    if (PreinitMmu && PreinitMmu->Enabled) {
      PianoEarlyMmuDisable(PreinitMmu, SelectorStart, SelectorBytes, PIANO_UI_CLEAN_START, PIANO_UI_CLEAN_BYTES);
      PreinitMmu->Enabled = 0;
    }
    return NormalizedDefault;
  }

  /* 1. Reuse live 1:1 EL1 MMU handed off from Power-Hold, or enable it fresh */
  PIANO_EARLY_MMU_STATE Mmu = {0};
  if (PreinitMmu && PreinitMmu->Enabled) {
    Mmu = *PreinitMmu;
    PreinitMmu->Enabled = 0;
  } else {
    PianoUiTryEnableMmu(&Mmu, Fdt, SelectorStart);
  }
  if (!Mmu.Enabled) {
    if (PreinitPogo && PreinitPogo->RailsOn) PianoEarlyPogoStop(PreinitPogo);
    return NormalizedDefault;
  }

  /* 2. Initialize physical keys (SPMI) & reuse or start WN8030 bring-up BEFORE sprite baking */
  PIANO_EARLY_KEYS Keys;
  uint8_t Stable = StartPaused ? PIANO_EARLY_KEY_POWER : 0;
  uint8_t Candidate = Stable, NowKey = 0;
  int HaveKeys = 0;
  if (PreinitKeys) {
    Keys = *PreinitKeys;
    HaveKeys = 1;
  } else if (PianoEarlyKeysStart(Fdt, &Keys) || PianoEarlyKeysStart(Fdt, &Keys)) {
    HaveKeys = 1;
  }
  if (HaveKeys && !PianoEarlyKeysSample(&Keys, &Stable) && !PianoEarlyKeysSample(&Keys, &Stable)) {
    Stable = StartPaused ? PIANO_EARLY_KEY_POWER : 0;
  }
  Candidate = Stable;

  PIANO_EARLY_POGO LocalPogo;
  PIANO_EARLY_POGO *Pogo = PreinitPogo ? PreinitPogo : &LocalPogo;
  uint64_t PogoStartTick = PianoEarlyCounter();
  if (!PreinitPogo || (!PreinitPogo->RailsOn && PreinitPogo->Step == 0 && !PreinitPogo->FailStep)) {
    PianoEarlyPogoStart(Pogo, PogoFwLz4, PogoFwLz4Bytes, Freq);
  } else if (Pogo->StartTick) {
    PogoStartTick = Pogo->StartTick;
  }

  /* 3. Silently pre-bake Nx2 card sprites while advancing WN8030 asynchronously in parallel */
  uint32_t CurFocus[MAX_CARDS];
  uint32_t StartFocus[MAX_CARDS];
  for (unsigned I = 0; I < MAX_CARDS; ++I) { CurFocus[I] = 0U; StartFocus[I] = 0U; }
  CurFocus[ActiveSlot] = 255U;
  StartFocus[ActiveSlot] = 255U;

  unsigned PendingPogoEv = PIANO_POGO_EV_NONE;
  for (unsigned I = 0; I < CARD_COUNT; ++I) {
    BakeCardSprite(I, 0);
    unsigned Ev0 = PianoEarlyPogoPoll(Pogo, PianoEarlyCounter());
    if (Ev0 != PIANO_POGO_EV_NONE && PendingPogoEv == PIANO_POGO_EV_NONE) PendingPogoEv = Ev0;
    BakeCardSprite(I, 1);
    unsigned Ev1 = PianoEarlyPogoPoll(Pogo, PianoEarlyCounter());
    if (Ev1 != PIANO_POGO_EV_NONE && PendingPogoEv == PIANO_POGO_EV_NONE) PendingPogoEv = Ev1;
  }

  /* Power-Hold (StartPaused == 1) skips both Prewarm and 440 ms intro animation AND avoids
   * the 27.3 MiB Non-Cacheable framebuffer readback that is only needed for dissolve. */
  int SkipIntro = (StartPaused || PendingPogoEv != PIANO_POGO_EV_NONE) ? 1 : 0;
  int KeySkipIntro = 0;
  if (!SkipIntro) {
    CopyBufRect(GET_BACKBUF(), GET_HW_FB(), 0, 0, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT);
    unsigned Ev = PianoEarlyPogoPoll(Pogo, PianoEarlyCounter());
    if (Ev != PIANO_POGO_EV_NONE && PendingPogoEv == PIANO_POGO_EV_NONE) {
      PendingPogoEv = Ev;
      SkipIntro = 1;
    }
  }

  /* Silent pre-warm while Xiaomi bootloader logo remains on screen (capped at 2.2 s) so that
   * even short 1s/2s boot timeouts start with the magnetic keyboard already READY (or cleanly
   * marked OFF when detached). Exits immediately on READY, OFF, or any physical key press;
   * skipped when StartPaused is set (Power-Hold already pre-initialized Pogo for 1.25 s). */
  uint64_t PrewarmDeadline = PogoStartTick + (Freq * 2200ULL) / 1000ULL;
  while (!StartPaused && !SkipIntro && Pogo->State == PIANO_POGO_STATE_SYNC) {
    uint64_t Now = PianoEarlyCounter();
    if (Now >= PrewarmDeadline) break;
    if (HaveKeys && PianoEarlyKeysSample(&Keys, &NowKey)) {
      if ((NowKey & (uint8_t)~Stable) != 0U) {
        SkipIntro = 1;
        KeySkipIntro = 1;
        break;
      }
      Stable &= NowKey;
    }
    unsigned Ev = PianoEarlyPogoPoll(Pogo, Now);
    if (Ev != PIANO_POGO_EV_NONE) {
      PendingPogoEv = Ev;
      SkipIntro = 1;
      break;
    }
    __asm__ volatile("yield");
  }

  int LastKbdState = Pogo->State;
  int Paused = (StartPaused && (HaveKeys || LastKbdState != PIANO_POGO_STATE_OFF)) ? 1 : 0;
  unsigned TimeoutSec = (TimeoutSecArg > 0U && TimeoutSecArg <= PIANO_BOOT_TIMEOUT_MAX_SEC)
                          ? TimeoutSecArg : BOOT_TIMEOUT_SEC;
  unsigned InteractTimeoutSec = (TimeoutSec < 3U) ? 3U : TimeoutSec;
  unsigned ShownSec = TimeoutSec;
  uint64_t FrameStep = Freq / 60ULL;

  /* Phase 1 (0..180 ms): 60fps Cubic Ease-Out dissolve from real Xiaomi splash -> midnight slate */
  if (!SkipIntro) {
    uint64_t IntroStart = PianoEarlyCounter();
    uint64_t DissolveDur = (Freq * 180ULL) / 1000ULL;
    uint64_t IntroLast = 0;
    for (;;) {
      uint64_t Now = PianoEarlyCounter();
      if (HaveKeys && PianoEarlyKeysSample(&Keys, &NowKey)) {
        if ((NowKey & (uint8_t)~Stable) != 0U) {
          SkipIntro = 1;
          KeySkipIntro = 1;
          break;
        }
        Stable &= NowKey;
      }
      unsigned Ev = PianoEarlyPogoPoll(Pogo, Now);
      LastKbdState = Pogo->State;
      if (Ev != PIANO_POGO_EV_NONE) {
        PendingPogoEv = Ev;
        SkipIntro = 1;
        break;
      }
      uint64_t Elap = Now - IntroStart;
      if (Elap >= DissolveDur) {
        DissolveXiaomiSplashFrame(GET_BACKBUF(), 255U);
        break;
      }
      if (!IntroLast || Now - IntroLast >= FrameStep) {
        IntroLast = Now;
        uint32_t RawT = (uint32_t)((Elap * 255ULL) / DissolveDur);
        DissolveXiaomiSplashFrame(GET_BACKBUF(), EaseOutCubic255(RawT));
      }
      __asm__ volatile("yield");
    }
  }

  /* Prepare clean midnight-slate BackBuf now that Xiaomi splash is dissolved */
  FillBgGradientRect(GET_BACKBUF(), 0, 0, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT);

  /* Phase 2 (180..440 ms): 60fps staggered 4-card upward glide + header/footer fade-in */
  if (!SkipIntro) {
    uint64_t RiseStart = PianoEarlyCounter();
    uint64_t RiseDur = (Freq * 260ULL) / 1000ULL;
    uint64_t IntroLast = 0;
    for (;;) {
      uint64_t Now = PianoEarlyCounter();
      if (HaveKeys && PianoEarlyKeysSample(&Keys, &NowKey)) {
        if ((NowKey & (uint8_t)~Stable) != 0U) {
          SkipIntro = 1;
          KeySkipIntro = 1;
          break;
        }
        Stable &= NowKey;
      }
      unsigned Ev = PianoEarlyPogoPoll(Pogo, Now);
      LastKbdState = Pogo->State;
      if (Ev != PIANO_POGO_EV_NONE) {
        PendingPogoEv = Ev;
        SkipIntro = 1;
        break;
      }
      uint64_t Elap = Now - RiseStart;
      if (Elap >= RiseDur) {
        RenderDockEntranceStep(ActiveSlot, LastKbdState, HaveKeys, ShownSec, Paused, 260U, 1);
        break;
      }
      if (!IntroLast || Now - IntroLast >= FrameStep) {
        IntroLast = Now;
        uint32_t ElapMs = (uint32_t)((Elap * 260ULL) / RiseDur);
        RenderDockEntranceStep(ActiveSlot, LastKbdState, HaveKeys, ShownSec, Paused, ElapMs, 1);
      }
      __asm__ volatile("yield");
    }
  }

  /* If user pressed a key or entered via Power-Hold, snap immediately to final crisp frame */
  if (SkipIntro) {
    LastKbdState = Pogo->State;
    DrawStaticBackgroundAndHeader(GET_BACKBUF());
    DrawStatusPill(LastKbdState, 0);
    for (unsigned I = 0; I < CARD_COUNT; ++I) CompositeCardSlot(I, CurFocus[I], 0);
    DrawCountdownText(ActiveSlot, ShownSec, Paused, 0, 0);
    DrawProgressBar(Paused ? 0xF59E0BU : SlotAccent(ActiveSlot), 1000U, 0);
    DrawFooterHints(LastKbdState == PIANO_POGO_STATE_READY, HaveKeys, Paused, 0);
    CopyBufRect(GET_HW_FB(), GET_BACKBUF(), 0, 0, (int32_t)FRAME_WIDTH, (int32_t)FRAME_HEIGHT);
  }
  gChooserRendered = CHOOSER_RENDERED;
  if (Pogo->State == PIANO_POGO_STATE_READY) Pogo->JustAttached = 0;

  /* Resync debounce candidate with post-intro Stable state so fast clicks right after
   * releasing Power during intro are never swallowed. */
  Candidate = Stable;
  unsigned Samples = 0;
  unsigned KeyFailCount = 0;
  int KeysWarned = 0;

  uint64_t StartTick   = PianoEarlyCounter();
  uint64_t TimeoutSpan = Freq * (uint64_t)TimeoutSec;
  uint64_t Deadline    = StartTick + TimeoutSpan;
  uint64_t LastKeyPoll = KeySkipIntro ? (StartTick - Freq / 50ULL) : StartTick;
  uint64_t LastFrame   = StartTick;
  uint64_t PowerDown   = 0;
  uint64_t RepeatTick  = 0;
  uint8_t  RepeatKey   = 0;
  int      ChordLatch  = 0;
  int      ExtendedKbd = (Pogo->State == PIANO_POGO_STATE_READY);
  int      Confirmed   = 0;

  /* 170 ms smooth Ease-Out transition state */
  const uint64_t AnimDur   = (Freq * 170ULL) / 1000ULL;
  int Animating = 0;
  uint64_t AnimStart = StartTick;
  uint32_t StartBarColor = SlotAccent(ActiveSlot);
  uint32_t CurBarColor   = StartBarColor;

  for (;;) {
    uint64_t Now = PianoEarlyCounter();
    if (!Paused && Now >= Deadline) break;

    int NeedSelect = 0;
    unsigned NewSlot = ActiveSlot;
    int TogglePause = 0;

    /* A. Poll async Nanosic WN8030 magnetic keyboard (consume any intro key first) */
    unsigned PogoEv = PendingPogoEv;
    PendingPogoEv = PIANO_POGO_EV_NONE;
    if (PogoEv == PIANO_POGO_EV_NONE) PogoEv = PianoEarlyPogoPoll(Pogo, Now);
    if (Pogo->State != LastKbdState) {
      LastKbdState = Pogo->State;
      if (Paused && !HaveKeys && LastKbdState == PIANO_POGO_STATE_OFF) {
        Paused = 0;
        TimeoutSpan = Freq * (uint64_t)TimeoutSec;
        Deadline = Now + TimeoutSpan;
        ShownSec = TimeoutSec;
        DrawCountdownText(ActiveSlot, ShownSec, 0, 0, 1);
        DrawProgressBar(SlotAccent(ActiveSlot), 1000U, 1);
      }
      DrawStatusPill(LastKbdState, 1);
      DrawFooterHints(LastKbdState == PIANO_POGO_STATE_READY, HaveKeys && !KeysWarned, Paused, 1);
    }
    if (Pogo->JustAttached) {
      Pogo->JustAttached = 0;
      if (!ExtendedKbd && !Paused) {
        ExtendedKbd = 1;
        unsigned KbdGraceSec = (TimeoutSec < 5U) ? TimeoutSec : 5U;
        uint64_t MinSpan = Freq * (uint64_t)KbdGraceSec;
        if (Deadline - Now < MinSpan) {
          TimeoutSpan = MinSpan;
          Deadline = Now + TimeoutSpan;
        }
      }
    }
    if (PogoEv == PIANO_POGO_EV_PREV)      { NewSlot = (ActiveSlot + CARD_COUNT - 1U) % CARD_COUNT; NeedSelect = 1; }
    else if (PogoEv == PIANO_POGO_EV_NEXT) { NewSlot = (ActiveSlot + 1U) % CARD_COUNT; NeedSelect = 1; }
    else if (PogoEv == PIANO_POGO_EV_SLOT0){ NewSlot = 0U; NeedSelect = 1; }
    else if (PogoEv == PIANO_POGO_EV_SLOT1 && CARD_COUNT > 1U){ NewSlot = 1U; NeedSelect = 1; }
    else if (PogoEv == PIANO_POGO_EV_SLOT2 && CARD_COUNT > 2U){ NewSlot = 2U; NeedSelect = 1; }
    else if (PogoEv == PIANO_POGO_EV_SLOT3 && CARD_COUNT > 3U){ NewSlot = 3U; NeedSelect = 1; }
    else if (PogoEv == PIANO_POGO_EV_SLOT4 && CARD_COUNT > 4U){ NewSlot = 4U; NeedSelect = 1; }
    else if (PogoEv == PIANO_POGO_EV_SLOT5 && CARD_COUNT > 5U){ NewSlot = 5U; NeedSelect = 1; }
    else if (PogoEv == PIANO_POGO_EV_PAUSE){ TogglePause = 1; }
    else if (PogoEv == PIANO_POGO_EV_CONFIRM) { Confirmed = 1; break; }

    /* B. Poll physical buttons (SPMI, 50 Hz debounce + hold auto-repeat + Vol+ & Vol- pause chord).
     * Never permanently disable HaveKeys on transient SPMI timeouts (which would deadlock in Paused mode). */
    uint64_t KeyPollInt = KeysWarned ? (Freq / 5ULL) : (Freq / 50ULL);
    if (HaveKeys && Now - LastKeyPoll >= KeyPollInt) {
      LastKeyPoll = Now;
      if (!PianoEarlyKeysSample(&Keys, &NowKey)) {
        if (KeyFailCount < 255U) KeyFailCount++;
        if (!KeysWarned && KeyFailCount >= 10U) {
          KeysWarned = 1;
          DrawFooterHints(LastKbdState == PIANO_POGO_STATE_READY, 0, Paused, 1);
        }
      } else {
        KeyFailCount = 0;
        if (KeysWarned) {
          KeysWarned = 0;
          Stable = NowKey;
          Candidate = NowKey;
          Samples = 0;
          PowerDown = 0;
          RepeatKey = 0;
          DrawFooterHints(LastKbdState == PIANO_POGO_STATE_READY, 1, Paused, 1);
        } else if (NowKey != Candidate) {
          Candidate = NowKey;
          Samples = 1;
        } else {
          if (Samples < 2) ++Samples;
          if (Samples >= 2 && Stable != NowKey) {
            uint8_t Pressed  = (uint8_t)(NowKey & (uint8_t)~Stable);
            uint8_t Released = (uint8_t)(Stable & (uint8_t)~NowKey);
            uint8_t BothVol  = PIANO_EARLY_KEY_UP | PIANO_EARLY_KEY_DOWN;

            if ((NowKey & BothVol) == BothVol) {
              if (!ChordLatch) { ChordLatch = 1; TogglePause = 1; }
              RepeatKey = 0;
            } else {
              if ((NowKey & BothVol) == 0U) ChordLatch = 0;
              if (!(NowKey & PIANO_EARLY_KEY_POWER) && !ChordLatch) {
                if (Pressed & PIANO_EARLY_KEY_UP) {
                  NewSlot = (ActiveSlot + CARD_COUNT - 1U) % CARD_COUNT; NeedSelect = 1;
                  RepeatKey = PIANO_EARLY_KEY_UP; RepeatTick = Now + (Freq * 380ULL) / 1000ULL;
                } else if (Pressed & PIANO_EARLY_KEY_DOWN) {
                  NewSlot = (ActiveSlot + 1U) % CARD_COUNT; NeedSelect = 1;
                  RepeatKey = PIANO_EARLY_KEY_DOWN; RepeatTick = Now + (Freq * 380ULL) / 1000ULL;
                }
                if (Released & RepeatKey) RepeatKey = 0;
              }
            }
            if (Pressed & PIANO_EARLY_KEY_POWER) PowerDown = Now;
            if (Released & PIANO_EARLY_KEY_POWER) {
              int DoConfirm = (PowerDown && (Now - PowerDown < Freq) && !(NowKey & BothVol));
              PowerDown = 0;
              if (DoConfirm) {
                Confirmed = 1;
                break;
              }
            }
            Stable = NowKey;
          } else if (RepeatKey && (Stable & RepeatKey) && Now >= RepeatTick) {
            NewSlot = (RepeatKey == PIANO_EARLY_KEY_UP)
                        ? ((ActiveSlot + CARD_COUNT - 1U) % CARD_COUNT)
                        : ((ActiveSlot + 1U) % CARD_COUNT);
            NeedSelect = 1;
            RepeatTick = Now + (Freq * 170ULL) / 1000ULL;
          }
        }
      }
    }

    /* C. Apply Pause toggle */
    if (TogglePause) {
      Paused = !Paused;
      if (!Paused) {
        TimeoutSpan = Freq * (uint64_t)InteractTimeoutSec;
        Deadline = Now + TimeoutSpan;
        ShownSec = InteractTimeoutSec;
      }
      DrawCountdownText(ActiveSlot, ShownSec, Paused, 0, 1);
      DrawProgressBar(Paused ? 0xF59E0BU : CurBarColor,
                      Paused ? 1000U : (unsigned)(((Deadline - Now) * 1000ULL) / TimeoutSpan), 1);
      DrawFooterHints(LastKbdState == PIANO_POGO_STATE_READY, HaveKeys && !KeysWarned, Paused, 1);
    }

    /* D. Apply Card switch (interruptible smooth Ease-Out transition) */
    if (NeedSelect && NewSlot != ActiveSlot) {
      for (unsigned I = 0; I < CARD_COUNT; ++I) StartFocus[I] = CurFocus[I];
      StartBarColor = CurBarColor;
      ActiveSlot = NewSlot;
      Animating = 1;
      AnimStart = Now;
      if (!Paused) {
        TimeoutSpan = Freq * (uint64_t)InteractTimeoutSec;
        Deadline = Now + TimeoutSpan;
        ShownSec = InteractTimeoutSec;
      }
      DrawCountdownText(ActiveSlot, ShownSec, Paused, 0, 1);
    }

    /* E. 60fps Animation & Smooth Continuous Progress Bar Tick */
    if (Now - LastFrame >= FrameStep) {
      LastFrame = Now;
      if (Animating) {
        uint64_t Elap = Now - AnimStart;
        uint32_t RawT = (Elap >= AnimDur) ? 255U : (uint32_t)((Elap * 255ULL) / AnimDur);
        uint32_t Eased = EaseOutCubic255(RawT);
        for (unsigned I = 0; I < CARD_COUNT; ++I) {
          uint32_t Goal = (I == ActiveSlot) ? 255U : 0U;
          uint32_t NextF = (uint32_t)((StartFocus[I] * (255U - Eased) + Goal * Eased + 127U) / 255U);
          if (NextF != CurFocus[I]) {
            CurFocus[I] = NextF;
            CompositeCardSlot(I, CurFocus[I], 1);
          }
        }
        CurBarColor = LerpRgb(StartBarColor, SlotAccent(ActiveSlot), Eased);
        if (RawT >= 255U) Animating = 0;
      }
      if (!Paused) {
        uint64_t Rem = (Now < Deadline) ? (Deadline - Now) : 0ULL;
        unsigned Sec = (unsigned)((Rem + Freq - 1ULL) / Freq);
        if (Sec != ShownSec) {
          ShownSec = Sec;
          DrawCountdownText(ActiveSlot, ShownSec, 0, 0, 1);
        }
        unsigned Permille = (TimeoutSpan > 0ULL) ? (unsigned)((Rem * 1000ULL) / TimeoutSpan) : 0U;
        DrawProgressBar(CurBarColor, Permille, 1);
      } else if (Animating) {
        DrawProgressBar(0xF59E0BU, 1000U, 1);
      }
    }
    __asm__ volatile("yield");
  }

  /* 4. Final Launch Confirmation Visual Frame (while MMU is still ON -> instant!) */
  for (unsigned I = 0; I < CARD_COUNT; ++I) {
    uint32_t Goal = (I == ActiveSlot) ? 255U : 0U;
    if (CurFocus[I] != Goal) {
      CurFocus[I] = Goal;
      CompositeCardSlot(I, Goal, 1);
    }
  }
  DrawCountdownText(ActiveSlot, 0U, 0, 1, 1);
  DrawProgressBar(SlotAccent(ActiveSlot), 1000U, 1);
  if (Confirmed) {
    uint64_t Brief = PianoEarlyCounter() + (Freq * 110ULL) / 1000ULL;
    while (PianoEarlyCounter() < Brief) __asm__ volatile("yield");
  }

  /* 5. Cleanly power down magnetic keyboard & restore RPMh + TLMM before disabling MMU */
  PianoEarlyPogoStop(Pogo);

  /* 6. Pure register-only PoC clean+invalidate & exact EL1 MMU teardown */
  PianoEarlyMmuDisable(&Mmu, SelectorStart, SelectorBytes, PIANO_UI_CLEAN_START, PIANO_UI_CLEAN_BYTES);
  return SlotToEntryIdx(ActiveSlot);
#else
  (void)Fdt; (void)TimeoutSecArg; (void)StartPaused;
  (void)SelectorStart; (void)SelectorBytes; (void)PogoFwLz4; (void)PogoFwLz4Bytes;
  (void)PreinitPogo; (void)PreinitMmu; (void)PreinitKeys;
  return NormalizedDefault;
#endif
}
