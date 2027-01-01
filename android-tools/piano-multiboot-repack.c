/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Unified Entry-Table MultiBoot v2 (PIANO-MULTIv2 + PIANO-UEFIv1) BOOT repacker,
 * unified UEFI/AuxOS auto-detecting importer, running-kernel verifier,
 * lossless migrator (PIANO-MULTIv2 / SUNUEFI-SPLITv1),
 * status inspector & byte-exact stock restorer. */
#define _GNU_SOURCE
#include "../selector/BootRequest.h"
#include "../selector/BootSelect.h"
#include "uefi_pkg.h"
#include "sha256.h"
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <linux/fs.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define PAGE                    4096u
#define BOOT_BYTES              (96u * 1024u * 1024u)
#define META_SIZE               1024u
#define CATALOG_HEADER          320u
#define CATALOG_LIMIT           (2u * 1024u * 1024u)
#define MAX_SELECTOR            (128u * 1024u)
#define AVB_RESERVE_BYTES       69632u

/* Official SunUEFI combined-boot restore catalog */
#define LEGACY_SUN_CAT_HEADER   320u

static const unsigned char multiv2_magic[16]  = "PIANO-MULTIv2\0\0";
static const unsigned char catalog_magic[16]  = "PIANO-RSTRv1\0\0\0";
static const unsigned char request_magic[16]  = "PIANO-NEXTv1\0\0\0";
static const unsigned char sun_split[16]      = "SUNUEFI-SPLITv1";
static const unsigned char sun_rstr_magic[16] = "SUNUEFI-RSTRv1\0";

