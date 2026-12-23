// Reference calls for the Blood image tests. Only linked by make compare.
#include "raylib.h"
#include <string.h>

static Image run_case(int num) {
    Color a = {230, 41, 55, 255}, b = {98, 150, 240, 128}, c = {255, 220, 10, 165};
    Image im = GenImageChecked(31, 17, 4, 3, a, b);
    if(num >= 100) {
        ImageFormat(&im, (num - 100)/13 + 1);
        ImageFormat(&im, (num - 100)%13 + 1);
        return im;
    }
    Vector2 p = {-1, 2}, q = {12, 13}, r = {20, 4};
    Rectangle rect = {2, 4, 13, 7};
    switch(num) {
        case 0: break;
        case 1: UnloadImage(im); im = GenImageGradientLinear(31, 17, 60, a, b); break;
        case 2: UnloadImage(im); im = GenImageGradientRadial(31, 17, 0.2f, a, b); break;
        case 3: UnloadImage(im); im = GenImageGradientSquare(31, 17, 0.2f, a, b); break;
        case 4: UnloadImage(im); im = GenImagePerlinNoise(31, 17, 2, 4, 1.3f); break;
        case 5: ImageDrawLine(&im, 39, -4, -1, 18, c); break;
        case 6: ImageDrawLineEx(&im, p, q, 4, b); break;
        case 7: ImageDrawTriangleGradient(&im, p, q, r, a, b, c); break;
        case 8: ImageDrawTriangle(&im, r, q, p, b); break;
        case 9: ImageDrawRectanglePro(&im, rect, p, 41.0f, c); break;
        case 10: ImageDrawRectangleGradientEx(&im, rect, c, a, b, WHITE); break;
        case 11: ImageDrawRectangleLinesEx(&im, rect, 2, c); break;
        case 12: ImageDrawCircleV(&im, q, 5, c); break;
        case 13: ImageDrawCircleLinesV(&im, r, 6, c); break;
        case 14: ImageDrawCircleGradient(&im, q, 9.0f, a, c); break;
        case 15: ImageRotate(&im, 60); break;
        case 16: ImageFlipHorizontal(&im); ImageRotateCW(&im); ImageFlipVertical(&im); break;
        case 17: ImageResizeCanvas(&im, 40, 19, 3, -4, b); break;
        case 18: ImageResizeNN(&im, 23, 9); break;
        case 19: ImageResize(&im, 23, 9); break;
        case 20: ImageAlphaClear(&im, c, 0.7f); break;
        case 21: ImageAlphaPremultiply(&im); break;
        case 22: ImageColorInvert(&im); ImageColorTint(&im, b); ImageColorContrast(&im, 20); ImageColorBrightness(&im, 10); break;
        case 23: ImageBlurGaussian(&im, 3); break;
        case 24: ImageDither(&im, 5, 6, 5, 0); break;
        case 25: { float kernel[]={0, 0.2f, 0, 0.2f, 0.2f, 0.2f, 0, 0.2f, 0}; ImageKernelConvolution(&im, kernel, 9); break; }
        case 26: { Image src = GenImageChecked(17, 9, 1, 1, a, b); ImageDrawImagePro(&im, src, rect, (Rectangle){12, 11, 15, 13}, p, 26, c); UnloadImage(src); break; }
        case 27: { Image src = GenImageChecked(17, 9, 1, 1, a, b); ImageDrawImagePro(&im, src, rect, (Rectangle){-1.6f, 11, 15, 13}, p, 0, c); UnloadImage(src); break; }
        case 28: { Image mask = GenImageChecked(31, 17, 2, 4, b, c); ImageAlphaMask(&im, mask); UnloadImage(mask); break; }
        case 29: ImageMipmaps(&im); break;
        case 30: ImageCrop(&im, (Rectangle){-1.2f, 4.5f, 11.8f, 9.9f}); break;
        case 31: ImageFormat(&im, 3); ImageResizeNN(&im, 15, 14); break;
        case 32: ImageFormat(&im, 9); ImageResize(&im, 16, 15); break;
        case 33: ImageFormat(&im, 2); ImageAlphaClear(&im, c, 0.7f); break;
        case 34: ImageFormat(&im, 11); ImageColorBrightness(&im, 30); break;
        case 35: ImageFormat(&im, 12); ImageDither(&im, 4, 4, 4, 4); break;
        case 36: ImageFormat(&im, 5); ImageBlurGaussian(&im, 1); break;
        case 37: ImageFormat(&im, 12); ImageColorReplace(&im, c, b); break;
    }
    return im;
}

