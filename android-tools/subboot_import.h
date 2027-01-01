/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* SunUEFI helpers shared by the importer and the BOOT migrator.
 *  - SUNUEFI-APPv1 header + SHA-256 verification
 *  - SUNUEFI-SPLITv1 descriptor lookup inside an official 96 MiB combined boot.img,
 *    returning the BootShim + PianoUEFI FD + SUNUEFI-APPv1 extents (Android kernel
 *    and SUNUEFI-RSTRv1 catalog are not required for import). */
#ifndef PIANO_SUBBOOT_IMPORT_H
#define PIANO_SUBBOOT_IMPORT_H
#include "sha256.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SB_PAGE     4096u
#define SB_FD_SIZE  0x300000u /* 3 MiB standard PianoUEFI FD */

static uint32_t sb_le32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint64_t sb_le64(const uint8_t *p) { return sb_le32(p) | ((uint64_t)sb_le32(p + 4) << 32); }

static int sb_find_bytes(const uint8_t *hay, size_t hlen, const void *needle, size_t nlen, size_t *off_out) {
  if (!needle || !nlen || nlen > hlen) return 0;
  const uint8_t *nd = (const uint8_t *)needle;
  for (size_t i = 0; i + nlen <= hlen; ++i) {
    if (hay[i] == nd[0] && !memcmp(hay + i, nd, nlen)) {
      if (off_out) *off_out = i;
      return 1;
    }
  }
  return 0;
}

/* Exact SUNUEFI-APPv1 blob: 64-byte header + body (len == 64 + body), body SHA-256 verified. */
static int sb_verify_sunuefi_app(const uint8_t *app, size_t len) {
  if (!app || len < 128u || memcmp(app, "SUNUEFI-APPv1\0\0", 16)) return 0;
  uint32_t ver = sb_le32(app + 16), hsz = sb_le32(app + 20);
  uint64_t body = sb_le64(app + 24);
  /* Overflow-safe: never evaluate 64 + body before bounding body. */
  if (ver != 1u || hsz != 64u || body < 64u || body > (uint64_t)len - 64u || body != (uint64_t)len - 64u) return 0;
  uint8_t h[32];
  piano_sha256(app + 64u, (size_t)body, h);
  return !memcmp(h, app + 32u, 32u);
}

/* SUNUEFI-APPv1 stored at the start of a zero-padded region (e.g. a fastboot ramdisk).
 * Returns the exact APPv1 length (64 + body) or 0 when invalid or the padding is non-zero. */
static size_t sb_app_in_region(const uint8_t *r, size_t rlen) {
  if (!r || rlen < 128u || memcmp(r, "SUNUEFI-APPv1\0\0", 16)) return 0;
  uint64_t body = sb_le64(r + 24);
  if (body < 64u || body > (uint64_t)rlen - 64u) return 0;
  size_t n = (size_t)(64u + body);
  for (size_t i = n; i < rlen; ++i) if (r[i]) return 0;
  return sb_verify_sunuefi_app(r, n) ? n : 0;
}

/* Extents of the SunUEFI payload inside an official combined boot.img
 * (offsets are relative to the start of the image). */
struct sunuefi_split_result {
  int valid;
  size_t shim_off, fd_off, app_off;
  uint64_t shim_bytes, fd_bytes, app_bytes;
  char error[160];
};

static struct sunuefi_split_result inspect_sunuefi_split(const uint8_t *buf, size_t len) {
  struct sunuefi_split_result r;
  memset(&r, 0, sizeof(r));
  if (!buf || len < 2u * SB_PAGE || memcmp(buf, "ANDROID!", 8)) {
    snprintf(r.error, sizeof(r.error), "not an ANDROID! boot image");
    return r;
  }
  uint32_t kbytes = sb_le32(buf + 8);
  if (kbytes >= 2u * SB_PAGE && SB_PAGE + (uint64_t)kbytes <= len) {
    const uint8_t *k = buf + SB_PAGE;
    uint32_t b = sb_le32(k + 4);
    if ((b >> 26) == 5u) {
      int64_t disp = (int64_t)(b & 0x3ffffffu);
      if (disp & 0x2000000u) disp -= 0x4000000u;
      int64_t sel = 4 + disp * 4;
      if (sel >= (int64_t)(2u * SB_PAGE) && (uint64_t)sel < kbytes) {
        size_t scan = (size_t)((kbytes - (uint64_t)sel) < 131072u ? (kbytes - (uint64_t)sel) : 131072u);
        for (size_t i = 0; i + 128u <= scan; i += 4u) {
          const uint8_t *m = k + sel + i;
          if (memcmp(m, "SUNUEFI-SPLITv1", 16) || sb_le32(m + 16) != 1u || sb_le32(m + 20) != 128u) continue;
          uint64_t soff = sb_le64(m + 48), sbytes = sb_le64(m + 56), fbytes = sb_le64(m + 64);
          uint64_t aoff = sb_le64(m + 72), abytes = sb_le64(m + 80);
          if (sbytes >= 64u && sbytes <= SB_PAGE && fbytes >= 0x10000u &&
              soff <= kbytes && sbytes <= kbytes - soff && fbytes <= kbytes - soff - sbytes &&
              aoff <= kbytes && abytes <= kbytes - aoff &&
              sb_verify_sunuefi_app(k + aoff, (size_t)abytes)) {
            r.valid = 1;
            r.shim_off = SB_PAGE + (size_t)soff; r.shim_bytes = sbytes;
            r.fd_off = SB_PAGE + (size_t)(soff + sbytes); r.fd_bytes = fbytes;
            r.app_off = SB_PAGE + (size_t)aoff; r.app_bytes = abytes;
            return r;
          }
          snprintf(r.error, sizeof(r.error), "SUNUEFI-SPLITv1 extents or SUNUEFI-APPv1 integrity invalid");
          return r;
        }
      }
    }
  }
  snprintf(r.error, sizeof(r.error), "ANDROID! boot.img does not contain a SUNUEFI-SPLITv1 descriptor");
  return r;
}

#endif
