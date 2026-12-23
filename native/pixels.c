// stb consumes and produces tightly packed rows synchronously. Validate both
// slice lengths here so every call through the service is checked.
#include <stdbool.h>
#include <stddef.h>
#include <limits.h>
#include "external/stb_image_resize2.h"

static bool fits_pixels(size_t bytes, int width, int height, int channels) {
    if (width <= 0 || height <= 0 || channels < 1 || channels > 4) return false;
    return width <= (INT_MAX - 1)/channels/height && bytes >= (size_t)width*height*channels;
}

bool brl_resize_pixels(const unsigned char *input, size_t in_length, int iw, int ih,
                       unsigned char *output, size_t out_length, int ow, int oh, int channels) {
    if (!input || !output || !fits_pixels(in_length, iw, ih, channels)
        || !fits_pixels(out_length, ow, oh, channels)) return false;
    return stbir_resize_uint8_linear(input, iw, ih, 0, output, ow, oh, 0, (stbir_pixel_layout)channels) != NULL;
}
