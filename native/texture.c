// stb and QOI do not accept source lengths for encoding. Check both the slice
// and the row/plane arithmetic used inside the encoders before handing it off.
#include <limits.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include "external/qoi.h"
#include "external/stb_image_write.h"

extern unsigned char *stbi_write_png_to_mem(const unsigned char *pixels, ptrdiff_t stride,
                                             int width, int height, int channels, int *out_len);

static bool byte_pixels(const unsigned char *bytes, size_t length, int width, int height, int channels)
{
    if (!bytes || width <= 0 || height <= 0 || channels < 1 || channels > 4) return false;
    const uint64_t row = (uint64_t)width*channels;
    // Leave room for the PNG filter byte, BMP padding and the encoded headers.
    return row*height <= length && (row + 4)*height <= INT_MAX - 128;
}

unsigned char *brl_encode_png(const unsigned char *bytes, size_t length,
                              int width, int height, int channels, int *count)
{
    if (!byte_pixels(bytes, length, width, height, channels)) return NULL;
    return stbi_write_png_to_mem(bytes, width*channels, width, height, channels, count);
}

bool brl_encode_bmp(const char *file, const unsigned char *bytes, size_t length,
                    int width, int height, int channels)
{
    if (!byte_pixels(bytes, length, width, height, channels)) return false;
    if (((uint64_t)width*4 + 4)*height > INT_MAX - 128) return false;
    return stbi_write_bmp(file, width, height, channels, bytes) != 0;
}

unsigned char *brl_encode_qoi(const unsigned char *bytes, size_t length,
                              int width, int height, int channels, int *count)
{
    if (!byte_pixels(bytes, length, width, height, channels) || channels < 3) return NULL;
    if ((uint64_t)width*height*(channels + 1) > INT_MAX - 22) return NULL;
    const qoi_desc desc = { width, height, (unsigned char)channels, QOI_SRGB };
    return qoi_encode(bytes, &desc, count);
}
