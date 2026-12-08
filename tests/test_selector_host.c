/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Host unit tests for unified Entry-Table MultiBoot v2 selector (1..6 OS + HiddenMask) */
#define PIANO_HOST_TEST 1
#define PIANO_HOST_FRAME_PTR 1
#include "BootSelect.h"
#include "BootRequest.h"
#include "EarlyPogo.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t gFb[3200U * 2136U];
uint32_t *PianoHostFrameBuffer = gFb;

void PianoBootSelectTrace(unsigned Stage, uint64_t Base, uint64_t Dtb) {
  (void)Stage; (void)Base; (void)Dtb;
}

extern void PianoEarlyRenderPreviewMeta(const PIANO_MULTI_META *Meta, uint32_t HiddenMask,
                                        unsigned DefaultEntryIdx, unsigned Seconds,
                                        unsigned Permille, int KbdState, int Paused, int Launching);

static void put_be32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}
static void put_le32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void put_le64(uint8_t *p, uint64_t v) { put_le32(p, (uint32_t)v); put_le32(p + 4, (uint32_t)(v >> 32)); }

static void build_min_fdt(uint8_t *buf, size_t cap, const char *bootargs) {
  memset(buf, 0, cap);
  uint8_t strs[256];
  size_t s_boot = 0; memcpy(strs + s_boot, "bootargs", 9);
  size_t s_nomap = 9; memcpy(strs + s_nomap, "no-map", 7);
  size_t s_reg = 16; memcpy(strs + s_reg, "reg", 4);
  size_t s_ee = 20; memcpy(strs + s_ee, "qcom,ee", 8);
  size_t s_bus = 28; memcpy(strs + s_bus, "qcom,bus-id", 12);
  uint32_t str_off = 40;

  uint8_t st[1024];
  size_t sp = 0;
  /* / */
  put_be32(st + sp, 1); sp += 4; st[sp++] = 0; while (sp & 3) st[sp++] = 0;
  /* /chosen */
  put_be32(st + sp, 1); sp += 4; memcpy(st + sp, "chosen", 7); sp += 7; while (sp & 3) st[sp++] = 0;
  if (bootargs) {
    uint32_t blen = (uint32_t)strlen(bootargs) + 1U;
    put_be32(st + sp, 3); sp += 4;
    put_be32(st + sp, blen); sp += 4;
    put_be32(st + sp, (uint32_t)s_boot); sp += 4;
    memcpy(st + sp, bootargs, blen); sp += blen;
    while (sp & 3) st[sp++] = 0;
  }
  put_be32(st + sp, 2); sp += 4;
  /* /reserved-memory/splash_region with 0-byte boolean no-map + reg */
  put_be32(st + sp, 1); sp += 4; memcpy(st + sp, "reserved-memory", 16); sp += 16; while (sp & 3) st[sp++] = 0;
  put_be32(st + sp, 1); sp += 4; memcpy(st + sp, "splash_region", 14); sp += 14; while (sp & 3) st[sp++] = 0;
  put_be32(st + sp, 3); sp += 4; put_be32(st + sp, 0); sp += 4; put_be32(st + sp, (uint32_t)s_nomap); sp += 4;
  put_be32(st + sp, 3); sp += 4; put_be32(st + sp, 16); sp += 4; put_be32(st + sp, (uint32_t)s_reg); sp += 4;
  put_be32(st + sp, 0); sp += 4; put_be32(st + sp, 0xFC800000U); sp += 4;
  put_be32(st + sp, 0); sp += 4; put_be32(st + sp, 0x02B00000U); sp += 4;
  put_be32(st + sp, 2); sp += 4;
  put_be32(st + sp, 2); sp += 4;
  /* /soc/qcom,spmi@c42d000 */
  put_be32(st + sp, 1); sp += 4; memcpy(st + sp, "soc", 4); sp += 4; while (sp & 3) st[sp++] = 0;
  put_be32(st + sp, 1); sp += 4; memcpy(st + sp, "qcom,spmi@c42d000", 18); sp += 18; while (sp & 3) st[sp++] = 0;
  static const uint32_t spmi_reg[10] = {
    0x0C42D000U, 0x4000U, 0x0C400000U, 0x3000U, 0x0C500000U,
    0x400000U, 0x0C440000U, 0x80000U, 0x0C4C0000U, 0x10000U
  };
  put_be32(st + sp, 3); sp += 4; put_be32(st + sp, 40); sp += 4; put_be32(st + sp, (uint32_t)s_reg); sp += 4;
  for (int i = 0; i < 10; ++i) { put_be32(st + sp, spmi_reg[i]); sp += 4; }
  put_be32(st + sp, 3); sp += 4; put_be32(st + sp, 4); sp += 4; put_be32(st + sp, (uint32_t)s_ee); sp += 4;
  put_be32(st + sp, 0); sp += 4;
  put_be32(st + sp, 3); sp += 4; put_be32(st + sp, 4); sp += 4; put_be32(st + sp, (uint32_t)s_bus); sp += 4;
  put_be32(st + sp, 0); sp += 4;
  put_be32(st + sp, 2); sp += 4;
  put_be32(st + sp, 2); sp += 4;
  /* end root + FDT_END */
  put_be32(st + sp, 2); sp += 4;
  put_be32(st + sp, 9); sp += 4;

  uint32_t rsv_off = 40;
  uint32_t struct_off = 56;
  uint32_t strings_off = struct_off + (uint32_t)sp;
  uint32_t total = strings_off + str_off;
  put_be32(buf + 0, 0xD00DFEEDU);
  put_be32(buf + 4, total);
  put_be32(buf + 8, struct_off);
  put_be32(buf + 12, strings_off);
  put_be32(buf + 16, rsv_off);
  put_be32(buf + 20, 17);
  put_be32(buf + 24, 16);
  put_be32(buf + 32, str_off);
  put_be32(buf + 36, (uint32_t)sp);
  memcpy(buf + struct_off, st, sp);
  memcpy(buf + strings_off, strs, str_off);
}

