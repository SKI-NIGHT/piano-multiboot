/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Atomic ping-pong boot request & menu visibility (HiddenMask) reader/writer for
 * unified Entry-Table PIANO-MULTIv2 BOOT images.
 * Touches ONLY the two 4 KiB PIANO-NEXTv1 v2 request pages; never repacks BOOT. */
#define _GNU_SOURCE
#include "../selector/BootRequest.h"
#include "../selector/BootSelect.h"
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

#define PAGE      4096u
#define BOOT_MAX  (96u * 1024u * 1024u)
#define META_SIZE 1024u

static const unsigned char multi_magic[16]   = "PIANO-MULTIv2\0\0";
static const unsigned char request_magic[16] = "PIANO-NEXTv1\0\0\0";

static uint32_t le32(const unsigned char *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint64_t le64(const unsigned char *p) { return le32(p) | ((uint64_t)le32(p + 4) << 32); }
static void put32(unsigned char *p, uint32_t v) {
  p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
  p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}
static void put64(unsigned char *p, uint64_t v) { put32(p, (uint32_t)v); put32(p + 4, (uint32_t)(v >> 32)); }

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

static int fail(const char *msg) {
  op_progress(-1, "ERROR: %s", msg);
  fprintf(stderr, "piano-multiboot-request: %s\n", msg);
  return 1;
}

static int transfer(int fd, unsigned char *buf, size_t len, off_t off, int write_mode) {
  size_t done = 0;
  while (done < len) {
    ssize_t n = write_mode ? pwrite(fd, buf + done, len - done, off + (off_t)done)
                           : pread(fd, buf + done, len - done, off + (off_t)done);
    if (n < 0) { if (errno == EINTR) continue; return -1; }
    if (n == 0) return -1;
    done += (size_t)n;
  }
  return 0;
}

static int parse_hex16(const char *hex, unsigned char out[16]) {
  if (!hex || strlen(hex) != 32) return -1;
  for (unsigned i = 0; i < 16; ++i) {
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
    out[i] = (unsigned char)v;
  }
  return 0;
}

static const char *kind_to_str(uint32_t k) {
  if (k == PIANO_ENTRY_KIND_ANDROID)      return "android";
  if (k == PIANO_ENTRY_KIND_UEFI_SUNUEFI) return "uefi_sunuefi";
  if (k == PIANO_ENTRY_KIND_UEFI_RAW)     return "uefi_raw";
  if (k == PIANO_ENTRY_KIND_AUXOS)        return "auxos";
  return "none";
}

static const char *icon_to_str(uint32_t ic) {
  if (ic == PIANO_ICON_ANDROID) return "android";
  if (ic == PIANO_ICON_LINUX)   return "linux";
  if (ic == PIANO_ICON_MACOS)   return "macos";
  if (ic == PIANO_ICON_WINDOWS) return "windows";
  return "uefi";
}

static int locate(int fd, uint64_t *offset_out, PIANO_MULTI_META *meta_out,
                  uint64_t *meta_off_out, uint32_t *kbytes_out) {
  unsigned char header[PAGE], image[64], scan[8192];
  if (transfer(fd, header, sizeof(header), 0, 0) || memcmp(header, "ANDROID!", 8)) return -1;
  uint32_t kbytes = le32(header + 8);
  uint32_t hver = le32(header + 40);
  if ((hver != 3 && hver != 4) || kbytes < PAGE || kbytes > BOOT_MAX - PAGE) return -1;
  if (transfer(fd, image, sizeof(image), PAGE, 0) || memcmp(image + 56, "ARMd", 4)) return -1;
  uint32_t branch = le32(image + 4);
  if ((branch >> 26) != 5u) return -1;
  int64_t disp = (int64_t)(branch & 0x3ffffffu);
  if (disp & 0x2000000u) disp -= 0x4000000u;
  int64_t selected = 4 + disp * 4;
  if (selected < (int64_t)(2 * PAGE) || (uint64_t)selected >= kbytes || ((uint64_t)selected & (PAGE - 1))) return -1;
  uint64_t selector = (uint64_t)selected;
  size_t sz = (kbytes - selector) < sizeof(scan) ? (size_t)(kbytes - selector) : sizeof(scan);
  if (transfer(fd, scan, sz, (off_t)(PAGE + selector), 0)) return -1;
  unsigned found = 0;
  uint64_t found_meta_off = 0;
  for (size_t i = 0; i + META_SIZE <= sz; i += 4) {
    const unsigned char *p = scan + i;
    if (memcmp(p, multi_magic, 16)) continue;
    uint32_t ver = le32(p + 16), msz = le32(p + 20);
    uint64_t sel_off = le64(p + 24), span = le64(p + 32), total = le64(p + 56);
    uint32_t ecount = le32(p + 48);
    if (ver != 2u || msz != META_SIZE || sel_off != selector || span > BOOT_MAX || total > kbytes) continue;
    if (ecount < 1u || ecount > PIANO_MAX_ENTRIES) continue;
    uint64_t req_off = (span + PAGE - 1u) & ~(uint64_t)(PAGE - 1u);
    if (req_off + 2u * PAGE != selector) continue;
    *offset_out = PAGE + req_off;
    memcpy(meta_out, p, sizeof(*meta_out));
    found_meta_off = (uint64_t)i;
    found++;
  }
  if (found != 1) return -1;
  if (meta_off_out) *meta_off_out = found_meta_off;
  if (kbytes_out) *kbytes_out = kbytes;
  return 0;
}

static int read_small_file(const char *path, size_t max_bytes, unsigned char **buf_out, size_t *len_out) {
  int fd = open(path, O_RDONLY | O_CLOEXEC);
  if (fd < 0) return -1;
  struct stat st;
  if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0 || (uint64_t)st.st_size > max_bytes) {
    close(fd);
    return -1;
  }
  size_t len = (size_t)st.st_size;
  unsigned char *buf = malloc(len);
  if (!buf) { close(fd); return -1; }
  if (transfer(fd, buf, len, 0, 0)) { free(buf); close(fd); return -1; }
  close(fd);
  *buf_out = buf;
  *len_out = len;
  return 0;
}

