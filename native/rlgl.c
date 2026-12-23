// Included after rcore.c in core.c. These accessors share rlgl's live state
// with platform and driver routines without duplicating rlglData's layout.
// The Blood modules handle transform, primitive and batching decisions.
typedef struct {
    int mode, depth;
    bool transformed;
} GlStack;

GlStack brl_gl_stack(void) {
    return (GlStack){ RLGL.State.currentMatrixMode, RLGL.State.stackCounter, RLGL.State.transformRequired };
}

void brl_gl_store_stack(GlStack state, int target) {
    if (state.depth < 0 || state.depth > RL_MAX_MATRIX_STACK_SIZE) return;
    RLGL.State.currentMatrixMode = state.mode;
    RLGL.State.stackCounter = state.depth;
    RLGL.State.transformRequired = state.transformed;
    if (target == RL_MODELVIEW) RLGL.State.currentMatrix = &RLGL.State.modelview;
    else if (target == RL_PROJECTION) RLGL.State.currentMatrix = &RLGL.State.projection;
    else if (target == -1) RLGL.State.currentMatrix = &RLGL.State.transform;
}

// Slot -1 identifies the current matrix. Nonnegative slots name stack entries.
static Matrix *brl_matrix_slot(int slot) {
    if (slot == -1) return RLGL.State.currentMatrix;
    if (slot >= 0 && slot < RL_MAX_MATRIX_STACK_SIZE) return &RLGL.State.stack[slot];
    return NULL;
}

Matrix brl_gl_matrix(int slot) {
    Matrix *matrix = brl_matrix_slot(slot);
    return matrix ? *matrix : (Matrix){ 0 };
}

void brl_gl_store_matrix(int slot, Matrix value) {
    Matrix *matrix = brl_matrix_slot(slot);
    if (matrix) *matrix = value;
}

typedef struct {
    rlDrawCall draw;
    int count, used, capacity;
    unsigned int pending, fallback;
    float depth;
    bool transformed;
} GlBatch;

GlBatch brl_gl_batch(void) {
    rlRenderBatch *batch = RLGL.currentBatch;
    if (!batch || !batch->vertexBuffer || !batch->draws || batch->drawCounter < 1 ||
        batch->drawCounter > RL_DEFAULT_BATCH_DRAWCALLS) return (GlBatch){ 0 };
    return (GlBatch){
        batch->draws[batch->drawCounter - 1], batch->drawCounter, RLGL.State.vertexCounter,
        batch->vertexBuffer[batch->currentBuffer].elementCount*4,
        RLGL.State.currentTextureId, RLGL.State.defaultTextureId, batch->currentDepth,
        RLGL.State.transformRequired
    };
}

void brl_gl_store_batch(GlBatch state) {
    rlRenderBatch *batch = RLGL.currentBatch;
    if (!batch || !batch->draws || state.count < 1 || state.count > RL_DEFAULT_BATCH_DRAWCALLS) return;
    batch->draws[state.count - 1] = state.draw;
    batch->drawCounter = state.count;
    batch->currentDepth = state.depth;
    RLGL.State.vertexCounter = state.used;
    RLGL.State.currentTextureId = state.pending;
}

// Write only the selected vertex into rlgl's four parallel arrays. The CPU
// transform and primitive-boundary checks have already run in Blood.
void brl_gl_vertex(Vector3 p) {
    rlRenderBatch *batch = RLGL.currentBatch;
    if (!batch || !batch->vertexBuffer || !batch->draws || batch->drawCounter < 1 ||
        batch->drawCounter > RL_DEFAULT_BATCH_DRAWCALLS) return;
    rlVertexBuffer *buffer = &batch->vertexBuffer[batch->currentBuffer];
    int i = RLGL.State.vertexCounter;
    if (i < 0 || i >= buffer->elementCount*4) return;
    buffer->vertices[3*i] = p.x;
    buffer->vertices[3*i + 1] = p.y;
    buffer->vertices[3*i + 2] = p.z;
    buffer->texcoords[2*i] = RLGL.State.texcoordx;
    buffer->texcoords[2*i + 1] = RLGL.State.texcoordy;
    buffer->normals[3*i] = RLGL.State.normalx;
    buffer->normals[3*i + 1] = RLGL.State.normaly;
    buffer->normals[3*i + 2] = RLGL.State.normalz;
    buffer->colors[4*i] = RLGL.State.colorr;
    buffer->colors[4*i + 1] = RLGL.State.colorg;
    buffer->colors[4*i + 2] = RLGL.State.colorb;
    buffer->colors[4*i + 3] = RLGL.State.colora;
    RLGL.State.vertexCounter++;
    batch->draws[batch->drawCounter - 1].vertexCount++;
}

