/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Unified PIANO-UEFIv1 container inspector & importer:
 *   - PIANO-UEFIv1 (.uefi)
 *   - AuxiliaryOS ANDROID! boot.img (-> LZ4 kernel + DTB + initrd)
 *   - Official SunUEFI combined boot.img (SUNUEFI-SPLITv1)
 *   - UEFI image carrying its own BootShim (BootShim + FD [+ DTB]) */
#ifndef PIANO_UEFI_PKG_H
#define PIANO_UEFI_PKG_H

#include "../selector/BootSelect.h"
#include "aux_import.h"
#include "subboot_import.h"
#include "sha256.h"
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define UEFI_PAGE      4096u
#define UEFI_HDR_SIZE  256u
#define UEFI_FD_3MB    0x300000u

static const uint8_t kUefiPkgMagic[16] = "PIANO-UEFIv1\0\0\0";

static uint32_t up_le32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint64_t up_le64(const uint8_t *p) { return up_le32(p) | ((uint64_t)up_le32(p + 4) << 32); }
static void up_put32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void up_put64(uint8_t *p, uint64_t v) { up_put32(p, (uint32_t)v); up_put32(p + 4, (uint32_t)(v >> 32)); }
static size_t up_align(size_t n, size_t u) { return (n + u - 1u) & ~(u - 1u); }

static void up_sanitize_name(const char *src, char dst[16], const char *fallback) {
  size_t o = 0;
  int last_sp = 1;
  if (src) {
    for (size_t i = 0; src[i] && o < 15u; ++i) {
      unsigned char c = (unsigned char)src[i];
      if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 'a' + 'A');
      if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
          c == '-' || c == '_' || c == '.' || c == '+') {
        dst[o++] = (char)c;
        last_sp = 0;
      } else if (c == ' ' && !last_sp) {
        dst[o++] = ' ';
        last_sp = 1;
      }
    }
  }
  while (o > 0 && dst[o - 1] == ' ') --o;
  if (o == 0 && fallback) {
    for (size_t i = 0; fallback[i] && o < 15u; ++i) dst[o++] = fallback[i];
  }
  if (o == 0) { dst[0] = 'U'; dst[1] = 'E'; dst[2] = 'F'; dst[3] = 'I'; o = 4; }
  for (size_t i = o; i < 16u; ++i) dst[i] = '\0';
}

/* Strict canonical validator shared across CLI / entries.conf / WebUI / selector:
 * - Trims leading/trailing spaces and collapses internal spaces
 * - Length 1..15 ASCII chars, allowed set: A-Z 0-9 space - _ . +
 * - Must contain at least one A-Z or 0-9
 * - Cannot be reserved "ANDROID" (Entry 0)
 */
static int up_validate_entry_name(const char *raw, char dst[16], char *err, size_t err_sz) {
  if (!raw) {
    if (err && err_sz) snprintf(err, err_sz, "entry name is empty");
    return -1;
  }
  const char *s = raw;
  while (*s == ' ') ++s;
  size_t len = strlen(s);
  while (len > 0 && s[len - 1] == ' ') --len;
  if (len == 0) {
    if (err && err_sz) snprintf(err, err_sz, "entry name cannot be empty");
    return -1;
  }
  size_t o = 0;
  int has_alnum = 0;
  int prev_sp = 0;
  for (size_t i = 0; i < len; ++i) {
    unsigned char c = (unsigned char)s[i];
    if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 'a' + 'A');
    if (c == ' ') {
      if (prev_sp) continue;
      if (o >= 15u) {
        if (err && err_sz) snprintf(err, err_sz, "entry name exceeds 15 ASCII characters");
        return -1;
      }
      dst[o++] = ' ';
      prev_sp = 1;
    } else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
               c == '-' || c == '_' || c == '.' || c == '+') {
      if (o >= 15u) {
        if (err && err_sz) snprintf(err, err_sz, "entry name exceeds 15 ASCII characters");
        return -1;
      }
      if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) has_alnum = 1;
      dst[o++] = (char)c;
      prev_sp = 0;
    } else {
      if (err && err_sz) snprintf(err, err_sz, "invalid character in entry name (allowed: A-Z 0-9 space - _ . +)");
      return -1;
    }
  }
  if (!has_alnum) {
    if (err && err_sz) snprintf(err, err_sz, "entry name must contain at least one letter or digit");
    return -1;
  }
  for (size_t i = o; i < 16u; ++i) dst[i] = '\0';
  if (!strcmp(dst, "ANDROID")) {
    if (err && err_sz) snprintf(err, err_sz, "entry name 'ANDROID' is reserved for stock Entry 0");
    return -1;
  }
  return 0;
}

