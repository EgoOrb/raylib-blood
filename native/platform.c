// Adapt C lifetime and varargs conventions to the Blood interface.
#include "raylib.h"
#include <stdlib.h>
#include <string.h>

void brl_trace_log(int level, const char *text) {
    TraceLog(level, "%s", text);
}

#include "rlgl.h"

// Shared by InitWindow and the Blood shape renderer. No rshapes.c linkage.
static Texture shape_texture = { 1, 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
static Rectangle shape_source = { 0, 0, 1, 1 };

void SetShapesTexture(Texture texture, Rectangle source) {
    if (!texture.id || !source.width || !source.height) {
        texture = (Texture){ 1, 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        source = (Rectangle){ 0, 0, 1, 1 };
    }
    shape_texture = texture;
    shape_source = source;
}

Texture GetShapesTexture(void) { return shape_texture; }
Rectangle GetShapesTextureRectangle(void) { return shape_source; }