static void check_payload_match(int boot_fd, const PIANO_MULTI_META *meta,
                                uint64_t meta_off, uint32_t kbytes,
                                const char *payload_dir,
                                int *same_sel_out, int *same_pogo_out) {
  *same_sel_out = 0;
  *same_pogo_out = 0;
  char fpath[1024];

  /* 1. Compare selector.bin (~106 KiB) with metadata slot zeroed */
  int n = snprintf(fpath, sizeof(fpath), "%s/selector.bin", payload_dir);
  if (n > 0 && (size_t)n < sizeof(fpath)) {
    unsigned char *want = NULL; size_t wlen = 0;
    if (!read_small_file(fpath, 2u * 1024u * 1024u, &want, &wlen)) {
      if (meta_off + META_SIZE <= wlen &&
          meta->SelectorOffset <= kbytes &&
          wlen <= (size_t)(kbytes - meta->SelectorOffset)) {
        size_t padded = (wlen + PAGE - 1u) & ~(size_t)(PAGE - 1u);
        if (padded > (size_t)(kbytes - meta->SelectorOffset)) padded = wlen;
        unsigned char *got = malloc(padded);
        if (got && !transfer(boot_fd, got, padded, (off_t)(PAGE + meta->SelectorOffset), 0)) {
          memset(got + meta_off, 0, META_SIZE);
          int tail_zero = 1;
          for (size_t i = wlen; i < padded; ++i) if (got[i] != 0) { tail_zero = 0; break; }
          if (tail_zero && !memcmp(got, want, wlen)) *same_sel_out = 1;
        }
        free(got);
      }
      free(want);
    }
  }

  /* 2. Compare standalone pogo_fw.lz4 (~3.5 KiB) */
  n = snprintf(fpath, sizeof(fpath), "%s/pogo_fw.lz4", payload_dir);
  if (n > 0 && (size_t)n < sizeof(fpath)) {
    unsigned char *want = NULL; size_t wlen = 0;
    if (!read_small_file(fpath, 128u * 1024u, &want, &wlen)) {
      if (meta->PogoFwBytes == wlen &&
          meta->PogoFwOff <= BOOT_MAX - PAGE &&
          wlen <= (size_t)(BOOT_MAX - PAGE - meta->PogoFwOff)) {
        unsigned char *got = malloc(wlen);
        if (got && !transfer(boot_fd, got, wlen, (off_t)(PAGE + meta->PogoFwOff), 0)) {
          if (!memcmp(got, want, wlen)) *same_pogo_out = 1;
        }
        free(got);
      }
      free(want);
    } else if (meta->PogoFwBytes == 0u) {
      *same_pogo_out = 1;
    }
  }
}

