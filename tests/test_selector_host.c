/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Host unit tests for unified Entry-Table MultiBoot v2 selector (1..6 OS + HiddenMask) */
#define PIANO_HOST_TEST 1
#define PIANO_HOST_FRAME_PTR 1
#include "BootSelect.h"
#include "BootRequest.h"
#include "EarlyKeys.h"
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
extern void PianoEarlyRenderPowerHoldPreview(unsigned Permille, int Done);
extern void PianoEarlyRestorePowerHoldPreview(void);

static void put_be32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}
static void put_le32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void put_le64(uint8_t *p, uint64_t v) { put_le32(p, (uint32_t)v); put_le32(p + 4, (uint32_t)(v >> 32)); }

static void build_min_fdt_initrd(uint8_t *buf, size_t cap, const char *bootargs,
                                 uint64_t initrd_start, uint64_t initrd_end) {
  memset(buf, 0, cap);
  uint8_t strs[256];
  size_t s_boot = 0; memcpy(strs + s_boot, "bootargs", 9);
  size_t s_nomap = 9; memcpy(strs + s_nomap, "no-map", 7);
  size_t s_reg = 16; memcpy(strs + s_reg, "reg", 4);
  size_t s_ee = 20; memcpy(strs + s_ee, "qcom,ee", 8);
  size_t s_bus = 28; memcpy(strs + s_bus, "qcom,bus-id", 12);
  size_t s_ist = 40; memcpy(strs + s_ist, "linux,initrd-start", 19);
  size_t s_iend = 59; memcpy(strs + s_iend, "linux,initrd-end", 17);
  uint32_t str_off = 76;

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
  if (initrd_end > initrd_start) {
    put_be32(st + sp, 3); sp += 4; put_be32(st + sp, 8); sp += 4; put_be32(st + sp, (uint32_t)s_ist); sp += 4;
    put_be32(st + sp, (uint32_t)(initrd_start >> 32)); sp += 4; put_be32(st + sp, (uint32_t)initrd_start); sp += 4;
    put_be32(st + sp, 3); sp += 4; put_be32(st + sp, 8); sp += 4; put_be32(st + sp, (uint32_t)s_iend); sp += 4;
    put_be32(st + sp, (uint32_t)(initrd_end >> 32)); sp += 4; put_be32(st + sp, (uint32_t)initrd_end); sp += 4;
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

static void build_min_fdt(uint8_t *buf, size_t cap, const char *bootargs) {
  build_min_fdt_initrd(buf, cap, bootargs, 0, 0);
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

static void make_req_v3(uint8_t *page, const uint8_t gen[16], uint64_t seq, uint32_t target,
                        uint32_t hidden_mask, uint32_t flags) {
  memset(page, 0, 4096);
  memcpy(page, "PIANO-NEXTv1\0\0\0", 16);
  put_le32(page + 16, 3);
  put_le32(page + 20, 64);
  put_le64(page + 24, seq);
  put_le32(page + 32, target);
  memcpy(page + 40, gen, 16);
  put_le32(page + 56, hidden_mask);
  put_le32(page + 60, flags);
  put_le32(page + 36, PianoBootRequestCrc32(page));
}

static uint32_t rd_le32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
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

  /* 2b. BootRequest v3 ping-pong with USB_CHARGER + TIMEOUT_SET flags & validation */
  {
    uint32_t rt = 0, rh = 0, rf = 0;
    make_req_v3(pages, gen, 20, 2, (1U << 3), PIANO_BOOT_REQ_FLAG_USB_CHARGER);
    make_req_v2(pages + 4096, gen, 19, 0, 0);
    PianoBootRequestReadFull(pages, gen, 6, &rt, &rh, &rf);
    assert(rt == 2 && rh == (1U << 3) && rf == PIANO_BOOT_REQ_FLAG_USB_CHARGER);
    assert(PianoBootRequestDefaultEntry(rt, 6) == 1U);
    assert(PianoBootRequestTimeoutSec(rt, rf) == 0U);
    /* Unknown flag bit rejected -> falls back to valid page 1 */
    make_req_v3(pages, gen, 30, 3, 0, 0x80U);
    PianoBootRequestReadFull(pages, gen, 6, &rt, &rh, &rf);
    assert(rt == 0 && rh == 0 && rf == 0);
    assert(PianoBootRequestDefaultEntry(rt, 6) == 0U);
    assert(PianoBootRequestTimeoutSec(rt, rf) == PIANO_BOOT_TIMEOUT_DEFAULT_SEC);

    /* Explicit timeout encoding/decoding (0..60s) + USB_CHARGER preservation */
    unsigned nt = 0;
    uint32_t nf = 0;
    PianoBootRequestNormalize(0U, 5U, 0U, &nt, &nf);
    assert(nt == 0U && nf == 0U);
    PianoBootRequestNormalize(2U, 0U, PIANO_BOOT_REQ_FLAG_USB_CHARGER, &nt, &nf);
    assert(nt == 3U && nf == PIANO_BOOT_REQ_FLAG_USB_CHARGER);
    PianoBootRequestNormalize(2U, 15U, PIANO_BOOT_REQ_FLAG_USB_CHARGER, &nt, &nf);
    assert(nt == 3U && PianoBootRequestFlagsValid(nf));
    assert(PianoBootRequestDefaultEntry(nt, 6) == 2U);
    assert(PianoBootRequestTimeoutSec(nt, nf) == 15U);
    assert((nf & PIANO_BOOT_REQ_FLAG_USB_CHARGER) != 0U);
    make_req_v3(pages, gen, 40, nt, (1U << 1), nf);
    PianoBootRequestReadFull(pages, gen, 6, &rt, &rh, &rf);
    assert(rt == 3U && rh == (1U << 1) && rf == nf);
    assert(PianoBootRequestDefaultEntry(rt, 6) == 2U);
    assert(PianoBootRequestTimeoutSec(rt, rf) == 15U);

    /* Timeout > 60 rejected -> falls back to page 1 (seq 19) */
    make_req_v3(pages, gen, 50, 3, 0, PIANO_BOOT_REQ_FLAG_TIMEOUT_SET | (61U << PIANO_BOOT_REQ_TIMEOUT_SHIFT));
    PianoBootRequestReadFull(pages, gen, 6, &rt, &rh, &rf);
    assert(rt == 0 && rh == 0 && rf == 0);

    /* Non-zero timeout byte without TIMEOUT_SET rejected -> falls back to page 1 */
    make_req_v3(pages, gen, 51, 3, 0, (10U << PIANO_BOOT_REQ_TIMEOUT_SHIFT));
    PianoBootRequestReadFull(pages, gen, 6, &rt, &rh, &rf);
    assert(rt == 0 && rh == 0 && rf == 0);
  }

  /* 3. FDT stock recovery / charging passthrough + cold USB pureason + bootconfig charger injection */
  uint8_t fdt_norm[1024], fdt_rec[1024], fdt_chg[1024];
  build_min_fdt(fdt_norm, sizeof(fdt_norm), "console=tty0 bootinfo.pureason=0x80001");
  build_min_fdt(fdt_rec,  sizeof(fdt_rec),  "bootmonitor.bootmode=recovery bootinfo.pureason=0x40011");
  build_min_fdt(fdt_chg,  sizeof(fdt_chg),  "bootmonitor.bootmode=poweroff_cg bootinfo.pureason=0x80010");
  assert(PianoBootSelectSplashFromFdt(fdt_norm, sizeof(fdt_norm)) == 1);
  assert(PianoBootSelectKeysFromFdt(fdt_norm, sizeof(fdt_norm)) == 1);
  assert(PianoBootSelectColdUsbFromFdt(fdt_norm, sizeof(fdt_norm)) == 0);
  assert(PianoBootSelectColdUsbFromFdt(fdt_rec, sizeof(fdt_rec)) == 0);
  assert(PianoBootSelectColdUsbFromFdt(fdt_chg, sizeof(fdt_chg)) == 1);
  uint8_t fdt_usb_only[1024];
  build_min_fdt(fdt_usb_only, sizeof(fdt_usb_only), "bootinfo.pureason=0x80011 bootmonitor.bootmode=normal");
  assert(PianoBootSelectColdUsbFromFdt(fdt_usb_only, sizeof(fdt_usb_only)) == 0);
  build_min_fdt(fdt_usb_only, sizeof(fdt_usb_only), "bootinfo.pureason=0x80020 bootmonitor.bootmode=normal");
  assert(PianoBootSelectColdUsbFromFdt(fdt_usb_only, sizeof(fdt_usb_only)) == 1);

  /* Test in-place bootconfig charger injection + checksum + FDT initrd-end update */
  {
    uint8_t initrd[512];
    memset(initrd, 0, sizeof(initrd));
    memcpy(initrd, "RAMDISKDATA!", 12);
    const char *bc0 = "androidboot.hardware = \"qcom\"\nandroidboot.slot_suffix = \"_a\"\n";
    uint32_t bc0_len = (uint32_t)strlen(bc0);
    uint32_t bc0_aligned = (bc0_len + 3U) & ~3U;
    memcpy(initrd + 16, bc0, bc0_len);
    uint32_t csum0 = 0;
    for (uint32_t i = 0; i < bc0_aligned; ++i) csum0 += initrd[16 + i];
    put_le32(initrd + 16 + bc0_aligned, bc0_aligned);
    put_le32(initrd + 16 + bc0_aligned + 4, csum0);
    memcpy(initrd + 16 + bc0_aligned + 8, "#BOOTCONFIG\n", 12);
    uint64_t initrd_phys = 0xB5932000ULL;
    uint64_t initrd_sz0 = 16ULL + bc0_aligned + 20ULL;

    uint8_t fdt_bc[1024];
    build_min_fdt_initrd(fdt_bc, sizeof(fdt_bc),
                         "bootinfo.pureason=0x80010 bootmonitor.bootmode=normal",
                         initrd_phys, initrd_phys + initrd_sz0);
    assert(PianoBootSelectColdUsbFromFdt(fdt_bc, sizeof(fdt_bc)) == 1);
    assert(PianoBootSelectInjectChargerInPlace(fdt_bc, sizeof(fdt_bc),
                                               initrd, initrd_phys, sizeof(initrd)) == 1);
    /* Verify updated bootconfig payload, checksum, magic and idempotency */
    const char *needle = "androidboot.mode = \"charger\"\n";
    assert(strstr((const char *)(initrd + 16), needle) != NULL);
    uint32_t expected_text = bc0_len + (uint32_t)strlen(needle);
    uint32_t expected_aligned = (expected_text + 3U) & ~3U;
    assert(rd_le32(initrd + 16 + expected_aligned) == expected_aligned);
    uint32_t csum1 = 0;
    for (uint32_t i = 0; i < expected_aligned; ++i) csum1 += initrd[16 + i];
    assert(rd_le32(initrd + 16 + expected_aligned + 4) == csum1);
    assert(memcmp(initrd + 16 + expected_aligned + 8, "#BOOTCONFIG\n", 12) == 0);
    /* Second call is idempotent (already has androidboot.mode) */
    assert(PianoBootSelectInjectChargerInPlace(fdt_bc, sizeof(fdt_bc),
                                               initrd, initrd_phys, sizeof(initrd)) == 1);
    assert(rd_le32(initrd + 16 + expected_aligned) == expected_aligned);
    /* Insufficient capacity rejected cleanly without corrupting FDT */
    build_min_fdt_initrd(fdt_bc, sizeof(fdt_bc),
                         "bootinfo.pureason=0x80010 bootmonitor.bootmode=normal",
                         initrd_phys, initrd_phys + initrd_sz0);
    memset(initrd + 16, 0, sizeof(initrd) - 16);
    memcpy(initrd + 16, bc0, bc0_len);
    put_le32(initrd + 16 + bc0_aligned, bc0_aligned);
    put_le32(initrd + 16 + bc0_aligned + 4, csum0);
    memcpy(initrd + 16 + bc0_aligned + 8, "#BOOTCONFIG\n", 12);
    assert(PianoBootSelectInjectChargerInPlace(fdt_bc, sizeof(fdt_bc),
                                               initrd, initrd_phys, (size_t)initrd_sz0 + 8U) == 0);
  }
  /* Test all 4 unaligned ramdisk-end offsets (mod 4 = 0, 1, 2, 3), matching Qualcomm ABL's
   * trailer-end 4-byte alignment (e.g. piano vendor_boot where OldSize % 4 == 2). */
  for (unsigned rem = 0; rem < 4U; ++rem) {
    uint8_t initrd[512];
    memset(initrd, 0, sizeof(initrd));
    uint32_t rd_len = 16U + rem;
    for (uint32_t i = 0; i < rd_len; ++i) initrd[i] = (uint8_t)(0x41U + (i & 15U));
    const char *bc0 = "androidboot.hardware = \"qcom\"\nandroidboot.slot_suffix = \"_b\"\n";
    uint32_t bc0_len = (uint32_t)strlen(bc0);
    uint64_t initrd_phys = 0xB592B000ULL;
    uint64_t data_phys = initrd_phys + rd_len;
    uint64_t tr_phys0 = (data_phys + bc0_len + 3ULL) & ~3ULL;
    uint32_t old_sz = (uint32_t)(tr_phys0 - data_phys);
    memcpy(initrd + rd_len, bc0, bc0_len);
    uint32_t csum0 = 0;
    for (uint32_t i = 0; i < old_sz; ++i) csum0 += initrd[rd_len + i];
    put_le32(initrd + rd_len + old_sz, old_sz);
    put_le32(initrd + rd_len + old_sz + 4, csum0);
    memcpy(initrd + rd_len + old_sz + 8, "#BOOTCONFIG\n", 12);
    uint64_t initrd_sz0 = (uint64_t)rd_len + old_sz + 20ULL;
    assert(((initrd_phys + initrd_sz0) & 3ULL) == 0ULL);

    uint8_t fdt_bc[1024];
    build_min_fdt_initrd(fdt_bc, sizeof(fdt_bc),
                         "bootinfo.pureason=0x80010 bootmonitor.bootmode=normal",
                         initrd_phys, initrd_phys + initrd_sz0);
    assert(PianoBootSelectInjectChargerInPlace(fdt_bc, sizeof(fdt_bc),
                                               initrd, initrd_phys, sizeof(initrd)) == 1);
    const char *needle = "androidboot.mode = \"charger\"\n";
    assert(strstr((const char *)(initrd + rd_len), needle) != NULL);
    uint32_t new_text = bc0_len + (uint32_t)strlen(needle);
    uint64_t tr_phys1 = (data_phys + new_text + 3ULL) & ~3ULL;
    uint32_t new_sz = (uint32_t)(tr_phys1 - data_phys);
    assert(((tr_phys1 + 20ULL) & 3ULL) == 0ULL);
    assert(rd_le32(initrd + rd_len + new_sz) == new_sz);
    uint32_t csum1 = 0;
    for (uint32_t i = 0; i < new_sz; ++i) csum1 += initrd[rd_len + i];
    assert(rd_le32(initrd + rd_len + new_sz + 4) == csum1);
    assert(memcmp(initrd + rd_len + new_sz + 8, "#BOOTCONFIG\n", 12) == 0);
    /* Second call remains idempotent */
    assert(PianoBootSelectInjectChargerInPlace(fdt_bc, sizeof(fdt_bc),
                                               initrd, initrd_phys, sizeof(initrd)) == 1);
  }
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
  /* Also test 6 entries with 2 hidden -> renders 4-card layout cleanly with non-zero pixels */
  memset(gFb, 0, sizeof(gFb));
  PianoEarlyRenderPreviewMeta(&m6, (1U << 2) | (1U << 5), 3U, 5, 1000, PIANO_POGO_STATE_OFF, 0, 0);
  {
    uint64_t nz = 0;
    for (size_t p = 0; p < 3200U * 2136U; p += 17) if (gFb[p]) ++nz;
    assert(nz > 100000);
  }

  /* 5. Mac-style power-hold overlay preview rendering + pixel-exact dirty strip restore */
  {
    static uint32_t gSplashRef[3200U * 2136U];
    for (size_t p = 0; p < 3200U * 2136U; ++p) {
      gSplashRef[p] = (uint32_t)(0x102030U + ((p * 2654435761U) & 0x00FFFFFFU));
    }
    memcpy(gFb, gSplashRef, sizeof(gFb));
    PianoEarlyRenderPowerHoldPreview(500U, 0);
    /* Overlay must modify pixels inside the hold strip (Y=1620..1812), leaving outside untouched */
    uint64_t changed50 = 0;
    for (size_t p = 1620U * 3200U; p < 1812U * 3200U; ++p) {
      if (gFb[p] != gSplashRef[p]) ++changed50;
    }
    assert(changed50 > 5000);
    assert(memcmp(gFb, gSplashRef, 1620U * 3200U * sizeof(uint32_t)) == 0);
    assert(memcmp(gFb + 1812U * 3200U, gSplashRef + 1812U * 3200U,
                  (2136U - 1812U) * 3200U * sizeof(uint32_t)) == 0);

    /* Early-release restore must recover the entire framebuffer 100% pixel-exact */
    PianoEarlyRestorePowerHoldPreview();
    assert(memcmp(gFb, gSplashRef, sizeof(gFb)) == 0);

    /* Done (100%) frame must render distinct pixels from 50% frame */
    PianoEarlyRenderPowerHoldPreview(1000U, 1);
    uint64_t changed100 = 0;
    for (size_t p = 1620U * 3200U; p < 1812U * 3200U; ++p) {
      if (gFb[p] != gSplashRef[p]) ++changed100;
    }
    assert(changed100 > changed50);
  }

  /* 6. Pure Power-Hold timing, release debounce & SPMI transient fault state machine */
  {
    const uint64_t deb = 250ULL;
    const uint64_t tot = 1500ULL;
    unsigned pm = 999U;

    /* Normal 0ms -> 249ms silent, 250ms first draw (0 permille), 875ms (500), 1499ms (999), 1500ms confirm */
    PIANO_POWER_HOLD_SM sm = { 0, 0, 0 };
    assert(PianoPowerHoldStep(&sm, 0ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER, &pm) == PIANO_HOLD_SILENT && pm == 0U);
    assert(PianoPowerHoldStep(&sm, 249ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER, &pm) == PIANO_HOLD_SILENT && pm == 0U);
    assert(PianoPowerHoldStep(&sm, 250ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER, &pm) == PIANO_HOLD_DRAW && pm == 0U);
    assert(PianoPowerHoldStep(&sm, 875ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER, &pm) == PIANO_HOLD_DRAW && pm == 500U);
    assert(PianoPowerHoldStep(&sm, 1499ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER, &pm) == PIANO_HOLD_DRAW && pm == 999U);
    assert(PianoPowerHoldStep(&sm, 1500ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER, &pm) == PIANO_HOLD_CONFIRM && pm == 1000U);

    /* Releasing at 235ms (240ms streak=1, 250ms streak=2) MUST stay SILENT (zero 1-frame flash) then ABORT at 260ms */
    sm = (PIANO_POWER_HOLD_SM){ 0, 0, 0 };
    assert(PianoPowerHoldStep(&sm, 240ULL, deb, tot, 1, 0U, &pm) == PIANO_HOLD_SILENT);
    assert(PianoPowerHoldStep(&sm, 250ULL, deb, tot, 1, 0U, &pm) == PIANO_HOLD_SILENT);
    assert(sm.Drawing == 0U);
    assert(PianoPowerHoldStep(&sm, 260ULL, deb, tot, 1, 0U, &pm) == PIANO_HOLD_ABORT);

    /* 1-2 release glitches or combo-key glitches after entering DRAW must NOT abort and must reset streak */
    sm = (PIANO_POWER_HOLD_SM){ 0, 0, 0 };
    assert(PianoPowerHoldStep(&sm, 250ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER, &pm) == PIANO_HOLD_DRAW);
    assert(PianoPowerHoldStep(&sm, 400ULL, deb, tot, 1, 0U, &pm) == PIANO_HOLD_DRAW);
    assert(PianoPowerHoldStep(&sm, 410ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER | PIANO_EARLY_KEY_UP, &pm) == PIANO_HOLD_DRAW);
    assert(PianoPowerHoldStep(&sm, 420ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER, &pm) == PIANO_HOLD_DRAW);
    assert(sm.BadKeyStreak == 0U);
    /* 3 consecutive non-Power-only samples MUST abort */
    assert(PianoPowerHoldStep(&sm, 500ULL, deb, tot, 1, 0U, &pm) == PIANO_HOLD_DRAW);
    assert(PianoPowerHoldStep(&sm, 510ULL, deb, tot, 1, 0U, &pm) == PIANO_HOLD_DRAW);
    assert(PianoPowerHoldStep(&sm, 520ULL, deb, tot, 1, 0U, &pm) == PIANO_HOLD_ABORT);

    /* 1-2 transient SPMI read failures must NOT abort; 3 consecutive failures MUST abort */
    sm = (PIANO_POWER_HOLD_SM){ 0, 0, 0 };
    assert(PianoPowerHoldStep(&sm, 100ULL, deb, tot, 0, 0U, &pm) == PIANO_HOLD_SILENT);
    assert(PianoPowerHoldStep(&sm, 110ULL, deb, tot, 0, 0U, &pm) == PIANO_HOLD_SILENT);
    assert(PianoPowerHoldStep(&sm, 120ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER, &pm) == PIANO_HOLD_SILENT);
    assert(sm.ReadFailStreak == 0U);
    assert(PianoPowerHoldStep(&sm, 250ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER, &pm) == PIANO_HOLD_DRAW);
    assert(PianoPowerHoldStep(&sm, 600ULL, deb, tot, 0, 0U, &pm) == PIANO_HOLD_DRAW);
    assert(PianoPowerHoldStep(&sm, 610ULL, deb, tot, 0, 0U, &pm) == PIANO_HOLD_DRAW);
    assert(PianoPowerHoldStep(&sm, 620ULL, deb, tot, 0, 0U, &pm) == PIANO_HOLD_ABORT);

    /* Reaching 1500ms while releasing or during read failure must NOT confirm */
    sm = (PIANO_POWER_HOLD_SM){ 0, 0, 0 };
    assert(PianoPowerHoldStep(&sm, 250ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER, &pm) == PIANO_HOLD_DRAW);
    assert(PianoPowerHoldStep(&sm, 1500ULL, deb, tot, 1, 0U, &pm) == PIANO_HOLD_DRAW);
    assert(PianoPowerHoldStep(&sm, 1510ULL, deb, tot, 0, 0U, &pm) == PIANO_HOLD_DRAW);
    assert(PianoPowerHoldStep(&sm, 1520ULL, deb, tot, 1, PIANO_EARLY_KEY_POWER, &pm) == PIANO_HOLD_CONFIRM);
  }

  puts("ALL UNIFIED MULTIBOOT v2 SELECTOR HOST TESTS PASSED!");
  return 0;
}