void brl_gl_normal(Vector3 n) {
    RLGL.State.normalx = n.x;
    RLGL.State.normaly = n.y;
    RLGL.State.normalz = n.z;
}

// OpenGL calls go through the same GLAD dispatch table as the platform.
typedef struct {
    float anisotropy;
    bool ready, npot, depth, mirror, fp16, fp32, dxt, etc1, etc2, pvrt, astc;
} GlTextureCaps;

GlTextureCaps brl_gl_texture_caps(void) {
    return (GlTextureCaps){
        RLGL.ExtSupported.maxAnisotropyLevel, isGpuReady, RLGL.ExtSupported.texNPOT,
        RLGL.ExtSupported.texDepth, RLGL.ExtSupported.texMirrorClamp,
        RLGL.ExtSupported.texFloat16, RLGL.ExtSupported.texFloat32,
        RLGL.ExtSupported.texCompDXT, RLGL.ExtSupported.texCompETC1,
        RLGL.ExtSupported.texCompETC2, RLGL.ExtSupported.texCompPVRT, RLGL.ExtSupported.texCompASTC
    };
}

typedef struct { unsigned int internal, format, type; } GlPixels;

unsigned int brl_gl_new_texture(void) {
    unsigned int id = 0;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glGenTextures(1, &id);
    return id;
}

void brl_gl_image(unsigned int target, int level, int w, int h, GlPixels pixels,
                  int compressed_size, const unsigned char *src) {
    if (compressed_size > 0) glCompressedTexImage2D(target, level, pixels.internal, w, h, 0, compressed_size, src);
    else glTexImage2D(target, level, pixels.internal, w, h, 0, pixels.format, pixels.type, src);
}

void brl_gl_sub_image(int x, int y, int w, int h, GlPixels pixels, const unsigned char *data) {
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, pixels.format, pixels.type, data);
}

int brl_gl_texture_extent(unsigned int axis) {
    int value = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, axis, &value);
    return value;
}

void brl_gl_read_image(GlPixels pixels, unsigned char *data) {
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    glPixelStorei(GL_PACK_SKIP_ROWS, 0);
    glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
    glGetTexImage(GL_TEXTURE_2D, 0, pixels.format, pixels.type, data);
}

void brl_gl_tex_i(unsigned int target, int key, int value) { glTexParameteri(target, key, value); }
void brl_gl_tex_f(unsigned int target, int key, float value) { glTexParameterf(target, key, value); }
void brl_gl_swizzle(unsigned int target, const int *mask) { glTexParameteriv(target, GL_TEXTURE_SWIZZLE_RGBA, mask); }
void brl_gl_mipmaps(void) { glGenerateMipmap(GL_TEXTURE_2D); }

unsigned int brl_gl_renderbuffer(int w, int h, unsigned int storage) {
    unsigned int id = 0;
    glGenRenderbuffers(1, &id);
    glBindRenderbuffer(GL_RENDERBUFFER, id);
    glRenderbufferStorage(GL_RENDERBUFFER, storage, w, h);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    return id;
}

void brl_gl_attach_texture(unsigned int attachment, unsigned int target, unsigned int texture, int level) {
    glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, target, texture, level);
}

void brl_gl_attach_buffer(unsigned int attachment, unsigned int id) {
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, attachment, GL_RENDERBUFFER, id);
}

unsigned int brl_gl_depth_attachment(unsigned int key) {
    int result = 0;
    glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, key, &result);
    return (unsigned int)result;
}

