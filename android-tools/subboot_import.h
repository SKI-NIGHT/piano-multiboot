/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Native on-device Linux (SunUEFI) and macOS (UniXNU) sub-boot validators & container converters.
 * Linux accepts: PIANO-LINUXv1 (.bin), SUNUEFI-APPv1 (app.bin), 3 MiB UEFI FD (fd.bin),
 *                or 96 MiB ANDROID! boot.img containing SUNUEFI-SPLITv1 / PIANO-MULTIv1.
 * macOS accepts: PIANO-MACOSv1 (.bin), raw UniXNU BootShim+FD+DTB (.bin/.fd),
 *                or 96 MiB ANDROID! boot.img containing SUNUEFI-MACOSv1 / PIANO-MULTIv1. */
#ifndef PIANO_SUBBOOT_IMPORT_H
#define PIANO_SUBBOOT_IMPORT_H
#include "sha256.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SB_PAGE     4096u
#define SB_HDR_SIZE 160u
#define SB_FD_SIZE  0x300000u /* 3 MiB standard PianoUEFI FD */

static uint32_t sb_le32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint64_t sb_le64(const uint8_t *p) { return sb_le32(p) | ((uint64_t)sb_le32(p + 4) << 32); }
static void sb_put32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void sb_put64(uint8_t *p, uint64_t v) { sb_put32(p, (uint32_t)v); sb_put32(p + 4, (uint32_t)(v >> 32)); }
static size_t sb_align(size_t n, size_t u) { return (n + u - 1u) & ~(u - 1u); }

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

static int sb_verify_sunuefi_app(const uint8_t *app, size_t len) {
  if (len < 64u || memcmp(app, "SUNUEFI-APPv1\0\0", 16)) return 0;
  uint32_t ver = sb_le32(app + 16), hsz = sb_le32(app + 20);
  uint64_t body = sb_le64(app + 24);
  if (ver != 1u || hsz != 64u || 64u + body != len) return 0;
  uint8_t h[32];
  piano_sha256(app + 64u, (size_t)body, h);
  return !memcmp(h, app + 32u, 32u);
}

/* ============================================================================
 * Linux / SunUEFI sub-boot inspection & conversion -> PIANO-LINUXv1
 * ============================================================================ */
struct linux_inspect_result {
  int valid;
  char kind[32]; /* prepacked_linux | sunuefi_app | uefi_fd | sunuefi_boot_img */
  int needs_base;
  uint64_t shim_bytes;
  uint64_t fd_bytes;
  uint64_t app_bytes;
  uint64_t pogo_bytes;
  size_t shim_off, fd_off, app_off, pogo_off;
  char error[160];
};

static struct linux_inspect_result inspect_linux_buffer(const uint8_t *buf, size_t len) {
  struct linux_inspect_result r;
  memset(&r, 0, sizeof(r));
  if (!buf || len < 64u) {
    snprintf(r.error, sizeof(r.error), "file too small");
    return r;
  }

  /* 1. Pre-packed PIANO-LINUXv1 container */
  if (len >= SB_PAGE + 64u && !memcmp(buf, "PIANO-LINUXv1\0\0", 16)) {
    uint32_t ver = sb_le32(buf + 16), hsz = sb_le32(buf + 20);
    uint64_t tot = sb_le64(buf + 24);
    uint64_t soff = sb_le64(buf + 32), sbytes = sb_le64(buf + 40), fbytes = sb_le64(buf + 48);
    uint64_t aoff = sb_le64(buf + 56), abytes = sb_le64(buf + 64);
    uint64_t poff = sb_le64(buf + 72), pbytes = sb_le64(buf + 80);
    if (ver != 1u || hsz != SB_HDR_SIZE || tot != len ||
        soff < SB_PAGE || soff + sbytes + fbytes > len ||
        aoff < SB_PAGE || aoff + abytes > len ||
        (pbytes && (poff < SB_PAGE || poff + pbytes > len))) {
      snprintf(r.error, sizeof(r.error), "corrupt PIANO-LINUXv1 header or extents");
      return r;
    }
    uint8_t sha[32];
    piano_sha256(buf + SB_PAGE, len - SB_PAGE, sha);
    if (memcmp(sha, buf + 112, 32)) {
      snprintf(r.error, sizeof(r.error), "PIANO-LINUXv1 payload SHA-256 mismatch");
      return r;
    }
    if (!sb_verify_sunuefi_app(buf + aoff, (size_t)abytes)) {
      snprintf(r.error, sizeof(r.error), "embedded SUNUEFI-APPv1 failed integrity check");
      return r;
    }
    r.valid = 1;
    snprintf(r.kind, sizeof(r.kind), "prepacked_linux");
    r.shim_off = (size_t)soff; r.shim_bytes = sbytes;
    r.fd_off = (size_t)(soff + sbytes); r.fd_bytes = fbytes;
    r.app_off = (size_t)aoff; r.app_bytes = abytes;
    r.pogo_off = (size_t)poff; r.pogo_bytes = pbytes;
    return r;
  }

