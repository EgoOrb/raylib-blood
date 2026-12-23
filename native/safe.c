// Transfers from raylib-owned storage to a caller-sized Blood slice.
#include "raylib.h"
#include <limits.h>
#include <stdint.h>
#include <string.h>

void brl_copy_bytes(const void *src, unsigned char *dst, size_t size) {
    if (src && dst && size) memcpy(dst, src, size);
}

void brl_digest(const unsigned char *data, size_t n, unsigned int *out, size_t words) {
    if (!out || n > INT_MAX) return;
    if (!data) data = (const unsigned char *)"";
    const unsigned int *result = NULL;
    if (words == 4) result = ComputeMD5((unsigned char *)data, (int)n);
    if (words == 5) result = ComputeSHA1((unsigned char *)data, (int)n);
    if (words == 8) result = ComputeSHA256((unsigned char *)data, (int)n);
    if (result) memcpy(out, result, words*sizeof(*out));
}