static uint32_t le32(const unsigned char *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint64_t le64(const unsigned char *p) { return le32(p) | ((uint64_t)le32(p + 4) << 32); }
static uint32_t be32(const unsigned char *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
static uint64_t be64(const unsigned char *p) { return ((uint64_t)be32(p) << 32) | be32(p + 4); }
static void put32(unsigned char *p, uint32_t v) {
  p[0]=(unsigned char)v; p[1]=(unsigned char)(v>>8); p[2]=(unsigned char)(v>>16); p[3]=(unsigned char)(v>>24);
}
static void put64(unsigned char *p, uint64_t v) { put32(p, (uint32_t)v); put32(p + 4, (uint32_t)(v >> 32)); }
static void put_be32(unsigned char *p, uint32_t v) {
  p[0]=(unsigned char)(v>>24); p[1]=(unsigned char)(v>>16); p[2]=(unsigned char)(v>>8); p[3]=(unsigned char)v;
}
static void put_be64(unsigned char *p, uint64_t v) { put_be32(p, (uint32_t)(v >> 32)); put_be32(p + 4, (uint32_t)v); }
static uint64_t align_to(uint64_t n, uint64_t u) { return (n + u - 1u) & ~(u - 1u); }

static void op_progress(int pct, const char *fmt, ...) {
  const char *p = getenv("PIANO_PROGRESS_LOG");
  if (!p || !p[0]) return;
  FILE *fp = fopen(p, "a");
  if (!fp) return;
  time_t now = time(NULL);
  struct tm tmv;
  localtime_r(&now, &tmv);
  fprintf(fp, "%02d:%02d:%02d|%d|", tmv.tm_hour, tmv.tm_min, tmv.tm_sec, pct);
  va_list ap;
  va_start(ap, fmt);
  vfprintf(fp, fmt, ap);
  va_end(ap);
  fputc('\n', fp);
  fclose(fp);
}

static void fail(const char *msg) {
  op_progress(-1, "ERROR: %s", msg);
  fprintf(stderr, "piano-multiboot-repack: %s\n", msg);
  exit(1);
}
static void require(int ok, const char *msg) { if (!ok) fail(msg); }

static void hex_encode(const uint8_t *in, size_t n, char *out) {
  for (size_t i = 0; i < n; ++i) snprintf(out + i * 2, 3, "%02x", in[i]);
}

static void json_escape(const char *src, char *dst, size_t cap) {
  size_t o = 0;
  for (size_t i = 0; src && src[i] && o + 2 < cap; ++i) {
    unsigned char c = (unsigned char)src[i];
    if (c == '"' || c == '\\') { dst[o++] = '\\'; dst[o++] = (char)c; }
    else if (c >= 0x20 && c < 0x7F) dst[o++] = (char)c;
  }
  dst[o] = '\0';
}

static int parse_hex(const char *hex, uint8_t *out, size_t n) {
  if (!hex || strlen(hex) != n * 2) return -1;
  for (size_t i = 0; i < n; ++i) {
    unsigned v = 0;
    for (unsigned j = 0; j < 2; ++j) {
      char c = hex[i * 2 + j];
      unsigned d;
      if (c >= '0' && c <= '9') d = (unsigned)(c - '0');
      else if (c >= 'a' && c <= 'f') d = (unsigned)(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F') d = (unsigned)(c - 'A' + 10);
      else return -1;
      v = (v << 4) | d;
    }
    out[i] = (uint8_t)v;
  }
  return 0;
}

static uint32_t parse_accent_hex(const char *s) {
  if (!s || !s[0]) return 0u;
  if (*s == '#') ++s;
  if (strlen(s) != 6u) return 0u;
  uint8_t rgb[3];
  if (parse_hex(s, rgb, 3u) != 0) return 0u;
  return ((uint32_t)rgb[0] << 16) | ((uint32_t)rgb[1] << 8) | rgb[2];
}

static int file_exists(const char *path) {
  struct stat st;
  return path && path[0] && stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static int transfer_all(int fd, unsigned char *buf, size_t len, off_t off, int write_mode) {
  size_t done = 0;
  while (done < len) {
    size_t step = len - done;
    if (step > 4u * 1024u * 1024u) step = 4u * 1024u * 1024u;
    ssize_t n = write_mode ? pwrite(fd, buf + done, step, off + (off_t)done)
                           : pread(fd, buf + done, step, off + (off_t)done);
    if (n < 0) { if (errno == EINTR) continue; return -1; }
    if (n == 0) return -1;
    done += (size_t)n;
  }
  return 0;
}

struct blob { unsigned char *data; size_t size; };

static struct blob read_file_exact(const char *path, size_t max_bytes) {
  int fd = open(path, O_RDONLY | O_CLOEXEC);
  require(fd >= 0, "cannot open input file");
  struct stat st;
  require(!fstat(fd, &st), "fstat failed");
  uint64_t sz = 0;
  if (S_ISBLK(st.st_mode)) {
    require(!ioctl(fd, BLKGETSIZE64, &sz), "BLKGETSIZE64 failed");
  } else {
    require(S_ISREG(st.st_mode), "unsupported file type");
    sz = (uint64_t)st.st_size;
  }
  require(sz > 0 && sz <= max_bytes, "file size out of bounds");
  struct blob b = { .data = malloc((size_t)sz), .size = (size_t)sz };
  require(b.data != NULL, "out of memory");
  require(!transfer_all(fd, b.data, b.size, 0, 0), "read failed");
  close(fd);
  return b;
}

static void write_target_verified(const char *path, const unsigned char *data, size_t size) {
  struct stat info;
  int existed = (stat(path, &info) == 0);
  if (existed && S_ISBLK(info.st_mode)) {
    uint64_t bsz = 0;
    int rfd = open(path, O_RDONLY | O_CLOEXEC);
    require(rfd >= 0, "cannot open block device");
    require(!ioctl(rfd, BLKGETSIZE64, &bsz) && bsz == size, "block device size mismatch (expected 96 MiB)");
    int ro = 0, restore_ro = 0;
    require(!ioctl(rfd, BLKROGET, &ro), "BLKROGET failed");
    if (ro) {
      int rw = 0;
      require(!ioctl(rfd, BLKROSET, &rw), "BLKROSET rw failed");
      restore_ro = 1;
    }
    int wfd = open(path, O_RDWR | O_CLOEXEC);
    if (wfd < 0) {
      if (restore_ro) ioctl(rfd, BLKROSET, &ro);
      close(rfd);
      fail("cannot open block device O_RDWR");
    }
    struct stat opened;
    int ok = (!fstat(wfd, &opened) && info.st_dev == opened.st_dev && info.st_rdev == opened.st_rdev &&
              !transfer_all(wfd, (unsigned char *)data, size, 0, 1) && !fsync(wfd));
    if (ok) op_progress(92, "写入完成，正在执行 %zu MiB 逐字节读回校验...", size / (1024u * 1024u));
    unsigned char *verify = ok ? malloc(size) : NULL;
    if (ok && verify) {
      ok = (!transfer_all(wfd, verify, size, 0, 0) && !memcmp(verify, data, size));
    } else {
      ok = 0;
    }
    free(verify);
    close(wfd);
    if (restore_ro) ioctl(rfd, BLKROSET, &ro);
    close(rfd);
    require(ok, "block device write/readback verification failed");
  } else {
    require(!existed || S_ISREG(info.st_mode), "output target must be a regular file or block device");
    char tmp_path[1024];
    int tn = snprintf(tmp_path, sizeof(tmp_path), "%s.tmp.XXXXXX", path);
    require(tn > 0 && (size_t)tn < sizeof(tmp_path), "output path too long");
    int wfd = mkstemp(tmp_path);
    require(wfd >= 0, "cannot create temporary output file");
    (void)fchmod(wfd, 0644);
    int wok = (!transfer_all(wfd, (unsigned char *)data, size, 0, 1) && !fsync(wfd));
    int mok = 0;
    if (wok) {
      unsigned char *verify = malloc(size ? size : 1u);
      if (verify) {
        mok = (!transfer_all(wfd, verify, size, 0, 0) && !memcmp(verify, data, size));
        free(verify);
      }
    }
    close(wfd);
    if (!wok) {
      unlink(tmp_path);
      fail("file write failed");
    }
    if (!mok) {
      unlink(tmp_path);
      fail("output file readback mismatch");
    }
    if (rename(tmp_path, path) != 0) {
      unlink(tmp_path);
      fail("cannot atomically replace output file");
    }
  }
}

/* ============================================================================
 * Running Android Kernel Identity Verification (/proc/version vs BOOT GKI)
 * ============================================================================ */
static void extract_release_from_banner(const char *banner, char *out, size_t cap) {
  out[0] = '\0';
  const char *p = strstr(banner, "Linux version ");
  if (!p) return;
  p += 14;
  size_t i = 0;
  while (p[i] && p[i] != ' ' && p[i] != '\n' && p[i] != '\r' && i + 1 < cap) {
    out[i] = p[i]; ++i;
  }
  out[i] = '\0';
}

static void read_running_banner(const char *override_banner, char *out, size_t cap) {
  out[0] = '\0';
  if (override_banner && override_banner[0]) {
    snprintf(out, cap, "%s", override_banner);
  } else {
    int fd = open("/proc/version", O_RDONLY | O_CLOEXEC);
    if (fd >= 0) {
      ssize_t n = read(fd, out, cap - 1u);
      close(fd);
      if (n > 0) out[n] = '\0';
    }
  }
  size_t len = strlen(out);
  while (len > 0 && (out[len - 1] == '\n' || out[len - 1] == '\r')) out[--len] = '\0';
}

static int verify_boot_matches_running_kernel(const unsigned char *stock_boot, uint32_t kbytes,
                                              const char *override_banner,
                                              char *boot_rel, size_t boot_rel_cap,
                                              char *run_rel, size_t run_rel_cap) {
  boot_rel[0] = '\0';
  run_rel[0] = '\0';
  char run_banner[512];
  read_running_banner(override_banner, run_banner, sizeof(run_banner));
  extract_release_from_banner(run_banner, run_rel, run_rel_cap);

  const unsigned char *k = stock_boot + PAGE;
  const char prefix[] = "Linux version ";
  const size_t plen = 14u;
  size_t rlen = strlen(run_banner);
  int exact_match = 0;

  for (size_t i = 0; i + plen + 8u <= kbytes; ++i) {
    if (k[i] == 'L' && !memcmp(k + i, prefix, plen)) {
      if (!boot_rel[0]) {
        char tmp[160];
        size_t take = (kbytes - i < sizeof(tmp) - 1u) ? (kbytes - i) : (sizeof(tmp) - 1u);
        memcpy(tmp, k + i, take); tmp[take] = '\0';
        extract_release_from_banner(tmp, boot_rel, boot_rel_cap);
      }
      if (rlen >= 20u && i + rlen <= kbytes && !memcmp(k + i, run_banner, rlen)) {
        exact_match = 1;
        break;
      }
    }
  }
  return exact_match;
}

static int json_get_str(const char *json, const char *key, char *out, size_t cap) {
  char pat[128];
  snprintf(pat, sizeof(pat), "\"%s\"", key);
  const char *p = strstr(json, pat);
  if (!p) return -1;
  p += strlen(pat);
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ':') ++p;
  if (*p != '"') return -1;
  ++p;
  size_t i = 0;
  while (*p && *p != '"' && i + 1 < cap) out[i++] = *p++;
  if (*p != '"') return -1;
  out[i] = '\0';
  return 0;
}

static int json_get_u64(const char *json, const char *key, uint64_t *out) {
  char pat[128];
  snprintf(pat, sizeof(pat), "\"%s\"", key);
  const char *p = strstr(json, pat);
  if (!p) return -1;
  p += strlen(pat);
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ':') ++p;
  if (*p < '0' || *p > '9') return -1;
  char *end = NULL;
  *out = strtoull(p, &end, 10);
  return end > p ? 0 : -1;
}

struct avb_info {
  int present;
  uint64_t original_bytes, vbmeta_offset, vbmeta_bytes, rollback, desc_offset, desc_bytes;
};

static struct avb_info parse_avb(const unsigned char *data, size_t len) {
  struct avb_info a;
  memset(&a, 0, sizeof(a));
  if (len < 64 || memcmp(data + len - 64, "AVBf", 4)) return a;
  const unsigned char *f = data + len - 64;
  uint64_t orig = be64(f + 12), vb_off = be64(f + 20), vb_sz = be64(f + 28);
  require(orig > 0 && orig <= vb_off && vb_sz >= 256 &&
          vb_off <= len - 64 && vb_sz <= len - 64 - vb_off, "invalid AVB footer");
  const unsigned char *v = data + vb_off;
  require(!memcmp(v, "AVB0", 4), "AVB footer without AVB0");
  uint64_t auth = be64(v + 12), aux = be64(v + 20);
  uint64_t doff = be64(v + 96), dlen = be64(v + 104), rb = be64(v + 112);
  require(auth <= vb_sz - 256u && aux <= vb_sz - 256u - auth &&
          doff <= aux && dlen <= aux - doff, "invalid AVB0 bounds");
  a.present = 1; a.original_bytes = orig; a.vbmeta_offset = vb_off; a.vbmeta_bytes = vb_sz;
  a.rollback = rb; a.desc_offset = vb_off + 256u + auth + doff; a.desc_bytes = dlen;
  return a;
}

struct stock_info {
  uint32_t kernel_bytes, ramdisk_bytes, sig_bytes, code0, code1;
  uint64_t span, sections_offset, sections_bytes;
  struct avb_info avb;
};

static struct stock_info parse_stock_boot(const unsigned char *data, size_t len) {
  struct stock_info s;
  memset(&s, 0, sizeof(s));
  require(len == BOOT_BYTES && !memcmp(data, "ANDROID!", 8), "input is not a 96 MiB ANDROID! boot image");
  uint32_t kbytes = le32(data + 8), rbytes = le32(data + 12), hsz = le32(data + 20), hver = le32(data + 40);
  require((hver == 3u || hver == 4u) && (hsz == 1580u || hsz == 1584u), "unsupported boot header version");
  uint32_t sbytes = (hver == 4u) ? le32(data + 1580) : 0u;
  require(kbytes >= 64u && kbytes <= len - PAGE, "invalid kernel_bytes");
  const unsigned char *k = data + PAGE;
  require(!memcmp(k + 56, "ARMd", 4), "kernel missing ARMd magic");
  uint32_t c0 = le32(k), c1 = le32(k + 4);
  require((c1 >> 26) == 5u, "kernel code1 is not an ARM64 branch");
  uint64_t span = le64(k + 16);
  require(span >= kbytes && span <= 0x08000000u, "unexpected kernel image_size span");
  uint64_t sec_off = PAGE + align_to(kbytes, PAGE);
  uint64_t sec_bytes = align_to(rbytes, PAGE) + align_to(sbytes, PAGE);
  require(sec_off + sec_bytes <= len, "truncated ramdisk/signature sections");
  s.kernel_bytes = kbytes; s.ramdisk_bytes = rbytes; s.sig_bytes = sbytes;
  s.code0 = c0; s.code1 = c1; s.span = span;
  s.sections_offset = sec_off; s.sections_bytes = sec_bytes;
  s.avb = parse_avb(data, len);
  return s;
}

static int decode_branch_selector(const unsigned char *boot, uint32_t *kbytes_out, uint64_t *sel_out) {
  if (memcmp(boot, "ANDROID!", 8)) return 0;
  uint32_t kbytes = le32(boot + 8);
  if (kbytes < 2 * PAGE || kbytes > BOOT_BYTES - PAGE) return 0;
  const unsigned char *k = boot + PAGE;
  if (memcmp(k + 56, "ARMd", 4)) return 0;
  uint32_t b = le32(k + 4);
  if ((b >> 26) != 5u) return 0;
  int64_t disp = (int64_t)(b & 0x3ffffffu);
  if (disp & 0x2000000u) disp -= 0x4000000u;
  int64_t sel = 4 + disp * 4;
  if (sel < (int64_t)(2 * PAGE) || (uint64_t)sel >= kbytes || ((uint64_t)sel & (PAGE - 1))) return 0;
  *kbytes_out = kbytes;
  *sel_out = (uint64_t)sel;
  return 1;
}

/* ============================================================================
 * Metadata Detectors: Native PIANO-MULTIv2 + official SUNUEFI-SPLITv1
 * ============================================================================ */
static int find_multiv2_meta(const unsigned char *boot, uint64_t *sel_off_out, const PIANO_MULTI_META **meta_out) {
  uint32_t kbytes = 0; uint64_t sel = 0;
  if (!decode_branch_selector(boot, &kbytes, &sel)) return 0;
  const unsigned char *k = boot + PAGE;
  uint64_t scan_len = (kbytes - sel) < 8192u ? (kbytes - sel) : 8192u;
  for (uint64_t i = 0; i + META_SIZE <= scan_len; i += 4) {
    const unsigned char *p = k + sel + i;
    if (!memcmp(p, multiv2_magic, 16) && le32(p + 16) == 2u && le32(p + 20) == META_SIZE &&
        le64(p + 24) == sel && le64(p + 56) <= kbytes) {
      *sel_off_out = sel;
      *meta_out = (const PIANO_MULTI_META *)p;
      return 1;
    }
  }
  return 0;
}

/* Any other PIANO-* / SUNUEFI-* wrapper at the selector branch target (e.g. retired
 * early-transition formats) is unsupported: refuse to treat it as stock BOOT. */
static int has_foreign_wrapper(const unsigned char *boot) {
  uint32_t kbytes = 0; uint64_t sel = 0;
  if (!decode_branch_selector(boot, &kbytes, &sel)) return 0;
  const unsigned char *k = boot + PAGE;
  uint64_t scan_len = (kbytes - sel) < 131072u ? (kbytes - sel) : 131072u;
  for (uint64_t i = 0; i + 16 <= scan_len; i += 4) {
    const unsigned char *p = k + sel + i;
    if ((p[0] == 'P' && !memcmp(p, "PIANO-", 6)) || (p[0] == 'S' && !memcmp(p, "SUNUEFI-", 8))) return 1;
  }
  return 0;
}

static int has_legacy_sunuefi(const unsigned char *boot) {
  uint32_t kbytes = 0; uint64_t sel = 0;
  if (!decode_branch_selector(boot, &kbytes, &sel)) return 0;
  const unsigned char *k = boot + PAGE;
  uint64_t scan_len = (kbytes - sel) < 131072u ? (kbytes - sel) : 131072u;
  for (uint64_t i = 0; i + 16 <= scan_len; i += 4) {
    if (!memcmp(k + sel + i, sun_split, 16)) return 1;
  }
  return 0;
}

/* ============================================================================
 * Generic RSTRv1 Stock Extractor (works for RSTRv1 v1/v2/v3 & SUNUEFI-RSTRv1)
 * ============================================================================ */
static struct blob restore_from_rstr_catalog(const unsigned char *wrapped, const unsigned char *c,
                                             uint64_t cat_off, uint32_t kbytes, uint32_t hdr_sz) {
  struct blob none = { NULL, 0 };
  uint64_t cat_bytes = le64(c + 24), orig_file = le64(c + 32), orig_k = le64(c + 40);
  uint64_t tail_start = le64(c + 56), records = le64(c + 64);
  if (orig_file != BOOT_BYTES || orig_k < 64u || orig_k > kbytes || orig_k > BOOT_BYTES - PAGE ||
      tail_start != PAGE + orig_k || cat_bytes < hdr_sz + PAGE + 64u ||
      cat_off > kbytes || cat_bytes > kbytes - cat_off) {
    return none;
  }

  unsigned char *out = calloc(1, BOOT_BYTES);
  if (!out) return none;
  const unsigned char *k = wrapped + PAGE;
  memcpy(out, c + hdr_sz, PAGE);
  memcpy(out + PAGE, k, (size_t)orig_k);
  memcpy(out + PAGE, c + hdr_sz + PAGE, 64u);

  uint8_t h[32];
  piano_sha256(out + PAGE, (size_t)orig_k, h);
  if (memcmp(h, c + 128, 32)) { free(out); return none; }

  uint64_t pos = hdr_sz + PAGE + 64u;
  for (uint64_t i = 0; i < records; ++i) {
    if (cat_bytes - pos < 16u) { free(out); return none; }
    uint64_t roff = le64(c + pos), rlen = le64(c + pos + 8);
    pos += 16u;
    if (rlen > cat_bytes - pos || roff < tail_start || roff > BOOT_BYTES || rlen > BOOT_BYTES - roff) {
      free(out); return none;
    }
    memcpy(out + roff, c + pos, (size_t)rlen);
    pos += rlen;
  }

  piano_sha256(out, BOOT_BYTES, h);
  if (memcmp(h, c + 96, 32)) { free(out); return none; }
  struct blob res = { .data = out, .size = BOOT_BYTES };
  return res;
}

static struct blob try_restore_sunuefi_rstr(const unsigned char *wrapped) {
  struct blob none = { NULL, 0 };
  if (memcmp(wrapped, "ANDROID!", 8)) return none;
  uint32_t kbytes = le32(wrapped + 8);
  if (kbytes < 2 * PAGE || kbytes > BOOT_BYTES - PAGE) return none;
  const unsigned char *k = wrapped + PAGE;
  for (uint64_t off = PAGE; off + LEGACY_SUN_CAT_HEADER + PAGE + 64u <= kbytes; off += 16u) {
    if (k[off] == 'S' && !memcmp(k + off, sun_rstr_magic, 16) &&
        le32(k + off + 16) == 1u && le32(k + off + 20) == LEGACY_SUN_CAT_HEADER) {
      return restore_from_rstr_catalog(wrapped, k + off, off, kbytes, LEGACY_SUN_CAT_HEADER);
    }
  }
  return none;
}

struct multiv2_inspect {
  PIANO_MULTI_META meta;
  uint8_t sel_sha[32];
  uint8_t bundle_sha[32];
  uint64_t sel_bytes, sel_mem, sel_meta_off;
  uint8_t entry_sha[PIANO_MAX_ENTRIES][32];
  uint8_t entry_payload_sha[PIANO_MAX_ENTRIES][32];
  unsigned char req_pages[2 * PAGE];
  int has_req;
  uint64_t boot_used_bytes;
};

static uint64_t compute_payload_end_v2(const PIANO_MULTI_META *m, uint64_t sel_off, uint64_t sel_mem) {
  uint64_t end = align_to(sel_off + sel_mem, PAGE);
  for (uint32_t i = 1; i < m->EntryCount && i < PIANO_MAX_ENTRIES; ++i) {
    uint64_t e = m->Entries[i].PayloadOff + m->Entries[i].PayloadBytes;
    if (e > end) end = e;
  }
  if (m->PogoFwOff && m->PogoFwBytes) {
    uint64_t e = m->PogoFwOff + m->PogoFwBytes;
    if (e > end) end = e;
  }
  return align_to(end, PAGE);
}

static struct blob restore_multiv2_boot(const unsigned char *wrapped, struct multiv2_inspect *mi) {
  uint64_t sel_off = 0; const PIANO_MULTI_META *m = NULL;
  require(find_multiv2_meta(wrapped, &sel_off, &m), "not a PIANO-MULTIv2 wrapped BOOT");
  uint32_t kbytes = le32(wrapped + 8);
  const unsigned char *k = wrapped + PAGE;
  require(m->EntryCount >= 1u && m->EntryCount <= PIANO_MAX_ENTRIES, "invalid EntryCount in PIANO-MULTIv2");

  /* Locate PIANO-RSTRv1 v3 catalog right after payload end (aligned 16) */
  uint64_t cat_off = 0;
  for (uint64_t off = align_to(sel_off + PAGE, 16u); off + CATALOG_HEADER + PAGE + 64u <= kbytes; off += 16u) {
    if (k[off] == 'P' && !memcmp(k + off, catalog_magic, 16) &&
        le32(k + off + 16) == 3u && le32(k + off + 20) == CATALOG_HEADER) {
      cat_off = off;
      break;
    }
  }
  require(cat_off >= sel_off, "missing PIANO-RSTRv1 v3 catalog");
  const unsigned char *c = k + cat_off;

  uint64_t cat_bytes = le64(c + 24), orig_file = le64(c + 32), orig_k = le64(c + 40);
  uint64_t orig_span = le64(c + 48), tail_start = le64(c + 56);
  uint64_t sel_bytes = le64(c + 72), sel_mem = le64(c + 80), meta_off = le64(c + 88);
  require(orig_file == BOOT_BYTES && orig_span == m->OriginalImageSize &&
          orig_k <= orig_span && orig_span <= sel_off && tail_start == PAGE + orig_k &&
          m->ContainerBytes == kbytes &&
          sel_bytes <= sel_mem && sel_mem <= MAX_SELECTOR && sel_mem <= cat_off - sel_off &&
          meta_off <= sel_bytes && META_SIZE <= sel_bytes - meta_off &&
          cat_bytes <= kbytes - cat_off &&
          (const unsigned char *)m == k + sel_off + meta_off, "invalid RSTRv1 v3 bounds");
  uint64_t floor = align_to(sel_off + sel_mem, PAGE);
  for (uint32_t i = 1; i < m->EntryCount; ++i) {
    const PIANO_BOOT_ENTRY *e = &m->Entries[i];
    require(e->PayloadOff >= floor && e->PayloadOff <= cat_off &&
            e->PayloadBytes && e->PayloadBytes <= cat_off - e->PayloadOff,
            "invalid BOOT entry payload bounds");
  }
  require((!m->PogoFwOff && !m->PogoFwBytes) ||
          (m->PogoFwOff >= floor && m->PogoFwOff <= cat_off &&
           m->PogoFwBytes && m->PogoFwBytes <= cat_off - m->PogoFwOff),
          "invalid BOOT Pogo firmware bounds");
  require(
          cat_off == align_to(compute_payload_end_v2(m, sel_off, sel_mem), 16u) &&
          align_to(cat_off + cat_bytes, PAGE) == kbytes, "invalid RSTRv1 v3 dimensions");

  unsigned char *sel_copy = malloc((size_t)sel_bytes);
  require(sel_copy != NULL, "out of memory");
  memcpy(sel_copy, k + sel_off, (size_t)sel_bytes);
  memset(sel_copy + meta_off, 0, META_SIZE);
  uint8_t h[32];
  piano_sha256(sel_copy, (size_t)sel_bytes, h);
  free(sel_copy);
  require(!memcmp(h, c + 160, 32), "embedded selector.bin SHA-256 mismatch");
  require(!memcmp(m->BundleSha256, c + 192, 32), "embedded bundle SHA-256 mismatch");

  struct blob stock = restore_from_rstr_catalog(wrapped, c, cat_off, kbytes, CATALOG_HEADER);
  require(stock.data != NULL, "RSTRv1 v3 stock restoration verification failed");

  if (mi) {
    memset(mi, 0, sizeof(*mi));
    mi->meta = *m;
    mi->sel_bytes = sel_bytes;
    mi->sel_mem = sel_mem;
    mi->sel_meta_off = meta_off;
    memcpy(mi->sel_sha, h, 32);
    memcpy(mi->bundle_sha, c + 192, 32);
    for (uint32_t i = 1; i < m->EntryCount; ++i) {
      uint64_t poff = m->Entries[i].PayloadOff, plen = m->Entries[i].PayloadBytes;
      if (poff && plen && poff + plen <= kbytes) {
        piano_sha256(k + poff, (size_t)plen, mi->entry_sha[i]);
        if (plen >= PAGE + 64u && !memcmp(k + poff, kUefiPkgMagic, 16)) {
          memcpy(mi->entry_payload_sha[i], k + poff + 136u, 32u);
        }
      }
    }
    uint64_t req_off = align_to(orig_span, PAGE);
    if (req_off + 2u * PAGE == sel_off) {
      memcpy(mi->req_pages, k + req_off, 2u * PAGE);
      mi->has_req = 1;
    }
    struct stock_info si = parse_stock_boot(stock.data, stock.size);
    mi->boot_used_bytes = PAGE + m->ContainerBytes + si.sections_bytes + (si.avb.present ? AVB_RESERVE_BYTES : 0u);
  }
  return stock;
}

static void make_request_page_v2(unsigned char page[PAGE], const uint8_t gen[16],
                                 uint64_t seq, uint32_t target, uint32_t hidden_mask,
                                 uint32_t request_flags) {
  uint32_t rf = request_flags & PIANO_BOOT_REQ_FLAG_MASK;
  memset(page, 0, PAGE);
  memcpy(page, request_magic, 16);
  put32(page + 16, rf ? 3u : 2u);
  put32(page + 20, 64u);
  put64(page + 24, seq);
  put32(page + 32, target);
  memcpy(page + 40, gen, 16);
  put32(page + 56, hidden_mask & ~1u);
  put32(page + 60, rf);
  put32(page + 36, PianoBootRequestCrc32(page));
}

static void add_unsigned_avb(unsigned char *out, uint64_t orig_end, const unsigned char *stock, const struct avb_info *avb) {
  unsigned char *props = malloc((size_t)avb->desc_bytes + 1u);
  require(props != NULL, "out of memory");
  uint64_t props_len = 0, at = 0;
  const unsigned char *desc = stock + avb->desc_offset;
  while (at + 16u <= avb->desc_bytes) {
    uint64_t tag = be64(desc + at), body = be64(desc + at + 8);
    require(body <= avb->desc_bytes - at - 16u, "corrupt AVB descriptor");
    uint64_t sz = 16u + body;
    if (tag == 0u) {
      memcpy(props + props_len, desc + at, (size_t)sz);
      props_len += sz;
    }
    at += sz;
  }
  uint64_t hash_bytes = 168u;
  uint64_t desc_bytes = props_len + hash_bytes;
  uint64_t aux = align_to(desc_bytes, 64u);
  uint64_t meta_bytes = 256u + aux;
  uint64_t offset = align_to(orig_end, PAGE);
  require(offset + align_to(meta_bytes, PAGE) <= BOOT_BYTES - PAGE, "wrapped AVB does not fit 96 MiB BOOT");
  unsigned char *v = out + offset;
  memset(v, 0, (size_t)meta_bytes);
  memcpy(v, "AVB0", 4);
  put_be32(v + 4, 1u);
  put_be64(v + 20, aux);
  put_be64(v + 104, desc_bytes);
  put_be64(v + 112, avb->rollback);
  memcpy(v + 128, "piano-multiboot-repack 2", 24);
  unsigned char *d = v + 256;
  put_be64(d, 2u);
  put_be64(d + 8, hash_bytes - 16u);
  put_be64(d + 16, orig_end);
  memcpy(d + 24, "sha256", 6);
  put_be32(d + 56, 4u);
  put_be32(d + 60, 0u);
  put_be32(d + 64, 32u);
  memcpy(d + 132, "boot", 4);
  piano_sha256(out, (size_t)orig_end, d + 136);
  if (props_len) memcpy(d + hash_bytes, props, (size_t)props_len);
  free(props);

  unsigned char *f = out + BOOT_BYTES - 64;
  memset(f, 0, 64);
  memcpy(f, "AVBf", 4);
  put_be32(f + 4, 1u);
  put_be64(f + 12, orig_end);
  put_be64(f + 20, offset);
  put_be64(f + 28, meta_bytes);
}

/* ============================================================================
 * Dynamic Entry Specification & Bundle Loading (0..5 secondary PIANO-UEFIv1)
 * ============================================================================ */
struct entry_spec {
  char name[16];
  char icon[16];
  char accent[16];
  char path[512];
};

struct loaded_entry {
  struct blob data;
  struct uefi_pkg_header hdr;
  char     name[16];
  uint32_t icon;
  uint32_t accent;
};

struct payload_bundle_v2 {
  struct blob selector;
  uint64_t sel_mem;
  uint64_t sel_meta_off;
  uint8_t  sel_sha[32];

  uint32_t sec_count; /* 0..5 secondary entries (Entries[1..sec_count]) */
  struct loaded_entry sec[PIANO_MAX_ENTRIES - 1];

  /* Optional standalone pogo_fw.lz4 fallback if no loaded entry embeds pogo */
  struct blob fallback_pogo;
  uint8_t bundle_sha[32];
};

static void free_bundle_v2(struct payload_bundle_v2 *pb) {
  free(pb->selector.data);
  for (uint32_t i = 0; i < pb->sec_count; ++i) free(pb->sec[i].data.data);
  free(pb->fallback_pogo.data);
  memset(pb, 0, sizeof(*pb));
}

static void compute_bundle_sha_v2(struct payload_bundle_v2 *pb) {
  unsigned char buf[4 + (PIANO_MAX_ENTRIES - 1) * (4 + 4 + 4 + 4 + 16 + 32)];
  memset(buf, 0, sizeof(buf));
  put32(buf, 1u + pb->sec_count);
  size_t pos = 4;
  for (uint32_t i = 0; i < pb->sec_count; ++i) {
    put32(buf + pos + 0,  pb->sec[i].hdr.kind);
    put32(buf + pos + 4,  pb->sec[i].hdr.entry_flags);
    put32(buf + pos + 8,  pb->sec[i].icon);
    put32(buf + pos + 12, pb->sec[i].accent);
    memcpy(buf + pos + 16, pb->sec[i].name, 16);
    memcpy(buf + pos + 32, pb->sec[i].hdr.file_sha, 32);
    pos += 64;
  }
  piano_sha256(buf, pos, pb->bundle_sha);
}

static struct blob copy_boot_blob(const unsigned char *image, uint64_t off, uint64_t bytes) {
  uint64_t kbytes = le32(image + 8);
  require(off <= kbytes && bytes <= kbytes - off && bytes, "invalid wrapped BOOT payload extent");
  struct blob out = {malloc((size_t)bytes), (size_t)bytes};
  require(out.data != NULL, "out of memory");
  memcpy(out.data, image + PAGE + off, out.size);
  return out;
}

static struct payload_bundle_v2 bundle_from_boot(const unsigned char *image,
                                                  const struct multiv2_inspect *mi) {
  struct payload_bundle_v2 pb = {0};
  const PIANO_MULTI_META *m = &mi->meta;
  pb.selector = copy_boot_blob(image, m->SelectorOffset, mi->sel_bytes);
  pb.sel_mem = mi->sel_mem;
  pb.sel_meta_off = mi->sel_meta_off;
  memset(pb.selector.data + pb.sel_meta_off, 0, META_SIZE);
  memcpy(pb.sel_sha, mi->sel_sha, 32);
  pb.sec_count = m->EntryCount - 1;
  int pogo_embedded = 0, seen_embedded = 0;
  for (uint32_t i = 0; i < pb.sec_count; ++i) {
    const PIANO_BOOT_ENTRY *e = &m->Entries[i + 1];
    struct loaded_entry *le = &pb.sec[i];
    le->data = copy_boot_blob(image, e->PayloadOff, e->PayloadBytes);
    char err[256];
    require(!parse_uefi_pkg(le->data.data, le->data.size, &le->hdr, err, sizeof(err)),
            "invalid existing UEFI entry");
    require(e->EntryId == i + 1 && e->Kind == le->hdr.kind &&
            e->PayloadBytes == le->hdr.total_bytes, "existing entry metadata mismatch");
    memcpy(le->name, e->Name, sizeof(le->name));
    le->icon = e->IconKind;
    le->accent = e->AccentRgb;
    if (!seen_embedded && le->hdr.pogo_bytes) {
      seen_embedded = 1;
      pogo_embedded = e->PayloadOff + le->hdr.pogo_rel == m->PogoFwOff &&
                      le->hdr.pogo_bytes == m->PogoFwBytes;
    }
  }
  if (m->PogoFwBytes && !pogo_embedded)
    pb.fallback_pogo = copy_boot_blob(image, m->PogoFwOff, m->PogoFwBytes);
  compute_bundle_sha_v2(&pb);
  require(!memcmp(pb.bundle_sha, mi->bundle_sha, 32), "existing BOOT bundle failed verification");
  return pb;
}

static void parse_entry_spec_str(const char *str, struct entry_spec *out) {
  memset(out, 0, sizeof(*out));
  /* Accept either "PATH", "NAME|ICON|ACCENT|PATH", or "KEY|NAME|ICON|ACCENT|PATH" */
  const char *parts[6];
  size_t lens[6];
  int n = 0;
  const char *p = str;
  while (n < 6) {
    const char *bar = strchr(p, '|');
    parts[n] = p;
    lens[n] = bar ? (size_t)(bar - p) : strlen(p);
    ++n;
    if (!bar) break;
    p = bar + 1;
  }
  if (n == 1) {
    snprintf(out->path, sizeof(out->path), "%.*s", (int)lens[0], parts[0]);
  } else if (n == 4) {
    snprintf(out->name,   sizeof(out->name),   "%.*s", (int)lens[0], parts[0]);
    snprintf(out->icon,   sizeof(out->icon),   "%.*s", (int)lens[1], parts[1]);
    snprintf(out->accent, sizeof(out->accent), "%.*s", (int)lens[2], parts[2]);
    snprintf(out->path,   sizeof(out->path),   "%.*s", (int)lens[3], parts[3]);
  } else if (n >= 5) {
    /* 5-field entries.conf format: KEY|NAME|ICON|ACCENT|PATH */
    snprintf(out->name,   sizeof(out->name),   "%.*s", (int)lens[1], parts[1]);
    snprintf(out->icon,   sizeof(out->icon),   "%.*s", (int)lens[2], parts[2]);
    snprintf(out->accent, sizeof(out->accent), "%.*s", (int)lens[3], parts[3]);
    snprintf(out->path,   sizeof(out->path),   "%.*s", (int)lens[4], parts[4]);
  } else {
    fail("invalid --entry / entries.conf line format");
  }
}

static uint32_t load_entries_file(const char *conf_path, struct entry_spec specs[PIANO_MAX_ENTRIES - 1]) {
  FILE *fp = fopen(conf_path, "r");
  require(fp != NULL, "cannot open --entries-file");
  char line[1024];
  uint32_t count = 0;
  while (fgets(line, sizeof(line), fp)) {
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' ')) line[--len] = '\0';
    char *s = line;
    while (*s == ' ' || *s == '\t') ++s;
    if (!*s || *s == '#') continue;
    require(count < PIANO_MAX_ENTRIES - 1, "entries.conf exceeds maximum 5 secondary OS entries");
    parse_entry_spec_str(s, &specs[count++]);
  }
  fclose(fp);
  return count;
}

