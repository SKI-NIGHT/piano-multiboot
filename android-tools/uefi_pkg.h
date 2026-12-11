/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Unified PIANO-UEFIv1 container inspector & auto-detecting importer.
 * Handles ALL non-Android boot payloads uniformly:
 *   - PIANO-UEFIv1 (.uefi)
 *   - Legacy PIANO-WINAUXv1 / PIANO-LINUXv1 / PIANO-MACOSv1 (.bin)
 *   - Raw AuxiliaryOS ANDROID! boot.img (v0/v2 -> LZ4 kernel + DTB + initrd)
 *   - SunUEFI SUNUEFI-APPv1 (app.bin), 3 MiB fd.bin, or SunUEFI/MultiBoot boot.img
 *   - UniXNU BootShim+FD+DTB (unixnu-kernel-field*.bin) or MultiBoot/SunUEFI boot.img
 *   - Generic ARM64 UEFI .fd (auto-prepends 432 B BootShim) or BootShim+FD (.bin/.fd) */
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
  up_sanitize_name((const char *)(buf + 48), h.default_name, "UEFI");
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
        up_le32(buf + h.pogo_rel) != 0x184D2204u))) {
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
  char source_format[32]; /* piano_uefi | legacy_winaux | legacy_linux | legacy_macos | auxos_img | sunuefi_app | sunuefi_fd | sunuefi_boot_img | unixnu_bin | uefi_bootshim_fd | raw_uefi_fd */
  uint32_t detected_kind;
  uint32_t detected_flags;
  uint32_t suggested_icon;
  uint32_t suggested_accent;
  char suggested_name[16];
  int needs_base_sunuefi;
  int needs_bootshim;
  int has_fvh;
  int has_fdt;
  int has_autoboot;
  int current_autoboot_script;
  int windows_menu_seconds;
  int dtb_matches_piano;
  char dtb_model[96];
  uint64_t payload_bytes;
  uint64_t pogo_bytes;
  char error[192];
};

static int up_extract_pogo_from_blob(const uint8_t *buf, size_t len, const uint8_t **ptr, size_t *sz) {
  if (!buf || len < UEFI_PAGE + 64u) return 0;
  if (!memcmp(buf, kUefiPkgMagic, 16)) {
    uint64_t off = up_le64(buf + 120), n = up_le64(buf + 128);
    if (off >= UEFI_PAGE && n >= 64u && off + n <= len) { *ptr = buf + off; *sz = (size_t)n; return 1; }
  } else if (!memcmp(buf, "PIANO-WINAUXv1\0", 16)) {
    uint64_t off = up_le64(buf + 88), n = up_le64(buf + 96);
    if (off >= UEFI_PAGE && n >= 64u && off + n <= len) { *ptr = buf + off; *sz = (size_t)n; return 1; }
  } else if (!memcmp(buf, "PIANO-LINUXv1\0\0", 16)) {
    uint64_t off = up_le64(buf + 72), n = up_le64(buf + 80);
    if (off >= UEFI_PAGE && n >= 64u && off + n <= len) { *ptr = buf + off; *sz = (size_t)n; return 1; }
  }
  return 0;
}