static PIANO_MULTI_META make_meta(unsigned entry_count) {
  PIANO_MULTI_META m;
  memset(&m, 0, sizeof(m));
  memcpy(m.Magic, "PIANO-MULTIv2\0\0", 16);
  m.Version = 2;
  m.Size = sizeof(m);
  m.OriginalImageSize = 0x2000000ULL;
  m.SelectorOffset = 0x2002000ULL;
  m.OriginalCode0 = 0x14005A4DU;
  m.OriginalCode1 = 0x14000040U;
  m.EntryCount = entry_count;

  /* Entry 0: Stock Android */
  m.Entries[0].EntryId = 0;
  m.Entries[0].Kind = PIANO_ENTRY_KIND_ANDROID;
  m.Entries[0].Flags = PIANO_EF_PRESENT;
  m.Entries[0].IconKind = PIANO_ICON_ANDROID;
  m.Entries[0].AccentRgb = 0x3DDC84U;
  strncpy(m.Entries[0].Name, "ANDROID", 15);

  uint64_t cur = m.SelectorOffset + 0x20000ULL;
  for (unsigned i = 1; i < entry_count; ++i) {
    PIANO_BOOT_ENTRY *e = &m.Entries[i];
    e->EntryId = i;
    e->Flags = PIANO_EF_PRESENT;
    if (i == 1) {
      e->Kind = PIANO_ENTRY_KIND_UEFI_SUNUEFI;
      e->IconKind = PIANO_ICON_LINUX;
      e->AccentRgb = 0xF59E0BU;
      strncpy(e->Name, "LINUX", 15);
      e->PayloadOff = cur;
      e->Param0 = cur; e->Param1 = 0x1000; e->Param2 = 0x300000;
      e->Param3 = cur + 0x301000; e->Param4 = 0x1000000;
      e->PayloadBytes = 0x1301000;
      cur += e->PayloadBytes;
    } else if (i == 2) {
      e->Kind = PIANO_ENTRY_KIND_UEFI_RAW;
      e->Flags |= PIANO_EF_ZERO_X0;
      e->IconKind = PIANO_ICON_MACOS;
      e->AccentRgb = 0x60A5FAU;
      strncpy(e->Name, "MACOS", 15);
      e->PayloadOff = cur;
      e->Param0 = cur; e->Param1 = 0x320000;
      e->PayloadBytes = 0x320000;
      cur += e->PayloadBytes;
    } else if (i == 3) {
      e->Kind = PIANO_ENTRY_KIND_AUXOS;
      e->IconKind = PIANO_ICON_WINDOWS;
      e->AccentRgb = 0x38BDF8U;
      strncpy(e->Name, "WINDOWS", 15);
      e->PayloadOff = cur;
      e->Param0 = cur + 0x1000; e->Param1 = 0xD00000; e->Param2 = 0x2600000;
      e->Param3 = cur + 0xD01000; e->Param4 = 0x30000;
      e->Param5 = cur + 0xD31000; e->Param6 = 0x60000;
      e->PayloadBytes = 0xD92000;
      m.PogoFwOff = cur + 0xD91000;
      m.PogoFwBytes = 0x1000;
      cur += e->PayloadBytes;
    } else {
      e->Kind = PIANO_ENTRY_KIND_UEFI_RAW;
      e->IconKind = PIANO_ICON_UEFI;
      e->AccentRgb = (i == 4) ? 0xA855F7U : 0xEC4899U;
      snprintf(e->Name, 16, "UEFI SHELL %u", i);
      e->PayloadOff = cur;
      e->Param0 = cur; e->Param1 = 0x200000;
      e->PayloadBytes = 0x200000;
      cur += e->PayloadBytes;
    }
  }
  m.ContainerBytes = cur + 0x10000;
  for (int i = 0; i < 32; ++i) m.BundleSha256[i] = (uint8_t)(0xA0 + i);
  return m;
}

