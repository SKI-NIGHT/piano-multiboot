/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Minimal zero-dependency LZ4 Frame encoder (256 KiB independent blocks, standard LZ4 frame). */
#ifndef PIANO_LZ4_FRAME_ENC_H
#define PIANO_LZ4_FRAME_ENC_H
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define LZ4_HASH_LOG  14u
#define LZ4_HASH_SIZE (1u << LZ4_HASH_LOG)
#define LZ4_BLOCK_MAX (256u * 1024u)

static inline uint32_t lz4_rd32(const uint8_t *p) {
  uint32_t v; memcpy(&v, p, 4); return v;
}
static inline uint32_t lz4_hash(uint32_t seq) {
  return (seq * 2654435761u) >> (32u - LZ4_HASH_LOG);
}
static inline uint32_t lz4_rotl32(uint32_t x, unsigned r) { return (x << r) | (x >> (32u - r)); }

static uint8_t lz4_xxh32_hc(const uint8_t *data, size_t len) {
  uint32_t h = 0x165667B1u + (uint32_t)len;
  for (size_t i = 0; i < len; ++i) {
    h += (uint32_t)data[i] * 0x165667B1u;
    h = lz4_rotl32(h, 11) * 0x9E3779B1u;
  }
  h ^= h >> 15; h *= 0x85EBCA77u;
  h ^= h >> 13; h *= 0xC2B2AE3Du;
  h ^= h >> 16;
  return (uint8_t)((h >> 8) & 0xFFu);
}

/* Compress one block (<= 256 KiB). Returns compressed size, or 0 if incompressible. */
static size_t lz4_compress_block(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap) {
  if (src_len < 13u) return 0;
  uint32_t table[LZ4_HASH_SIZE];
  memset(table, 0, sizeof(table));

  const uint8_t *ip = src;
  const uint8_t *anchor = src;
  const uint8_t *iend = src + src_len;
  const uint8_t *mflimit = iend - 12;
  const uint8_t *matchlimit = iend - 5;
  uint8_t *op = dst;
  uint8_t *oend = dst + dst_cap;

  ++ip;
  for (;;) {
    const uint8_t *ref = NULL;
    size_t step = 1u, search_ctr = (1u << 6);
    while (ip < mflimit) {
      uint32_t h = lz4_hash(lz4_rd32(ip));
      uint32_t idx = table[h];
      table[h] = (uint32_t)(ip - src);
      const uint8_t *cand = src + idx;
      if (cand < ip && (size_t)(ip - cand) <= 65535u && lz4_rd32(cand) == lz4_rd32(ip)) {
        ref = cand;
        break;
      }
      ip += step;
      step = (search_ctr++ >> 6);
    }
    if (!ref) break;

    /* Extend backwards if possible */
    while (ip > anchor && ref > src && ip[-1] == ref[-1]) { --ip; --ref; }

    size_t lit_len = (size_t)(ip - anchor);
    size_t offset = (size_t)(ip - ref);
    const uint8_t *match_start = ip;
    ip += 4; ref += 4;
    while (ip < matchlimit && *ip == *ref) { ++ip; ++ref; }
    size_t match_len = (size_t)(ip - match_start) - 4u;

    /* Worst-case space check */
    if ((size_t)(oend - op) < 1u + lit_len + lit_len / 255u + 2u + match_len / 255u + 8u) return 0;

    uint8_t *token = op++;
    if (lit_len >= 15u) {
      *token = 0xF0u;
      size_t rem = lit_len - 15u;
      while (rem >= 255u) { *op++ = 255u; rem -= 255u; }
      *op++ = (uint8_t)rem;
    } else {
      *token = (uint8_t)(lit_len << 4);
    }
    if (lit_len) { memcpy(op, anchor, lit_len); op += lit_len; }

    *op++ = (uint8_t)(offset & 0xFFu);
    *op++ = (uint8_t)((offset >> 8) & 0xFFu);

    if (match_len >= 15u) {
      *token |= 0x0Fu;
      size_t rem = match_len - 15u;
      while (rem >= 255u) { *op++ = 255u; rem -= 255u; }
      *op++ = (uint8_t)rem;
    } else {
      *token |= (uint8_t)match_len;
    }

    anchor = ip;
    if (ip < mflimit) {
      table[lz4_hash(lz4_rd32(ip - 2))] = (uint32_t)((ip - 2) - src);
    }
  }

  /* Final literals */
  size_t last_lit = (size_t)(iend - anchor);
  if ((size_t)(oend - op) < 1u + last_lit + last_lit / 255u + 2u) return 0;
  if (last_lit >= 15u) {
    *op++ = 0xF0u;
    size_t rem = last_lit - 15u;
    while (rem >= 255u) { *op++ = 255u; rem -= 255u; }
    *op++ = (uint8_t)rem;
  } else {
    *op++ = (uint8_t)(last_lit << 4);
  }
  if (last_lit) { memcpy(op, anchor, last_lit); op += last_lit; }

  size_t out_len = (size_t)(op - dst);
  return (out_len < src_len) ? out_len : 0;
}

/* Compress buffer into standard LZ4 Frame (independent 256 KiB blocks, no content checksum). */
static int piano_lz4_frame_compress(const uint8_t *src, size_t src_len,
                                    uint8_t **out_buf, size_t *out_len) {
  size_t num_blocks = (src_len + LZ4_BLOCK_MAX - 1u) / LZ4_BLOCK_MAX;
  size_t cap = 16u + src_len + num_blocks * 8u + 16u;
  uint8_t *out = (uint8_t *)malloc(cap);
  uint8_t *blk = (uint8_t *)malloc(LZ4_BLOCK_MAX);
  if (!out || !blk) { free(out); free(blk); return -1; }

  size_t pos = 0;
  /* Magic: 0x184D2204 little-endian */
  out[pos++] = 0x04; out[pos++] = 0x22; out[pos++] = 0x4D; out[pos++] = 0x18;
  /* FLG=0x60 (version 01, B.Indep=1, B.Checksum=0, C.Size=0, C.Checksum=0), BD=0x50 (256 KiB) */
  uint8_t desc[2] = { 0x60u, 0x50u };
  out[pos++] = desc[0];
  out[pos++] = desc[1];
  out[pos++] = lz4_xxh32_hc(desc, 2);

  size_t off = 0;
  while (off < src_len) {
    size_t chunk = (src_len - off > LZ4_BLOCK_MAX) ? LZ4_BLOCK_MAX : (src_len - off);
    size_t csz = lz4_compress_block(src + off, chunk, blk, chunk);
    if (csz > 0 && csz < chunk) {
      uint32_t hdr = (uint32_t)csz;
      out[pos++] = (uint8_t)hdr; out[pos++] = (uint8_t)(hdr >> 8);
      out[pos++] = (uint8_t)(hdr >> 16); out[pos++] = (uint8_t)(hdr >> 24);
      memcpy(out + pos, blk, csz);
      pos += csz;
    } else {
      uint32_t hdr = (uint32_t)chunk | 0x80000000u;
      out[pos++] = (uint8_t)hdr; out[pos++] = (uint8_t)(hdr >> 8);
      out[pos++] = (uint8_t)(hdr >> 16); out[pos++] = (uint8_t)(hdr >> 24);
      memcpy(out + pos, src + off, chunk);
      pos += chunk;
    }
    off += chunk;
  }
  /* EndMark = 0x00000000 */
  out[pos++] = 0; out[pos++] = 0; out[pos++] = 0; out[pos++] = 0;
  free(blk);
  *out_buf = out;
  *out_len = pos;
  return 0;
}
#endif