void brl_gl_delete_renderbuffer(unsigned int id) { glDeleteRenderbuffers(1, &id); }
void brl_gl_delete_framebuffer(unsigned int id) { glDeleteFramebuffers(1, &id); }

unsigned int brl_gl_sampler(int i) {
    return (i >= 0 && i < RL_DEFAULT_BATCH_MAX_TEXTURE_UNITS) ? RLGL.State.activeTextureId[i] : 0;
}

void brl_gl_store_sampler(int i, unsigned int texture) {
    if (i >= 0 && i < RL_DEFAULT_BATCH_MAX_TEXTURE_UNITS) RLGL.State.activeTextureId[i] = texture;
}

void brl_gl_uniform_int(int loc, int value) { glUniform1i(loc, value); }
unsigned int brl_gl_shader(void) { return RLGL.State.currentShaderId; }

void brl_gl_store_shader(unsigned int id, int *locs) {
    RLGL.State.currentShaderId = id;
    static int active[RL_MAX_SHADER_LOCATIONS];
    memcpy(active, locs, sizeof active);
    RLGL.State.currentShaderLocs = active;
}

typedef struct {
    int mode, src, dst, equation, src_rgb, dst_rgb, src_alpha, dst_alpha, eq_rgb, eq_alpha;
    bool modified;
} GlBlend;

GlBlend brl_gl_blend(void) {
    return (GlBlend){
        RLGL.State.currentBlendMode, RLGL.State.glBlendSrcFactor, RLGL.State.glBlendDstFactor,
        RLGL.State.glBlendEquation, RLGL.State.glBlendSrcFactorRGB, RLGL.State.glBlendDestFactorRGB,
        RLGL.State.glBlendSrcFactorAlpha, RLGL.State.glBlendDestFactorAlpha,
        RLGL.State.glBlendEquationRGB, RLGL.State.glBlendEquationAlpha, RLGL.State.glCustomBlendModeModified
    };
}

void brl_gl_store_blend(GlBlend state) {
    RLGL.State.currentBlendMode = state.mode;
    RLGL.State.glBlendSrcFactor = state.src;
    RLGL.State.glBlendDstFactor = state.dst;
    RLGL.State.glBlendEquation = state.equation;
    RLGL.State.glBlendSrcFactorRGB = state.src_rgb;
    RLGL.State.glBlendDestFactorRGB = state.dst_rgb;
    RLGL.State.glBlendSrcFactorAlpha = state.src_alpha;
    RLGL.State.glBlendDestFactorAlpha = state.dst_alpha;
    RLGL.State.glBlendEquationRGB = state.eq_rgb;
    RLGL.State.glBlendEquationAlpha = state.eq_alpha;
    RLGL.State.glCustomBlendModeModified = state.modified;
}

void brl_gl_blend_func(int src, int dst, int op) {
    glBlendFunc(src, dst);
    glBlendEquation(op);
}

void brl_gl_blend_separate(int src, int dst, int sa, int da, int rgb, int alpha) {
    glBlendFuncSeparate(src, dst, sa, da);
    glBlendEquationSeparate(rgb, alpha);
}

unsigned int brl_gl_default_stage(bool vertex) {
    return vertex ? RLGL.State.defaultVShaderId : RLGL.State.defaultFShaderId;
}

void brl_gl_detach(unsigned int id, unsigned int stage) { glDetachShader(id, stage); }
void brl_gl_draw_strip(int size) { glDrawArrays(GL_TRIANGLE_STRIP, 0, size); }
void brl_default_locs(int *out, size_t count) {
    const int *locs = rlGetShaderLocsDefault();
    if (locs && count == RL_MAX_SHADER_LOCATIONS) memcpy(out, locs, count*sizeof(*out));
}

// Keep each retained address stable until its Blood owner is consumed.
// Closing a context retires the GPU allocations even for still-live owners.
typedef struct BatchSlot {
    rlRenderBatch batch;
    struct BatchSlot *next;
} BatchSlot;
static BatchSlot *batches;