static void load_single_entry_spec(const char *dir, const struct entry_spec *spec,
                                   struct loaded_entry *le,
                                   const struct loaded_entry *existing, uint32_t existing_count,
                                   int skip_index) {
  memset(le, 0, sizeof(*le));
  char full[1024];
  int fn;
  if (spec->path[0] == '/') fn = snprintf(full, sizeof(full), "%s", spec->path);
  else fn = snprintf(full, sizeof(full), "%s/%s", dir, spec->path);
  require(fn > 0 && (size_t)fn < sizeof(full), "entry path too long");
  le->data = read_file_exact(full, 48u * 1024u * 1024u);
  char err[160] = {0};
  if (parse_uefi_pkg(le->data.data, le->data.size, &le->hdr, err, sizeof(err)) != 0) {
    fprintf(stderr, "piano-multiboot-repack: invalid PIANO-UEFIv1 '%s': %s\n", full, err);
    exit(1);
  }
  if (spec->name[0]) {
    char nerr[160] = {0};
    if (up_validate_entry_name(spec->name, le->name, nerr, sizeof(nerr)) != 0) {
      fprintf(stderr, "piano-multiboot-repack: invalid entry name '%s': %s\n", spec->name, nerr);
      exit(1);
    }
  } else {
    up_sanitize_name(le->hdr.default_name, le->name, "UEFI");
    if (!strcmp(le->name, "ANDROID")) {
      fprintf(stderr, "piano-multiboot-repack: secondary entry cannot use reserved name 'ANDROID'\n");
      exit(1);
    }
  }
  for (uint32_t j = 0; j < existing_count; ++j) {
    if ((int)j == skip_index) continue;
    if (!strcmp(existing[j].name, le->name)) {
      fprintf(stderr, "piano-multiboot-repack: duplicate OS entry name '%s'\n", le->name);
      exit(1);
    }
  }
  le->icon = spec->icon[0] ? up_parse_icon(spec->icon, le->hdr.icon_kind) : le->hdr.icon_kind;
  uint32_t parsed_acc = parse_accent_hex(spec->accent);
  le->accent = parsed_acc ? parsed_acc
                          : (spec->icon[0] ? up_default_accent_for_icon(le->icon)
                                           : (le->hdr.accent_rgb ? le->hdr.accent_rgb : up_default_accent_for_icon(le->icon)));
}

