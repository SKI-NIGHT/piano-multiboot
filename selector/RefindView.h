/* SPDX-License-Identifier: BSD-2-Clause-Patent
 * rEFInd-minimal adaptation for Piano's freestanding framebuffer renderer.
 * Artwork and credits in vendor/sunuefi/README.md. No disk or image decoder.
 */
#include "RefindData.h"

#define REFIND_INK 0x1A1A1AU
#define TIMER_CY   1290
#define TIMER_R    44

/* Fixed-point bilinear interpolation. Identical noise at a fixed (x,y)
 * prevents seams and flicker when restoring a dirty rectangle. */
static void RefindBackground(uint32_t *Dst, int X0, int Y0, int X1, int Y1) {
  for (int Y = Y0; Y < Y1; Y++) {
    int V = Y & 127;
    const uint8_t *Row = kRefindGrid + (Y >> 7) * 26 * 3;
    for (int X = X0; X < X1;) {
      int U = X & 127;
      int Stop = IMin(X1, X + 128 - U);
      const uint8_t *P = Row + (X >> 7) * 3;
      int Val[3], Step[3];
      for (int K = 0; K < 3; K++) {
        int A = P[K] * (128 - V) + P[K + 78] * V;
        int B = P[K + 3] * (128 - V) + P[K + 81] * V;
        Step[K] = B - A;
        Val[K] = A * 128 + U * Step[K];
      }
      for (; X < Stop; X++) {
        uint32_t N = ((uint32_t)X * 18713U + (uint32_t)Y * 45751U) ^ ((uint32_t)X * (uint32_t)Y * 313U);
        int D = (int)((N * 2654435761U) >> 17) - 8192;
        Dst[(size_t)Y * FRAME_WIDTH + X] =
           ((uint32_t)((Val[0] + D) >> 14) << 16) |
           ((uint32_t)((Val[1] + D) >> 14) << 8) | (uint32_t)((Val[2] + D) >> 14);
        for (int K = 0; K < 3; K++) Val[K] += Step[K];
      }
    }
  }
}

static int RefindRepeatedIcon(unsigned Slot) {
  for (unsigned I = 0; I < CARD_COUNT; ++I)
    if (I != Slot && SlotIconKind(I) == SlotIconKind(Slot)) return 1;
  return 0;
}

/* Rasterize a compact monochrome sprite once. Use the same scratch mask and
 * sprite arena as the dark layout, so neither theme raises the RAM ceiling. */
static void BakeRefindIcon(unsigned Slot, uint32_t *Buf) {
  /* Scale the 96-pixel artwork by 2.2 instead of 2. Sample at pixel centers
   * across the 95 intervals, leaving room for both bilinear neighbors. */
  enum { Side = 96, Scale = 22, Step = 10, Span = (Side - 1) * Scale / Step };
  unsigned Kind = SlotIconKind(Slot);
  if (Kind > PIANO_ICON_UEFI) Kind = PIANO_ICON_UEFI;
  uint8_t *M = GET_MASK();
  unsigned At = 0;
  for (unsigned I = kRefindOffset[Kind]; I < kRefindOffset[Kind + 1]; ++I) {
    unsigned R = kRefindMasks[I];
    unsigned Count = R < 128U ? 1U : 1U + (R & 63U);
    uint8_t A = R < 128U ? (uint8_t)(2U * R) : (R < 192U ? 0U : 255U);
    while (Count-- && At < Side * Side) M[At++] = A;
  }
  if (At != Side * Side) return;
  const int Left = SPR_W / 2 - (Span + 1) / 2;
  const int Top = 144 - (Span + 1) / 2;
  for (unsigned Y = 0; Y < Span; ++Y) {
    unsigned Sy = Y * Step + Step / 2, V = Sy % Scale;
    const uint8_t *Row = M + (Sy / Scale) * Side;
    uint32_t *Dst = Buf + (size_t)(Y + Top) * SPR_W + Left;
    for (unsigned X = 0; X < Span; ++X) {
      unsigned Sx = X * Step + Step / 2, U = Sx % Scale;
      const uint8_t *P = Row + Sx / Scale;
      unsigned A = P[0] * (Scale - U) + P[1] * U;
      unsigned B = P[Side] * (Scale - U) + P[Side + 1] * U;
      unsigned Alpha = (A * (Scale - V) + B * V + Scale * Scale / 2) / (Scale * Scale);
      Dst[X] = (Alpha << 24) | REFIND_INK;
    }
  }
  /* Match the theme's hidden labels except where identical glyphs make a
   * choice ambiguous (two UEFI loaders, two Windows installations, etc.). */
  if (RefindRepeatedIcon(Slot)) {
    UI_CANVAS Cv = { Buf, SPR_W, SPR_W, SPR_H, 1 };
    int H = 23;
    while (H > 14 && MeasureTextPx(SlotLabel(Slot), H, 8) > SPR_W - 18) --H;
    DrawTextCentered(&Cv, SlotLabel(Slot), SPR_W / 2, 304, H,
                     STROKE_MEDIUM(H), 8, REFIND_INK, 216U);
  }
}