static struct uefi_inspect_result inspect_uefi_buffer(const uint8_t *buf, size_t len, const char *kind_hint) {
  struct uefi_inspect_result r;
  memset(&r, 0, sizeof(r));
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
      r.valid = 1;
      snprintf(r.source_format, sizeof(r.source_format), "piano_uefi");
      r.detected_kind    = h.kind;
      r.detected_flags   = h.entry_flags;
      r.suggested_icon   = h.icon_kind;
      r.suggested_accent = h.accent_rgb ? h.accent_rgb : up_default_accent_for_icon(h.icon_kind);
      memcpy(r.suggested_name, h.default_name, 16);
      r.payload_bytes    = len;
      r.pogo_bytes       = h.pogo_bytes;
      return r;
    }
    return r;
  }

  /* 2. Legacy PIANO-WINAUXv1 */
  if (len >= UEFI_PAGE + 64u && !memcmp(buf, "PIANO-WINAUXv1\0", 16)) {
    struct aux_inspect_result a = inspect_aux_buffer(buf, len, NULL);
    if (!a.valid) { snprintf(r.error, sizeof(r.error), "%s", a.error); return r; }
    r.valid = 1;
    snprintf(r.source_format, sizeof(r.source_format), "legacy_winaux");
    r.detected_kind = PIANO_ENTRY_KIND_AUXOS;
    r.detected_flags = PIANO_EF_PRESENT;
    r.suggested_icon = PIANO_ICON_WINDOWS;
    r.suggested_accent = 0x38BDF8u;
    up_sanitize_name("WINDOWS", r.suggested_name, "WINDOWS");
    r.has_autoboot = a.has_autoboot;
    r.windows_menu_seconds = aux_menu_seconds(buf + a.initrd_off, a.initrd_len);
    r.dtb_matches_piano = a.dtb_matches_piano;
    snprintf(r.dtb_model, sizeof(r.dtb_model), "%s", a.dtb_model);
    r.payload_bytes = len;
    r.pogo_bytes = a.pogo_fw_bytes;
    return r;
  }

  /* 3. Legacy PIANO-LINUXv1 */
  if (len >= UEFI_PAGE + 64u && !memcmp(buf, "PIANO-LINUXv1\0\0", 16)) {
    struct linux_inspect_result l = inspect_linux_buffer(buf, len);
    if (!l.valid) { snprintf(r.error, sizeof(r.error), "%s", l.error); return r; }
    r.valid = 1;
    snprintf(r.source_format, sizeof(r.source_format), "legacy_linux");
    r.detected_kind = PIANO_ENTRY_KIND_UEFI_SUNUEFI;
    r.detected_flags = PIANO_EF_PRESENT;
    r.suggested_icon = PIANO_ICON_LINUX;
    r.suggested_accent = 0xF59E0Bu;
    up_sanitize_name("LINUX", r.suggested_name, "LINUX");
    r.payload_bytes = len;
    r.pogo_bytes = l.pogo_bytes;
    return r;
  }

  /* 4. Legacy PIANO-MACOSv1 */
  if (len >= UEFI_PAGE + 64u && !memcmp(buf, "PIANO-MACOSv1\0\0", 16)) {
    struct macos_inspect_result m = inspect_macos_buffer(buf, len);
    if (!m.valid) { snprintf(r.error, sizeof(r.error), "%s", m.error); return r; }
    r.valid = 1;
    snprintf(r.source_format, sizeof(r.source_format), "legacy_macos");
    r.detected_kind = PIANO_ENTRY_KIND_UEFI_RAW;
    r.detected_flags = PIANO_EF_PRESENT | PIANO_EF_ZERO_X0;
    r.suggested_icon = PIANO_ICON_MACOS;
    r.suggested_accent = 0x60A5FAu;
    up_sanitize_name("MACOS", r.suggested_name, "MACOS");
    r.has_fvh = m.has_fvh;
    r.has_fdt = m.has_fdt;
    r.payload_bytes = m.payload_bytes;
    return r;
  }

  /* 5. Standalone SUNUEFI-APPv1 (app.bin) */
  if (!memcmp(buf, "SUNUEFI-APPv1\0\0", 16)) {
    if (!sb_verify_sunuefi_app(buf, len)) {
      snprintf(r.error, sizeof(r.error), "invalid SUNUEFI-APPv1 header or SHA-256");
      return r;
    }
    r.valid = 1;
    snprintf(r.source_format, sizeof(r.source_format), "sunuefi_app");
    r.detected_kind = PIANO_ENTRY_KIND_UEFI_SUNUEFI;
    r.detected_flags = PIANO_EF_PRESENT;
    r.suggested_icon = PIANO_ICON_LINUX;
    r.suggested_accent = 0xF59E0Bu;
    up_sanitize_name("LINUX", r.suggested_name, "LINUX");
    r.needs_base_sunuefi = 1;
    r.payload_bytes = len;
    return r;
  }

  /* 6. ANDROID! boot.img: could be raw AuxiliaryOS (v0/v2), or wrapped SunUEFI/MultiBoot boot.img */
  if (len >= 2u * UEFI_PAGE && !memcmp(buf, "ANDROID!", 8)) {
    uint32_t hver = up_le32(buf + 40);
    if (hver == 0u || hver == 1u || hver == 2u) {
      struct aux_inspect_result a = inspect_aux_buffer(buf, len, NULL);
      if (a.valid) {
        r.valid = 1;
        snprintf(r.source_format, sizeof(r.source_format), "auxos_img");
        r.detected_kind = PIANO_ENTRY_KIND_AUXOS;
        r.detected_flags = PIANO_EF_PRESENT;
        r.suggested_icon = PIANO_ICON_WINDOWS;
        r.suggested_accent = 0x38BDF8u;
        up_sanitize_name("WINDOWS", r.suggested_name, "WINDOWS");
        r.has_autoboot = a.has_autoboot;
        r.windows_menu_seconds = aux_menu_seconds(buf + a.initrd_off, a.initrd_len);
        r.dtb_matches_piano = a.dtb_matches_piano;
        snprintf(r.dtb_model, sizeof(r.dtb_model), "%s", a.dtb_model);
        r.payload_bytes = a.kernel_raw_bytes + a.dtb_bytes + a.initrd_bytes;
        return r;
      }
      snprintf(r.error, sizeof(r.error), "%s", a.error);
      return r;
    }
    /* v3/v4 ANDROID! boot.img: check macOS or SunUEFI based on hint */
    int prefer_macos = (kind_hint && (!strcasecmp(kind_hint, "macos") || !strcasecmp(kind_hint, "unixnu")));
    if (prefer_macos) {
      struct macos_inspect_result m = inspect_macos_buffer(buf, len);
      if (m.valid) {
        r.valid = 1;
        snprintf(r.source_format, sizeof(r.source_format), "multiboot_macos_img");
        r.detected_kind = PIANO_ENTRY_KIND_UEFI_RAW;
        r.detected_flags = PIANO_EF_PRESENT | PIANO_EF_ZERO_X0;
        r.suggested_icon = PIANO_ICON_MACOS;
        r.suggested_accent = 0x60A5FAu;
        up_sanitize_name("MACOS", r.suggested_name, "MACOS");
        r.has_fvh = m.has_fvh; r.has_fdt = m.has_fdt;
        r.payload_bytes = m.payload_bytes;
        return r;
      }
    }
    struct linux_inspect_result l = inspect_linux_buffer(buf, len);
    if (l.valid) {
      r.valid = 1;
      snprintf(r.source_format, sizeof(r.source_format), "sunuefi_boot_img");
      r.detected_kind = PIANO_ENTRY_KIND_UEFI_SUNUEFI;
      r.detected_flags = PIANO_EF_PRESENT;
      r.suggested_icon = PIANO_ICON_LINUX;
      r.suggested_accent = 0xF59E0Bu;
      up_sanitize_name("LINUX", r.suggested_name, "LINUX");
      r.payload_bytes = l.shim_bytes + l.fd_bytes + l.app_bytes;
      return r;
    }
    struct macos_inspect_result m = inspect_macos_buffer(buf, len);
    if (m.valid) {
      r.valid = 1;
      snprintf(r.source_format, sizeof(r.source_format), "multiboot_macos_img");
      r.detected_kind = PIANO_ENTRY_KIND_UEFI_RAW;
      r.detected_flags = PIANO_EF_PRESENT | PIANO_EF_ZERO_X0;
      r.suggested_icon = PIANO_ICON_MACOS;
      r.suggested_accent = 0x60A5FAu;
      up_sanitize_name("MACOS", r.suggested_name, "MACOS");
      r.has_fvh = m.has_fvh; r.has_fdt = m.has_fdt;
      r.payload_bytes = m.payload_bytes;
      return r;
    }
    snprintf(r.error, sizeof(r.error), "ANDROID! boot.img does not contain a supported UEFI/AuxOS payload");
    return r;
  }

  /* 7. Raw UEFI FD / BootShim+FD / UniXNU binaries (contains _FVH in first 64 KiB) */
  if (len >= 0x20000u && len <= 0x1000000u) {
    size_t fvh_off = 0, fdt_off = 0;
    size_t probe = len < 65536u ? len : 65536u;
    if (sb_find_bytes(buf, probe, "_FVH", 4u, &fvh_off)) {
      r.has_fvh = 1;
      r.has_fdt = (len > 0x100000u && sb_find_bytes(buf + 0x100000u, len - 0x100000u, "\xd0\x0d\xfe\xed", 4u, &fdt_off));
      int want_sunuefi = (kind_hint && (!strcasecmp(kind_hint, "linux") || !strcasecmp(kind_hint, "sunuefi")));
      int has_shim_prefix = (fvh_off >= 0x80u && (up_le32(buf) != 0u || up_le32(buf + 4) != 0u));

      /* 7a. 3 MiB raw FD specifically upgrading SunUEFI Linux */
      if (len == UEFI_FD_3MB && !has_shim_prefix && want_sunuefi) {
        r.valid = 1;
        snprintf(r.source_format, sizeof(r.source_format), "sunuefi_fd");
        r.detected_kind = PIANO_ENTRY_KIND_UEFI_SUNUEFI;
        r.detected_flags = PIANO_EF_PRESENT;
        r.suggested_icon = PIANO_ICON_LINUX;
        r.suggested_accent = 0xF59E0Bu;
        up_sanitize_name("LINUX", r.suggested_name, "LINUX");
        r.needs_base_sunuefi = 1;
        r.payload_bytes = len;
        return r;
      }

      /* 7b. UniXNU BootShim+FD+DTB (has BootShim + appended FDT) */
      if (has_shim_prefix && r.has_fdt) {
        r.valid = 1;
        snprintf(r.source_format, sizeof(r.source_format), "unixnu_bin");
        r.detected_kind = PIANO_ENTRY_KIND_UEFI_RAW;
        r.detected_flags = PIANO_EF_PRESENT | PIANO_EF_ZERO_X0;
        r.suggested_icon = PIANO_ICON_MACOS;
        r.suggested_accent = 0x60A5FAu;
        up_sanitize_name("MACOS", r.suggested_name, "MACOS");
        r.payload_bytes = len;
        return r;
      }

      /* 7c. Generic BootShim+FD image (already starts with BootShim before _FVH) */
      if (has_shim_prefix) {
        r.valid = 1;
        snprintf(r.source_format, sizeof(r.source_format), "uefi_bootshim_fd");
        r.detected_kind = PIANO_ENTRY_KIND_UEFI_RAW;
        r.detected_flags = PIANO_EF_PRESENT;
        r.suggested_icon = PIANO_ICON_UEFI;
        r.suggested_accent = 0xA855F7u;
        up_sanitize_name("UEFI", r.suggested_name, "UEFI");
        r.payload_bytes = len;
        return r;
      }

      /* 7d. Standalone raw UEFI .fd without BootShim (e.g. _FVH at 0x28) -> auto-prepend bootshim.bin! */
      r.valid = 1;
      snprintf(r.source_format, sizeof(r.source_format), "raw_uefi_fd");
      r.detected_kind = PIANO_ENTRY_KIND_UEFI_RAW;
      r.detected_flags = PIANO_EF_PRESENT;
      r.suggested_icon = PIANO_ICON_UEFI;
      r.suggested_accent = 0xA855F7u;
      up_sanitize_name("UEFI", r.suggested_name, "UEFI");
      r.needs_bootshim = 1;
      r.payload_bytes = len;
      return r;
    }
  }

  snprintf(r.error, sizeof(r.error),
           "unsupported file (expected .uefi, AuxiliaryOS .img, SunUEFI app.bin/fd.bin/boot.img, UniXNU .bin, or raw UEFI .fd)");
  return r;
}

