/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Native on-device AuxiliaryOS (.img / .bin) validator & PIANO-WINAUXv1 converter. */
#ifndef PIANO_AUX_IMPORT_H
#define PIANO_AUX_IMPORT_H
#include "gzip_inflate.h"
#include "lz4_frame_enc.h"
#include "sha256.h"
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aux_autoboot.generated.h"

struct aux_inspect_result {
  int valid;
  int is_prepacked_winaux;
  int has_autoboot;
  int dtb_matches_piano;
  uint64_t kernel_raw_bytes;
  uint64_t dtb_bytes;
  uint64_t initrd_bytes;
  uint64_t pogo_fw_bytes;
  size_t k_gz_off, k_gz_len;
  size_t dtb_off, dtb_len;
  size_t initrd_off, initrd_len;
  char error[160];
  char dtb_model[96];
};

static int mem_contains_ci(const uint8_t *hay, size_t hlen, const char *needle) {
  size_t nlen = strlen(needle);
  if (!nlen || nlen > hlen) return 0;
  for (size_t i = 0; i + nlen <= hlen; ++i) {
    size_t j = 0;
    while (j < nlen && tolower((unsigned char)hay[i + j]) == tolower((unsigned char)needle[j])) ++j;
    if (j == nlen) return 1;
  }
  return 0;
}

static uint32_t aux_le32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
static uint32_t aux_be32(const uint8_t *p) {
  return ((uint32_t)p[0]<<24) | ((uint32_t)p[1]<<16) | ((uint32_t)p[2]<<8) | (uint32_t)p[3];
}
static uint64_t aux_le64(const uint8_t *p) { return aux_le32(p) | ((uint64_t)aux_le32(p+4) << 32); }

