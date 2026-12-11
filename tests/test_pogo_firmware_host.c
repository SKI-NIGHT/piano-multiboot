/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#include "BootSelect.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned le32(const unsigned char *p) {
    return (unsigned)p[0] | ((unsigned)p[1] << 8) |
           ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

int main(int argc, char **argv) {
    unsigned char packed[128 * 1024], decoded[64 * 1024];
    size_t n, out = 0;
    assert(argc == 2 || argc == 3);
    FILE *f = fopen(argv[1], "rb");
    assert(f);
    n = fread(packed, 1, sizeof(packed), f);
    assert(!ferror(f) && feof(f));
    fclose(f);
    assert(PianoLz4Decompress(packed, n, decoded, sizeof(decoded), &out, NULL) == 0);
    assert(out >= 68 && !memcmp(decoded, "NANO IC", 7));
    assert(le32(decoded + 48) == out - 64 && (out - 64) % 4 == 0);
    unsigned sum = 0;
    for (size_t i = 64; i < out; ++i) sum += decoded[i];
    assert(sum == le32(decoded + 52));
    if (argc == 3) {
        f = fopen(argv[2], "wb");
        assert(f);
        assert(fwrite(decoded, 1, out, f) == out);
        assert(fclose(f) == 0);
    }
    printf("Pogo firmware decoded by selector: %zu bytes\n", out);
    return 0;
}