static const char *up_kind_name(uint32_t kind) {
  if (kind == PIANO_ENTRY_KIND_ANDROID)      return "android";
  if (kind == PIANO_ENTRY_KIND_UEFI_SUNUEFI) return "uefi_sunuefi";
  if (kind == PIANO_ENTRY_KIND_UEFI_RAW)     return "uefi_raw";
  if (kind == PIANO_ENTRY_KIND_AUXOS)        return "auxos";
  return "none";
}

static const char *up_icon_name(uint32_t icon) {
  if (icon == PIANO_ICON_ANDROID) return "android";
  if (icon == PIANO_ICON_LINUX)   return "linux";
  if (icon == PIANO_ICON_MACOS)   return "macos";
  if (icon == PIANO_ICON_WINDOWS) return "windows";
  return "uefi";
}

static uint32_t up_parse_icon(const char *s, uint32_t def_icon) {
  if (!s || !s[0]) return def_icon;
  if (!strcasecmp(s, "android") || !strcmp(s, "0")) return PIANO_ICON_ANDROID;
  if (!strcasecmp(s, "linux")   || !strcmp(s, "1")) return PIANO_ICON_LINUX;
  if (!strcasecmp(s, "macos")   || !strcmp(s, "2")) return PIANO_ICON_MACOS;
  if (!strcasecmp(s, "windows") || !strcmp(s, "3")) return PIANO_ICON_WINDOWS;
  if (!strcasecmp(s, "uefi")    || !strcmp(s, "4")) return PIANO_ICON_UEFI;
  return def_icon;
}

static uint32_t up_default_accent_for_icon(uint32_t icon) {
  if (icon == PIANO_ICON_ANDROID) return 0x3DDC84u;
  if (icon == PIANO_ICON_LINUX)   return 0xF59E0Bu;
  if (icon == PIANO_ICON_MACOS)   return 0x60A5FAu;
  if (icon == PIANO_ICON_WINDOWS) return 0x38BDF8u;
  return 0xA855F7u;
}

/* Parsed metadata of a verified PIANO-UEFIv1 container */
struct uefi_pkg_header {
  uint64_t total_bytes;
  uint32_t kind;
  uint32_t entry_flags;
  uint32_t icon_kind;
  uint32_t accent_rgb;
  char     default_name[16];
  uint64_t p[7];
  uint64_t pogo_rel;
  uint64_t pogo_bytes;
  uint8_t  payload_sha[32];
  uint8_t  file_sha[32];
};

static int up_payload_range(uint64_t off, uint64_t bytes, uint64_t end, uint64_t alignment) {
  return off >= UEFI_PAGE && !(off & (alignment - 1u)) && off <= end && bytes <= end - off;
}

static int up_ranges_overlap(uint64_t a, uint64_t n, uint64_t b, uint64_t m) {
  return a <= b ? n > b - a : m > a - b;
}

/* WN8030 keyboard firmware: LZ4 frame whose payload is a 64-byte "NANO IC" header
 * (code size @48, byte-sum checksum @52) followed by the MCU code. */
#define UP_POGO_RAW_CAP 0x10000u
static int up_validate_pogo_fw(const uint8_t *lz4, size_t len) {
  if (!lz4 || len < 64u || len > 0x20000u) return 0;
  uint8_t *raw = malloc(UP_POGO_RAW_CAP);
  if (!raw) return 0;
  size_t n = 0;
  int ok = PianoLz4Decompress(lz4, len, raw, UP_POGO_RAW_CAP, &n, NULL) == 0 &&
           n >= 68u && !memcmp(raw, "NANO IC", 7) &&
           up_le32(raw + 48) == n - 64u && ((n - 64u) & 3u) == 0;
  if (ok) {
    uint32_t sum = 0;
    for (size_t i = 64; i < n; ++i) sum += raw[i];
    ok = sum == up_le32(raw + 52);
  }
  free(raw);
  return ok;
}