/* Unified converter: ANY supported file -> verified PIANO-UEFIv1 container */
static int build_uefi_from_file(const uint8_t *raw, size_t raw_len,
                                const char *kind_hint,
                                const char *opt_name, const char *opt_icon, uint32_t opt_accent,
                                int windows_menu_seconds,
                                const uint8_t *base_uefi, size_t base_len,
                                const uint8_t *bootshim, size_t bootshim_len,
                                const uint8_t *pogo_lz4, size_t pogo_len,
                                uint8_t **out_buf, size_t *out_len,
                                struct uefi_inspect_result *info_out) {
  struct uefi_inspect_result r = inspect_uefi_buffer(raw, raw_len, kind_hint);
  if (!r.valid) {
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
      r.valid = 0;
      if (info_out) *info_out = r;
      return -1;
    }
  } else {
    up_sanitize_name(r.suggested_name, final_name, "UEFI");
  }

  /* Case 1: Already PIANO-UEFIv1 -> re-stamp optional metadata / pogo if requested, or pass through */
  if (!strcmp(r.source_format, "piano_uefi")) {
    struct uefi_pkg_header h;
    char tmp_err[128] = {0};
    if (parse_uefi_pkg(raw, raw_len, &h, tmp_err, sizeof(tmp_err)) != 0) {
      snprintf(r.error, sizeof(r.error), "%s", tmp_err);
      r.valid = 0; if (info_out) *info_out = r; return -1;
    }
    uint8_t *buf = NULL;
    size_t bytes = raw_len;
    if (h.kind == PIANO_ENTRY_KIND_AUXOS && windows_menu_seconds != -2) {
      if (repack_aux_components(raw, raw_len, h.p, h.pogo_rel, h.pogo_bytes,
                                windows_menu_seconds, &buf, &bytes)) {
        snprintf(r.error, sizeof(r.error), "Unsupported AuxiliaryOS initramfs or Windows policy");
        r.valid = 0; if (info_out) *info_out = r; return -1;
      }
      for (unsigned i = 0; i < 7u; ++i) h.p[i] = up_le64(buf + 32u + i * 8u);
      h.pogo_rel = up_le64(buf + 88);
      h.pogo_bytes = up_le64(buf + 96);
      r.has_autoboot = windows_menu_seconds >= 0;
      r.windows_menu_seconds = windows_menu_seconds;
      r.payload_bytes = bytes;
    } else {
      buf = malloc(raw_len);
      if (!buf) { snprintf(r.error, sizeof(r.error), "out of memory"); r.valid = 0; if (info_out) *info_out = r; return -1; }
      memcpy(buf, raw, raw_len);
    }
    write_uefi_pkg_header(buf, bytes, h.kind, h.entry_flags, final_icon, final_accent,
                          final_name, h.p, h.pogo_rel, h.pogo_bytes);
    *out_buf = buf; *out_len = bytes;
    r.suggested_icon = final_icon; r.suggested_accent = final_accent; memcpy(r.suggested_name, final_name, 16);
    if (info_out) *info_out = r;
    return 0;
  }

  /* Case 2: AuxiliaryOS (.img or legacy PIANO-WINAUXv1) */
  if (!strcmp(r.source_format, "auxos_img") || !strcmp(r.source_format, "legacy_winaux")) {
    uint8_t *wbuf = NULL; size_t wlen = 0;
    struct aux_inspect_result ainfo;
    if (build_winaux_from_aux_img(raw, raw_len, pogo_lz4, pogo_len, windows_menu_seconds, &wbuf, &wlen, &ainfo) != 0) {
      snprintf(r.error, sizeof(r.error), "%s", ainfo.error[0] ? ainfo.error : "AuxOS conversion failed");
      r.valid = 0; if (info_out) *info_out = r; return -1;
    }
    /* Re-header the 4 KiB page 0 from PIANO-WINAUXv1 -> PIANO-UEFIv1 in place! */
    uint64_t p[7] = {
      up_le64(wbuf + 32), up_le64(wbuf + 40), up_le64(wbuf + 48),
      up_le64(wbuf + 56), up_le64(wbuf + 64),
      up_le64(wbuf + 72), up_le64(wbuf + 80)
    };
    uint64_t prel = up_le64(wbuf + 88), plen = up_le64(wbuf + 96);
    write_uefi_pkg_header(wbuf, wlen, PIANO_ENTRY_KIND_AUXOS, PIANO_EF_PRESENT,
                          final_icon, final_accent, final_name, p, prel, plen);
    r.has_autoboot = ainfo.has_autoboot;
    r.windows_menu_seconds = aux_menu_seconds(wbuf + p[5], (size_t)p[6]);
    r.pogo_bytes = plen;
    r.payload_bytes = wlen;
    r.suggested_icon = final_icon; r.suggested_accent = final_accent; memcpy(r.suggested_name, final_name, 16);
    *out_buf = wbuf; *out_len = wlen;
    if (info_out) *info_out = r;
    return 0;
  }

  /* Case 3: SunUEFI (legacy_linux, sunuefi_boot_img, sunuefi_app, sunuefi_fd) */
  if (!strcmp(r.source_format, "legacy_linux") || !strcmp(r.source_format, "sunuefi_boot_img") ||
      !strcmp(r.source_format, "sunuefi_app")  || !strcmp(r.source_format, "sunuefi_fd")) {
    const uint8_t *shim_p = NULL, *fd_p = NULL, *app_p = NULL, *pogo_p = pogo_lz4;
    size_t shim_n = 0, fd_n = 0, app_n = 0, pogo_n = pogo_len;

    if (!strcmp(r.source_format, "legacy_linux") || !strcmp(r.source_format, "sunuefi_boot_img")) {
      struct linux_inspect_result l = inspect_linux_buffer(raw, raw_len);
      if (!l.valid) { snprintf(r.error, sizeof(r.error), "%s", l.error); r.valid = 0; if (info_out) *info_out = r; return -1; }
      shim_p = raw + l.shim_off; shim_n = (size_t)l.shim_bytes;
      fd_p   = raw + l.fd_off;   fd_n   = (size_t)l.fd_bytes;
      app_p  = raw + l.app_off;  app_n  = (size_t)l.app_bytes;
      if (l.pogo_bytes) { pogo_p = raw + l.pogo_off; pogo_n = (size_t)l.pogo_bytes; }
    } else {
      /* Partial update (app.bin or fd.bin) -> merge with base PIANO-UEFIv1 or legacy PIANO-LINUXv1 */
      if (base_uefi && base_len >= UEFI_PAGE + 64u && !memcmp(base_uefi, kUefiPkgMagic, 16)) {
        struct uefi_pkg_header bh;
        char berr[128] = {0};
        if (parse_uefi_pkg(base_uefi, base_len, &bh, berr, sizeof(berr)) != 0 ||
            bh.kind != PIANO_ENTRY_KIND_UEFI_SUNUEFI) {
          snprintf(r.error, sizeof(r.error), "partial SunUEFI update requires valid SunUEFI base container");
          r.valid = 0; if (info_out) *info_out = r; return -1;
        }
        shim_p = base_uefi + bh.p[0];          shim_n = (size_t)bh.p[1];
        fd_p   = base_uefi + bh.p[0] + bh.p[1]; fd_n   = (size_t)bh.p[2];
        app_p  = base_uefi + bh.p[3];          app_n  = (size_t)bh.p[4];
        if (!pogo_p && bh.pogo_bytes) { pogo_p = base_uefi + bh.pogo_rel; pogo_n = (size_t)bh.pogo_bytes; }
      } else {
        struct linux_inspect_result b = inspect_linux_buffer(base_uefi, base_len);
        if (!b.valid || strcmp(b.kind, "prepacked_linux")) {
          snprintf(r.error, sizeof(r.error), "partial SunUEFI update (%s) requires valid SunUEFI base container", r.source_format);
          r.valid = 0; if (info_out) *info_out = r; return -1;
        }
        shim_p = base_uefi + b.shim_off; shim_n = (size_t)b.shim_bytes;
        fd_p   = base_uefi + b.fd_off;   fd_n   = (size_t)b.fd_bytes;
        app_p  = base_uefi + b.app_off;  app_n  = (size_t)b.app_bytes;
        if (!pogo_p && b.pogo_bytes) { pogo_p = base_uefi + b.pogo_off; pogo_n = (size_t)b.pogo_bytes; }
      }
      if (!strcmp(r.source_format, "sunuefi_app")) { app_p = raw; app_n = raw_len; }
      else                                         { fd_p  = raw; fd_n  = raw_len; }
    }

    size_t shim_off = UEFI_PAGE;
    size_t app_off  = up_align(shim_off + shim_n + fd_n, UEFI_PAGE);
    size_t pogo_off = pogo_n ? up_align(app_off + app_n, UEFI_PAGE) : 0u;
    size_t total    = pogo_n ? up_align(pogo_off + pogo_n, UEFI_PAGE) : up_align(app_off + app_n, UEFI_PAGE);

    uint8_t *buf = calloc(1, total);
    if (!buf) { snprintf(r.error, sizeof(r.error), "out of memory"); r.valid = 0; if (info_out) *info_out = r; return -1; }
    memcpy(buf + shim_off, shim_p, shim_n);
    memcpy(buf + shim_off + shim_n, fd_p, fd_n);
    memcpy(buf + app_off, app_p, app_n);
    if (pogo_n) memcpy(buf + pogo_off, pogo_p, pogo_n);

    uint64_t p[7] = { shim_off, shim_n, fd_n, app_off, app_n, 0, 0 };
    write_uefi_pkg_header(buf, total, PIANO_ENTRY_KIND_UEFI_SUNUEFI, PIANO_EF_PRESENT,
                          final_icon, final_accent, final_name, p, pogo_off, pogo_n);
    r.pogo_bytes = pogo_n;
    r.payload_bytes = total;
    r.suggested_icon = final_icon; r.suggested_accent = final_accent; memcpy(r.suggested_name, final_name, 16);
    *out_buf = buf; *out_len = total;
    if (info_out) *info_out = r;
    return 0;
  }

  /* Case 4: UEFI_RAW (legacy_macos, multiboot_macos_img, unixnu_bin, uefi_bootshim_fd, raw_uefi_fd) */
  const uint8_t *pay = raw;
  size_t pay_n = raw_len;
  int prepend_shim = 0;
  if (!strcmp(r.source_format, "legacy_macos") || !strcmp(r.source_format, "multiboot_macos_img")) {
    struct macos_inspect_result m = inspect_macos_buffer(raw, raw_len);
    if (!m.valid) { snprintf(r.error, sizeof(r.error), "%s", m.error); r.valid = 0; if (info_out) *info_out = r; return -1; }
    pay = raw + m.payload_off;
    pay_n = (size_t)m.payload_bytes;
  } else if (!strcmp(r.source_format, "raw_uefi_fd")) {
    if (!bootshim || bootshim_len < 64u || bootshim_len > UEFI_PAGE) {
      snprintf(r.error, sizeof(r.error), "raw UEFI .fd requires --bootshim (432 B BootShim)");
      r.valid = 0; if (info_out) *info_out = r; return -1;
    }
    /* ARMd is also used by the Quad UniXNU shim's Linux Image header.
     * Its image_size covers the shim and FD, rounded to a page. */
    if (!memcmp(bootshim + 56, "ARMd", 4)) {
      uint64_t fd_base = up_le64(bootshim + 8);
      uint64_t image_size = up_le64(bootshim + 16);
      int unixnu_shim = bootshim_len == 192u && fd_base == 0 &&
                        up_le64(bootshim + 24) == 0xAu &&
                        up_le32(bootshim) == 0x10000601u && /* adr x1, FD at +192 */
                        up_le32(bootshim + 4) == 0x1400000Fu && /* b +0x3c to code at 0x40 */
                        up_le32(bootshim + 0x50) == 0xD2A00606u; /* mov x6, #0x300000 */
      if (unixnu_shim) {
        if (pay_n != UEFI_FD_3MB || image_size != up_align(bootshim_len + pay_n, UEFI_PAGE)) {
          snprintf(r.error, sizeof(r.error), "raw UEFI .fd size does not match the UniXNU BootShim");
          r.valid = 0; if (info_out) *info_out = r; return -1;
        }
        r.detected_flags |= PIANO_EF_ZERO_X0;
      } else if (!fd_base || (fd_base & (UEFI_PAGE - 1u)) || image_size != pay_n) {
        snprintf(r.error, sizeof(r.error), "raw UEFI .fd size does not match BootShim FD_SIZE; provide a matching shim");
        r.valid = 0; if (info_out) *info_out = r; return -1;
      }
    }
    prepend_shim = 1;
  }

  size_t entry_len = (prepend_shim ? bootshim_len : 0u) + pay_n;
  size_t pogo_off = pogo_len ? up_align(UEFI_PAGE + entry_len, UEFI_PAGE) : 0u;
  size_t total    = pogo_len ? up_align(pogo_off + pogo_len, UEFI_PAGE) : up_align(UEFI_PAGE + entry_len, UEFI_PAGE);
  uint8_t *buf = calloc(1, total);
  if (!buf) { snprintf(r.error, sizeof(r.error), "out of memory"); r.valid = 0; if (info_out) *info_out = r; return -1; }
  if (prepend_shim) {
    memcpy(buf + UEFI_PAGE, bootshim, bootshim_len);
    memcpy(buf + UEFI_PAGE + bootshim_len, pay, pay_n);
  } else {
    memcpy(buf + UEFI_PAGE, pay, pay_n);
  }
  if (pogo_len) memcpy(buf + pogo_off, pogo_lz4, pogo_len);

  uint64_t p[7] = { UEFI_PAGE, entry_len, 0, 0, 0, 0, 0 };
  write_uefi_pkg_header(buf, total, PIANO_ENTRY_KIND_UEFI_RAW, r.detected_flags,
                        final_icon, final_accent, final_name, p, pogo_off, pogo_len);
  r.pogo_bytes = pogo_len;
  r.payload_bytes = total;
  r.suggested_icon = final_icon; r.suggested_accent = final_accent; memcpy(r.suggested_name, final_name, 16);
  *out_buf = buf; *out_len = total;
  if (info_out) *info_out = r;
  return 0;
}

#endif