  /* 2. Standalone SUNUEFI-APPv1 (app.bin) */
  if (!memcmp(buf, "SUNUEFI-APPv1\0\0", 16)) {
    if (!sb_verify_sunuefi_app(buf, len)) {
      snprintf(r.error, sizeof(r.error), "invalid SUNUEFI-APPv1 header or SHA-256");
      return r;
    }
    r.valid = 1;
    r.needs_base = 1;
    snprintf(r.kind, sizeof(r.kind), "sunuefi_app");
    r.app_off = 0; r.app_bytes = len;
    return r;
  }

  /* 3. Standalone 3 MiB PianoUEFI FD (fd.bin) */
  if (len == SB_FD_SIZE) {
    size_t fvh_off = 0;
    if (sb_find_bytes(buf, 65536u, "_FVH", 4u, &fvh_off)) {
      r.valid = 1;
      r.needs_base = 1;
      snprintf(r.kind, sizeof(r.kind), "uefi_fd");
      r.fd_off = 0; r.fd_bytes = len;
      return r;
    }
  }

  /* 4. 96 MiB ANDROID! boot.img carrying PIANO-MULTIv1 or SUNUEFI-SPLITv1 */
  if (len >= 2u * SB_PAGE && !memcmp(buf, "ANDROID!", 8)) {
    uint32_t kbytes = sb_le32(buf + 8);
    if (kbytes >= 2u * SB_PAGE && SB_PAGE + kbytes <= len) {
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
            if (i + 256u <= scan && !memcmp(m, "PIANO-MULTIv1\0\0", 16) && sb_le32(m + 16) == 1u) {
              uint32_t pmask = sb_le32(m + 48);
              if (!(pmask & 2u)) {
                snprintf(r.error, sizeof(r.error), "PIANO-MULTIv1 boot.img does not contain Linux/SunUEFI");
                return r;
              }
              uint64_t soff = sb_le64(m + 64), sbytes = sb_le64(m + 72), fbytes = sb_le64(m + 80);
              uint64_t aoff = sb_le64(m + 88), abytes = sb_le64(m + 96);
              if (soff + sbytes + fbytes <= kbytes && aoff + abytes <= kbytes &&
                  sb_verify_sunuefi_app(k + aoff, (size_t)abytes)) {
                r.valid = 1;
                snprintf(r.kind, sizeof(r.kind), "sunuefi_boot_img");
                r.shim_off = SB_PAGE + (size_t)soff; r.shim_bytes = sbytes;
                r.fd_off = SB_PAGE + (size_t)(soff + sbytes); r.fd_bytes = fbytes;
                r.app_off = SB_PAGE + (size_t)aoff; r.app_bytes = abytes;
                return r;
              }
            }
            if (!memcmp(m, "SUNUEFI-SPLITv1", 16) && sb_le32(m + 16) == 1u && sb_le32(m + 20) == 128u) {
              uint64_t soff = sb_le64(m + 48), sbytes = sb_le64(m + 56), fbytes = sb_le64(m + 64);
              uint64_t aoff = sb_le64(m + 72), abytes = sb_le64(m + 80);
              if (soff + sbytes + fbytes <= kbytes && aoff + abytes <= kbytes &&
                  sb_verify_sunuefi_app(k + aoff, (size_t)abytes)) {
                r.valid = 1;
                snprintf(r.kind, sizeof(r.kind), "sunuefi_boot_img");
                r.shim_off = SB_PAGE + (size_t)soff; r.shim_bytes = sbytes;
                r.fd_off = SB_PAGE + (size_t)(soff + sbytes); r.fd_bytes = fbytes;
                r.app_off = SB_PAGE + (size_t)aoff; r.app_bytes = abytes;
                return r;
              }
            }
          }
        }
      }
    }
    snprintf(r.error, sizeof(r.error), "ANDROID! boot.img lacks embedded Linux/SunUEFI payload");
    return r;
  }

  snprintf(r.error, sizeof(r.error), "unsupported Linux file (expected linux.bin, fd.bin, app.bin, or SunUEFI boot.img)");
  return r;
}