static int parse_uefi_pkg(const uint8_t *buf, size_t len, struct uefi_pkg_header *out, char *err, size_t err_cap) {
  if (!buf || len < UEFI_PAGE + 64u || (len & (UEFI_PAGE - 1u))) {
    if (err) snprintf(err, err_cap, "PIANO-UEFIv1 size invalid");
    return -1;
  }
  if (memcmp(buf, kUefiPkgMagic, 16) != 0) {
    if (err) snprintf(err, err_cap, "missing PIANO-UEFIv1 magic");
    return -1;
  }
  uint32_t ver = up_le32(buf + 16), hsz = up_le32(buf + 20);
  uint64_t tot = up_le64(buf + 24);
  if (ver != 1u || hsz != UEFI_HDR_SIZE || tot != len) {
    if (err) snprintf(err, err_cap, "corrupt PIANO-UEFIv1 header");
    return -1;
  }
  struct uefi_pkg_header h;
  memset(&h, 0, sizeof(h));
  h.total_bytes = tot;
  h.kind        = up_le32(buf + 32);
  h.entry_flags = up_le32(buf + 36);
  h.icon_kind   = up_le32(buf + 40);
  h.accent_rgb  = up_le32(buf + 44) & 0xFFFFFFu;
  {
    char raw_name[17];
    memcpy(raw_name, buf + 48, 16u);
    raw_name[16] = '\0';
    up_sanitize_name(raw_name, h.default_name, "UEFI");
  }
  for (int i = 0; i < 7; ++i) h.p[i] = up_le64(buf + 64 + i * 8);
  h.pogo_rel   = up_le64(buf + 120);
  h.pogo_bytes = up_le64(buf + 128);
  memcpy(h.payload_sha, buf + 136, 32);

  uint64_t first_bytes = h.p[1];
  if (h.kind == PIANO_ENTRY_KIND_UEFI_SUNUEFI) {
    if (h.p[1] < 64u || h.p[2] < 0x10000u ||
        !up_payload_range(h.p[0], h.p[1], len, 4u) ||
        h.p[2] > len - h.p[0] - h.p[1] ||
        h.p[4] < 64u || !up_payload_range(h.p[3], h.p[4], len, UEFI_PAGE) ||
        up_ranges_overlap(h.p[0], h.p[1] + h.p[2], h.p[3], h.p[4]) ||
        h.p[5] || h.p[6] ||
        !sb_verify_sunuefi_app(buf + h.p[3], (size_t)h.p[4])) {
      if (err) snprintf(err, err_cap, "PIANO-UEFIv1 SunUEFI extents or APPv1 invalid");
      return -1;
    }
    first_bytes += h.p[2];
  } else if (h.kind == PIANO_ENTRY_KIND_UEFI_RAW) {
    if (h.p[1] < 0x10000u || h.p[1] > 0x02000000u ||
        !up_payload_range(h.p[0], h.p[1], len, UEFI_PAGE) ||
        h.p[2] || h.p[3] || h.p[4] || h.p[5] || h.p[6]) {
      if (err) snprintf(err, err_cap, "PIANO-UEFIv1 UEFI_RAW extents invalid");
      return -1;
    }
  } else if (h.kind == PIANO_ENTRY_KIND_AUXOS) {
    if (h.p[1] < 64u || h.p[2] < 0x100000u || h.p[2] > 0x03000000u ||
        !up_payload_range(h.p[0], h.p[1], len, UEFI_PAGE) ||
        h.p[4] < 64u || h.p[4] > PIANO_AUX_DTB_CAPACITY ||
        !up_payload_range(h.p[3], h.p[4], len, UEFI_PAGE) ||
        h.p[6] < 64u || h.p[6] > 0x00100000u ||
        !up_payload_range(h.p[5], h.p[6], len, UEFI_PAGE) ||
        up_ranges_overlap(h.p[0], h.p[1], h.p[3], h.p[4]) ||
        up_ranges_overlap(h.p[0], h.p[1], h.p[5], h.p[6]) ||
        up_ranges_overlap(h.p[3], h.p[4], h.p[5], h.p[6])) {
      if (err) snprintf(err, err_cap, "PIANO-UEFIv1 AUXOS extents invalid");
      return -1;
    }
  } else {
    if (err) snprintf(err, err_cap, "unsupported PIANO-UEFIv1 kind");
    return -1;
  }

  if ((!h.pogo_bytes && h.pogo_rel) ||
      (h.pogo_bytes &&
       (h.pogo_bytes < 64u || h.pogo_bytes > 0x20000u ||
        !up_payload_range(h.pogo_rel, h.pogo_bytes, len, UEFI_PAGE) ||
        up_ranges_overlap(h.pogo_rel, h.pogo_bytes, h.p[0], first_bytes) ||
        (h.p[4] && up_ranges_overlap(h.pogo_rel, h.pogo_bytes, h.p[3], h.p[4])) ||
        (h.p[6] && up_ranges_overlap(h.pogo_rel, h.pogo_bytes, h.p[5], h.p[6])) ||
        up_le32(buf + h.pogo_rel) != 0x184D2204u ||
        !up_validate_pogo_fw(buf + h.pogo_rel, (size_t)h.pogo_bytes)))) {
    if (err) snprintf(err, err_cap, "PIANO-UEFIv1 pogo firmware bounds invalid");
    return -1;
  }

  uint8_t sha[32];
  piano_sha256(buf + UEFI_PAGE, len - UEFI_PAGE, sha);
  if (memcmp(sha, h.payload_sha, 32) != 0) {
    if (err) snprintf(err, err_cap, "PIANO-UEFIv1 internal payload SHA-256 mismatch");
    return -1;
  }
  piano_sha256(buf, len, h.file_sha);
  if (out) *out = h;
  return 0;
}