BatchSlot *brl_new_batch(int buffers, int elements) {
    if (!isGpuReady || buffers <= 0 || elements <= 0 ||
        buffers > INT32_MAX/(int)sizeof(rlVertexBuffer) || elements > INT32_MAX/48) return NULL;
    BatchSlot *slot = RL_MALLOC(sizeof(*slot));
    if (!slot) return NULL;
    // Like rlglInit, bind a VAO slot even for attributes optimized out of
    // the current shader. The default shader has no active normal attribute.
    int *saved = RLGL.State.currentShaderLocs;
    int locs[RL_MAX_SHADER_LOCATIONS];
    memcpy(locs, saved, sizeof locs);
    if (locs[RL_SHADER_LOC_VERTEX_POSITION] < 0) locs[RL_SHADER_LOC_VERTEX_POSITION] = RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION;
    if (locs[RL_SHADER_LOC_VERTEX_TEXCOORD01] < 0) locs[RL_SHADER_LOC_VERTEX_TEXCOORD01] = RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD;
    if (locs[RL_SHADER_LOC_VERTEX_NORMAL] < 0) locs[RL_SHADER_LOC_VERTEX_NORMAL] = RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL;
    if (locs[RL_SHADER_LOC_VERTEX_COLOR] < 0) locs[RL_SHADER_LOC_VERTEX_COLOR] = RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR;
    RLGL.State.currentShaderLocs = locs;
    slot->batch = rlLoadRenderBatch(buffers, elements);
    RLGL.State.currentShaderLocs = saved;
    slot->next = batches;
    batches = slot;
    return slot;
}

void brl_gl_select_batch(BatchSlot *slot) {
    if (!isGpuReady || (slot && !slot->batch.vertexBuffer)) return;
    rlSetRenderBatchActive(slot ? &slot->batch : NULL);
}

void brl_draw_batch(BatchSlot *slot) {
    if (!isGpuReady || !slot || !slot->batch.vertexBuffer) return;
    // rlgl uses one global vertex count. Never apply the active count to
    // a different batch whose backing arrays may be smaller.
    if (RLGL.currentBatch != &slot->batch) rlDrawRenderBatchActive();
    rlDrawRenderBatch(&slot->batch);
}

void brl_free_batch(BatchSlot *slot) {
    BatchSlot **link = &batches;
    while (*link && *link != slot) link = &(*link)->next;
    if (!*link) return;
    *link = slot->next;
    if (slot->batch.vertexBuffer) {
        if (RLGL.currentBatch == &slot->batch) rlSetRenderBatchActive(NULL);
        rlUnloadRenderBatch(slot->batch);
    }
    RL_FREE(slot);
}

void brl_gl_close(void) {
    if (!isGpuReady) return;
    if (RLGL.currentBatch != &RLGL.defaultBatch) rlSetRenderBatchActive(NULL);
    for (BatchSlot *slot = batches; slot; slot = slot->next) {
        if (slot->batch.vertexBuffer) rlUnloadRenderBatch(slot->batch);
        slot->batch = (rlRenderBatch){0};
    }
    rlglClose();
    RLGL.currentBatch = NULL;
    RLGL.defaultBatch = (rlRenderBatch){0};
    memset(&RLGL.State, 0, sizeof RLGL.State);
}

// A bound element buffer interprets the address as a *byte offset*.
// Never allow an arbitrary CPU address to be interpreted as an offset or vice versa.
void brl_indexed(int offset, int count, const unsigned short *indices, size_t n, int instances) {
    if (offset < 0 || count <= 0 || instances <= 0) return;
    int bound = 0;
    glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &bound);
    const void *base;
    if (n) {
        if (bound || (size_t)offset + count > n) return;
        base = indices + offset;
    } else {
        if (!bound) return;
        int bytes = 0;
        glGetBufferParameteriv(GL_ELEMENT_ARRAY_BUFFER, GL_BUFFER_SIZE, &bytes);
        if ((size_t)offset + count > (size_t)bytes/sizeof(*indices)) return;
        base = (const void *)((uintptr_t)offset*sizeof(*indices));
    }
    if (instances == 1) glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, base);
    else glDrawElementsInstanced(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, base, instances);
}