static struct payload_bundle_v2 load_payloads_v2(const char *dir,
                                                 const struct entry_spec *specs, uint32_t spec_count,
                                                 int use_explicit_specs) {
  struct payload_bundle_v2 pb;
  memset(&pb, 0, sizeof(pb));

  char path[512];
  snprintf(path, sizeof(path), "%s/policy.json", dir);
  struct blob pol = read_file_exact(path, 65536u);
  char *pol_txt = malloc(pol.size + 1u);
  require(pol_txt != NULL, "out of memory");
  memcpy(pol_txt, pol.data, pol.size); pol_txt[pol.size] = '\0';
  free(pol.data);

  char expect_sel_hex[65] = {0};
  uint64_t expect_sel_bytes = 0;
  require(!json_get_u64(pol_txt, "selector_memory_bytes", &pb.sel_mem) &&
          !json_get_u64(pol_txt, "selector_metadata_offset", &pb.sel_meta_off) &&
          !json_get_u64(pol_txt, "selector_bytes", &expect_sel_bytes) &&
          !json_get_str(pol_txt, "selector_sha256", expect_sel_hex, sizeof(expect_sel_hex)),
          "invalid policy.json in payload directory");

  uint8_t expect_sel[32];
  require(!parse_hex(expect_sel_hex, expect_sel, 32), "invalid selector_sha256 in policy.json");

  snprintf(path, sizeof(path), "%s/selector.bin", dir);
  pb.selector = read_file_exact(path, MAX_SELECTOR);
  require(pb.selector.size == expect_sel_bytes && pb.selector.size <= pb.sel_mem &&
          pb.sel_mem <= MAX_SELECTOR && !(pb.sel_meta_off & 15u) &&
          pb.sel_meta_off + META_SIZE <= pb.selector.size, "selector.bin layout mismatch");
  for (size_t i = 0; i < META_SIZE; ++i)
    require(pb.selector.data[pb.sel_meta_off + i] == 0, "selector.bin metadata slot is non-zero");
  piano_sha256(pb.selector.data, pb.selector.size, pb.sel_sha);
  require(!memcmp(pb.sel_sha, expect_sel, 32), "selector.bin SHA-256 mismatch vs policy.json");

  static const struct { const char *file, *bytes_key, *sha_key; size_t max_bytes; } assets[] = {
    { "pogo_fw.lz4", "pogo_fw_bytes", "pogo_fw_sha256", 128u * 1024u },
  };
  for (size_t i = 0; i < sizeof(assets) / sizeof(assets[0]); ++i) {
    char expect_hex[65] = {0};
    uint64_t expect_bytes = 0;
    int has_bytes = !json_get_u64(pol_txt, assets[i].bytes_key, &expect_bytes);
    int has_sha = !json_get_str(pol_txt, assets[i].sha_key, expect_hex, sizeof(expect_hex));
    snprintf(path, sizeof(path), "%s/%s", dir, assets[i].file);
    if (!file_exists(path)) {
      require(!has_bytes && !has_sha, assets[i].file);
      continue;
    }
    if (!has_bytes && !has_sha) continue;
    require(has_bytes && has_sha, assets[i].sha_key);
    struct blob asset = read_file_exact(path, assets[i].max_bytes);
    uint8_t want[32], got[32];
    require(asset.size == expect_bytes && !parse_hex(expect_hex, want, sizeof(want)),
            assets[i].bytes_key);
    piano_sha256(asset.data, asset.size, got);
    require(!memcmp(want, got, sizeof(want)), assets[i].sha_key);
    free(asset.data);
  }

  /* Without --entry / --entries-file only the stock Android entry is installed. */
  if (!use_explicit_specs) spec_count = 0;

  require(spec_count <= PIANO_MAX_ENTRIES - 1, "at most 5 secondary entries supported");
  for (uint32_t i = 0; i < spec_count; ++i) {
    load_single_entry_spec(dir, &specs[i], &pb.sec[pb.sec_count], pb.sec, pb.sec_count, -1);
    pb.sec_count++;
  }

  /* Optional standalone pogo_fw.lz4 fallback if present in payload_dir */
  snprintf(path, sizeof(path), "%s/pogo_fw.lz4", dir);
  if (file_exists(path)) {
    pb.fallback_pogo = read_file_exact(path, 128u * 1024u);
  }

  free(pol_txt);
  compute_bundle_sha_v2(&pb);
  return pb;
}

