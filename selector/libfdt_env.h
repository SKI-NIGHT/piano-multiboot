/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Minimal freestanding libfdt_env.h for selector4 (zero libc dependency). */
#ifndef LIBFDT_ENV_H
#define LIBFDT_ENV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <limits.h>

#ifdef __CHECKER__
#define FDT_FORCE __attribute__((force))
#define FDT_BITWISE __attribute__((bitwise))
#else
#define FDT_FORCE
#define FDT_BITWISE
#endif

typedef uint16_t FDT_BITWISE fdt16_t;
typedef uint32_t FDT_BITWISE fdt32_t;
typedef uint64_t FDT_BITWISE fdt64_t;

static inline uint16_t fdt16_to_cpu(fdt16_t x) { return __builtin_bswap16((uint16_t)x); }
static inline fdt16_t cpu_to_fdt16(uint16_t x) { return (fdt16_t)__builtin_bswap16(x); }
static inline uint32_t fdt32_to_cpu(fdt32_t x) { return __builtin_bswap32((uint32_t)x); }
static inline fdt32_t cpu_to_fdt32(uint32_t x) { return (fdt32_t)__builtin_bswap32(x); }
static inline uint64_t fdt64_to_cpu(fdt64_t x) { return __builtin_bswap64((uint64_t)x); }
static inline fdt64_t cpu_to_fdt64(uint64_t x) { return (fdt64_t)__builtin_bswap64(x); }

void *memcpy(void *dst, const void *src, size_t n);
void *memmove(void *dst, const void *src, size_t n);
void *memset(void *dst, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
void *memchr(const void *s, int c, size_t n);
size_t strlen(const char *s);
size_t strnlen(const char *s, size_t maxlen);
char *strchr(const char *s, int c);
char *strrchr(const char *s, int c);

#endif /* LIBFDT_ENV_H */