static Image run_filter(int fmt, int kind){
    Color a = {230, 41, 55, 255}, b = {98, 150, 240, 128}, c = {255, 220, 10, 165};
    Image im = GenImageGradientLinear(31, 17, 35, a, b);
    ImageFormat(&im, fmt);
    Vector2 p = {-1.6f, 2.4f}, q = {12.25f, 13.7f}, r = {20.3f, 4.2f};
    Rectangle rect = {2.2f, 4.4f, 13.5f, 7.3f};
    switch(kind) {
        case 0: break;
        case 1: ImageAlphaClear(&im, c, 0.7f); break;
        case 2: ImageAlphaPremultiply(&im); break;
        case 3: ImageBlurGaussian(&im, 2); break;
        case 4: ImageColorInvert(&im); break;
        case 5: ImageColorTint(&im, b); break;
        case 6: ImageColorBrightness(&im, -50); break;
        case 7: ImageColorContrast(&im, 55); break;
        case 8: ImageColorReplace(&im, c, b); break;
        case 9: ImageDrawLineEx(&im, p, q, 3, b); break;
        case 10: ImageDrawTriangleGradient(&im, p, q, r, a, b, c); break;
        case 11: ImageDrawTriangle(&im, r, q, p, b); break;
        case 12: ImageDrawRectanglePro(&im, rect, p, 41.0f, c); break;
        case 13: ImageDrawRectangleGradientEx(&im, rect, c, a, b, WHITE); break;
        case 14: ImageDrawRectangleLinesEx(&im, rect, 2, c); break;
        case 15: ImageDrawCircleV(&im, q, 5, c); break;
        case 16: ImageDrawCircleLinesV(&im, r, 6, c); break;
        case 17: ImageDrawCircleGradient(&im, q, 9.0f, a, c); break;
        case 18: ImageResize(&im, 22, 9); break;
        case 19: ImageResizeNN(&im, 22, 9); break;
        case 20: ImageResizeCanvas(&im, 40, 19, 3, -4, b); break;
        case 21: ImageRotate(&im, 60); break;
        case 22: { Image mip = ImageFromChannel(im, 1); UnloadImage(im); im = mip; break; }
        case 23: ImageDither(&im, 5, 6, 5, 0); break;
        case 24: ImageMipmaps(&im); break;
        case 25: { Image mask = GenImageChecked(31, 17, 2, 4, b, c); ImageAlphaMask(&im, mask); UnloadImage(mask); break; }
        case 26: { Image src = GenImageChecked(17, 9, 1, 1, a, b); ImageDrawImagePro(&im, src, rect, (Rectangle){12, 11, 15, 13}, p, 26, c); UnloadImage(src); break; }
        case 27: { float kernel[]={0, 0.2f, 0, 0.2f, 0.2f, 0.2f, 0, 0.2f, 0}; ImageKernelConvolution(&im, kernel, 9); break; }
    }
    return im;
}

// A reference allocation never crosses the ABI. Check metadata and all level
// sizes before copying the pixels to the caller's bounded buffer.
static bool capture(Image image, int width, int height, int format, int levels,
                    unsigned char *out, size_t capacity) {
    bool match = image.data && out && width == image.width && height == image.height &&
                 format == image.format && levels == image.mipmaps;
    size_t size = 0;
    for (int i = 0; match && i < levels; ++i) {
        int n = GetPixelDataSize(width, height, format);
        if (n <= 0 || (size_t)n > capacity - size) match = false;
        else size += (size_t)n;
        if (width > 1) width /= 2;
        if (height > 1) height /= 2;
    }
    match = match && size == capacity;
    if (match) memcpy(out, image.data, size);
    UnloadImage(image);
    return match;
}

bool ref_case(int n, int w, int h, int fmt, int levels, unsigned char *out, size_t size) {
    return capture(run_case(n), w, h, fmt, levels, out, size);
}

bool ref_filter(int f, int n, int w, int h, int fmt, int levels, unsigned char *out, size_t size) {
    return capture(run_filter(f, n), w, h, fmt, levels, out, size);
}

static unsigned char *binary_hook(const char *name, int *count) {
    if(strcmp(name, "virtual")) return NULL;
    unsigned char *data = MemAlloc(2);
    data[0]=23; data[1]=0; *count = 2; return data;
}
static char *text_hook(const char *name) {
    if(strcmp(name, "virtual")) return NULL;
    char *data = MemAlloc(4);
    memcpy(data, "abc", 4); return data;
}
static bool write_hook(const char *name, const void *data, int count) {
    return !strcmp(name, "virtual") && count == 3 && ((const unsigned char *)data)[1]==2;
}
static bool text_write_hook(const char *name, const char *data) {
    return !strcmp(name, "virtual") && !strcmp(data, "abc");
}
void ref_storage_hooks(bool on) {
    SetLoadFileDataCallback(on?binary_hook:NULL);
    SetSaveFileDataCallback(on?write_hook:NULL);
    SetLoadFileTextCallback(on?text_hook:NULL);
    SetSaveFileTextCallback(on?text_write_hook:NULL);
}

static int received;
void ref_trace_received(int level, const unsigned char *text, size_t count) {
    if (level != LOG_WARNING) return;
    if (count == 9 && !memcmp(text, "answer 42", 9)) received |= 1;
    if (count == 1025 && !memcmp(text + 1023, ":7", 2)) {
        for (size_t i = 0; i < 1023; ++i) if (text[i] != 'a') return;
        received |= 2;
    }
}

bool ref_emit_trace(void) {
    received = 0;
    TraceLog(LOG_WARNING, "answer %d", 42);
    char long_text[1024];
    memset(long_text, 'a', sizeof long_text - 1);
    long_text[sizeof long_text - 1] = 0;
    TraceLog(LOG_WARNING, "%s:%d", long_text, 7);
    return received == 3;
}