static void write_uefi_pkg_header(uint8_t *buf, size_t total,
                                  uint32_t kind, uint32_t flags, uint32_t icon, uint32_t accent,
                                  const char *name, const uint64_t p[7],
                                  uint64_t pogo_rel, uint64_t pogo_bytes) {
  uint8_t sha[32];
  piano_sha256(buf + UEFI_PAGE, total - UEFI_PAGE, sha);
  memset(buf, 0, UEFI_HDR_SIZE);
  memcpy(buf, kUefiPkgMagic, 16);
  up_put32(buf + 16, 1u);
  up_put32(buf + 20, UEFI_HDR_SIZE);
  up_put64(buf + 24, total);
  up_put32(buf + 32, kind);
  up_put32(buf + 36, flags | PIANO_EF_PRESENT);
  up_put32(buf + 40, icon);
  up_put32(buf + 44, accent & 0xFFFFFFu);
  char clean[16];
  up_sanitize_name(name, clean, "UEFI");
  memcpy(buf + 48, clean, 16);
  for (int i = 0; i < 7; ++i) up_put64(buf + 64 + i * 8, p[i]);
  up_put64(buf + 120, pogo_rel);
  up_put64(buf + 128, pogo_bytes);
  memcpy(buf + 136, sha, 32);
}

/* Result of unified inspect_uefi_buffer() */
struct uefi_inspect_result {
  int valid;
  char source_format[32]; /* piano_uefi | sunuefi_boot_img | sunuefi_fastboot_img | auxos_img |
                             android_uefi_img | uefi_bootshim_fd | unixnu_bin */
  uint32_t detected_kind;
  uint32_t detected_flags;
  uint32_t suggested_icon;
  uint32_t suggested_accent;
  char suggested_name[16];
  int has_fvh;
  int has_fdt;
  int has_autoboot;
  int current_autoboot_script;
  int windows_menu_seconds;
  int dtb_matches_piano;
  char dtb_model[96];
  uint64_t payload_bytes;
  uint64_t pogo_bytes;
  uint64_t shim_bytes;   /* BootShim length (UEFI kinds) */
  uint64_t fv_bytes;     /* FvLength of the first firmware volume */
  char error[384];
};

#define UP_UNSUPPORTED_MSG \
  "unsupported file (expected: 1) PIANO-UEFIv1 .uefi, 2) official SunUEFI boot.img or SunUEFI-UEFI-Fastboot.img, " \
  "3) AuxiliaryOS .img, 4) UEFI image with its own BootShim, raw or ANDROID!-wrapped)"
#define UP_GZIP_CAP (64u * 1024u * 1024u)
#define UP_RAW_UEFI_MAX 0x02000000u

