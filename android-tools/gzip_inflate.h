/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Minimal zero-dependency RFC 1951/1952 gzip decompressor for Android native tools. */
#ifndef PIANO_GZIP_INFLATE_H
#define PIANO_GZIP_INFLATE_H
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct {
  uint16_t Table[16];
  uint16_t Trans[288];
} GZ_HUFF_TREE;

typedef struct {
  const uint8_t *Src;
  size_t SrcLen, SrcPos;
  uint32_t BitBuf;
  int BitCnt;
  uint8_t *Dst;
  size_t DstCap, DstPos;
  GZ_HUFF_TREE LitLenTree, DistTree, CodeLenTree;
  uint8_t Lengths[288 + 32];
  uint32_t CrcTable[256];
} GZ_CTX;

static inline uint16_t gz_rd16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static inline uint32_t gz_rd32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static int gz_need(GZ_CTX *c, int n) {
  while (c->BitCnt < n) {
    if (c->SrcPos >= c->SrcLen) return -1;
    c->BitBuf |= ((uint32_t)c->Src[c->SrcPos++]) << c->BitCnt;
    c->BitCnt += 8;
  }
  return 0;
}
static uint32_t gz_bits(GZ_CTX *c, int n, int *err) {
  if (!n) return 0;
  if (gz_need(c, n)) { *err = -1; return 0; }
  uint32_t v = c->BitBuf & ((1u << n) - 1u);
  c->BitBuf >>= n; c->BitCnt -= n;
  return v;
}
static int gz_build(GZ_HUFF_TREE *t, const uint8_t *lens, unsigned num) {
  uint16_t offs[16];
  for (unsigned i = 0; i < 16; ++i) t->Table[i] = 0;
  for (unsigned i = 0; i < num; ++i) {
    if (lens[i] > 15) return -2;
    t->Table[lens[i]]++;
  }
  t->Table[0] = 0;
  uint16_t sum = 0;
  for (unsigned i = 0; i < 16; ++i) { offs[i] = sum; sum = (uint16_t)(sum + t->Table[i]); }
  for (unsigned i = 0; i < num; ++i) if (lens[i]) t->Trans[offs[lens[i]]++] = (uint16_t)i;
  return 0;
}
static int gz_sym(GZ_CTX *c, const GZ_HUFF_TREE *t) {
  int sum = 0, cur = 0, len = 0;
  for (;;) {
    if (!c->BitCnt) {
      if (c->SrcPos >= c->SrcLen) return -3;
      c->BitBuf = c->Src[c->SrcPos++]; c->BitCnt = 8;
    }
    cur = (cur << 1) | (int)(c->BitBuf & 1u);
    c->BitBuf >>= 1; c->BitCnt--; len++;
    if (len > 15) return -4;
    int cnt = t->Table[len];
    if (cur - cnt < 0) return (int)t->Trans[sum + cur];
    sum += cnt; cur -= cnt;
  }
}
static int gz_fixed(GZ_CTX *c) {
  for (unsigned i = 0; i < 144; ++i) c->Lengths[i] = 8;
  for (unsigned i = 144; i < 256; ++i) c->Lengths[i] = 9;
  for (unsigned i = 256; i < 280; ++i) c->Lengths[i] = 7;
  for (unsigned i = 280; i < 288; ++i) c->Lengths[i] = 8;
  if (gz_build(&c->LitLenTree, c->Lengths, 288)) return -5;
  for (unsigned i = 0; i < 32; ++i) c->Lengths[i] = 5;
  return gz_build(&c->DistTree, c->Lengths, 32);
}
static int gz_dynamic(GZ_CTX *c) {
  static const uint8_t order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
  int err = 0;
  unsigned hlit = gz_bits(c, 5, &err) + 257u;
  unsigned hdist = gz_bits(c, 5, &err) + 1u;
  unsigned hclen = gz_bits(c, 4, &err) + 4u;
  if (err || hlit > 286u || hdist > 30u || hclen > 19u) return -6;
  uint8_t cl[19] = {0};
  for (unsigned i = 0; i < hclen; ++i) cl[order[i]] = (uint8_t)gz_bits(c, 3, &err);
  if (err || gz_build(&c->CodeLenTree, cl, 19)) return -7;
  unsigned num = 0, total = hlit + hdist;
  while (num < total) {
    int s = gz_sym(c, &c->CodeLenTree);
    if (s < 0) return s;
    if (s < 16) { c->Lengths[num++] = (uint8_t)s; }
    else {
      uint8_t val = 0; unsigned rep = 0;
      if (s == 16) { if (!num) return -8; val = c->Lengths[num - 1]; rep = gz_bits(c, 2, &err) + 3u; }
      else if (s == 17) rep = gz_bits(c, 3, &err) + 3u;
      else if (s == 18) rep = gz_bits(c, 7, &err) + 11u;
      else return -9;
      if (err || num + rep > total) return -10;
      while (rep--) c->Lengths[num++] = val;
    }
  }
  if (gz_build(&c->LitLenTree, c->Lengths, hlit)) return -11;
  return gz_build(&c->DistTree, c->Lengths + hlit, hdist);
}
static int gz_huff_block(GZ_CTX *c) {
  static const uint16_t lbase[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
  static const uint8_t  lext[29]  = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
  static const uint16_t dbase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
  static const uint8_t  dext[30]  = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
  int err = 0;
  for (;;) {
    int s = gz_sym(c, &c->LitLenTree);
    if (s < 0) return s;
    if (s < 256) {
      if (c->DstPos >= c->DstCap) return -12;
      c->Dst[c->DstPos++] = (uint8_t)s;
    } else if (s == 256) {
      return 0;
    } else {
      unsigned li = (unsigned)(s - 257);
      if (li >= 29u) return -13;
      unsigned len = lbase[li] + gz_bits(c, lext[li], &err);
      if (err) return -14;
      int ds = gz_sym(c, &c->DistTree);
      if (ds < 0 || ds >= 30) return -15;
      unsigned dist = dbase[ds] + gz_bits(c, dext[ds], &err);
      if (err || !dist || dist > c->DstPos || c->DstPos + len > c->DstCap) return -16;
      while (len--) { c->Dst[c->DstPos] = c->Dst[c->DstPos - dist]; c->DstPos++; }
    }
  }
}
static uint32_t gz_crc32(GZ_CTX *c, const uint8_t *buf, size_t len) {
  for (uint32_t i = 0; i < 256u; ++i) {
    uint32_t v = i;
    for (int b = 0; b < 8; ++b) v = (v & 1u) ? (0xEDB88320u ^ (v >> 1)) : (v >> 1);
    c->CrcTable[i] = v;
  }
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < len; ++i) crc = c->CrcTable[(crc ^ buf[i]) & 0xFFu] ^ (crc >> 8);
  return ~crc;
}
/* Inflate a single gzip member. *consumed (optional) receives the exact member length
 * (header + deflate stream + 8-byte CRC32/ISIZE trailer); bytes after it are ignored. */
