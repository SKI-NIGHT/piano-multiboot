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
  char source_format[32]; /* piano_uefi | auxos_img | sunuefi_boot_img | unixnu_bin | uefi_bootshim_fd */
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
  char error[320];
};

#define UP_UNSUPPORTED_MSG \
  "unsupported file (expected PIANO-UEFIv1 .uefi, official SunUEFI boot.img, AuxiliaryOS .img, or a UEFI image with its own BootShim)"

static struct uefi_inspect_result inspect_uefi_buffer(const uint8_t *buf, size_t len) {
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

  /* 2. ANDROID! boot.img: AuxiliaryOS (v0..v2) or official SunUEFI combined boot.img (v3/v4) */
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
    struct sunuefi_split_result s = inspect_sunuefi_split(buf, len);
    if (s.valid) {
      r.valid = 1;
      snprintf(r.source_format, sizeof(r.source_format), "sunuefi_boot_img");
      r.detected_kind = PIANO_ENTRY_KIND_UEFI_SUNUEFI;
      r.detected_flags = PIANO_EF_PRESENT;
      r.suggested_icon = PIANO_ICON_LINUX;
      r.suggested_accent = 0xF59E0Bu;
      up_sanitize_name("LINUX", r.suggested_name, "LINUX");
      r.payload_bytes = s.shim_bytes + s.fd_bytes + s.app_bytes;
      return r;
    }
    snprintf(r.error, sizeof(r.error), "%s; " UP_UNSUPPORTED_MSG, s.error);
    return r;
  }

  /* 3. BootShim + UEFI FD (+ optional appended DTB), e.g. UniXNU / Project Mu builds */
  if (len >= 0x20000u && len <= 0x1000000u) {
    size_t fvh_off = 0, fdt_off = 0;
    size_t probe = len < 65536u ? len : 65536u;
    if (sb_find_bytes(buf, probe, "_FVH", 4u, &fvh_off)) {
      r.has_fvh = 1;
      r.has_fdt = (len > 0x100000u && sb_find_bytes(buf + 0x100000u, len - 0x100000u, "\xd0\x0d\xfe\xed", 4u, &fdt_off));
      int has_shim_prefix = (fvh_off >= 0x80u && (up_le32(buf) != 0u || up_le32(buf + 4) != 0u));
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
      snprintf(r.error, sizeof(r.error),
               "UEFI FD without an embedded BootShim is not supported; use an image that carries its own BootShim");
      return r;
    }
  }

  snprintf(r.error, sizeof(r.error), UP_UNSUPPORTED_MSG);
  return r;
}

/* Unified converter: supported file -> verified PIANO-UEFIv1 container */
static int build_uefi_from_file(const uint8_t *raw, size_t raw_len,
                                const char *opt_name, const char *opt_icon, uint32_t opt_accent,
                                int windows_menu_seconds,
                                uint8_t **out_buf, size_t *out_len,
                                struct uefi_inspect_result *info_out) {
  struct uefi_inspect_result r = inspect_uefi_buffer(raw, raw_len);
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

  /* Case 1: Already PIANO-UEFIv1 -> re-stamp metadata / AuxiliaryOS policy */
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

  /* Case 2: AuxiliaryOS ANDROID! boot.img */
  if (!strcmp(r.source_format, "auxos_img")) {
    uint8_t *wbuf = NULL; size_t wlen = 0;
    struct aux_inspect_result ainfo;
    if (build_aux_container(raw, raw_len, windows_menu_seconds, &wbuf, &wlen, &ainfo) != 0) {
      snprintf(r.error, sizeof(r.error), "%s", ainfo.error[0] ? ainfo.error : "AuxOS conversion failed");
      r.valid = 0; if (info_out) *info_out = r; return -1;
    }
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

  /* Case 3: Official SunUEFI combined boot.img (SUNUEFI-SPLITv1) */
  if (!strcmp(r.source_format, "sunuefi_boot_img")) {
    struct sunuefi_split_result s = inspect_sunuefi_split(raw, raw_len);
    if (!s.valid) { snprintf(r.error, sizeof(r.error), "%s", s.error); r.valid = 0; if (info_out) *info_out = r; return -1; }
    size_t shim_n = (size_t)s.shim_bytes, fd_n = (size_t)s.fd_bytes, app_n = (size_t)s.app_bytes;
    size_t shim_off = UEFI_PAGE;
    size_t app_off  = up_align(shim_off + shim_n + fd_n, UEFI_PAGE);
    size_t total    = up_align(app_off + app_n, UEFI_PAGE);

    uint8_t *buf = calloc(1, total);
    if (!buf) { snprintf(r.error, sizeof(r.error), "out of memory"); r.valid = 0; if (info_out) *info_out = r; return -1; }
    memcpy(buf + shim_off, raw + s.shim_off, shim_n);
    memcpy(buf + shim_off + shim_n, raw + s.fd_off, fd_n);
    memcpy(buf + app_off, raw + s.app_off, app_n);

    uint64_t p[7] = { shim_off, shim_n, fd_n, app_off, app_n, 0, 0 };
    write_uefi_pkg_header(buf, total, PIANO_ENTRY_KIND_UEFI_SUNUEFI, PIANO_EF_PRESENT,
                          final_icon, final_accent, final_name, p, 0, 0);
    r.pogo_bytes = 0;
    r.payload_bytes = total;
    r.suggested_icon = final_icon; r.suggested_accent = final_accent; memcpy(r.suggested_name, final_name, 16);
    *out_buf = buf; *out_len = total;
    if (info_out) *info_out = r;
    return 0;
  }

  /* Case 4: UEFI_RAW (unixnu_bin, uefi_bootshim_fd): payload already carries its BootShim */
  size_t total = up_align(UEFI_PAGE + raw_len, UEFI_PAGE);
  uint8_t *buf = calloc(1, total);
  if (!buf) { snprintf(r.error, sizeof(r.error), "out of memory"); r.valid = 0; if (info_out) *info_out = r; return -1; }
  memcpy(buf + UEFI_PAGE, raw, raw_len);
  uint64_t p[7] = { UEFI_PAGE, raw_len, 0, 0, 0, 0, 0 };
  write_uefi_pkg_header(buf, total, PIANO_ENTRY_KIND_UEFI_RAW, r.detected_flags,
                        final_icon, final_accent, final_name, p, 0, 0);
  r.pogo_bytes = 0;
  r.payload_bytes = total;
  r.suggested_icon = final_icon; r.suggested_accent = final_accent; memcpy(r.suggested_name, final_name, 16);
  *out_buf = buf; *out_len = total;
  if (info_out) *info_out = r;
  return 0;
}

#endif