static int parse_cpio_hex8(const uint8_t *p, uint32_t *out) {
  uint32_t v = 0;
  for (int i = 0; i < 8; ++i) {
    unsigned char c = p[i];
    uint32_t d;
    if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
    else if (c >= 'a' && c <= 'f') d = (uint32_t)(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') d = (uint32_t)(c - 'A' + 10);
    else return -1;
    v = (v << 4) | d;
  }
  *out = v;
  return 0;
}

static int cpio_find_trailer(const uint8_t *rd, size_t rlen, size_t *trailer_off, uint32_t *max_ino,
                             int *has_autoboot, int *current_script) {
  if (rlen < 110u || (memcmp(rd, "070701", 6) && memcmp(rd, "070702", 6))) return -1;
  size_t pos = 0;
  uint32_t max_i = 0x200000u;
  int found_ab = 0;
  int found_script = 0;
  while (pos + 110u <= rlen && (!memcmp(rd + pos, "070701", 6) || !memcmp(rd + pos, "070702", 6))) {
    uint32_t ino = 0, fsz = 0, nsz = 0;
    if (parse_cpio_hex8(rd + pos + 6, &ino) ||
        parse_cpio_hex8(rd + pos + 54, &fsz) ||
        parse_cpio_hex8(rd + pos + 94, &nsz)) return -1;
    if (ino > max_i) max_i = ino;
    if (nsz == 0 || pos + 110u + nsz > rlen) return -1;
    const char *name = (const char *)(rd + pos + 110u);
    if (nsz == 11u && !memcmp(name, "TRAILER!!!", 10)) {
      if (trailer_off) *trailer_off = pos;
      if (max_ino) *max_ino = max_i;
      if (has_autoboot) *has_autoboot = found_ab;
      if (current_script) *current_script = found_script;
      return 0;
    }
    if (rd[pos + 110u + nsz - 1u] != 0) return -1;
    if (!strcmp(name, "etc/esysmgr/units/autoboot-windows.yaml") ||
        !strcmp(name, "./etc/esysmgr/units/autoboot-windows.yaml")) found_ab = 1;
    size_t doff = (pos + 110u + nsz + 3u) & ~(size_t)3u;
    if (doff > rlen || fsz > rlen - doff) return -1;
    if (nsz > 2u && !memcmp(name, "./", 2)) name += 2;
    if (current_script && !strcmp(name, "etc/esysmgr/piano-autoboot-windows.sh")) {
      found_script = fsz == sizeof(kAutobootWindowsScript) - 1u &&
                     !memcmp(rd + doff, kAutobootWindowsScript, fsz);
    }
    pos = (doff + fsz + 3u) & ~(size_t)3u;
  }
  return -1;
}

static size_t append_cpio_entry(uint8_t *dst, const char *name, uint32_t mode,
                                const uint8_t *data, size_t dlen, uint32_t ino) {
  size_t nlen = strlen(name) + 1u;
  uint32_t nlink = ((mode & 0170000u) == 0040000u) ? 2u : 1u;
  char hdr[111];
  snprintf(hdr, sizeof(hdr),
           "070701%08X%08X0000000000000000%08X00000000%08X00000000000000000000000000000000%08X00000000",
           ino, mode, nlink, (unsigned)dlen, (unsigned)nlen);
  size_t p = 0;
  memcpy(dst + p, hdr, 110u); p += 110u;
  memcpy(dst + p, name, nlen); p += nlen;
  while (p & 3u) dst[p++] = 0;
  if (dlen) { memcpy(dst + p, data, dlen); p += dlen; }
  while (p & 3u) dst[p++] = 0;
  return p;
}

/* Validate either a raw AuxiliaryOS v0 boot.img OR a pre-packed PIANO-WINAUXv1 .bin */
static struct aux_inspect_result inspect_aux_buffer(const uint8_t *buf, size_t len, uint8_t **out_raw_kernel) {
  struct aux_inspect_result r;
  memset(&r, 0, sizeof(r));
  if (out_raw_kernel) *out_raw_kernel = NULL;

  /* Case A: Pre-packed PIANO-WINAUXv1 binary */
  if (len >= 4096u + 64u && !memcmp(buf, "PIANO-WINAUXv1\0", 16)) {
    if (aux_le32(buf + 16) != 1u || aux_le32(buf + 20) != 160u || aux_le64(buf + 24) != len) {
      snprintf(r.error, sizeof(r.error), "PIANO-WINAUXv1 header invalid or truncated");
      return r;
    }
    uint8_t psha[32];
    piano_sha256(buf + 4096u, len - 4096u, psha);
    if (memcmp(psha, buf + 112, 32)) {
      snprintf(r.error, sizeof(r.error), "PIANO-WINAUXv1 internal SHA-256 mismatch");
      return r;
    }
    uint64_t ko = aux_le64(buf + 32), kb = aux_le64(buf + 40);
    uint64_t ks = aux_le64(buf + 48), d = aux_le64(buf + 56), ds = aux_le64(buf + 64);
    uint64_t i = aux_le64(buf + 72), is = aux_le64(buf + 80);
    uint64_t po = aux_le64(buf + 88), ps = aux_le64(buf + 96);
    if (ko < 4096u || ko > len || kb < 64u || kb > len - ko ||
        ks < 0x100000u || ks > 0x4000000u ||
        d < ko + kb || d > len || ds < 64u || ds > len - d ||
        i < d + ds || i > len || is < 4096u || is > 0x100000u || is > len - i ||
        (ps && (po < i + is || po > len || ps < 64u || ps > len - po)) || (!ps && po)) {
      snprintf(r.error, sizeof(r.error), "PIANO-WINAUXv1 invalid component extents");
      return r;
    }
    r.valid = 1;
    r.is_prepacked_winaux = 1;
    r.dtb_matches_piano = 1;
    r.kernel_raw_bytes = aux_le64(buf + 48);
    r.dtb_bytes = aux_le64(buf + 64);
    r.initrd_bytes = aux_le64(buf + 80);
    r.pogo_fw_bytes = aux_le64(buf + 96);
    r.initrd_off = (size_t)i;
    r.initrd_len = (size_t)is;
    cpio_find_trailer(buf + i, (size_t)is, NULL, NULL, &r.has_autoboot, NULL);
    snprintf(r.dtb_model, sizeof(r.dtb_model), "PIANO-WINAUXv1 container");
    return r;
  }

  /* Case B: Raw AuxiliaryOS Android boot.img v0 */
  if (len < 4096u || memcmp(buf, "ANDROID!", 8)) {
    snprintf(r.error, sizeof(r.error), "Not an ANDROID! boot image or PIANO-WINAUXv1 file");
    return r;
  }
  uint32_t ksize = aux_le32(buf + 8), rsize = aux_le32(buf + 16);
  uint32_t psize = aux_le32(buf + 36), hver = aux_le32(buf + 40);
  if (hver != 0u) {
    snprintf(r.error, sizeof(r.error), "Not an AuxiliaryOS v0 image (header v%u — did you pick an Android boot.img?)", hver);
    return r;
  }
  if (psize != 2048u && psize != 4096u) {
    snprintf(r.error, sizeof(r.error), "Unsupported AuxiliaryOS page_size=%u", psize);
    return r;
  }
  uint64_t r_off = (uint64_t)psize + (((uint64_t)ksize + psize - 1u) & ~((uint64_t)psize - 1u));
  if (ksize < 1024u || rsize < 110u || rsize > 1024u * 1024u ||
      (uint64_t)psize + ksize > len || r_off + rsize > len) {
    snprintf(r.error, sizeof(r.error), "Invalid or truncated kernel/ramdisk bounds");
    return r;
  }

  const uint8_t *kr = buf + psize;
  if (kr[0] != 0x1Fu || kr[1] != 0x8Bu || kr[2] != 0x08u) {
    snprintf(r.error, sizeof(r.error), "AuxiliaryOS kernel is not gzip-compressed");
    return r;
  }

  /* Locate appended DTB at end of kernel region */
  size_t dtb_rel = 0, dtb_sz = 0;
  for (size_t off = 64u; off + 40u <= ksize; ++off) {
    if (kr[off] == 0xD0 && kr[off+1] == 0x0D && kr[off+2] == 0xFE && kr[off+3] == 0xED) {
      uint32_t ts = aux_be32(kr + off + 4);
      if (ts >= 4096u && ts <= 512u * 1024u && off + ts == ksize) {
        dtb_rel = off; dtb_sz = ts;
        break;
      }
    }
  }
  if (!dtb_sz) {
    snprintf(r.error, sizeof(r.error), "Missing appended DTB at end of AuxiliaryOS kernel");
    return r;
  }

  const uint8_t *dtb = kr + dtb_rel;
  r.dtb_matches_piano = (mem_contains_ci(dtb, dtb_sz, "piano") || mem_contains_ci(dtb, dtb_sz, "sm8750"));
  if (!r.dtb_matches_piano) {
    snprintf(r.error, sizeof(r.error), "Appended DTB is not for Xiaomi Pad 8 Pro (piano / sm8750)");
    return r;
  }
  /* Best-effort extract readable model string from DTB */
  for (size_t i = 0; i + 10 < dtb_sz; ++i) {
    if (!memcmp(dtb + i, "Xiaomi ", 7)) {
      size_t j = 0;
      while (i + j < dtb_sz && j + 1 < sizeof(r.dtb_model) && dtb[i + j] >= 0x20 && dtb[i + j] < 0x7F) {
        r.dtb_model[j] = (char)dtb[i + j]; j++;
      }
      r.dtb_model[j] = '\0';
      break;
    }
  }
  if (!r.dtb_model[0]) snprintf(r.dtb_model, sizeof(r.dtb_model), "SM8750 / piano DTB");

  /* Validate uncompressed newc cpio initramfs + TRAILER!!! */
  const uint8_t *rd = buf + r_off;
  int has_ab = 0;
  if (cpio_find_trailer(rd, rsize, NULL, NULL, &has_ab, NULL) != 0) {
    snprintf(r.error, sizeof(r.error), "Initramfs is not a valid uncompressed newc cpio with TRAILER!!!");
    return r;
  }

  /* Inflate gzip kernel with full RFC 1952 CRC32 + ISIZE verification */
  size_t kcap = 48u * 1024u * 1024u;
  uint8_t *kraw = (uint8_t *)malloc(kcap);
  if (!kraw) { snprintf(r.error, sizeof(r.error), "Out of memory"); return r; }
  size_t kraw_len = 0;
  int inf_rc = piano_gzip_inflate(kr, dtb_rel, kraw, kcap, &kraw_len);
  if (inf_rc != 0 || kraw_len < 64u || memcmp(kraw + 56, "ARMd", 4)) {
    free(kraw);
    snprintf(r.error, sizeof(r.error), "AuxiliaryOS kernel gzip inflate or ARMd magic check failed (rc=%d)", inf_rc);
    return r;
  }

  r.valid = 1;
  r.has_autoboot = has_ab;
  r.kernel_raw_bytes = kraw_len;
  r.dtb_bytes = dtb_sz;
  r.initrd_bytes = rsize;
  r.k_gz_off = psize; r.k_gz_len = dtb_rel;
  r.dtb_off = psize + dtb_rel; r.dtb_len = dtb_sz;
  r.initrd_off = (size_t)r_off; r.initrd_len = rsize;
  if (out_raw_kernel) *out_raw_kernel = kraw;
  else free(kraw);
  return r;
}

static int aux_control_initrd(const uint8_t *rd, size_t len, int seconds,
                              uint8_t **out, size_t *out_len) {
  if (len > 0x100000u || seconds < -1 || seconds > 60) return -1;
  const char *dirs[] = {"etc", "etc/esysmgr", "etc/esysmgr/units"};
  const char *script = "etc/esysmgr/piano-autoboot-windows.sh";
  const char *unit = "etc/esysmgr/units/autoboot-windows.yaml";
  const char *marker = "tmp/.bootmenu-shown";
  int seen_tmp = 0, seen_marker = 0;
  uint8_t *copy = calloc(1, len + 4096u + sizeof(kAutobootWindowsScript) + sizeof(kAutobootWindowsYaml));
  if (!copy) return -1;
  uint32_t max_ino = 0x200000u;
  unsigned seen = 0;
  size_t pos = 0, used = 0;
  int found = 0;
  while (pos + 110u <= len) {
    const uint8_t *p = rd + pos;
    uint32_t ino, size, nsz;
    if ((memcmp(p, "070701", 6) && memcmp(p, "070702", 6)) ||
        parse_cpio_hex8(p + 6, &ino) || parse_cpio_hex8(p + 54, &size) ||
        parse_cpio_hex8(p + 94, &nsz) || !nsz || nsz > len - pos - 110u) goto invalid;
    size_t name_end = pos + 110u + nsz;
    size_t doff = (name_end + 3u) & ~(size_t)3u;
    if (rd[name_end - 1u] || doff > len || size > len - doff) goto invalid;
    size_t next = (doff + size + 3u) & ~(size_t)3u;
    if (next > len) goto invalid;
    const char *name = (const char *)p + 110u;
    if (nsz > 2u && !memcmp(name, "./", 2)) name += 2;
    if (!strcmp(name, "TRAILER!!!")) {
      for (size_t i = next; i < len; ++i) if (rd[i]) goto invalid;
      found = 1;
      break;
    }
    int is_marker = !strcmp(name, marker);
    int owned_marker = is_marker && size == sizeof(kAutobootMenuMarker) - 1u &&
                       !memcmp(rd + doff, kAutobootMenuMarker, size);
    if (strcmp(name, unit) && strcmp(name, script) && !owned_marker) {
      if (!strcmp(name, "tmp")) seen_tmp = 1;
      if (is_marker) seen_marker = 1;
      memcpy(copy + used, p, next - pos);
      used += next - pos;
      if (ino > max_ino) max_ino = ino;
      for (unsigned j = 0; j < 3u; ++j)
        if (!strcmp(name, dirs[j])) seen |= 1u << j;
    }
    pos = next;
  }
  if (!found) goto invalid;
  if (seconds < 0 && used == pos) {
    memcpy(copy, rd, len);
    used = len;
  } else {
    if (seconds >= 0) {
      char yaml[sizeof(kAutobootWindowsYaml) + 8u];
      int yaml_len = snprintf(yaml, sizeof(yaml), kAutobootWindowsYaml, (unsigned)seconds);
      if (max_ino > UINT32_MAX - 7u || yaml_len < 0 || (size_t)yaml_len >= sizeof(yaml)) goto invalid;
      for (unsigned j = 0; j < 3u; ++j)
        if (!(seen & (1u << j)))
          used += append_cpio_entry(copy + used, dirs[j], 0040755u, NULL, 0, ++max_ino);
      used += append_cpio_entry(copy + used, script, 0100644u,
                               (const uint8_t *)kAutobootWindowsScript, sizeof(kAutobootWindowsScript) - 1u, ++max_ino);
      used += append_cpio_entry(copy + used, unit, 0100644u,
                               (const uint8_t *)yaml, (size_t)yaml_len, ++max_ino);
      if (!seconds && !seen_marker) {
        if (!seen_tmp)
          used += append_cpio_entry(copy + used, "tmp", 0041777u, NULL, 0, ++max_ino);
        used += append_cpio_entry(copy + used, marker, 0100644u,
                                  (const uint8_t *)kAutobootMenuMarker,
                                  sizeof(kAutobootMenuMarker) - 1u, ++max_ino);
      }
    }
    used += append_cpio_entry(copy + used, "TRAILER!!!", 0u, NULL, 0, 0);
    used = (used + 511u) & ~(size_t)511u;
    if (used < 4096u) used = 4096u;
    if (used > 0x100000u) goto invalid;
  }
  *out = copy;
  *out_len = used;
  return 0;
invalid:
  free(copy);
  return -1;
}

static int aux_menu_seconds(const uint8_t *rd, size_t len) {
  static const char key[] = "/etc/esysmgr/piano-autoboot-windows.sh, \"";
  for (size_t i = 0; i + sizeof(key) + 1u < len; ++i) {
    if (memcmp(rd + i, key, sizeof(key) - 1u)) continue;
    size_t j = i + sizeof(key) - 1u;
    if (rd[j] < '0' || rd[j] > '9') continue;
    int n = rd[j++] - '0';
    if (rd[j] >= '0' && rd[j] <= '9') n = n * 10 + rd[j++] - '0';
    if (rd[j] == '"' && rd[j + 1] == ']' && n <= 60) return n;
  }
  return -1;
}

/* Package already-compressed components without changing kernel, DTB or Pogo bytes. */
static int pack_aux_components(const uint8_t *klz4, size_t klz4_len, size_t kraw_len,
                               const uint8_t *dtb, size_t dtb_len, const uint8_t *rd, size_t rd_len,
                               const uint8_t *pogo, size_t pogo_len,
                               uint8_t **out_buf, size_t *out_len) {
  size_t k_off = 4096u;
  size_t d_off = (k_off + klz4_len + 4095u) & ~(size_t)4095u;
  size_t i_off = (d_off + dtb_len + 4095u) & ~(size_t)4095u;
  size_t p_off = pogo_len ? (i_off + rd_len + 4095u) & ~(size_t)4095u : 0u;
  size_t total = ((p_off ? p_off + pogo_len : i_off + rd_len) + 4095u) & ~(size_t)4095u;
  uint8_t *out = calloc(1, total);
  if (!out) return -1;
  memcpy(out + k_off, klz4, klz4_len);
  memcpy(out + d_off, dtb, dtb_len);
  memcpy(out + i_off, rd, rd_len);
  if (p_off) memcpy(out + p_off, pogo, pogo_len);
  memcpy(out, "PIANO-WINAUXv1\0", 16);
  uint32_t ver = 1u, hsz = 160u;
  memcpy(out + 16, &ver, 4); memcpy(out + 20, &hsz, 4);
  uint64_t fields[11] = {
    total, k_off, klz4_len, kraw_len, d_off, dtb_len, i_off, rd_len,
    p_off, p_off ? pogo_len : 0u, 0u
  };
  memcpy(out + 24, fields, sizeof(fields));
  piano_sha256(out + 4096u, total - 4096u, out + 112);
  *out_buf = out;
  *out_len = total;
  return 0;
}

static int repack_aux_components(const uint8_t *src, size_t len, const uint64_t p[7],
                                 uint64_t poff, uint64_t plen, int seconds,
                                 uint8_t **out, size_t *out_len) {
  if (p[0] > len || p[1] > len - p[0] || p[3] > len || p[4] > len - p[3] ||
      p[5] > len || p[6] > len - p[5] || poff > len || plen > len - poff) return -1;
  uint8_t *rd = NULL; size_t rd_len = 0;
  if (aux_control_initrd(src + p[5], (size_t)p[6], seconds, &rd, &rd_len)) return -1;
  int rc = pack_aux_components(src + p[0], (size_t)p[1], (size_t)p[2],
                               src + p[3], (size_t)p[4], rd, rd_len, src + poff, (size_t)plen,
                               out, out_len);
  free(rd);
  return rc;
}

static int build_winaux_from_aux_img(const uint8_t *aux_buf, size_t aux_len,
                                     const uint8_t *pogo_lz4, size_t pogo_len, int seconds,
                                     uint8_t **out_buf, size_t *out_len, struct aux_inspect_result *out_info) {
  uint8_t *kraw = NULL;
  struct aux_inspect_result r = inspect_aux_buffer(aux_buf, aux_len, &kraw);
  if (out_info) *out_info = r;
  if (!r.valid) { free(kraw); return -1; }
  if (r.is_prepacked_winaux) {
    if (seconds == -2) {
      uint8_t *copy = malloc(aux_len);
      if (!copy) return -1;
      memcpy(copy, aux_buf, aux_len);
      *out_buf = copy;
      *out_len = aux_len;
      return 0;
    }
    uint64_t p[7];
    for (unsigned i = 0; i < 7u; ++i) p[i] = aux_le64(aux_buf + 32u + i * 8u);
    if (repack_aux_components(aux_buf, aux_len, p, aux_le64(aux_buf+88), aux_le64(aux_buf+96),
                              seconds, out_buf, out_len)) return -1;
  } else {
    uint8_t *klz4 = NULL;
    size_t klz4_len = 0, rd_len = r.initrd_len;
    if (piano_lz4_frame_compress(kraw, (size_t)r.kernel_raw_bytes, &klz4, &klz4_len)) {
      free(kraw);
      return -1;
    }
    free(kraw);
    const uint8_t *rd = aux_buf + r.initrd_off;
    uint8_t *replacement = NULL;
    int mode = seconds == -2 && !r.has_autoboot ? AUX_DEFAULT_WINDOWS_MENU_SECONDS : seconds;
    if (mode != -2 && aux_control_initrd(rd, rd_len, mode, &replacement, &rd_len)) {
      free(klz4);
      return -1;
    }
    int rc = pack_aux_components(klz4, klz4_len, (size_t)r.kernel_raw_bytes,
                                 aux_buf + r.dtb_off, r.dtb_len, replacement ? replacement : rd, rd_len,
                                 pogo_lz4, pogo_len >= 64u ? pogo_len : 0u, out_buf, out_len);
    free(replacement);
    free(klz4);
    if (rc) return rc;
  }
  if (out_info) {
    out_info->initrd_bytes = aux_le64(*out_buf + 80);
    out_info->pogo_fw_bytes = aux_le64(*out_buf + 96);
    int ab = 0;
    cpio_find_trailer(*out_buf + aux_le64(*out_buf + 72), (size_t)out_info->initrd_bytes, NULL, NULL, &ab, NULL);
    out_info->has_autoboot = ab;
  }
  return 0;
}
#endif