static int piano_gzip_inflate_ex(const uint8_t *src, size_t src_len,
                                 uint8_t *dst, size_t dst_cap, size_t *out_len, size_t *consumed) {
  if (!src || !dst || !out_len || src_len < 18u) return -100;
  if (src[0] != 0x1Fu || src[1] != 0x8Bu || src[2] != 0x08u) return -101;
  uint8_t flg = src[3];
  size_t pos = 10u;
  if (flg & 0x04u) { if (pos + 2u > src_len) return -102; pos += 2u + gz_rd16(src + pos); }
  if (flg & 0x08u) { while (pos < src_len && src[pos]) ++pos; ++pos; }
  if (flg & 0x10u) { while (pos < src_len && src[pos]) ++pos; ++pos; }
  if (flg & 0x02u) pos += 2u;
  if (pos + 8u > src_len) return -104;

  GZ_CTX *c = (GZ_CTX *)calloc(1, sizeof(GZ_CTX));
  if (!c) return -199;
  c->Src = src; c->SrcLen = src_len - 8u; c->SrcPos = pos;
  c->Dst = dst; c->DstCap = dst_cap;
  int err = 0, rc = 0;
  for (;;) {
    uint32_t bfinal = gz_bits(c, 1, &err);
    uint32_t btype = gz_bits(c, 2, &err);
    if (err) { rc = -105; break; }
    if (btype == 0u) {
      c->BitBuf = 0; c->BitCnt = 0;
      if (c->SrcPos > c->SrcLen || c->SrcLen - c->SrcPos < 4u) { rc = -106; break; }
      uint16_t len = gz_rd16(c->Src + c->SrcPos), nlen = gz_rd16(c->Src + c->SrcPos + 2u);
      c->SrcPos += 4u;
      if (((uint32_t)len ^ (uint32_t)nlen) != 0xFFFFu ||
          len > c->SrcLen - c->SrcPos ||
          c->DstPos > c->DstCap || len > c->DstCap - c->DstPos) { rc = -107; break; }
      for (uint16_t i = 0; i < len; ++i) c->Dst[c->DstPos++] = c->Src[c->SrcPos++];
    } else if (btype == 1u) {
      if ((rc = gz_fixed(c)) || (rc = gz_huff_block(c))) break;
    } else if (btype == 2u) {
      if ((rc = gz_dynamic(c)) || (rc = gz_huff_block(c))) break;
    } else { rc = -110; break; }
    if (bfinal) break;
  }
  if (!rc) {
    size_t tp = c->SrcPos - (size_t)(c->BitCnt / 8);
    if (tp + 8u > src_len) rc = -111;
    else {
      uint32_t ecrc = gz_rd32(src + tp), esz = gz_rd32(src + tp + 4u);
      if (esz != (uint32_t)(c->DstPos & 0xFFFFFFFFu)) rc = -112;
      else if (gz_crc32(c, dst, c->DstPos) != ecrc) rc = -113;
      else { *out_len = c->DstPos; if (consumed) *consumed = tp + 8u; }
    }
  }
  free(c);
  return rc;
}

static int piano_gzip_inflate(const uint8_t *src, size_t src_len,
                              uint8_t *dst, size_t dst_cap, size_t *out_len) {
  return piano_gzip_inflate_ex(src, src_len, dst, dst_cap, out_len, NULL);
}
#endif
