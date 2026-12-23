#include <limits.h>
#include <stdint.h>
#include <string.h>

// Included after rtext.c, which gives its bundled stb_truetype functions internal linkage.
// stb retains references to font tables after initialization. Keep those bytes
// in the same allocation as the context so no Blood slice escapes the call.
unsigned char *brl_ttf_open(const unsigned char *data, size_t length)
{
    if (!data || length < 12 || length >= INT_MAX) return NULL;
    stbtt_fontinfo *info = RL_MALLOC(sizeof(*info) + length);
    if (!info) return NULL;
    memset(info, 0, sizeof(*info));
    unsigned char *tables = (unsigned char *)(info + 1);
    memcpy(tables, data, length);
    if (!stbtt_InitFont(info, tables, 0))
    {
        RL_FREE(info);
        return NULL;
    }
    return (unsigned char *)info;
}

float brl_ttf_scale(unsigned char *info, float height, int *ascent)
{
    int descent = 0;
    stbtt_GetFontVMetrics((stbtt_fontinfo *)info, ascent, &descent, NULL);
    if (*ascent <= descent) return 0;
    return stbtt_ScaleForPixelHeight((stbtt_fontinfo *)info, height);
}

int brl_ttf_index(unsigned char *info, int codepoint)
{
    return stbtt_FindGlyphIndex((stbtt_fontinfo *)info, codepoint);
}

int brl_ttf_advance(unsigned char *info, int glyph)
{
    int advance = 0;
    stbtt_GetGlyphHMetrics((stbtt_fontinfo *)info, glyph, &advance, NULL);
    return advance;
}

// stb's bitmap allocation uses signed width*height. Validate that product
// before rasterization, including the extra border used for distance fields.
static bool fits_glyph_bitmap(stbtt_fontinfo *font, float scale, int glyph, int padding)
{
    if (!(scale > 0 && scale <= 32768) || glyph <= 0 || glyph >= font->numGlyphs) return false;
    int x0, y0, x1, y1;
    stbtt_GetGlyphBitmapBox(font, glyph, scale, scale, &x0, &y0, &x1, &y1);
    const int64_t width = (int64_t)x1 - x0 + 2*padding;
    const int64_t height = (int64_t)y1 - y0 + 2*padding;
    return x1 > x0 && y1 > y0 && width <= 32768 && height <= 32768;
}

unsigned char *brl_ttf_bitmap(unsigned char *info, float scale, int glyph, int *w, int *h, int *x, int *y)
{
    if (!fits_glyph_bitmap((stbtt_fontinfo *)info, scale, glyph, 0)) return NULL;
    return stbtt_GetGlyphBitmap((stbtt_fontinfo *)info, scale, scale, glyph, w, h, x, y);
}

unsigned char *brl_ttf_sdf(unsigned char *info, float scale, int glyph, int padding, unsigned char edge,
                           float distance, int *w, int *h, int *x, int *y)
{
    if (!fits_glyph_bitmap((stbtt_fontinfo *)info, scale, glyph, padding)) return NULL;
    return stbtt_GetGlyphSDF((stbtt_fontinfo *)info, scale, glyph, padding, edge, distance, w, h, x, y);
}

// Keep raylib's window-owned glyph pointers within the backend.
Texture brl_font_atlas(int *size, int *count)
{
    const Font font = GetFontDefault();
    *size = 0;
    *count = 0;
    if (!font.recs || !font.glyphs || font.baseSize <= 0 || font.glyphCount <= 0) return (Texture){0};
    *size = font.baseSize;
    *count = font.glyphCount;
    return font.texture;
}

bool brl_font_pixels(int index, unsigned char *bytes, size_t length)
{
    const Font font = GetFontDefault();
    if (!font.glyphs || index < 0 || index >= font.glyphCount) return false;
    const Image image = font.glyphs[index].image;
    if (!bytes || !image.data || image.width <= 0 || image.height <= 0 ||
        image.format != PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA ||
        (uint64_t)image.width*image.height*2 != length) return false;
    memcpy(bytes, image.data, length);
    return true;
}