struct record {
  unsigned char page[PAGE];
  uint64_t sequence;
  uint32_t target;
  uint32_t hidden_mask;
  uint32_t flags;
  int valid;
};

static void read_record(struct record *r, const unsigned char generation[16], uint32_t entry_count) {
  unsigned char *p = r->page;
  unsigned nonzero = 0, reserved = 0;
  uint32_t ver = le32(p + 16);
  for (unsigned i = 0; i < 16; ++i) nonzero |= generation[i];
  if (ver == 1u) {
    for (unsigned i = 56; i < 64; ++i) reserved |= p[i];
    r->hidden_mask = 0u;
    r->flags = 0u;
  } else if (ver == 2u) {
    for (unsigned i = 60; i < 64; ++i) reserved |= p[i];
    r->hidden_mask = le32(p + 56) & ~1u;
    r->flags = 0u;
  } else if (ver == 3u) {
    r->hidden_mask = le32(p + 56) & ~1u;
    r->flags = le32(p + 60);
    if (!PianoBootRequestFlagsValid(r->flags)) {
      r->valid = 0;
      return;
    }
  } else {
    r->valid = 0;
    return;
  }
  r->sequence = le64(p + 24);
  r->target = le32(p + 32);
  r->valid = nonzero && !reserved && !memcmp(p, request_magic, 16) &&
             !memcmp(p + 40, generation, 16) &&
             le32(p + 20) == 64u && r->target <= entry_count &&
             le32(p + 36) == PianoBootRequestCrc32(p) &&
             (r->sequence || (r->target == PIANO_BOOT_REQUEST_MENU && r->hidden_mask == 0u && r->flags == 0u));
  r->hidden_mask &= (1u << entry_count) - 1u;
  r->flags &= PIANO_BOOT_REQ_FLAG_MASK;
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

static int resolve_target_arg(const char *arg, const PIANO_MULTI_META *meta, uint32_t *out_target) {
  if (!arg || !arg[0]) return -1;
  if (!strcasecmp(arg, "menu")) { *out_target = 0u; return 0; }
  if (!strncmp(arg, "entry:", 6)) {
    uint32_t idx = 0;
    if (parse_u32_strict(arg + 6, 0, &idx) != 0 || idx >= meta->EntryCount) return -1;
    *out_target = idx + 1u;
    return 0;
  }
  for (uint32_t i = 0; i < meta->EntryCount; ++i) {
    char name[16];
    memcpy(name, meta->Entries[i].Name, 16); name[15] = '\0';
    if (!strcasecmp(arg, name)) {
      *out_target = i + 1u;
      return 0;
    }
  }
  return -1;
}

static void target_to_lower_name(uint32_t target, const PIANO_MULTI_META *meta, char out[20]) {
  if (target == 0u || target > meta->EntryCount) {
    snprintf(out, 20, "menu");
    return;
  }
  const char *src = meta->Entries[target - 1u].Name;
  size_t i = 0;
  for (; i < 15u && src[i]; ++i) out[i] = (char)tolower((unsigned char)src[i]);
  out[i] = '\0';
}

int main(int argc, char **argv) {
  if (argc == 2 && !strcmp(argv[1], "--help")) {
    puts("piano-multiboot-request status|set --device PATH\n"
         "  [--payload-dir DIR]\n"
         "  [--target menu|entry:0..5|<entry-name>]\n"
         "  [--timeout 0..60]\n"
         "  [--hidden-mask MASK] [--hide ENTRY_IDX] [--show ENTRY_IDX]\n"
         "  [--usb-charger 0|1]\n"
         "  [--expect-generation HEX32]");
    return 0;
  }
  if (argc < 4) return fail("use --help for syntax");
  const char *action = argv[1], *path = NULL, *payload_dir = NULL, *target_arg = NULL, *expect_hex = NULL;
  int writing = !strcmp(action, "set");
  if (!writing && strcmp(action, "status")) return fail("unknown action");

  int have_hidden_mask = 0;
  uint32_t set_hidden_mask = 0;
  uint32_t hide_bits = 0, show_bits = 0;
  int usb_charger_arg = -1;
  int timeout_arg = -1;

  for (int i = 2; i < argc; ++i) {
    if (!strcmp(argv[i], "--device") && i + 1 < argc) path = argv[++i];
    else if (!strcmp(argv[i], "--payload-dir") && i + 1 < argc) payload_dir = argv[++i];
    else if (!strcmp(argv[i], "--target") && i + 1 < argc) target_arg = argv[++i];
    else if (!strcmp(argv[i], "--timeout") && i + 1 < argc) {
      uint32_t n = 0;
      if (parse_u32_strict(argv[++i], 0, &n) != 0 || n > PIANO_BOOT_TIMEOUT_MAX_SEC)
        return fail("--timeout requires an integer from 0 to 60");
      timeout_arg = (int)n;
    }
    else if (!strcmp(argv[i], "--expect-generation") && i + 1 < argc) expect_hex = argv[++i];
    else if (!strcmp(argv[i], "--hidden-mask") && i + 1 < argc) {
      if (parse_u32_strict(argv[++i], 1, &set_hidden_mask) != 0)
        return fail("--hidden-mask requires an unsigned 32-bit integer");
      have_hidden_mask = 1;
    } else if (!strcmp(argv[i], "--hide") && i + 1 < argc) {
      uint32_t idx = 0;
      if (parse_u32_strict(argv[++i], 0, &idx) != 0 || idx == 0 || idx >= PIANO_MAX_ENTRIES)
        return fail("--hide requires entry index 1..5 (Android entry 0 cannot be hidden)");
      hide_bits |= (1u << idx);
    } else if (!strcmp(argv[i], "--show") && i + 1 < argc) {
      uint32_t idx = 0;
      if (parse_u32_strict(argv[++i], 0, &idx) != 0 || idx >= PIANO_MAX_ENTRIES)
        return fail("--show requires entry index 0..5");
      show_bits |= (1u << idx);
    } else if (!strcmp(argv[i], "--usb-charger") && i + 1 < argc) {
      const char *v = argv[++i];
      if (!strcmp(v, "1") || !strcmp(v, "true")) usb_charger_arg = 1;
      else if (!strcmp(v, "0") || !strcmp(v, "false")) usb_charger_arg = 0;
      else return fail("--usb-charger requires 0 or 1");
    } else return fail("unknown argument");
  }
  if (!path) return fail("--device is required");
  unsigned char expect_gen[16];
  if (expect_hex && parse_hex16(expect_hex, expect_gen)) return fail("invalid --expect-generation");

  int fd = open(path, O_RDONLY | O_CLOEXEC);
  if (fd < 0) return fail(strerror(errno));
  struct stat info;
  uint64_t offset = 0, meta_off = 0;
  uint32_t kbytes = 0;
  PIANO_MULTI_META meta;
  if (fstat(fd, &info) || (!S_ISREG(info.st_mode) && !S_ISBLK(info.st_mode)) ||
      locate(fd, &offset, &meta, &meta_off, &kbytes)) {
    close(fd);
    return fail("BOOT is not wrapped with PIANO-MULTIv2");
  }
  int have_payload_cmp = 0, same_selector = 0, same_pogo = 0;
  if (payload_dir && !writing) {
    check_payload_match(fd, &meta, meta_off, kbytes, payload_dir, &same_selector, &same_pogo);
    have_payload_cmp = 1;
  }
  const unsigned char *gen = meta.BundleSha256;
  if (expect_hex && memcmp(expect_gen, gen, 16)) {
    close(fd);
    return fail("generation mismatch");
  }

  struct record recs[2];
  for (unsigned i = 0; i < 2; ++i) {
    if (transfer(fd, recs[i].page, PAGE, (off_t)(offset + i * PAGE), 0)) {
      close(fd);
      return fail("cannot read request page");
    }
    read_record(&recs[i], gen, meta.EntryCount);
  }
  if (!recs[0].valid && !recs[1].valid) { close(fd); return fail("both request pages invalid"); }
  if (recs[0].valid && recs[1].valid && recs[0].sequence == recs[1].sequence &&
      (recs[0].target != recs[1].target || recs[0].hidden_mask != recs[1].hidden_mask ||
       recs[0].flags != recs[1].flags)) {
    close(fd);
    return fail("conflicting request pages");
  }
  unsigned current = !recs[0].valid ? 1u : !recs[1].valid ? 0u : (recs[1].sequence > recs[0].sequence ? 1u : 0u);
  uint64_t sequence = recs[current].sequence;
  uint32_t chosen = recs[current].target;
  uint32_t hidden = recs[current].hidden_mask & ((1u << meta.EntryCount) - 1u) & ~1u;
  uint32_t flags = recs[current].flags & PIANO_BOOT_REQ_FLAG_MASK;
  int rc = 0;

  if (writing) {
    op_progress(25, "已定位 PIANO-NEXTv1 请求页 (offset 0x%" PRIx64 ", seq=%" PRIu64 ")", offset, sequence);
    unsigned new_default = PianoBootRequestDefaultEntry(chosen, meta.EntryCount);
    unsigned new_timeout = PianoBootRequestTimeoutSec(chosen, flags);
    if (target_arg) {
      uint32_t parsed_t = 0;
      if (resolve_target_arg(target_arg, &meta, &parsed_t) != 0) {
        close(fd);
        return fail("requested --target does not match 'menu', 'entry:0..N', or any installed OS name");
      }
      new_default = PianoBootRequestDefaultEntry(parsed_t, meta.EntryCount);
      if (timeout_arg < 0) {
        new_timeout = (parsed_t == PIANO_BOOT_REQUEST_MENU) ? PIANO_BOOT_TIMEOUT_DEFAULT_SEC : 0u;
      }
    }
    if (timeout_arg >= 0) {
      new_timeout = (unsigned)timeout_arg;
    }
    uint32_t valid_bits = ((1u << meta.EntryCount) - 1u) & ~1u;
    if ((hide_bits & ~valid_bits) != 0u) {
      close(fd);
      return fail("--hide entry index out of range for installed entries");
    }
    if ((show_bits & ~((1u << meta.EntryCount) - 1u)) != 0u) {
      close(fd);
      return fail("--show entry index out of range for installed entries");
    }
    uint32_t new_hidden = have_hidden_mask ? (set_hidden_mask & valid_bits) : hidden;
    new_hidden = (new_hidden | (hide_bits & valid_bits)) & ~(show_bits & valid_bits) & ~1u;
    int default_is_hidden = (new_default > 0u) &&
      (((new_hidden & (1u << new_default)) != 0u) ||
       ((meta.Entries[new_default].Flags & PIANO_EF_HIDDEN) != 0u));
    if (default_is_hidden) {
      close(fd);
      if (target_arg && !(hide_bits & (1u << new_default)) && !have_hidden_mask) {
        return fail("cannot set a hidden entry as default boot target (unhide it first)");
      }
      return fail("cannot hide the current default boot entry (switch default target first)");
    }
    uint32_t base_flags = flags & PIANO_BOOT_REQ_FLAG_USB_CHARGER;
    if (usb_charger_arg == 1) base_flags |= PIANO_BOOT_REQ_FLAG_USB_CHARGER;
    else if (usb_charger_arg == 0) base_flags &= ~PIANO_BOOT_REQ_FLAG_USB_CHARGER;

    unsigned new_target_u = 0u;
    uint32_t new_flags = 0u;
    PianoBootRequestNormalize(new_default, new_timeout, base_flags, &new_target_u, &new_flags);
    uint32_t new_target = (uint32_t)new_target_u;

    if (sequence == UINT64_MAX) { close(fd); return fail("sequence exhausted"); }
    unsigned page = !recs[0].valid ? 0u : !recs[1].valid ? 1u : (recs[0].sequence <= recs[1].sequence ? 0u : 1u);
    op_progress(60, "原子写入 ping-pong 页 #%u (default=%u, timeout=%us, hidden_mask=0x%x, flags=0x%x, seq=%" PRIu64 ")...",
                page, new_default, new_timeout, new_hidden, new_flags, sequence + 1u);
    unsigned char expected[PAGE], verify[PAGE];
    memcpy(expected, recs[page].page, PAGE);
    memset(expected, 0, 64);
    memcpy(expected, request_magic, 16);
    put32(expected + 16, new_flags ? 3u : 2u);
    put32(expected + 20, 64u);
    put64(expected + 24, sequence + 1u);
    put32(expected + 32, new_target);
    memcpy(expected + 40, gen, 16);
    put32(expected + 56, new_hidden);
    put32(expected + 60, new_flags);
    put32(expected + 36, PianoBootRequestCrc32(expected));

    int ro = 0, restore_ro = 0;
    if (S_ISBLK(info.st_mode)) {
      if (ioctl(fd, BLKROGET, &ro)) { close(fd); return fail("BLKROGET failed"); }
      if (ro) {
        int rw = 0;
        if (ioctl(fd, BLKROSET, &rw)) { close(fd); return fail("BLKROSET rw failed"); }
        restore_ro = 1;
      }
    }
    int wfd = open(path, O_RDWR | O_CLOEXEC);
    struct stat opened;
    if (wfd < 0) rc = fail(strerror(errno));
    else if (fstat(wfd, &opened) || info.st_dev != opened.st_dev || info.st_ino != opened.st_ino || info.st_rdev != opened.st_rdev)
      rc = fail("device identity changed");
    else {
      uint64_t loff = 0;
      PIANO_MULTI_META lmeta;
      unsigned char latest[PAGE];
      if (locate(wfd, &loff, &lmeta, NULL, NULL) || loff != offset || memcmp(lmeta.BundleSha256, gen, 16))
        rc = fail("BOOT layout changed before write");
      for (unsigned i = 0; i < 2 && !rc; ++i)
        if (transfer(wfd, latest, PAGE, (off_t)(offset + i * PAGE), 0) || memcmp(latest, recs[i].page, PAGE))
          rc = fail("request pages changed before write");
      if (!rc && (transfer(wfd, expected, PAGE, (off_t)(offset + page * PAGE), 1) ||
                  fsync(wfd) ||
                  transfer(wfd, verify, PAGE, (off_t)(offset + page * PAGE), 0) ||
                  memcmp(expected, verify, PAGE)))
        rc = fail("request page write/readback mismatch");
    }
    if (wfd >= 0) close(wfd);
    if (restore_ro && ioctl(fd, BLKROSET, &ro)) rc = fail("cannot restore BLKROSET");
    if (!rc) {
      sequence++; chosen = new_target; hidden = new_hidden; flags = new_flags;
      op_progress(95, "4 KiB 原子写入与读回校验通过（未改动原厂内核）");
    }
  }
  close(fd);

  if (!rc) {
    char gen_hex[33], tname[20], def_name[20];
    for (unsigned i = 0; i < 16; ++i) snprintf(gen_hex + i * 2, 3, "%02x", gen[i]);
    target_to_lower_name(chosen, &meta, tname);
    unsigned def_idx = PianoBootRequestDefaultEntry(chosen, meta.EntryCount);
    unsigned boot_timeout = PianoBootRequestTimeoutSec(chosen, flags);
    target_to_lower_name(def_idx + 1u, &meta, def_name);
    printf("{\"wrapped\":true,\"format\":\"PIANO-MULTIv2\",\"entry_count\":%u,"
           "\"hidden_mask\":%u,\"usb_charger_mode\":%s,\"target\":%u,\"target_name\":\"%s\","
           "\"default_entry\":%u,\"default_entry_name\":\"%s\",\"boot_timeout_sec\":%u,"
           "\"sequence\":%" PRIu64 ",\"request_pages_offset\":%" PRIu64 ",\"container_bytes\":%" PRIu64
           ",\"generation\":\"%s\"",
           meta.EntryCount, hidden, (flags & PIANO_BOOT_REQ_FLAG_USB_CHARGER) ? "true" : "false",
           chosen, tname, def_idx, def_name, boot_timeout, sequence, offset, meta.ContainerBytes, gen_hex);
    if (have_payload_cmp) {
      printf(",\"same_selector\":%s,\"same_pogo\":%s,\"same_core\":%s",
             same_selector ? "true" : "false",
             same_pogo ? "true" : "false",
             (same_selector && same_pogo) ? "true" : "false");
    }
    printf(",\"entries\":[");
    for (uint32_t i = 0; i < meta.EntryCount; ++i) {
      const PIANO_BOOT_ENTRY *e = &meta.Entries[i];
      char nm[16];
      memcpy(nm, e->Name, 16); nm[15] = '\0';
      int is_hidden = (i > 0u) && (((e->Flags & PIANO_EF_HIDDEN) != 0u) || ((hidden & (1u << i)) != 0u));
      printf("%s{\"id\":%u,\"name\":\"%s\",\"kind\":\"%s\",\"icon\":\"%s\","
             "\"accent\":\"#%06x\",\"hidden\":%s,\"payload_bytes\":%" PRIu64 "}",
             i ? "," : "", i, nm, kind_to_str(e->Kind), icon_to_str(e->IconKind),
             e->AccentRgb & 0xFFFFFFu, is_hidden ? "true" : "false", e->PayloadBytes);
    }
    printf("],\"operation\":\"%s\",\"original_kernel_changed\":false}\n", action);
  }
  return rc;
}