static uint16_t up_le16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t up_be32(const uint8_t *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

/* EFI_FIRMWARE_VOLUME_HEADER at fv (\"_FVH\" at fv + 0x28). */
static int up_fv_header_valid(const uint8_t *p, size_t len, size_t fv, uint64_t *fv_len) {
  if (fv < 64u || fv > UEFI_PAGE || (fv & 3u) || fv > len || len - fv < 0x48u) return 0;
  const uint8_t *h = p + fv;
  if (memcmp(h + 0x28, "_FVH", 4)) return 0;
  uint64_t flen = up_le64(h + 0x20);
  uint32_t hlen = up_le16(h + 0x30);
  if (h[0x37] != 2u || hlen < 0x48u || (hlen & 1u) || hlen > 0x1000u || hlen > len - fv) return 0;
  if (flen < hlen || flen > (uint64_t)(len - fv)) return 0;
  uint16_t sum = 0;
  for (uint32_t i = 0; i < hlen; i += 2u) sum = (uint16_t)(sum + up_le16(h + i));
  if (sum) return 0;
  if (fv_len) *fv_len = flen;
  return 1;
}

/* BootShim + UEFI FD: first valid FV header whose signature lies in [0x68, 64 KiB);
 * the BootShim is everything before the FV and must start with a non-zero instruction. */
static int up_find_bootshim_fv(const uint8_t *p, size_t len, size_t *shim_bytes, uint64_t *fv_len) {
  if (!p || len < 0x20000u) return 0;
  size_t lim = len < 65536u ? len : 65536u;
  for (size_t o = 0x68u; o + 4u <= lim; ++o) {
    if (p[o] != '_' || memcmp(p + o, "_FVH", 4)) continue;
    if (!up_fv_header_valid(p, len, o - 0x28u, fv_len)) continue;
    if (!up_le32(p) && !up_le32(p + 4)) return 0;
    *shim_bytes = o - 0x28u;
    return 1;
  }
  return 0;
}

/* UniXNU: fingerprinted 192-byte shim, or an appended Apple device tree after the FD. */
static int up_is_unixnu(const uint8_t *p, size_t len, size_t shim, uint64_t fv_len) {
  if (shim == 192u && up_le32(p) == 0x10000601u && up_le32(p + 4) == 0x1400000Fu) return 1;
  size_t start = shim + (size_t)fv_len, off = 0;
  if (start >= len || !sb_find_bytes(p + start, len - start, "\xd0\x0d\xfe\xed", 4u, &off)) return 0;
  size_t d = start + off;
  if (len - d < 0x40u) return 0;
  uint32_t ts = up_be32(p + d + 4);
  if (ts < 0x40u || ts > len - d) return 0;
  return sb_find_bytes(p + d, ts, "apple,", 6u, NULL);
}

/* Android boot image segments (header v0..v4). */
struct up_android {
  int valid;
  uint32_t hver;
  size_t k_off, k_len, r_off, r_len;
};

static struct up_android up_parse_android(const uint8_t *buf, size_t len) {
  struct up_android a;
  memset(&a, 0, sizeof(a));
  if (len < 2u * UEFI_PAGE || memcmp(buf, "ANDROID!", 8)) return a;
  a.hver = up_le32(buf + 40);
  uint64_t page, ks = up_le32(buf + 8), rs;
  if (a.hver <= 2u) {
    page = up_le32(buf + 36);
    rs = up_le32(buf + 16);
    if (page < 2048u || page > 16384u || (page & (page - 1u))) return a;
  } else if (a.hver <= 4u) {
    page = UEFI_PAGE;
    rs = up_le32(buf + 12);
  } else {
    return a;
  }
  uint64_t ko = page, ro = page + ((ks + page - 1u) & ~(page - 1u));
  if (ks == 0 || ko + ks > len || ro > len || rs > len - ro) return a;
  a.k_off = (size_t)ko; a.k_len = (size_t)ks;
  a.r_off = (size_t)ro; a.r_len = (size_t)rs;
  a.valid = 1;
  return a;
}

/* Kernel segment payload: a single gzip member (anything after it, e.g. an appended
 * Qualcomm DTB for fastboot, is discarded) or the raw segment. *owned is malloc'ed. */
static int up_kernel_payload(const uint8_t *k, size_t klen, uint8_t **owned, const uint8_t **p, size_t *plen) {
  *owned = NULL;
  if (klen >= 18u && k[0] == 0x1Fu && k[1] == 0x8Bu && k[2] == 0x08u) {
    uint8_t *raw = malloc(UP_GZIP_CAP);
    if (!raw) return -1;
    size_t n = 0, used = 0;
    if (piano_gzip_inflate_ex(k, klen, raw, UP_GZIP_CAP, &n, &used) != 0 || used > klen) { free(raw); return -1; }
    *owned = raw; *p = raw; *plen = n;
    return 1;
  }
  *p = k; *plen = klen;
  return 0;
}

static void up_set(struct uefi_inspect_result *r, const char *fmt, uint32_t kind, uint32_t flags,
                   uint32_t icon, uint32_t accent, const char *name) {
  r->valid = 1;
  snprintf(r->source_format, sizeof(r->source_format), "%s", fmt);
  r->detected_kind = kind;
  r->detected_flags = flags;
  r->suggested_icon = icon;
  r->suggested_accent = accent;
  up_sanitize_name(name, r->suggested_name, name);
}

/* Located components of a supported input (pointers into the input or into *owned). */
struct up_parts {
  const uint8_t *shim; size_t shim_n;   /* SunUEFI */
  const uint8_t *fd;   size_t fd_n;
  const uint8_t *app;  size_t app_n;
  const uint8_t *raw;  size_t raw_n;    /* UEFI_RAW payload */
  uint8_t *owned;
};

static struct uefi_inspect_result up_detect(const uint8_t *buf, size_t len, struct up_parts *parts) {
  struct uefi_inspect_result r;
  struct up_parts tmp;
  memset(&r, 0, sizeof(r));
  if (!parts) parts = &tmp;
  memset(parts, 0, sizeof(*parts));
  r.windows_menu_seconds = -1;
  if (!buf || len < 64u) {
    snprintf(r.error, sizeof(r.error), "file too small");
    return r;
  }

  /* 1. Native PIANO-UEFIv1 container */
  if (len >= UEFI_PAGE + 64u && !memcmp(buf, kUefiPkgMagic, 16)) {
    struct uefi_pkg_header h;
    if (parse_uefi_pkg(buf, len, &h, r.error, sizeof(r.error)) == 0) {
      if (h.kind == PIANO_ENTRY_KIND_AUXOS) {
        cpio_find_trailer(buf + h.p[5], (size_t)h.p[6], NULL, NULL, &r.has_autoboot, &r.current_autoboot_script);
        r.windows_menu_seconds = aux_menu_seconds(buf + h.p[5], (size_t)h.p[6]);
      }
      up_set(&r, "piano_uefi", h.kind, h.entry_flags, h.icon_kind,
             h.accent_rgb ? h.accent_rgb : up_default_accent_for_icon(h.icon_kind), h.default_name);
      memcpy(r.suggested_name, h.default_name, 16);
      r.payload_bytes = len;
      r.pogo_bytes = h.pogo_bytes;
    }
    return r;
  }

  /* 2. ANDROID! boot images */
  struct up_android a = up_parse_android(buf, len);
  if (a.valid) {
    if (a.hver >= 3u) {
      struct sunuefi_split_result s = inspect_sunuefi_split(buf, len);
      if (s.valid) {
        up_set(&r, "sunuefi_boot_img", PIANO_ENTRY_KIND_UEFI_SUNUEFI, PIANO_EF_PRESENT,
               PIANO_ICON_LINUX, 0xF59E0Bu, "LINUX");
        parts->shim = buf + s.shim_off; parts->shim_n = (size_t)s.shim_bytes;
        parts->fd = buf + s.fd_off;     parts->fd_n = (size_t)s.fd_bytes;
        parts->app = buf + s.app_off;   parts->app_n = (size_t)s.app_bytes;
        r.shim_bytes = s.shim_bytes;
        r.payload_bytes = s.shim_bytes + s.fd_bytes + s.app_bytes;
        return r;
      }
    }
    if (a.hver <= 2u && a.r_len >= 110u &&
        (!memcmp(buf + a.r_off, "070701", 6) || !memcmp(buf + a.r_off, "070702", 6))) {
      struct aux_inspect_result x = inspect_aux_buffer(buf, len, NULL);
      if (x.valid) {
        up_set(&r, "auxos_img", PIANO_ENTRY_KIND_AUXOS, PIANO_EF_PRESENT, PIANO_ICON_WINDOWS, 0x38BDF8u, "WINDOWS");
        r.has_autoboot = x.has_autoboot;
        r.windows_menu_seconds = aux_menu_seconds(buf + x.initrd_off, x.initrd_len);
        r.dtb_matches_piano = x.dtb_matches_piano;
        snprintf(r.dtb_model, sizeof(r.dtb_model), "%s", x.dtb_model);
        r.payload_bytes = x.kernel_raw_bytes + x.dtb_bytes + x.initrd_bytes;
        return r;
      }
      snprintf(r.error, sizeof(r.error), "%s; " UP_UNSUPPORTED_MSG, x.error);
      return r;
    }
    const uint8_t *kp = NULL; size_t kn = 0;
    int gz = up_kernel_payload(buf + a.k_off, a.k_len, &parts->owned, &kp, &kn);
    if (gz < 0) {
      snprintf(r.error, sizeof(r.error), "ANDROID! kernel gzip stream is corrupt; " UP_UNSUPPORTED_MSG);
      return r;
    }
    size_t shim = 0; uint64_t fvl = 0;
    if (up_find_bootshim_fv(kp, kn, &shim, &fvl)) {
      r.has_fvh = 1;
      r.shim_bytes = shim;
      r.fv_bytes = fvl;
      if (a.r_len >= 16u && !memcmp(buf + a.r_off, "SUNUEFI-APPv1\0\0", 16)) {
        size_t app_n = sb_app_in_region(buf + a.r_off, a.r_len);
        if (!app_n) {
          snprintf(r.error, sizeof(r.error), "SunUEFI fastboot ramdisk has invalid SUNUEFI-APPv1 header, SHA-256, or non-zero padding");
          return r;
        }
        if (kn - shim != SB_FD_SIZE) {
          snprintf(r.error, sizeof(r.error), "SunUEFI fastboot image kernel must hold BootShim + 3 MiB FD");
          return r;
        }
        up_set(&r, "sunuefi_fastboot_img", PIANO_ENTRY_KIND_UEFI_SUNUEFI, PIANO_EF_PRESENT,
               PIANO_ICON_LINUX, 0xF59E0Bu, "LINUX");
        parts->shim = kp;        parts->shim_n = shim;
        parts->fd = kp + shim;   parts->fd_n = kn - shim;
        parts->app = buf + a.r_off; parts->app_n = app_n;
        r.payload_bytes = kn + app_n;
        return r;
      }
      if (kn > UP_RAW_UEFI_MAX) {
        snprintf(r.error, sizeof(r.error), "UEFI payload exceeds 32 MiB");
        return r;
      }
      /* Never ZERO_X0: x0 keeps the ABL FDT for ANDROID!-wrapped UEFI images. */
      up_set(&r, "android_uefi_img", PIANO_ENTRY_KIND_UEFI_RAW, PIANO_EF_PRESENT, PIANO_ICON_UEFI, 0xA855F7u, "UEFI");
      parts->raw = kp; parts->raw_n = kn;
      r.payload_bytes = kn;
      return r;
    }
    free(parts->owned);
    parts->owned = NULL;
    snprintf(r.error, sizeof(r.error), "ANDROID! v%u image is not a supported UEFI/SunUEFI/AuxiliaryOS payload "
             "(stock Android boot images cannot be imported); " UP_UNSUPPORTED_MSG, a.hver);
    return r;
  }

  /* 3. Raw BootShim + UEFI FD (+ optional internal / appended DTB) */
  if (len <= UP_RAW_UEFI_MAX) {
    size_t shim = 0; uint64_t fvl = 0;
    if (up_find_bootshim_fv(buf, len, &shim, &fvl)) {
      r.has_fvh = 1;
      r.shim_bytes = shim;
      r.fv_bytes = fvl;
      if (up_is_unixnu(buf, len, shim, fvl)) {
        up_set(&r, "unixnu_bin", PIANO_ENTRY_KIND_UEFI_RAW, PIANO_EF_PRESENT | PIANO_EF_ZERO_X0,
               PIANO_ICON_MACOS, 0x60A5FAu, "MACOS");
        r.has_fdt = 1;
      } else {
        up_set(&r, "uefi_bootshim_fd", PIANO_ENTRY_KIND_UEFI_RAW, PIANO_EF_PRESENT, PIANO_ICON_UEFI, 0xA855F7u, "UEFI");
      }
      parts->raw = buf; parts->raw_n = len;
      r.payload_bytes = len;
      return r;
    }
    size_t off = 0;
    if (len >= 0x20000u && sb_find_bytes(buf, len < 65536u ? len : 65536u, "_FVH", 4u, &off)) {
      snprintf(r.error, sizeof(r.error),
               "UEFI FD without an embedded BootShim is not supported; use an image that carries its own BootShim");
      return r;
    }
  }

  snprintf(r.error, sizeof(r.error), UP_UNSUPPORTED_MSG);
  return r;
}

static struct uefi_inspect_result inspect_uefi_buffer(const uint8_t *buf, size_t len) {
  struct up_parts parts;
  struct uefi_inspect_result r = up_detect(buf, len, &parts);
  free(parts.owned);
  return r;
}

static int up_fail(struct uefi_inspect_result *r, struct uefi_inspect_result *info_out, const char *msg) {
  if (msg) snprintf(r->error, sizeof(r->error), "%s", msg);
  r->valid = 0;
  if (info_out) *info_out = *r;
  return -1;
}

/* Unified converter: supported file -> verified PIANO-UEFIv1 container */
static int build_uefi_from_file(const uint8_t *raw, size_t raw_len,
                                const char *opt_name, const char *opt_icon, uint32_t opt_accent,
                                int windows_menu_seconds,
                                uint8_t **out_buf, size_t *out_len,
                                struct uefi_inspect_result *info_out) {
  struct up_parts parts;
  struct uefi_inspect_result r = up_detect(raw, raw_len, &parts);
  if (!r.valid) {
    free(parts.owned);
    if (info_out) *info_out = r;
    return -1;
  }

  uint32_t final_icon   = up_parse_icon(opt_icon, r.suggested_icon);
  uint32_t final_accent = opt_accent ? (opt_accent & 0xFFFFFFu)
                                     : (opt_icon && opt_icon[0] ? up_default_accent_for_icon(final_icon)
                                                                : r.suggested_accent);
  char final_name[16];
  if (opt_name && opt_name[0]) {
    if (up_validate_entry_name(opt_name, final_name, r.error, sizeof(r.error)) != 0) {
      free(parts.owned);
      return up_fail(&r, info_out, NULL);
    }
  } else {
    up_sanitize_name(r.suggested_name, final_name, "UEFI");
  }

  uint8_t *buf = NULL;
  size_t total = 0;
  const char *fmt = r.source_format;

  if (!strcmp(fmt, "piano_uefi")) {
    struct uefi_pkg_header h;
    char tmp_err[128] = {0};
    if (parse_uefi_pkg(raw, raw_len, &h, tmp_err, sizeof(tmp_err)) != 0) return up_fail(&r, info_out, tmp_err);
    total = raw_len;
    if (h.kind == PIANO_ENTRY_KIND_AUXOS && windows_menu_seconds != -2) {
      if (repack_aux_components(raw, raw_len, h.p, h.pogo_rel, h.pogo_bytes,
                                windows_menu_seconds, &buf, &total))
        return up_fail(&r, info_out, "Unsupported AuxiliaryOS initramfs or Windows policy");
      for (unsigned i = 0; i < 7u; ++i) h.p[i] = up_le64(buf + 32u + i * 8u);
      h.pogo_rel = up_le64(buf + 88);
      h.pogo_bytes = up_le64(buf + 96);
      r.has_autoboot = windows_menu_seconds >= 0;
      r.windows_menu_seconds = windows_menu_seconds;
    } else {
      buf = malloc(raw_len);
      if (!buf) return up_fail(&r, info_out, "out of memory");
      memcpy(buf, raw, raw_len);
    }
    write_uefi_pkg_header(buf, total, h.kind, h.entry_flags, final_icon, final_accent,
                          final_name, h.p, h.pogo_rel, h.pogo_bytes);
    r.pogo_bytes = h.pogo_bytes;
  } else if (!strcmp(fmt, "auxos_img")) {
    struct aux_inspect_result ainfo;
    if (build_aux_container(raw, raw_len, windows_menu_seconds, &buf, &total, &ainfo) != 0)
      return up_fail(&r, info_out, ainfo.error[0] ? ainfo.error : "AuxOS conversion failed");
    uint64_t p[7] = {
      up_le64(buf + 32), up_le64(buf + 40), up_le64(buf + 48),
      up_le64(buf + 56), up_le64(buf + 64),
      up_le64(buf + 72), up_le64(buf + 80)
    };
    write_uefi_pkg_header(buf, total, PIANO_ENTRY_KIND_AUXOS, PIANO_EF_PRESENT,
                          final_icon, final_accent, final_name, p, 0, 0);
    r.has_autoboot = ainfo.has_autoboot;
    r.windows_menu_seconds = aux_menu_seconds(buf + p[5], (size_t)p[6]);
    r.pogo_bytes = 0;
  } else if (parts.app) {
    /* SunUEFI (combined boot.img or fastboot image): BootShim + FD contiguous, APPv1 page aligned */
    size_t shim_off = UEFI_PAGE;
    size_t app_off  = up_align(shim_off + parts.shim_n + parts.fd_n, UEFI_PAGE);
    total = up_align(app_off + parts.app_n, UEFI_PAGE);
    buf = calloc(1, total);
    if (!buf) { free(parts.owned); return up_fail(&r, info_out, "out of memory"); }
    memcpy(buf + shim_off, parts.shim, parts.shim_n);
    memcpy(buf + shim_off + parts.shim_n, parts.fd, parts.fd_n);
    memcpy(buf + app_off, parts.app, parts.app_n);
    uint64_t p[7] = { shim_off, parts.shim_n, parts.fd_n, app_off, parts.app_n, 0, 0 };
    write_uefi_pkg_header(buf, total, PIANO_ENTRY_KIND_UEFI_SUNUEFI, PIANO_EF_PRESENT,
                          final_icon, final_accent, final_name, p, 0, 0);
  } else {
    /* UEFI_RAW: payload already carries its BootShim */
    total = up_align(UEFI_PAGE + parts.raw_n, UEFI_PAGE);
    buf = calloc(1, total);
    if (!buf) { free(parts.owned); return up_fail(&r, info_out, "out of memory"); }
    memcpy(buf + UEFI_PAGE, parts.raw, parts.raw_n);
    uint64_t p[7] = { UEFI_PAGE, parts.raw_n, 0, 0, 0, 0, 0 };
    write_uefi_pkg_header(buf, total, PIANO_ENTRY_KIND_UEFI_RAW, r.detected_flags,
                          final_icon, final_accent, final_name, p, 0, 0);
  }
  free(parts.owned);

  char perr[128] = {0};
  struct uefi_pkg_header chk;
  if (parse_uefi_pkg(buf, total, &chk, perr, sizeof(perr)) != 0) {
    free(buf);
    return up_fail(&r, info_out, perr);
  }
  r.payload_bytes = total;
  r.suggested_icon = final_icon; r.suggested_accent = final_accent; memcpy(r.suggested_name, final_name, 16);
  *out_buf = buf; *out_len = total;
  if (info_out) *info_out = r;
  return 0;
}

/* Restamp the display name of a verified container (used when auto-imported entries must yield). */
static __attribute__((unused)) void up_restamp_name(uint8_t *buf, size_t len, const char *name) {
  struct uefi_pkg_header h;
  if (parse_uefi_pkg(buf, len, &h, NULL, 0) != 0) return;
  write_uefi_pkg_header(buf, len, h.kind, h.entry_flags, h.icon_kind, h.accent_rgb, name,
                        h.p, h.pogo_rel, h.pogo_bytes);
}

#endif