static __attribute__((unused)) int build_linux_from_file(const uint8_t *raw, size_t raw_len,
                                 const uint8_t *base_linux, size_t base_len,
                                 const uint8_t *pogo_lz4, size_t pogo_len,
                                 uint8_t **out_buf, size_t *out_len,
                                 struct linux_inspect_result *info_out) {
  struct linux_inspect_result r = inspect_linux_buffer(raw, raw_len);
  if (!r.valid) {
    if (info_out) *info_out = r;
    return -1;
  }

  const uint8_t *shim_p = NULL, *fd_p = NULL, *app_p = NULL, *pogo_p = pogo_lz4;
  size_t shim_n = 0, fd_n = 0, app_n = 0, pogo_n = pogo_len;

  if (!strcmp(r.kind, "prepacked_linux")) {
    shim_p = raw + r.shim_off; shim_n = (size_t)r.shim_bytes;
    fd_p   = raw + r.fd_off;   fd_n   = (size_t)r.fd_bytes;
    app_p  = raw + r.app_off;  app_n  = (size_t)r.app_bytes;
    if (r.pogo_bytes) { pogo_p = raw + r.pogo_off; pogo_n = (size_t)r.pogo_bytes; }
  } else if (!strcmp(r.kind, "sunuefi_boot_img")) {
    shim_p = raw + r.shim_off; shim_n = (size_t)r.shim_bytes;
    fd_p   = raw + r.fd_off;   fd_n   = (size_t)r.fd_bytes;
    app_p  = raw + r.app_off;  app_n  = (size_t)r.app_bytes;
  } else {
    /* sunuefi_app or uefi_fd -> merge with base PIANO-LINUXv1 */
    struct linux_inspect_result b = inspect_linux_buffer(base_linux, base_len);
    if (!b.valid || strcmp(b.kind, "prepacked_linux")) {
      snprintf(r.error, sizeof(r.error), "partial Linux update (%s) requires valid built-in linux.bin base", r.kind);
      r.valid = 0;
      if (info_out) *info_out = r;
      return -1;
    }
    shim_p = base_linux + b.shim_off; shim_n = (size_t)b.shim_bytes;
    fd_p   = base_linux + b.fd_off;   fd_n   = (size_t)b.fd_bytes;
    app_p  = base_linux + b.app_off;  app_n  = (size_t)b.app_bytes;
    if (!pogo_p && b.pogo_bytes) { pogo_p = base_linux + b.pogo_off; pogo_n = (size_t)b.pogo_bytes; }
    if (!strcmp(r.kind, "sunuefi_app")) { app_p = raw; app_n = raw_len; }
    else if (!strcmp(r.kind, "uefi_fd")) { fd_p = raw; fd_n = raw_len; }
  }

  size_t shim_off = SB_PAGE;
  size_t app_off = sb_align(shim_off + shim_n + fd_n, SB_PAGE);
  size_t pogo_off = pogo_n ? sb_align(app_off + app_n, SB_PAGE) : 0u;
  size_t total = pogo_n ? sb_align(pogo_off + pogo_n, SB_PAGE) : sb_align(app_off + app_n, SB_PAGE);

  uint8_t *buf = calloc(1, total);
  if (!buf) {
    snprintf(r.error, sizeof(r.error), "out of memory");
    r.valid = 0;
    if (info_out) *info_out = r;
    return -1;
  }
  memcpy(buf + shim_off, shim_p, shim_n);
  memcpy(buf + shim_off + shim_n, fd_p, fd_n);
  memcpy(buf + app_off, app_p, app_n);
  if (pogo_n) memcpy(buf + pogo_off, pogo_p, pogo_n);

  uint8_t payload_sha[32];
  piano_sha256(buf + SB_PAGE, total - SB_PAGE, payload_sha);
  memcpy(buf, "PIANO-LINUXv1\0\0", 16);
  sb_put32(buf + 16, 1u);
  sb_put32(buf + 20, SB_HDR_SIZE);
  sb_put64(buf + 24, total);
  sb_put64(buf + 32, shim_off);
  sb_put64(buf + 40, shim_n);
  sb_put64(buf + 48, fd_n);
  sb_put64(buf + 56, app_off);
  sb_put64(buf + 64, app_n);
  sb_put64(buf + 72, pogo_off);
  sb_put64(buf + 80, pogo_n);
  memcpy(buf + 112, payload_sha, 32);

  r.shim_bytes = shim_n; r.fd_bytes = fd_n; r.app_bytes = app_n; r.pogo_bytes = pogo_n;
  *out_buf = buf;
  *out_len = total;
  if (info_out) *info_out = r;
  return 0;
}

