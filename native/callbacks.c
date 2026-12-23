// Adapt raylib's global callbacks to the Blood slice ABI. Register or clear
// callbacks on the main thread while no corresponding operation is active.
#include "raylib.h"
#include <stdio.h>
#include <string.h>

typedef int (*Loader)(const unsigned char *, size_t, unsigned char *, size_t);
typedef bool (*Saver)(const unsigned char *, size_t, const unsigned char *, size_t);
typedef void (*Logger)(int, const unsigned char *, size_t);

static Loader data_loader, text_loader;
static Saver data_saver, text_saver;
static Logger logger;

// Only raylib creates and owns the returned allocation. A callback can never
// transfer a Blood buffer to a codec or claim a larger second-pass result.
static unsigned char *read_file(Loader load, const char *path, int *out_size, bool text) {
    if (out_size) *out_size = 0;
    if (!load || !path) return NULL;
    const unsigned char *name = (const unsigned char *)path;
    size_t length = strlen(path);
    int size = load(name, length, NULL, 0);
    if (size < 0) return NULL;
    unsigned int capacity = (unsigned int)size + (text || size == 0 ? 1u : 0u);
    unsigned char *out = MemAlloc(capacity);
    if (!out) return NULL;
    if (load(name, length, out, (size_t)size) != size ||
        (text && memchr(out, 0, (size_t)size))) {
        MemFree(out);
        return NULL;
    }
    if (text) out[size] = 0;
    if (out_size) *out_size = size;
    return out;
}

static unsigned char *read_data(const char *path, int *size) {
    return read_file(data_loader, path, size, false);
}

static char *read_text(const char *path) {
    return (char *)read_file(text_loader, path, NULL, true);
}

static bool write_data(const char *path, const void *data, int size) {
    if (!data_saver || !path || size < 0 || (!data && size)) return false;
    return data_saver((const unsigned char *)path, strlen(path), data, (size_t)size);
}

static bool write_text(const char *path, const char *text) {
    if (!text_saver || !path || !text) return false;
    return text_saver((const unsigned char *)path, strlen(path),
                      (const unsigned char *)text, strlen(text));
}

static void trace_message(int level, const char *format, va_list args) {
    if (!logger || !format) return;
    char buffer[512];
    va_list copy;
    va_copy(copy, args);
    int size = vsnprintf(buffer, sizeof buffer, format, copy);
    va_end(copy);
    if (size < 0) return;
    if ((size_t)size < sizeof buffer) {
        logger(level, (const unsigned char *)buffer, (size_t)size);
        return;
    }
    char *full = MemAlloc((unsigned int)size + 1u);
    if (!full) return;
    va_copy(copy, args);
    int written = vsnprintf(full, (size_t)size + 1, format, copy);
    va_end(copy);
    if (written == size) logger(level, (const unsigned char *)full, (size_t)size);
    MemFree(full);
}

void brl_register_data_loader(Loader fn) {
    data_loader = fn;
    SetLoadFileDataCallback(fn ? read_data : NULL);
}

void brl_register_text_loader(Loader fn) {
    text_loader = fn;
    SetLoadFileTextCallback(fn ? read_text : NULL);
}

void brl_register_data_saver(Saver fn) {
    data_saver = fn;
    SetSaveFileDataCallback(fn ? write_data : NULL);
}

void brl_register_text_saver(Saver fn) {
    text_saver = fn;
    SetSaveFileTextCallback(fn ? write_text : NULL);
}

void brl_register_trace(Logger fn) {
    logger = fn;
    SetTraceLogCallback(fn ? trace_message : NULL);
}