/* A small upward pointer, positioned like the original selection_big. */
static void RefindPointer(int Cx, int Y, unsigned Alpha) {
  for (int J = 0; J < 15; ++J) {
    for (int X = -13; X <= 13; ++X) {
      int D = 32 + J * 214 - (X < 0 ? -X : X) * 256;
      unsigned A = ((unsigned)IClamp(128 + D, 0, 255) * Alpha + 127U) / 255U;
      CanvasBlendArgb(GET_BACKBUF(), FRAME_WIDTH, FRAME_WIDTH, FRAME_HEIGHT,
                      Cx + X, Y + J, 0x202020U, A, 0);
    }
  }
}

static unsigned RefindClockAngle(int X, int Y) {
  unsigned Ax = (unsigned)(X < 0 ? -X : X), Ay = (unsigned)(Y < 0 ? -Y : Y);
  unsigned T = Ax <= Ay ? kRefindAngle[Ax * 128U / Ay] : 250U - kRefindAngle[Ay * 128U / Ax];
  if (Y > 0) T = 500U - T;
  if (X < 0) T = 1000U - T;
  return T;
}

/* The small timer occupies the lower tool row. A pause or confirmation
 * changes its center symbol, without adding action buttons to the menu. */
static void RefindTimer(unsigned Permille, uint32_t Alpha, int PushHw) {
  const int Cx = FRAME_WIDTH / 2, Cy = TIMER_CY, R = TIMER_R;
  uint32_t *Back = GET_BACKBUF();
  UI_CANVAS Cv = { Back, FRAME_WIDTH, FRAME_WIDTH, FRAME_HEIGHT, 0 };
  RefindBackground(Back, Cx - 50, Cy - 50, Cx + 50, Cy + 50);
  if (Alpha) {
    for (int Y = -R-3; Y <= R+3; ++Y) {
      for (int X = -R-3; X <= R+3; ++X) {
        unsigned S = (unsigned)(X*X + Y*Y);
        if (S < (R-3)*(R-3) || S > (R+3)*(R+3)) continue;
        int Dist = (int)ISqrt64((uint64_t)S << 8) - R*16;
        unsigned Edge = (unsigned)IClamp(32 - (Dist < 0 ? -Dist : Dist), 0, 16);
        unsigned A = RefindClockAngle(X,Y) < Permille ? 211U : 43U;
        CanvasBlendArgb(Back, FRAME_WIDTH, FRAME_WIDTH, FRAME_HEIGHT, Cx+X, Cy+Y,
                        REFIND_INK, (Edge * A * Alpha) / (16U * 255U), 0);
      }
    }
    if (gLayout.TimerState == 1) {
      for (int X = -7; X <= 7; X += 14)
        DrawPill(&Cv, Cx+X-3, Cy-13, 6, 26, 3, REFIND_INK, Alpha, 0, 0, 0);
    } else if (gLayout.TimerState == 2) {
      MaskClear(52,52);
      MaskCapsuleQ4(52,52, 10*16,26*16, 21*16,36*16, 38);
      MaskCapsuleQ4(52,52, 21*16,36*16, 42*16,15*16, 38);
      MaskBlit(&Cv, Cx-26,Cy-26,52,52,REFIND_INK,REFIND_INK,Alpha);
    } else {
      unsigned S = gLayout.TimerSeconds;
      char Digits[3];
      int I = 0;
      if (S >= 10U) Digits[I++] = (char)('0' + ((S/10U)%10U));
      Digits[I++] = (char)('0' + (S%10U));
      Digits[I] = 0;
      DrawTextCentered(&Cv, Digits, Cx, Cy-14, 28, STROKE_MEDIUM(28), 8, REFIND_INK, Alpha);
    }
  }
  if (PushHw) CopyBufRect(GET_HW_FB(), Back, Cx-50,Cy-50,100,100);
}