/* ============================================================================
 * macOS / UniXNU sub-boot inspection & conversion -> PIANO-MACOSv1
 * ============================================================================ */
struct macos_inspect_result {
  int valid;
  char kind[32]; /* prepacked_macos | unixnu_fd | multiboot_boot_img */
  uint64_t payload_bytes;
  size_t payload_off;
  int has_fvh;
  int has_fdt;
  char error[160];
};

static int sb_check_unixnu_payload(const uint8_t *p, size_t len, int *has_fvh, int *has_fdt) {
  if (len < 0x100000u || len > 0x1000000u) return 0;
  size_t fvh_off = 0, fdt_off = 0;
  int fvh = sb_find_bytes(p, len < 65536u ? len : 65536u, "_FVH", 4u, &fvh_off);
  int fdt = sb_find_bytes(p, len, "\xd0\x0d\xfe\xed", 4u, &fdt_off);
  if (has_fvh) *has_fvh = fvh;
  if (has_fdt) *has_fdt = fdt;
  /* Require UEFI FV signature inside first 64 KiB and non-zero entry */
  return fvh && (sb_le32(p) != 0u || sb_le32(p + 4) != 0u);
}

static struct macos_inspect_result inspect_macos_buffer(const uint8_t *buf, size_t len) {
  struct macos_inspect_result r;
  memset(&r, 0, sizeof(r));
  if (!buf || len < 4096u) {
    snprintf(r.error, sizeof(r.error), "file too small");
    return r;
  }

  /* 1. Pre-packed PIANO-MACOSv1 */
  if (len >= SB_PAGE + 64u && !memcmp(buf, "PIANO-MACOSv1\0\0", 16)) {
    uint32_t ver = sb_le32(buf + 16), hsz = sb_le32(buf + 20);
    uint64_t tot = sb_le64(buf + 24), poff = sb_le64(buf + 32), pbytes = sb_le64(buf + 40);
    if (ver != 1u || hsz != SB_HDR_SIZE || tot != len || poff < SB_PAGE || poff + pbytes > len) {
      snprintf(r.error, sizeof(r.error), "corrupt PIANO-MACOSv1 header");
      return r;
    }
    uint8_t sha[32];
    piano_sha256(buf + SB_PAGE, len - SB_PAGE, sha);
    if (memcmp(sha, buf + 112, 32)) {
      snprintf(r.error, sizeof(r.error), "PIANO-MACOSv1 payload SHA-256 mismatch");
      return r;
    }
    if (!sb_check_unixnu_payload(buf + poff, (size_t)pbytes, &r.has_fvh, &r.has_fdt)) {
      snprintf(r.error, sizeof(r.error), "embedded macOS payload missing UEFI _FVH signature");
      return r;
    }
    r.valid = 1;
    snprintf(r.kind, sizeof(r.kind), "prepacked_macos");
    r.payload_off = (size_t)poff; r.payload_bytes = pbytes;
    return r;
  }