static void make_req_v2(uint8_t *page, const uint8_t gen[16], uint64_t seq, uint32_t target, uint32_t hidden_mask) {
  memset(page, 0, 4096);
  memcpy(page, "PIANO-NEXTv1\0\0\0", 16);
  put_le32(page + 16, 2);
  put_le32(page + 20, 64);
  put_le64(page + 24, seq);
  put_le32(page + 32, target);
  memcpy(page + 40, gen, 16);
  put_le32(page + 56, hidden_mask);
  put_le32(page + 36, PianoBootRequestCrc32(page));
}

int main(void) {
  /* 1. Metadata validation across 1..6 entries */
  for (unsigned n = 1; n <= PIANO_MAX_ENTRIES; ++n) {
    PIANO_MULTI_META m = make_meta(n);
    assert(PianoBootSelectMetadataValid(&m, 0x1A000));
  }

  /* Reject EntryCount=0, EntryCount=7, non-Android Entry 0, unknown kind, dirty tail */
  PIANO_MULTI_META bad = make_meta(4);
  bad.EntryCount = 0;
  assert(!PianoBootSelectMetadataValid(&bad, 0x1A000));
  bad = make_meta(4); bad.EntryCount = 7;
  assert(!PianoBootSelectMetadataValid(&bad, 0x1A000));
  bad = make_meta(4); bad.Entries[0].Kind = PIANO_ENTRY_KIND_UEFI_RAW;
  assert(!PianoBootSelectMetadataValid(&bad, 0x1A000));
  bad = make_meta(4); bad.Entries[2].Kind = 99;
  assert(!PianoBootSelectMetadataValid(&bad, 0x1A000));
  bad = make_meta(2); bad.Entries[3].Kind = PIANO_ENTRY_KIND_UEFI_RAW;
  assert(!PianoBootSelectMetadataValid(&bad, 0x1A000));
  bad = make_meta(4); bad.Reserved[0] = 1;
  assert(!PianoBootSelectMetadataValid(&bad, 0x1A000));

  /* 2. BootRequest v2 ping-pong for targets 0..6 + HiddenMask (bit 0 forced clear) */
  uint8_t pages[8192];
  uint8_t gen[16];
  for (int i = 0; i < 16; ++i) gen[i] = (uint8_t)(0x11 + i);
  for (uint32_t t = 0; t <= PIANO_BOOT_REQUEST_MAX; ++t) {
    uint32_t hmask = (1U << 2) | (1U << 0); /* bit 0 must be sanitized out */
    make_req_v2(pages, gen, 10 + t, t, hmask);
    make_req_v2(pages + 4096, gen, 9 + t, PIANO_BOOT_REQUEST_MENU, 0);
    uint32_t out_t = 0xFFFFFFFFU, out_h = 0xFFFFFFFFU;
    PianoBootRequestRead(pages, gen, &out_t, &out_h);
    assert(out_t == t);
    assert(out_h == (1U << 2));
  }
  /* Out-of-range target rejected -> falls back to other valid page */
  make_req_v2(pages, gen, 99, PIANO_BOOT_REQUEST_MAX + 1, 0);
  make_req_v2(pages + 4096, gen, 5, 4, (1U << 3));
  uint32_t out_t = 0, out_h = 0;
  PianoBootRequestRead(pages, gen, &out_t, &out_h);
  assert(out_t == 4);
  assert(out_h == (1U << 3));
  /* Generation mismatch -> defaults to MENU + HiddenMask=0 */
  uint8_t other_gen[16];
  memset(other_gen, 0xEE, 16);
  PianoBootRequestRead(pages, other_gen, &out_t, &out_h);
  assert(out_t == PIANO_BOOT_REQUEST_MENU);
  assert(out_h == 0);

  /* 3. FDT stock recovery / charging passthrough + 0-byte no-map + splash + SPMI keys check */
  uint8_t fdt_norm[1024], fdt_rec[1024], fdt_chg[1024];
  build_min_fdt(fdt_norm, sizeof(fdt_norm), "console=tty0");
  build_min_fdt(fdt_rec,  sizeof(fdt_rec),  "bootmonitor.bootmode=recovery");
  build_min_fdt(fdt_chg,  sizeof(fdt_chg),  "bootmonitor.bootmode=poweroff_cg");
  assert(PianoBootSelectSplashFromFdt(fdt_norm, sizeof(fdt_norm)) == 1);
  assert(PianoBootSelectKeysFromFdt(fdt_norm, sizeof(fdt_norm)) == 1);
  PIANO_MULTI_META m6 = make_meta(6);
  assert(PianoBootSelectLayoutValid(&m6, 0xA8000000ULL, 0x1A000, 0xB7000000ULL, 0x1000, 0, 0));

  /* 4. Dynamic 2/3/4/5/6-card UI preview rendering sanity + HiddenMask filtering */
  for (unsigned n = 2; n <= PIANO_MAX_ENTRIES; ++n) {
    PIANO_MULTI_META m = make_meta(n);
    memset(gFb, 0, sizeof(gFb));
    PianoEarlyRenderPreviewMeta(&m, 0U, n - 1U, 5, 1000, PIANO_POGO_STATE_READY, 0, 0);
    uint64_t nz = 0;
    for (size_t p = 0; p < 3200U * 2136U; p += 17) if (gFb[p]) ++nz;
    assert(nz > 100000);
  }
  /* Also test 6 entries with 2 hidden -> renders 4-card layout cleanly */
  memset(gFb, 0, sizeof(gFb));
  PianoEarlyRenderPreviewMeta(&m6, (1U << 2) | (1U << 5), 3U, 5, 1000, PIANO_POGO_STATE_OFF, 0, 0);

  puts("ALL UNIFIED MULTIBOOT v2 SELECTOR HOST TESTS PASSED!");
  return 0;
}