static int parse_u32_strict(const char *s, int allow_hex, uint32_t *out) {
  if (!s || !s[0]) return -1;
  int base = 10;
  if (allow_hex && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
    if (!s[2]) return -1;
    base = 16;
    s += 2;
  } else if (allow_hex && s[0] == '0' && s[1] != '\0') {
    return -1;
  }
  for (const char *p = s; *p; ++p) {
    unsigned char c = (unsigned char)*p;
    int ok = (c >= '0' && c <= '9') ||
             (base == 16 && ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')));
    if (!ok) return -1;
  }
  char *end = NULL;
  errno = 0;
  unsigned long long v = strtoull(s, &end, base);
  if (errno != 0 || end == s || *end != '\0' || v > 0xFFFFFFFFULL) return -1;
  *out = (uint32_t)v;
  return 0;
}

static int resolve_target_for_bundle(const char *arg, const struct payload_bundle_v2 *pb, uint32_t *out_t) {
  if (!arg || !arg[0]) return -1;
  if (!strcasecmp(arg, "menu")) { *out_t = 0u; return 0; }
  if (!strcasecmp(arg, "android")) { *out_t = 1u; return 0; }
  if (!strncmp(arg, "entry:", 6)) {
    uint32_t idx = 0;
    if (parse_u32_strict(arg + 6, 0, &idx) != 0 || idx > pb->sec_count) return -1;
    *out_t = idx + 1u;
    return 0;
  }
  for (uint32_t i = 0; i < pb->sec_count; ++i) {
    if (!strcasecmp(arg, pb->sec[i].name)) { *out_t = i + 2u; return 0; }
  }
  return -1;
}

static struct blob build_multiv2_boot(const unsigned char *stock, const struct payload_bundle_v2 *pb,
                                      int have_target, uint32_t target,
                                      int opt_timeout,
                                      int have_hidden, uint32_t hidden_mask,
                                      int opt_usb_charger,
                                      const unsigned char *saved_req, int have_saved_req,
                                      const PIANO_MULTI_META *previous,
                                      const uint8_t (*prev_payload_sha)[32],
                                      uint64_t *used_bytes_out,
                                      uint8_t stock_sha_out[32],
                                      struct multiv2_inspect *mi_out) {
  struct stock_info s = parse_stock_boot(stock, BOOT_BYTES);
  uint64_t req_off = align_to(s.span, PAGE);
  uint64_t sel_off = req_off + 2u * PAGE;
  uint64_t cur = align_to(sel_off + pb->sel_mem, PAGE);

  uint64_t entry_offs[PIANO_MAX_ENTRIES - 1];
  uint64_t pogo_off = 0, pogo_bytes = 0;
  for (uint32_t i = 0; i < pb->sec_count; ++i) {
    entry_offs[i] = cur;
    if (!pogo_bytes && pb->sec[i].hdr.pogo_bytes) {
      pogo_off = cur + pb->sec[i].hdr.pogo_rel;
      pogo_bytes = pb->sec[i].hdr.pogo_bytes;
    }
    cur = align_to(cur + pb->sec[i].data.size, PAGE);
  }
  int append_fallback_pogo = 0;
  if (pb->fallback_pogo.size >= 64u) {
    pogo_off = cur;
    pogo_bytes = pb->fallback_pogo.size;
    append_fallback_pogo = 1;
    cur = align_to(cur + pogo_bytes, PAGE);
  }
  uint64_t cat_off = align_to(cur, 16u);

  unsigned char *tail_buf = malloc(CATALOG_LIMIT);
  require(tail_buf != NULL, "out of memory");
  uint64_t tail_len = 0, tail_recs = 0;
  uint64_t off = PAGE + s.kernel_bytes;
  while (off < BOOT_BYTES) {
    uint64_t step = (BOOT_BYTES - off < PAGE) ? (BOOT_BYTES - off) : PAGE;
    int nz = 0;
    for (uint64_t j = 0; j < step; ++j) if (stock[off + j]) { nz = 1; break; }
    if (nz) {
      uint64_t end = off + step;
      while (end < BOOT_BYTES) {
        uint64_t nstep = (BOOT_BYTES - end < PAGE) ? (BOOT_BYTES - end) : PAGE;
        int nnz = 0;
        for (uint64_t j = 0; j < nstep; ++j) if (stock[end + j]) { nnz = 1; break; }
        if (!nnz) break;
        end += nstep;
      }
      uint64_t clen = end - off;
      require(tail_len + 16u + clen <= CATALOG_LIMIT, "sparse tail exceeds 2 MiB catalog limit");
      put64(tail_buf + tail_len, off);
      put64(tail_buf + tail_len + 8, clen);
      memcpy(tail_buf + tail_len + 16, stock + off, (size_t)clen);
      tail_len += 16u + clen;
      tail_recs++;
      off = end;
    } else {
      off += step;
    }
  }

  uint64_t cat_bytes = CATALOG_HEADER + PAGE + 64u + tail_len;
  uint64_t total_kernel = align_to(cat_off + cat_bytes, PAGE);
  uint64_t new_sec_off = PAGE + total_kernel;
  uint64_t raw_end = new_sec_off + s.sections_bytes;
  uint64_t total_used = raw_end + (s.avb.present ? AVB_RESERVE_BYTES : 0u);
  require(total_kernel < 0x08000000u && total_used < BOOT_BYTES,
          "combined OS/UEFI entries exceed 96 MiB BOOT partition capacity (remove an entry to free space)");
  if (used_bytes_out) *used_bytes_out = total_used;

  struct blob out = { .data = calloc(1, BOOT_BYTES), .size = BOOT_BYTES };
  require(out.data != NULL, "out of memory");
  memcpy(out.data, stock, PAGE + s.kernel_bytes);
  put32(out.data + 8, (uint32_t)total_kernel);

  unsigned char *k = out.data + PAGE;
  require(((sel_off - 4u) / 4u) < (1u << 25), "selector offset exceeds ARM64 branch range");
  uint32_t branch = 0x14000000u | (uint32_t)(((sel_off - 4u) / 4u) & 0x03ffffffu);
  put32(k + 4, branch);
  put64(k + 16, total_kernel);

  uint32_t entry_count = 1u + pb->sec_count;
  uint32_t valid_hmask = ((1u << entry_count) - 1u) & ~1u;
  unsigned init_def = 0u;
  unsigned init_to = PIANO_BOOT_TIMEOUT_DEFAULT_SEC;
  uint32_t init_h = 0u;
  uint32_t init_base_f = 0u;
  if (have_saved_req) {
    uint32_t prev_t = 0, prev_h = 0, prev_f = 0;
    PianoBootRequestReadFull(saved_req, previous->BundleSha256, previous->EntryCount, &prev_t, &prev_h, &prev_f);
    unsigned prev_def = PianoBootRequestDefaultEntry(prev_t, previous->EntryCount);
    unsigned prev_to = PianoBootRequestTimeoutSec(prev_t, prev_f);
    init_base_f = prev_f & PIANO_BOOT_REQ_FLAG_USB_CHARGER;
    int matched_default = (prev_def == 0u);
    if (prev_def == 0u) {
      init_def = 0u;
      init_to = prev_to;
    }
    uint32_t old_matched[PIANO_MAX_ENTRIES] = { 0 };
    uint8_t new_claimed[PIANO_MAX_ENTRIES] = { 0 };
    /* Pass 1: exact case-insensitive name matches claim their destination slot first */
    for (uint32_t old_id = 1; old_id < previous->EntryCount; ++old_id) {
      for (uint32_t new_id = 1; new_id < entry_count; ++new_id) {
        if (!new_claimed[new_id] && !strncasecmp(previous->Entries[old_id].Name, pb->sec[new_id - 1].name, 16)) {
          old_matched[old_id] = new_id;
          new_claimed[new_id] = 1u;
          break;
        }
      }
    }
    /* Pass 2: payload_sha fallback only matches unambiguous 1-to-1 pairs among
     * unmatched old entries and unclaimed new slots */
    if (prev_payload_sha) {
      for (uint32_t old_id = 1; old_id < previous->EntryCount; ++old_id) {
        if (old_matched[old_id]) continue;
        uint32_t old_hits = 0u;
        for (uint32_t oid2 = 1; oid2 < previous->EntryCount; ++oid2) {
          if (!old_matched[oid2] &&
              !memcmp(prev_payload_sha[old_id], prev_payload_sha[oid2], 32u)) {
            ++old_hits;
          }
        }
        if (old_hits != 1u) continue;
        uint32_t hits = 0u, cand = 0u;
        for (uint32_t new_id = 1; new_id < entry_count; ++new_id) {
          if (!new_claimed[new_id] &&
              !memcmp(prev_payload_sha[old_id], pb->sec[new_id - 1].hdr.payload_sha, 32u)) {
            cand = new_id;
            ++hits;
          }
        }
        if (hits == 1u) {
          old_matched[old_id] = cand;
          new_claimed[cand] = 1u;
        }
      }
    }
    for (uint32_t old_id = 1; old_id < previous->EntryCount; ++old_id) {
      uint32_t matched = old_matched[old_id];
      if (matched) {
        if (prev_def == old_id) {
          init_def = matched;
          init_to = prev_to;
          matched_default = 1;
        }
        if (prev_h & (1u << old_id)) init_h |= 1u << matched;
      }
    }
    if (!matched_default) {
      init_def = 0u;
      init_to = PIANO_BOOT_TIMEOUT_DEFAULT_SEC;
    }
  }
  if (have_target) {
    require(target <= entry_count, "requested --target out of range");
    init_def = PianoBootRequestDefaultEntry(target, entry_count);
    if (opt_timeout < 0) {
      init_to = (target == PIANO_BOOT_REQUEST_MENU) ? PIANO_BOOT_TIMEOUT_DEFAULT_SEC : 0u;
    }
  }
  if (opt_timeout >= 0) {
    init_to = (unsigned)opt_timeout;
  }
  if (have_hidden) init_h = hidden_mask & valid_hmask;
  if (opt_usb_charger == 1) init_base_f |= PIANO_BOOT_REQ_FLAG_USB_CHARGER;
  else if (opt_usb_charger == 0) init_base_f &= ~PIANO_BOOT_REQ_FLAG_USB_CHARGER;

  int init_def_hidden = (init_def > 0u) &&
    (((init_h & (1u << init_def)) != 0u) ||
     ((pb->sec[init_def - 1].hdr.entry_flags & PIANO_EF_HIDDEN) != 0u));
  if (init_def_hidden) {
    if (have_target || have_hidden) {
      fail("hidden entry cannot be set as default boot target");
    }
    init_def = 0u;
    init_to = PIANO_BOOT_TIMEOUT_DEFAULT_SEC;
  }

  unsigned init_t_u = 0u;
  uint32_t init_f = 0u;
  PianoBootRequestNormalize(init_def, init_to, init_base_f, &init_t_u, &init_f);
  uint32_t init_t = (uint32_t)init_t_u;

  unsigned char rp[PAGE];
  make_request_page_v2(rp, pb->bundle_sha, (init_t || init_h || init_f) ? 1u : 0u, init_t, init_h, init_f);
  memcpy(k + req_off, rp, PAGE);
  memcpy(k + req_off + PAGE, rp, PAGE);

  /* Copy selector + populate 1024-byte PIANO_MULTI_META */
  memcpy(k + sel_off, pb->selector.data, pb->selector.size);
  PIANO_MULTI_META meta;
  memset(&meta, 0, sizeof(meta));
  memcpy(meta.Magic, multiv2_magic, 16);
  meta.Version = 2u;
  meta.Size = META_SIZE;
  meta.SelectorOffset = sel_off;
  meta.OriginalImageSize = s.span;
  meta.OriginalCode0 = s.code0;
  meta.OriginalCode1 = s.code1;
  meta.EntryCount = entry_count;
  meta.ContainerBytes = total_kernel;
  meta.PogoFwOff = pogo_off;
  meta.PogoFwBytes = pogo_bytes;
  memcpy(meta.BundleSha256, pb->bundle_sha, 32);

  /* Entry 0: Stock Android */
  meta.Entries[0].EntryId   = 0u;
  meta.Entries[0].Kind      = PIANO_ENTRY_KIND_ANDROID;
  meta.Entries[0].Flags     = PIANO_EF_PRESENT;
  meta.Entries[0].IconKind  = PIANO_ICON_ANDROID;
  meta.Entries[0].AccentRgb = 0x3DDC84u;
  memcpy(meta.Entries[0].Name, "ANDROID", 8);

  /* Entries 1..sec_count: unified PIANO-UEFIv1 containers */
  for (uint32_t i = 0; i < pb->sec_count; ++i) {
    const struct loaded_entry *le = &pb->sec[i];
    uint64_t base = entry_offs[i];
    memcpy(k + base, le->data.data, le->data.size);

    PIANO_BOOT_ENTRY *e = &meta.Entries[i + 1u];
    e->EntryId      = i + 1u;
    e->Kind         = le->hdr.kind;
    e->Flags        = PIANO_EF_PRESENT | (le->hdr.entry_flags & (PIANO_EF_HIDDEN | PIANO_EF_ZERO_X0));
    e->IconKind     = le->icon;
    e->AccentRgb    = le->accent & 0xFFFFFFu;
    memcpy(e->Name, le->name, 16);
    e->PayloadOff   = base;
    e->PayloadBytes = le->data.size;
    if (e->Kind == PIANO_ENTRY_KIND_UEFI_SUNUEFI) {
      e->Param0 = base + le->hdr.p[0];
      e->Param1 = le->hdr.p[1];
      e->Param2 = le->hdr.p[2];
      e->Param3 = base + le->hdr.p[3];
      e->Param4 = le->hdr.p[4];
    } else if (e->Kind == PIANO_ENTRY_KIND_UEFI_RAW) {
      e->Param0 = base + le->hdr.p[0];
      e->Param1 = le->hdr.p[1];
    } else if (e->Kind == PIANO_ENTRY_KIND_AUXOS) {
      e->Param0 = base + le->hdr.p[0];
      e->Param1 = le->hdr.p[1];
      e->Param2 = le->hdr.p[2];
      e->Param3 = base + le->hdr.p[3];
      e->Param4 = le->hdr.p[4];
      e->Param5 = base + le->hdr.p[5];
      e->Param6 = le->hdr.p[6];
    }
  }
  if (append_fallback_pogo) {
    memcpy(k + pogo_off, pb->fallback_pogo.data, pb->fallback_pogo.size);
  }
  memcpy(k + sel_off + pb->sel_meta_off, &meta, sizeof(meta));

  /* Write PIANO-RSTRv1 v3 catalog (320-byte header) */
  unsigned char *c = k + cat_off;
  memset(c, 0, CATALOG_HEADER);
  memcpy(c, catalog_magic, 16);
  put32(c + 16, 3u);
  put32(c + 20, CATALOG_HEADER);
  put64(c + 24, cat_bytes);
  put64(c + 32, BOOT_BYTES);
  put64(c + 40, s.kernel_bytes);
  put64(c + 48, s.span);
  put64(c + 56, PAGE + s.kernel_bytes);
  put64(c + 64, tail_recs);
  put64(c + 72, pb->selector.size);
  put64(c + 80, pb->sel_mem);
  put64(c + 88, pb->sel_meta_off);
  piano_sha256(stock, BOOT_BYTES, c + 96);
  if (stock_sha_out) memcpy(stock_sha_out, c + 96, 32);
  piano_sha256(stock + PAGE, s.kernel_bytes, c + 128);
  memcpy(c + 160, pb->sel_sha, 32);
  memcpy(c + 192, pb->bundle_sha, 32);
  put32(c + 224, entry_count);
  memcpy(c + CATALOG_HEADER, stock, PAGE);
  memcpy(c + CATALOG_HEADER + PAGE, stock + PAGE, 64u);
  memcpy(c + CATALOG_HEADER + PAGE + 64u, tail_buf, (size_t)tail_len);
  free(tail_buf);

  if (s.sections_bytes) memcpy(out.data + new_sec_off, stock + s.sections_offset, (size_t)s.sections_bytes);
  if (s.avb.present) add_unsigned_avb(out.data, raw_end, stock, &s.avb);

  /* Mandatory in-memory lossless roundtrip verification before any write! */
  op_progress(76, "执行内存无损还原自检 (RSTRv1 v3 roundtrip)...");
  struct blob rt = restore_multiv2_boot(out.data, mi_out);
  require(rt.size == BOOT_BYTES && !memcmp(rt.data, stock, BOOT_BYTES),
          "in-memory lossless roundtrip self-check FAILED");
  free(rt.data);
  op_progress(82, "无损自检通过，容器总大小 %.1f MiB", (double)total_used / (1024.0 * 1024.0));
  return out;
}

static void target_to_lower_name_v2(uint32_t target, const PIANO_MULTI_META *m, char out[20]) {
  if (target == 0u || target > m->EntryCount) { snprintf(out, 20, "menu"); return; }
  const char *s = m->Entries[target - 1u].Name;
  size_t i = 0;
  for (; i < 15u && s[i]; ++i) out[i] = (char)tolower((unsigned char)s[i]);
  out[i] = '\0';
}

static void print_entries_json(const PIANO_MULTI_META *m, uint32_t hidden_mask,
                               const uint8_t entry_sha[PIANO_MAX_ENTRIES][32]) {
  printf("[");
  for (uint32_t i = 0; i < m->EntryCount; ++i) {
    const PIANO_BOOT_ENTRY *e = &m->Entries[i];
    char nm[16], sha_hex[65];
    memcpy(nm, e->Name, 16); nm[15] = '\0';
    if (i > 0 && entry_sha) hex_encode(entry_sha[i], 32, sha_hex);
    else sha_hex[0] = '\0';
    int is_hidden = (i > 0u) && (((e->Flags & PIANO_EF_HIDDEN) != 0u) || ((hidden_mask & (1u << i)) != 0u));
    printf("%s{\"id\":%u,\"name\":\"%s\",\"kind\":\"%s\",\"icon\":\"%s\","
           "\"accent\":\"#%06x\",\"hidden\":%s,\"payload_bytes\":%" PRIu64 ",\"sha256\":\"%s\"}",
           i ? "," : "", i, nm, up_kind_name(e->Kind), up_icon_name(e->IconKind),
           e->AccentRgb & 0xFFFFFFu, is_hidden ? "true" : "false", e->PayloadBytes, sha_hex);
  }
  printf("]");
}

int main(int argc, char **argv) {
  if (argc < 2 || !strcmp(argv[1], "--help")) {
    puts("piano-multiboot-repack status|install|restore|inspect-uefi|import-uefi|windows-direct|windows-direct-info [options]\n"
         "  --device PATH           96 MiB BOOT block device or file\n"
         "  --payload-dir DIR       directory with policy.json, selector.bin and pogo_fw.lz4\n"
         "  --entries-file CONF     entries.conf listing secondary OS entries (KEY|NAME|ICON|ACCENT|PATH)\n"
         "  --entries-from-boot IMG read existing secondary entries directly from a PIANO-MULTIv2 BOOT\n"
         "  --append-entry SPEC     with --entries-from-boot, append one secondary entry\n"
         "  --replace-entry-id N    with --entries-from-boot and --replace-entry, replace entry 1..5\n"
         "  --replace-entry SPEC    replacement entry for --replace-entry-id\n"
         "  --remove-entry-id N     with --entries-from-boot, remove entry 1..5\n"
         "  export-entries --device BOOT --output DIR  export entries into an existing empty directory\n"
         "  --entry-id N            AuxiliaryOS entry number for windows-direct[-info]\n"
         "  --entry-output PATH     also save the modified AuxiliaryOS .uefi\n"
         "  --entry SPEC            add secondary entry (PATH or NAME|ICON|ACCENT|PATH; repeatable up to 5)\n"
         "  --file PATH             input file for inspect-uefi / import-uefi\n"
         "  --name STR              override entry display name (<=15 ASCII chars)\n"
         "  --icon STR              override icon: android|linux|macos|windows|uefi\n"
         "  --accent HEX6           override accent color (e.g. 38BDF8)\n"
         "  --direct-windows 0|1    enable or disable AuxiliaryOS direct boot\n"
         "  --windows-menu-seconds N  show AuxiliaryOS menu for 0..60 seconds before direct boot\n"
         "  --target menu|entry:0..5|<name>   set initial boot target\n"
         "  --timeout 0..60         set boot menu countdown seconds (0 = direct boot)\n"
         "  --hidden-mask MASK      set initial hidden bitmask\n"
         "  --usb-charger 0|1       force off-mode charging on cold USB charger wakeup\n"
         "  --output FILE | --execute\n"
         "  --require-running-kernel [--expect-kernel-banner STR]");
    return 0;
  }

  const char *action = argv[1];
  const char *device = NULL, *payload_dir = NULL, *output = NULL, *target_arg = NULL;
  const char *entries_file = NULL, *expect_banner = NULL, *entry_output = NULL;
  const char *entries_from_boot = NULL;
  uint32_t entry_id = 0, replace_entry_id = 0, remove_entry_id = 0;
  int have_append_entry = 0, have_replace_entry = 0;
  struct entry_spec append_spec = {0}, replace_spec = {0};
  const char *in_file = NULL, *opt_name = NULL, *opt_icon = NULL, *opt_accent = NULL;
  int execute = 0, require_running = 0, direct_windows = -1, windows_menu_seconds = -2;
  int have_hidden = 0; uint32_t opt_hidden_mask = 0;
  int opt_usb_charger = -1;
  int opt_timeout = -1;
  struct entry_spec cli_specs[PIANO_MAX_ENTRIES - 1];
  uint32_t cli_spec_count = 0;

  for (int i = 2; i < argc; ++i) {
    if (!strcmp(argv[i], "--device") && i + 1 < argc) device = argv[++i];
    else if (!strcmp(argv[i], "--payload-dir") && i + 1 < argc) payload_dir = argv[++i];
    else if (!strcmp(argv[i], "--entries-file") && i + 1 < argc) entries_file = argv[++i];
    else if (!strcmp(argv[i], "--entries-from-boot") && i + 1 < argc) entries_from_boot = argv[++i];
    else if (!strcmp(argv[i], "--append-entry") && i + 1 < argc) {
      parse_entry_spec_str(argv[++i], &append_spec);
      have_append_entry = 1;
    } else if (!strcmp(argv[i], "--replace-entry-id") && i + 1 < argc) {
      const char *v = argv[++i];
      require(v[0] >= '1' && v[0] <= '5' && !v[1], "--replace-entry-id expects 1..5");
      replace_entry_id = (uint32_t)(v[0] - '0');
    } else if (!strcmp(argv[i], "--replace-entry") && i + 1 < argc) {
      parse_entry_spec_str(argv[++i], &replace_spec);
      have_replace_entry = 1;
    } else if (!strcmp(argv[i], "--remove-entry-id") && i + 1 < argc) {
      const char *v = argv[++i];
      require(v[0] >= '1' && v[0] <= '5' && !v[1], "--remove-entry-id expects 1..5");
      remove_entry_id = (uint32_t)(v[0] - '0');
    }
    else if (!strcmp(argv[i], "--entry-id") && i + 1 < argc) {
      const char *v = argv[++i];
      require(v[0] >= '1' && v[0] <= '5' && !v[1], "--entry-id expects 1..5");
      entry_id = (uint32_t)(v[0] - '0');
    }
    else if (!strcmp(argv[i], "--entry-output") && i + 1 < argc) entry_output = argv[++i];
    else if (!strcmp(argv[i], "--entry") && i + 1 < argc) {
      require(cli_spec_count < PIANO_MAX_ENTRIES - 1, "at most 5 --entry arguments allowed");
      parse_entry_spec_str(argv[++i], &cli_specs[cli_spec_count++]);
    }
    else if (!strcmp(argv[i], "--file") && i + 1 < argc) in_file = argv[++i];
    else if (!strcmp(argv[i], "--name") && i + 1 < argc) opt_name = argv[++i];
    else if (!strcmp(argv[i], "--icon") && i + 1 < argc) opt_icon = argv[++i];
    else if (!strcmp(argv[i], "--accent") && i + 1 < argc) opt_accent = argv[++i];
    else if (!strcmp(argv[i], "--output") && i + 1 < argc) output = argv[++i];
    else if (!strcmp(argv[i], "--target") && i + 1 < argc) target_arg = argv[++i];
    else if (!strcmp(argv[i], "--timeout") && i + 1 < argc) {
      uint32_t n = 0;
      require(parse_u32_strict(argv[++i], 0, &n) == 0 && n <= PIANO_BOOT_TIMEOUT_MAX_SEC,
              "--timeout expects 0..60");
      opt_timeout = (int)n;
    }
    else if (!strcmp(argv[i], "--hidden-mask") && i + 1 < argc) {
      uint32_t mask = 0;
      require(parse_u32_strict(argv[++i], 1, &mask) == 0,
              "--hidden-mask expects an unsigned 32-bit integer");
      opt_hidden_mask = mask;
      have_hidden = 1;
    }
    else if (!strcmp(argv[i], "--usb-charger") && i + 1 < argc) {
      const char *value = argv[++i];
      require(!strcmp(value, "0") || !strcmp(value, "1"), "--usb-charger expects 0 or 1");
      opt_usb_charger = value[0] - '0';
    }
    else if (!strcmp(argv[i], "--expect-kernel-banner") && i + 1 < argc) expect_banner = argv[++i];
    else if (!strcmp(argv[i], "--direct-windows") && i + 1 < argc) {
      const char *value = argv[++i];
      require(!strcmp(value, "0") || !strcmp(value, "1"), "--direct-windows expects 0 or 1");
      direct_windows = value[0] - '0';
    } else if (!strcmp(argv[i], "--windows-menu-seconds") && i + 1 < argc) {
      uint32_t n = 0;
      require(parse_u32_strict(argv[++i], 0, &n) == 0 && n <= 60u, "--windows-menu-seconds expects 0..60");
      windows_menu_seconds = (int)n;
    }
    else if (!strcmp(argv[i], "--require-running-kernel")) require_running = 1;
    else if (!strcmp(argv[i], "--execute")) execute = 1;
    else fail("unknown argument");
  }

  if (direct_windows == 0) windows_menu_seconds = -1;
  if (direct_windows == 1 && windows_menu_seconds == -2)
    windows_menu_seconds = AUX_DEFAULT_WINDOWS_MENU_SECONDS;

  /* 1. Unified inspect-uefi */
  if (!strcmp(action, "inspect-uefi")) {
    require(in_file != NULL, "--file is required");
    struct blob raw = read_file_exact(in_file, 128u * 1024u * 1024u);
    struct uefi_inspect_result r = inspect_uefi_buffer(raw.data, raw.size);
    uint8_t sha[32];
    piano_sha256(raw.data, raw.size, sha);
    char sha_hex[65], model_esc[192], err_esc[800];
    hex_encode(sha, 32, sha_hex);
    json_escape(r.dtb_model, model_esc, sizeof(model_esc));
    json_escape(r.error, err_esc, sizeof(err_esc));
    printf("{\"valid\":%s,\"source_format\":\"%s\",\"kind\":\"%s\","
           "\"suggested_name\":\"%s\",\"suggested_icon\":\"%s\",\"suggested_accent\":\"#%06x\","
           "\"has_fvh\":%s,\"has_fdt\":%s,\"has_autoboot\":%s,\"windows_menu_seconds\":%d,"
           "\"current_autoboot_script\":%s,\"dtb_matches_piano\":%s,"
           "\"dtb_model\":\"%s\",\"file_bytes\":%zu,\"payload_bytes\":%" PRIu64
           ",\"pogo_bytes\":%" PRIu64 ",\"sha256\":\"%s\",\"error\":\"%s\"}\n",
           r.valid ? "true" : "false", r.source_format, up_kind_name(r.detected_kind),
           r.suggested_name, up_icon_name(r.suggested_icon), r.suggested_accent & 0xFFFFFFu,
           r.has_fvh ? "true" : "false", r.has_fdt ? "true" : "false",
           r.has_autoboot ? "true" : "false", r.windows_menu_seconds,
           r.current_autoboot_script ? "true" : "false", r.dtb_matches_piano ? "true" : "false",
           model_esc, raw.size, r.payload_bytes, r.pogo_bytes, sha_hex, err_esc);
    free(raw.data);
    return r.valid ? 0 : 2;
  }

  /* 2. Unified import-uefi */
  if (!strcmp(action, "import-uefi")) {
    require(in_file != NULL && output != NULL, "--file and --output are required");
    if (payload_dir) {
      struct payload_bundle_v2 assets = load_payloads_v2(payload_dir, NULL, 0, 1);
      free_bundle_v2(&assets);
    }
    op_progress(12, "读取源文件并识别 UEFI / 镜像格式...");
    struct blob raw = read_file_exact(in_file, 128u * 1024u * 1024u);

    uint8_t *out_buf = NULL; size_t out_len = 0;
    struct uefi_inspect_result info;
    uint32_t acc = parse_accent_hex(opt_accent);
    op_progress(24, "转换为统一 PIANO-UEFIv1 容器并计算 SHA-256...");
    int rc = build_uefi_from_file(raw.data, raw.size,
                                  opt_name, opt_icon, acc, windows_menu_seconds,
                                  &out_buf, &out_len, &info);
    free(raw.data);
    if (rc != 0) {
      op_progress(-1, "UEFI 转换失败: %s", info.error[0] ? info.error : "conversion failed");
      fprintf(stderr, "piano-multiboot-repack: UEFI import rejected: %s\n",
              info.error[0] ? info.error : "conversion failed");
      return 1;
    }
    op_progress(38, "已封装 %s (%s, %.1f MiB)，写入缓存并校验...",
                info.suggested_name, info.source_format, (double)out_len / (1024.0 * 1024.0));
    write_target_verified(output, out_buf, out_len);
    uint8_t sha[32];
    piano_sha256(out_buf, out_len, sha);
    char sha_hex[65];
    hex_encode(sha, 32, sha_hex);
    printf("{\"operation\":\"import-uefi\",\"valid\":true,\"source_format\":\"%s\","
           "\"kind\":\"%s\",\"name\":\"%s\",\"icon\":\"%s\",\"accent\":\"#%06x\","
           "\"has_autoboot\":%s,\"windows_menu_seconds\":%d,"
           "\"bytes\":%zu,\"pogo_bytes\":%" PRIu64 ",\"sha256\":\"%s\"}\n",
           info.source_format, up_kind_name(info.detected_kind),
           info.suggested_name, up_icon_name(info.suggested_icon), info.suggested_accent & 0xFFFFFFu,
           info.has_autoboot ? "true" : "false",
           info.windows_menu_seconds, out_len, info.pogo_bytes, sha_hex);
    free(out_buf);
    return 0;
  }

  require(device != NULL, "--device is required");

  int edit_windows = !strcmp(action, "windows-direct");
  if (!strcmp(action, "windows-direct-info")) {
    struct blob cur = read_file_exact(device, BOOT_BYTES);
    require(cur.size == BOOT_BYTES, "BOOT image must be 96 MiB");
    struct multiv2_inspect mi;
    struct blob stock = restore_multiv2_boot(cur.data, &mi);
    require(entry_id && entry_id < mi.meta.EntryCount, "invalid AuxiliaryOS entry number");
    const PIANO_BOOT_ENTRY *e = &mi.meta.Entries[entry_id];
    struct blob entry = copy_boot_blob(cur.data, e->PayloadOff, e->PayloadBytes);
    struct uefi_inspect_result r = inspect_uefi_buffer(entry.data, entry.size);
    require(r.valid && r.detected_kind == PIANO_ENTRY_KIND_AUXOS, "entry is not AuxiliaryOS");
    char sha[65];
    hex_encode(mi.entry_sha[entry_id], 32, sha);
    printf("{\"kind\":\"auxos\",\"has_autoboot\":%s,\"windows_menu_seconds\":%d,"
           "\"current_autoboot_script\":%s,\"sha256\":\"%s\"}\n",
           r.has_autoboot ? "true" : "false", r.windows_menu_seconds,
           r.current_autoboot_script ? "true" : "false", sha);
    free(entry.data); free(stock.data); free(cur.data);
    return 0;
  }

  if (!strcmp(action, "export-entries")) {
    require(device && output && !execute, "export-entries requires --device and --output DIR");
    require(!strpbrk(output, "|\r\n"), "invalid export directory");
    struct blob image = read_file_exact(device, BOOT_BYTES);
    require(image.size == BOOT_BYTES, "BOOT image must be 96 MiB");
    struct multiv2_inspect mi;
    struct blob stock = restore_multiv2_boot(image.data, &mi);
    free(stock.data);
    struct payload_bundle_v2 pb = bundle_from_boot(image.data, &mi);
    free(image.data);

    char manifest[4096] = "# Piano MultiBoot v2 entries: KEY|NAME|ICON|ACCENT|PATH\n";
    size_t used = strlen(manifest);
    char generation[33];
    hex_encode(mi.bundle_sha, 16, generation);
    char paths[PIANO_MAX_ENTRIES - 1][512];
    char manifest_path[512];
    /* Pre-validate and check every destination path before writing any file (all-or-nothing) */
    for (uint32_t i = 0; i < pb.sec_count; ++i) {
      const struct loaded_entry *entry = &pb.sec[i];
      char name[16], key[64];
      require(memchr(entry->name, '\0', sizeof(entry->name)) &&
              !up_validate_entry_name(entry->name, name, NULL, 0) &&
              !memcmp(name, entry->name, sizeof(name)), "invalid BOOT entry name");
      require(entry->icon <= PIANO_ICON_UEFI && entry->accent <= 0xffffffu,
              "invalid BOOT entry appearance");
      snprintf(key, sizeof(key), "boot-%s-%u", generation, i + 1);
      int n = snprintf(paths[i], sizeof(paths[i]), "%s/%s.uefi", output, key);
      require(n > 0 && (size_t)n < sizeof(paths[i]), "export path too long");
      n = snprintf(manifest + used, sizeof(manifest) - used, "%s|%s|%s|%06X|%s\n",
                   key, name, up_icon_name(entry->icon), entry->accent, paths[i]);
      require(n > 0 && (size_t)n < sizeof(manifest) - used, "entry manifest too large");
      used += (size_t)n;
      struct stat st;
      require(lstat(paths[i], &st) != 0 && errno == ENOENT, "export destination already exists");
    }
    int mn = snprintf(manifest_path, sizeof(manifest_path), "%s/entries.conf", output);
    require(mn > 0 && (size_t)mn < sizeof(manifest_path), "export path too long");
    struct stat mst;
    require(lstat(manifest_path, &mst) != 0 && errno == ENOENT, "export manifest already exists");
    for (uint32_t i = 0; i < pb.sec_count; ++i) {
      write_target_verified(paths[i], pb.sec[i].data.data, pb.sec[i].data.size);
    }
    write_target_verified(manifest_path, (const unsigned char *)manifest, used);
    free_bundle_v2(&pb);
    printf("{\"generation\":\"%s\"}\n", generation);
    return 0;
  }

  /* Resolve entry specs if --entries-file or --entry was given */
  struct entry_spec active_specs[PIANO_MAX_ENTRIES - 1];
  uint32_t active_spec_count = 0;
  int use_explicit_specs = 0;
  if (entries_file) {
    active_spec_count = load_entries_file(entries_file, active_specs);
    use_explicit_specs = 1;
  } else if (cli_spec_count > 0) {
    memcpy(active_specs, cli_specs, cli_spec_count * sizeof(cli_specs[0]));
    active_spec_count = cli_spec_count;
    use_explicit_specs = 1;
  }

  /* 3. status */
  if (!strcmp(action, "status")) {
    struct blob img = read_file_exact(device, BOOT_BYTES);
    require(img.size == BOOT_BYTES, "BOOT image must be 96 MiB");
    uint64_t sel_off = 0; const PIANO_MULTI_META *m2 = NULL;
    char boot_rel[128] = {0}, run_rel[128] = {0};
    char boot_rel_esc[256] = {0}, run_rel_esc[256] = {0};

    if (find_multiv2_meta(img.data, &sel_off, &m2)) {
      struct multiv2_inspect mi;
      struct blob stock = restore_multiv2_boot(img.data, &mi);
      struct stock_info si = parse_stock_boot(stock.data, stock.size);
      int kmatch = verify_boot_matches_running_kernel(stock.data, si.kernel_bytes, expect_banner,
                                                      boot_rel, sizeof(boot_rel), run_rel, sizeof(run_rel));
      uint8_t stock_sha[32];
      piano_sha256(stock.data, stock.size, stock_sha);
      free(stock.data);

      uint32_t req_t = 0, hidden_mask = 0, req_flags = 0;
      if (mi.has_req) PianoBootRequestReadFull(mi.req_pages, mi.bundle_sha, mi.meta.EntryCount, &req_t, &hidden_mask, &req_flags);
      hidden_mask &= ((1u << mi.meta.EntryCount) - 1u) & ~1u;

      int same_sel = 0, same_pogo = 0, same_entries = 0;
      if (payload_dir) {
        struct payload_bundle_v2 pb = load_payloads_v2(payload_dir, active_specs, active_spec_count, use_explicit_specs);
        same_sel  = !memcmp(mi.sel_sha, pb.sel_sha, 32);
        same_entries = !memcmp(mi.bundle_sha, pb.bundle_sha, 32);
        for (uint32_t i = 0; same_entries && i < pb.sec_count; ++i)
          same_entries = !memcmp(mi.entry_sha[i + 1], pb.sec[i].hdr.file_sha, 32);
        /* Standalone Pogo firmware is outside BundleSha256 (entry table ABI).
         * Compare the effective firmware separately so upgrades do not skip it. */
        const unsigned char *expected_pogo = NULL;
        size_t expected_pogo_bytes = 0;
        if (pb.fallback_pogo.size >= 64u) {
          expected_pogo = pb.fallback_pogo.data;
          expected_pogo_bytes = pb.fallback_pogo.size;
        }
        for (uint32_t i = 0; !expected_pogo_bytes && i < pb.sec_count; ++i) {
          if (pb.sec[i].hdr.pogo_bytes) {
            expected_pogo = pb.sec[i].data.data + pb.sec[i].hdr.pogo_rel;
            expected_pogo_bytes = (size_t)pb.sec[i].hdr.pogo_bytes;
            break;
          }
        }
        same_pogo = mi.meta.PogoFwBytes == expected_pogo_bytes &&
          (!expected_pogo_bytes ||
           (mi.meta.PogoFwOff <= BOOT_BYTES - PAGE &&
            expected_pogo_bytes <= BOOT_BYTES - PAGE - mi.meta.PogoFwOff &&
            !memcmp(img.data + PAGE + mi.meta.PogoFwOff, expected_pogo, expected_pogo_bytes)));
        free_bundle_v2(&pb);
      }

      char gen_hex[33], stock_hex[65], sel_hex[65], tname[20], def_name[20];
      hex_encode(mi.bundle_sha, 16, gen_hex);
      hex_encode(stock_sha, 32, stock_hex);
      hex_encode(mi.sel_sha, 32, sel_hex);
      target_to_lower_name_v2(req_t, &mi.meta, tname);
      unsigned def_idx = PianoBootRequestDefaultEntry(req_t, mi.meta.EntryCount);
      unsigned boot_timeout = PianoBootRequestTimeoutSec(req_t, req_flags);
      target_to_lower_name_v2(def_idx + 1u, &mi.meta, def_name);
      json_escape(boot_rel, boot_rel_esc, sizeof(boot_rel_esc));
      json_escape(run_rel, run_rel_esc, sizeof(run_rel_esc));
      uint64_t free_bytes = (mi.boot_used_bytes < BOOT_BYTES) ? (BOOT_BYTES - mi.boot_used_bytes) : 0u;

      printf("{\"wrapped\":true,\"format\":\"PIANO-MULTIv2\",\"foreign_wrapper\":false,"
             "\"entry_count\":%u,\"max_entries\":%u,\"hidden_mask\":%u,\"usb_charger_mode\":%s,"
             "\"same_core\":%s,\"same_selector\":%s,\"same_pogo\":%s,\"same_entries\":%s,"
             "\"kernel_matches_running\":%s,\"needs_ota_update\":false,"
             "\"boot_kernel_release\":\"%s\",\"running_kernel_release\":\"%s\","
             "\"target\":%u,\"target_name\":\"%s\","
             "\"default_entry\":%u,\"default_entry_name\":\"%s\",\"boot_timeout_sec\":%u,"
             "\"generation\":\"%s\","
             "\"selector_sha256\":\"%s\","
             "\"container_bytes\":%" PRIu64 ",\"boot_used_bytes\":%" PRIu64
             ",\"boot_free_bytes\":%" PRIu64 ",\"boot_max_bytes\":%u,"
             "\"stock_sha256\":\"%s\",\"lossless_restore_ok\":true,\"entries\":",
             mi.meta.EntryCount, PIANO_MAX_ENTRIES, hidden_mask,
             (req_flags & PIANO_BOOT_REQ_FLAG_USB_CHARGER) ? "true" : "false",
             same_sel && same_pogo && same_entries ? "true" : "false",
             same_sel ? "true" : "false", same_pogo ? "true" : "false", same_entries ? "true" : "false",
             kmatch ? "true" : "false",
             boot_rel_esc, run_rel_esc, req_t, tname, def_idx, def_name, boot_timeout, gen_hex, sel_hex,
             mi.meta.ContainerBytes, mi.boot_used_bytes, free_bytes, BOOT_BYTES, stock_hex);
      print_entries_json(&mi.meta, hidden_mask, mi.entry_sha);
      printf("}\n");
    } else if (has_legacy_sunuefi(img.data)) {
      const char *fmt = "SUNUEFI-SPLITv1";
      struct blob extracted = try_restore_sunuefi_rstr(img.data);
      if (extracted.data) {
        struct stock_info si = parse_stock_boot(extracted.data, extracted.size);
        int kmatch = verify_boot_matches_running_kernel(extracted.data, si.kernel_bytes, expect_banner,
                                                        boot_rel, sizeof(boot_rel), run_rel, sizeof(run_rel));
        uint8_t stock_sha[32];
        piano_sha256(extracted.data, extracted.size, stock_sha);
        free(extracted.data);
        char stock_hex[65];
        hex_encode(stock_sha, 32, stock_hex);
        json_escape(boot_rel, boot_rel_esc, sizeof(boot_rel_esc));
        json_escape(run_rel, run_rel_esc, sizeof(run_rel_esc));
        printf("{\"wrapped\":false,\"foreign_wrapper\":true,\"foreign_restorable\":true,"
               "\"legacy_format\":\"%s\",\"same_core\":false,"
               "\"kernel_matches_running\":%s,\"needs_ota_update\":false,"
               "\"boot_kernel_release\":\"%s\",\"running_kernel_release\":\"%s\","
               "\"stock_sha256\":\"%s\",\"lossless_restore_ok\":true,"
               "\"message\":\"%s detected; stock Android BOOT verified for lossless migration to PIANO-MULTIv2\"}\n",
               fmt, kmatch ? "true" : "false", boot_rel_esc, run_rel_esc, stock_hex, fmt);
      } else {
        printf("{\"wrapped\":false,\"foreign_wrapper\":true,\"foreign_restorable\":false,"
               "\"legacy_format\":\"%s\",\"same_core\":false,\"kernel_matches_running\":false,"
               "\"needs_ota_update\":false,\"lossless_restore_ok\":false,"
               "\"message\":\"foreign wrapper detected without valid lossless restore catalog\"}\n", fmt);
      }
    } else if (has_foreign_wrapper(img.data)) {
      printf("{\"wrapped\":false,\"foreign_wrapper\":true,\"foreign_restorable\":false,"
             "\"legacy_format\":\"unsupported\",\"same_core\":false,\"kernel_matches_running\":false,"
             "\"needs_ota_update\":false,\"lossless_restore_ok\":false,"
             "\"message\":\"unsupported legacy multiboot wrapper; flash the matching stock BOOT first\"}\n");
    } else {
      struct stock_info s = parse_stock_boot(img.data, img.size);
      int kmatch = verify_boot_matches_running_kernel(img.data, s.kernel_bytes, expect_banner,
                                                      boot_rel, sizeof(boot_rel), run_rel, sizeof(run_rel));
      uint8_t stock_sha[32];
      piano_sha256(img.data, img.size, stock_sha);
      char stock_hex[65];
      hex_encode(stock_sha, 32, stock_hex);
      json_escape(boot_rel, boot_rel_esc, sizeof(boot_rel_esc));
      json_escape(run_rel, run_rel_esc, sizeof(run_rel_esc));
      printf("{\"wrapped\":false,\"format\":\"STOCK\",\"foreign_wrapper\":false,\"same_core\":false,"
             "\"kernel_matches_running\":%s,\"needs_ota_update\":%s,"
             "\"boot_kernel_release\":\"%s\",\"running_kernel_release\":\"%s\","
             "\"kernel_bytes\":%u,\"span\":%" PRIu64 ",\"avb_present\":%s,\"stock_sha256\":\"%s\"}\n",
             kmatch ? "true" : "false", kmatch ? "true" : "false",
             boot_rel_esc, run_rel_esc, s.kernel_bytes, s.span, s.avb.present ? "true" : "false", stock_hex);
    }
    free(img.data);
    return 0;
  }

  /* 4. install */
  if (!strcmp(action, "install") || edit_windows) {
    if (edit_windows) require(entry_id && windows_menu_seconds != -2, "specify --entry-id and direct boot settings");
    else require(payload_dir != NULL, "--payload-dir is required for install");
    require(execute || output != NULL, "pass --execute or --output FILE");
    int boot_mut_count = have_append_entry + (replace_entry_id || have_replace_entry ? 1 : 0) + (remove_entry_id ? 1 : 0);
    if (boot_mut_count > 0) {
      require(entries_from_boot != NULL && !edit_windows,
              "--append-entry/--replace-entry-id/--remove-entry-id require --entries-from-boot");
      require(boot_mut_count == 1, "specify at most one boot entry mutation per install");
      require(!replace_entry_id == !have_replace_entry,
              "--replace-entry-id and --replace-entry must be used together");
    }
    if (entries_from_boot) {
      require(!edit_windows && !entries_file && cli_spec_count == 0,
              "--entries-from-boot cannot be combined with --entries-file or --entry");
    }

    op_progress(44, "读取 96 MiB BOOT 分区 (%s)...", device);
    struct blob cur = read_file_exact(device, BOOT_BYTES);
    require(cur.size == BOOT_BYTES, "BOOT image must be 96 MiB");
    struct blob stock;
    unsigned char saved_req[2 * PAGE];
    PIANO_MULTI_META previous;
    uint8_t prev_payload_sha[PIANO_MAX_ENTRIES][32];
    int has_saved_req = 0;
    uint64_t sel_off = 0; const PIANO_MULTI_META *m2 = NULL;
    const char *migrated_from = "stock";
    struct payload_bundle_v2 pb = {0};
    struct payload_bundle_v2 boot_entries_src = {0};
    int have_boot_entries_src = 0;
    char previous_entry_sha[65] = {0};
    struct blob auto_sunuefi = {0, 0};
    int auto_imported = 0;
    char auto_name[16] = {0}, auto_sha[65] = {0};
    memset(prev_payload_sha, 0, sizeof(prev_payload_sha));

    if (find_multiv2_meta(cur.data, &sel_off, &m2)) {
      op_progress(50, "检测到 PIANO-MULTIv2，正在无损提取原厂 Android BOOT...");
      struct multiv2_inspect mi;
      stock = restore_multiv2_boot(cur.data, &mi);
      if (mi.has_req) {
        memcpy(saved_req, mi.req_pages, 2 * PAGE);
        previous = mi.meta;
        memcpy(prev_payload_sha, mi.entry_payload_sha, sizeof(prev_payload_sha));
        has_saved_req = 1;
      }
      if (edit_windows) {
        require(entry_id < mi.meta.EntryCount, "invalid AuxiliaryOS entry number");
        pb = bundle_from_boot(cur.data, &mi);
        struct loaded_entry *le = &pb.sec[entry_id - 1];
        require(le->hdr.kind == PIANO_ENTRY_KIND_AUXOS, "entry is not AuxiliaryOS");
        hex_encode(mi.entry_sha[entry_id], 32, previous_entry_sha);
        struct blob replacement = {0};
        struct uefi_inspect_result r;
        int rc = build_uefi_from_file(le->data.data, le->data.size, NULL, NULL, 0,
                                      windows_menu_seconds,
                                      &replacement.data, &replacement.size, &r);
        require(rc == 0, r.error[0] ? r.error : "cannot edit AuxiliaryOS initrd");
        free(le->data.data);
        le->data = replacement;
        char err[256];
        require(!parse_uefi_pkg(le->data.data, le->data.size, &le->hdr, err, sizeof(err)),
                "invalid modified AuxiliaryOS entry");
        compute_bundle_sha_v2(&pb);
      } else if (entries_from_boot && !strcmp(entries_from_boot, device)) {
        boot_entries_src = bundle_from_boot(cur.data, &mi);
        have_boot_entries_src = 1;
      }
      migrated_from = "PIANO-MULTIv2";
      free(cur.data);
    } else if (has_legacy_sunuefi(cur.data)) {
      op_progress(50, "检测到官方 SUNUEFI-SPLITv1，正在无损提取原厂 BOOT 与内置 Linux 条目...");
      stock = try_restore_sunuefi_rstr(cur.data);
      require(stock.data != NULL, "SUNUEFI-SPLITv1 lacks valid SUNUEFI-RSTRv1 catalog; flash the matching stock boot first");
      struct uefi_inspect_result sr;
      int src = build_uefi_from_file(cur.data, cur.size, "LINUX", "linux", 0xF59E0Bu, -2,
                                     &auto_sunuefi.data, &auto_sunuefi.size, &sr);
      free(cur.data);
      require(src == 0 && auto_sunuefi.data != NULL,
              sr.error[0] ? sr.error : "failed to extract Linux entry from SUNUEFI-SPLITv1 BOOT");
      migrated_from = "SUNUEFI-SPLITv1";
    } else {
      require(!has_foreign_wrapper(cur.data), "unsupported legacy multiboot wrapper; flash the matching stock BOOT first");
      op_progress(50, "检测到原厂未修改 Android BOOT");
      stock = cur;
    }

    struct stock_info si = parse_stock_boot(stock.data, stock.size);
    char boot_rel[128] = {0}, run_rel[128] = {0};
    int kmatch = verify_boot_matches_running_kernel(stock.data, si.kernel_bytes, expect_banner,
                                                    boot_rel, sizeof(boot_rel), run_rel, sizeof(run_rel));
    require(!edit_windows || pb.selector.data, "windows-direct requires PIANO-MULTIv2 BOOT");
    if (require_running) {
      require(kmatch, "BOOT partition kernel does not match currently running Android kernel (/proc/version); reboot into the updated Android first");
    }
    op_progress(56, "内核版本校验通过: %s", boot_rel[0] ? boot_rel : "ok");

    op_progress(62, "加载 selector.bin 与全部 PIANO-UEFIv1 条目载荷...");
    if (!edit_windows) {
      if (entries_from_boot) {
        if (!have_boot_entries_src) {
          struct blob src_img = read_file_exact(entries_from_boot, BOOT_BYTES);
          require(src_img.size == BOOT_BYTES, "--entries-from-boot image must be 96 MiB");
          struct multiv2_inspect src_mi;
          struct blob src_stock = restore_multiv2_boot(src_img.data, &src_mi);
          free(src_stock.data);
          boot_entries_src = bundle_from_boot(src_img.data, &src_mi);
          free(src_img.data);
          have_boot_entries_src = 1;
        }
        pb = load_payloads_v2(payload_dir, NULL, 0, 1);
        pb.sec_count = boot_entries_src.sec_count;
        for (uint32_t i = 0; i < boot_entries_src.sec_count; ++i) {
          pb.sec[i] = boot_entries_src.sec[i];
          boot_entries_src.sec[i].data.data = NULL;
          boot_entries_src.sec[i].data.size = 0;
        }
        boot_entries_src.sec_count = 0;
        free_bundle_v2(&boot_entries_src);
        if (have_append_entry) {
          require(pb.sec_count < PIANO_MAX_ENTRIES - 1,
                  "already at maximum 5 secondary entries; remove one entry first");
          load_single_entry_spec(payload_dir, &append_spec, &pb.sec[pb.sec_count],
                                 pb.sec, pb.sec_count, -1);
          pb.sec_count++;
        } else if (replace_entry_id) {
          require(replace_entry_id <= pb.sec_count, "invalid --replace-entry-id");
          uint32_t idx = replace_entry_id - 1u;
          struct loaded_entry repl;
          load_single_entry_spec(payload_dir, &replace_spec, &repl,
                                 pb.sec, pb.sec_count, (int)idx);
          free(pb.sec[idx].data.data);
          pb.sec[idx] = repl;
        } else if (remove_entry_id) {
          require(remove_entry_id <= pb.sec_count, "invalid --remove-entry-id");
          uint32_t idx = remove_entry_id - 1u;
          free(pb.sec[idx].data.data);
          for (uint32_t i = idx; i + 1u < pb.sec_count; ++i) pb.sec[i] = pb.sec[i + 1u];
          pb.sec_count--;
          memset(&pb.sec[pb.sec_count], 0, sizeof(pb.sec[pb.sec_count]));
        }
        compute_bundle_sha_v2(&pb);
      } else {
        pb = load_payloads_v2(payload_dir, active_specs, active_spec_count, use_explicit_specs);
      }
    }
    if (!edit_windows && auto_sunuefi.data) {
      struct uefi_pkg_header ah;
      char aerr[128] = {0};
      require(parse_uefi_pkg(auto_sunuefi.data, auto_sunuefi.size, &ah, aerr, sizeof(aerr)) == 0,
              aerr[0] ? aerr : "extracted SunUEFI Linux container is invalid");
      int dup = 0;
      for (uint32_t i = 0; i < pb.sec_count; ++i) {
        if (!memcmp(pb.sec[i].hdr.payload_sha, ah.payload_sha, 32u)) { dup = 1; break; }
      }
      if (dup) {
        free(auto_sunuefi.data);
        auto_sunuefi.data = NULL;
      } else {
        require(pb.sec_count < PIANO_MAX_ENTRIES - 1,
                "cannot auto-import SunUEFI LINUX entry: already at maximum 5 secondary entries; remove one entry first");
        char chosen[16] = "LINUX";
        for (int n = 1; n <= 9; ++n) {
          if (n > 1) snprintf(chosen, sizeof(chosen), "LINUX %d", n);
          int clash = 0;
          for (uint32_t i = 0; i < pb.sec_count; ++i) {
            if (!strcasecmp(pb.sec[i].name, chosen)) { clash = 1; break; }
          }
          if (!clash) break;
        }
        if (strcmp(chosen, "LINUX") != 0) {
          up_restamp_name(auto_sunuefi.data, auto_sunuefi.size, chosen);
          require(parse_uefi_pkg(auto_sunuefi.data, auto_sunuefi.size, &ah, aerr, sizeof(aerr)) == 0,
                  "failed to restamp auto-imported SunUEFI entry");
        }
        struct loaded_entry *le = &pb.sec[pb.sec_count++];
        memset(le, 0, sizeof(*le));
        le->data = auto_sunuefi;
        le->hdr = ah;
        memcpy(le->name, chosen, sizeof(le->name));
        le->icon = PIANO_ICON_LINUX;
        le->accent = 0xF59E0Bu;
        auto_sunuefi.data = NULL;
        auto_imported = 1;
        memcpy(auto_name, chosen, sizeof(auto_name));
        hex_encode(ah.file_sha, 32, auto_sha);
        compute_bundle_sha_v2(&pb);
      }
    }
    uint32_t target = 0; int have_target = 0;
    if (target_arg) {
      require(resolve_target_for_bundle(target_arg, &pb, &target) == 0,
              "requested --target does not match menu/entry/installed OS");
      have_target = 1;
    }

    op_progress(70, "打包 PIANO-MULTIv2 (%u 个条目) + RSTRv1 v3 + AVB...", 1u + pb.sec_count);
    uint64_t used_bytes = 0;
    uint8_t stock_sha[32], packed_sha[32];
    struct multiv2_inspect out_mi;
    struct blob packed = build_multiv2_boot(stock.data, &pb, have_target, target, opt_timeout,
                                            have_hidden, opt_hidden_mask, opt_usb_charger,
                                            saved_req, has_saved_req, &previous, prev_payload_sha,
                                            &used_bytes, stock_sha, &out_mi);
    if (edit_windows && entry_output) {
      const struct blob *entry = &pb.sec[entry_id - 1].data;
      require(strcmp(entry_output, device) && (!output || strcmp(entry_output, output)), "entry output must be separate");
      write_target_verified(entry_output, entry->data, entry->size);
    }
    const char *dest = output ? output : device;
    op_progress(86, "正在写入 96 MiB BOOT (%s)...", dest);
    write_target_verified(dest, packed.data, packed.size);
    op_progress(95, "写入校验通过，正在生成最终镜像摘要...");
    piano_sha256(packed.data, packed.size, packed_sha);
    op_progress(98, "96 MiB 读回校验一致，操作成功！");

    char stock_hex[65], packed_hex[65], sel_hex[65], gen_hex[33], boot_rel_esc[256], tname[20], def_name[20];
    hex_encode(stock_sha, 32, stock_hex);
    hex_encode(packed_sha, 32, packed_hex);
    hex_encode(pb.sel_sha, 32, sel_hex);
    hex_encode(pb.bundle_sha, 16, gen_hex);
    json_escape(boot_rel, boot_rel_esc, sizeof(boot_rel_esc));

    uint32_t final_t = 0, final_h = 0, final_f = 0;
    PianoBootRequestReadFull(out_mi.req_pages, pb.bundle_sha, out_mi.meta.EntryCount, &final_t, &final_h, &final_f);
    target_to_lower_name_v2(final_t, &out_mi.meta, tname);
    unsigned final_def = PianoBootRequestDefaultEntry(final_t, out_mi.meta.EntryCount);
    unsigned final_to = PianoBootRequestTimeoutSec(final_t, final_f);
    target_to_lower_name_v2(final_def + 1u, &out_mi.meta, def_name);
    uint64_t free_bytes = (used_bytes < BOOT_BYTES) ? (BOOT_BYTES - used_bytes) : 0u;

    unsigned final_seq = (final_t || final_h || final_f) ? 1u : 0u;
    printf("{\"operation\":\"%s\",\"wrapped\":true,\"format\":\"PIANO-MULTIv2\","
           "\"migrated_from\":\"%s\",\"entry_count\":%u,\"hidden_mask\":%u,\"usb_charger_mode\":%s,"
           "\"kernel_matches_running\":%s,\"boot_kernel_release\":\"%s\","
           "\"target\":%u,\"target_name\":\"%s\","
           "\"default_entry\":%u,\"default_entry_name\":\"%s\",\"boot_timeout_sec\":%u,"
           "\"sequence\":%u,\"generation\":\"%s\","
           "\"selector_sha256\":\"%s\","
           "\"container_bytes\":%" PRIu64 ",\"boot_used_bytes\":%" PRIu64
           ",\"boot_free_bytes\":%" PRIu64 ",\"boot_max_bytes\":%u,"
           "\"stock_sha256\":\"%s\",\"packed_sha256\":\"%s\",\"lossless_roundtrip_verified\":true,\"previous_entry_sha256\":\"%s\",\"entries\":",
           action, migrated_from, out_mi.meta.EntryCount, final_h,
           (final_f & PIANO_BOOT_REQ_FLAG_USB_CHARGER) ? "true" : "false",
           kmatch ? "true" : "false", boot_rel_esc,
           final_t, tname, final_def, def_name, final_to, final_seq, gen_hex, sel_hex,
           out_mi.meta.ContainerBytes, used_bytes, free_bytes, BOOT_BYTES, stock_hex, packed_hex, previous_entry_sha);
    print_entries_json(&out_mi.meta, final_h, out_mi.entry_sha);
    if (auto_imported) {
      printf(",\"auto_imported\":[{\"name\":\"%s\",\"sha256\":\"%s\"}]", auto_name, auto_sha);
    } else {
      printf(",\"auto_imported\":[]");
    }
    printf("}\n");
    free(stock.data); free(packed.data); free_bundle_v2(&pb);
    return 0;
  }

  /* 5. restore (supports PIANO-MULTIv2 and official SUNUEFI-SPLITv1) */
  if (!strcmp(action, "restore")) {
    require(execute || output != NULL, "pass --execute or --output FILE");
    op_progress(20, "读取 96 MiB BOOT 分区 (%s)...", device);
    struct blob cur = read_file_exact(device, BOOT_BYTES);
    require(cur.size == BOOT_BYTES, "BOOT image must be 96 MiB");
    uint64_t sel_off = 0; const PIANO_MULTI_META *m2 = NULL;
    struct blob stock;
    op_progress(45, "从 RSTRv1 还原目录无损重构原厂 Android BOOT...");
    if (find_multiv2_meta(cur.data, &sel_off, &m2)) {
      stock = restore_multiv2_boot(cur.data, NULL);
    } else if (has_legacy_sunuefi(cur.data)) {
      stock = try_restore_sunuefi_rstr(cur.data);
      require(stock.data != NULL, "SUNUEFI-SPLITv1 restore failed");
    } else {
      free(cur.data);
      fail("BOOT is not wrapped with PIANO-MULTIv2 / SUNUEFI-SPLITv1");
    }
    free(cur.data);

    struct stock_info si = parse_stock_boot(stock.data, stock.size);
    char boot_rel[128] = {0}, run_rel[128] = {0};
    int kmatch = verify_boot_matches_running_kernel(stock.data, si.kernel_bytes, expect_banner,
                                                    boot_rel, sizeof(boot_rel), run_rel, sizeof(run_rel));
    if (require_running) {
      require(kmatch, "RSTRv1 stock kernel does not match currently running Android kernel; refusing restore");
    }
    op_progress(68, "原厂内核校验通过 (%s)，正在写回 96 MiB BOOT...", boot_rel[0] ? boot_rel : "ok");
    const char *dest = output ? output : device;
    write_target_verified(dest, stock.data, stock.size);
    op_progress(95, "读回校验通过，正在计算原厂镜像摘要...");
    uint8_t stock_sha[32];
    piano_sha256(stock.data, stock.size, stock_sha);
    op_progress(98, "96 MiB 读回校验一致，已还原原厂 BOOT！");
    char stock_hex[65];
    hex_encode(stock_sha, 32, stock_hex);
    printf("{\"operation\":\"restore\",\"wrapped\":false,\"kernel_matches_running\":%s,"
           "\"stock_sha256\":\"%s\",\"verified\":true}\n",
           kmatch ? "true" : "false", stock_hex);
    free(stock.data);
    return 0;
  }

  fail("unknown action");
  return 1;
}