  /* 2. 96 MiB ANDROID! boot.img carrying PIANO-MULTIv1 or SUNUEFI-MACOSv1 */
  if (len >= 2u * SB_PAGE && !memcmp(buf, "ANDROID!", 8)) {
    uint32_t kbytes = sb_le32(buf + 8);
    if (kbytes >= 2u * SB_PAGE && SB_PAGE + kbytes <= len) {
      const uint8_t *k = buf + SB_PAGE;
      uint32_t b = sb_le32(k + 4);
      if ((b >> 26) == 5u) {
        int64_t disp = (int64_t)(b & 0x3ffffffu);
        if (disp & 0x2000000u) disp -= 0x4000000u;
        int64_t sel = 4 + disp * 4;
        if (sel >= (int64_t)(2u * SB_PAGE) && (uint64_t)sel < kbytes) {
          size_t scan = (size_t)((kbytes - (uint64_t)sel) < 131072u ? (kbytes - (uint64_t)sel) : 131072u);
          for (size_t i = 0; i + 32u <= scan; i += 4u) {
            const uint8_t *m = k + sel + i;
            if (i + 256u <= scan && !memcmp(m, "PIANO-MULTIv1\0\0", 16) && sb_le32(m + 16) == 1u) {
              uint32_t pmask = sb_le32(m + 48);
              if (!(pmask & 4u)) {
                snprintf(r.error, sizeof(r.error), "PIANO-MULTIv1 boot.img does not contain macOS/UniXNU");
                return r;
              }
              uint64_t moff = sb_le64(m + 104), mbytes = sb_le64(m + 112);
              if (moff + mbytes <= kbytes &&
                  sb_check_unixnu_payload(k + moff, (size_t)mbytes, &r.has_fvh, &r.has_fdt)) {
                r.valid = 1;
                snprintf(r.kind, sizeof(r.kind), "multiboot_boot_img");
                r.payload_off = SB_PAGE + (size_t)moff; r.payload_bytes = mbytes;
                return r;
              }
            }
            if (!memcmp(m, "SUNUEFI-MACOSv1", 16)) {
              uint64_t moff = sb_le64(m + 16), mbytes = sb_le64(m + 24);
              if (moff + mbytes <= kbytes &&
                  sb_check_unixnu_payload(k + moff, (size_t)mbytes, &r.has_fvh, &r.has_fdt)) {
                r.valid = 1;
                snprintf(r.kind, sizeof(r.kind), "multiboot_boot_img");
                r.payload_off = SB_PAGE + (size_t)moff; r.payload_bytes = mbytes;
                return r;
              }
            }
          }
        }
      }
    }
    snprintf(r.error, sizeof(r.error), "ANDROID! boot.img lacks embedded macOS/UniXNU payload");
    return r;
  }

  /* 3. Raw UniXNU BootShim + bundled FD + DTB (unixnu-kernel-field*.bin) */
  if (sb_check_unixnu_payload(buf, len, &r.has_fvh, &r.has_fdt)) {
    if (!r.has_fdt) {
      snprintf(r.error, sizeof(r.error), "raw UniXNU FD missing appended DTB (0xD00DFEED); pass unixnu-kernel-field*.bin");
      return r;
    }
    r.valid = 1;
    snprintf(r.kind, sizeof(r.kind), "unixnu_fd");
    r.payload_off = 0; r.payload_bytes = len;
    return r;
  }

  snprintf(r.error, sizeof(r.error), "unsupported macOS file (expected macos.bin, unixnu-kernel-field*.bin, or MultiBoot boot.img)");
  return r;
}

static __attribute__((unused)) int build_macos_from_file(const uint8_t *raw, size_t raw_len,
                                 uint8_t **out_buf, size_t *out_len,
                                 struct macos_inspect_result *info_out) {
  struct macos_inspect_result r = inspect_macos_buffer(raw, raw_len);
  if (!r.valid) {
    if (info_out) *info_out = r;
    return -1;
  }
  const uint8_t *pay = raw + r.payload_off;
  size_t pay_n = (size_t)r.payload_bytes;
  size_t total = sb_align(SB_PAGE + pay_n, SB_PAGE);
  uint8_t *buf = calloc(1, total);
  if (!buf) {
    snprintf(r.error, sizeof(r.error), "out of memory");
    r.valid = 0;
    if (info_out) *info_out = r;
    return -1;
  }
  memcpy(buf + SB_PAGE, pay, pay_n);
  uint8_t payload_sha[32];
  piano_sha256(buf + SB_PAGE, total - SB_PAGE, payload_sha);
  memcpy(buf, "PIANO-MACOSv1\0\0", 16);
  sb_put32(buf + 16, 1u);
  sb_put32(buf + 20, SB_HDR_SIZE);
  sb_put64(buf + 24, total);
  sb_put64(buf + 32, SB_PAGE);
  sb_put64(buf + 40, pay_n);
  memcpy(buf + 112, payload_sha, 32);

  *out_buf = buf;
  *out_len = total;
  if (info_out) *info_out = r;
  return 0;
}

#endif
