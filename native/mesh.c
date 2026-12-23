// Keep the format-specific decoders in their original translation unit.
// Blood handles dispatch, mesh upload, material defaults and ownership.
#include "rmodels.c"
#include <limits.h>
#include <stdint.h>
#include <string.h>

// Temporary owners stay in C. Blood sees only private borrowed handles and
// size-checked slice copies, and defers release immediately after a decode.
static Model *decoded_model(Model value) {
    Model *result = RL_MALLOC(sizeof(*result));
    if (result) *result = value;
    else UnloadModel(value);
    return result;
}

void brl_release_model(Model *model) {
    if (!model) return;
    UnloadModel(*model);
    RL_FREE(model);
}

Model *brl_decode_obj(const char *file) { return decoded_model(LoadOBJ(file)); }
Model *brl_decode_iqm(const char *file) { return decoded_model(LoadIQM(file)); }
Model *brl_decode_gltf(const char *file) { return decoded_model(LoadGLTF(file)); }
Model *brl_decode_vox(const char *file) { return decoded_model(LoadVOX(file)); }
Model *brl_decode_m3d(const char *file) { return decoded_model(LoadM3D(file)); }

ModelAnimation *brl_animations_iqm(const char *file, int *count) {
    return LoadModelAnimationsIQM(file, count);
}

ModelAnimation *brl_animations_gltf(const char *file, int *count) {
    return LoadModelAnimationsGLTF(file, count);
}

ModelAnimation *brl_animations_m3d(const char *file, int *count) {
    return LoadModelAnimationsM3D(file, count);
}

tinyobj_material_t *brl_decode_mtl(const char *file, unsigned int *count) {
    tinyobj_material_t *materials = NULL;
    tinyobj_parse_mtl_file(&materials, count, file);
    return materials;
}

// Blood owns the long-lived buffers. These calls borrow slices only for the
// duration of an upload or a copy out of a decoder's temporary allocations.
void brl_model_update_floats(unsigned int id, const float *data, size_t count) {
    if (data && count && count <= INT_MAX/sizeof(*data))
        rlUpdateVertexBuffer(id, data, (int)(count*sizeof(*data)), 0);
}

unsigned int brl_model_upload_indices(const unsigned short *data, size_t count, bool dynamic) {
    if (!data || !count || count > INT_MAX/sizeof(*data)) return 0;
    return rlLoadVertexBufferElement(data, (int)(count*sizeof(*data)), dynamic);
}

static bool copy_channel(void *out, size_t len, const void *src, size_t count, size_t stride) {
    if (!src || !count) return len == 0;
    if (!out || len != count || count > SIZE_MAX/stride) return false;
    memcpy(out, src, count*stride);
    return true;
}

typedef struct { int meshes, materials; unsigned bones; } ModelInfo;

ModelInfo brl_model_info(const Model *model) {
    if (!model) return (ModelInfo){0};
    return (ModelInfo){model->meshes ? model->meshCount : 0, model->materials ? model->materialCount : 0,
                       model->skeleton.bones && model->skeleton.bindPose ? model->skeleton.boneCount : 0};
}

const Mesh *brl_model_mesh_at(const Model *model, int index, int *material) {
    if (!model || !model->meshes || index < 0 || index >= model->meshCount) return NULL;
    *material = model->meshMaterial ? model->meshMaterial[index] : 0;
    return &model->meshes[index];
}

typedef struct { int vertices, triangles; unsigned channels; } MeshInfo;

MeshInfo brl_mesh_info(const Mesh *mesh) {
    if (!mesh || !mesh->vertices) return (MeshInfo){0};
    const void *channels[] = {
        mesh->vertices, mesh->texcoords, mesh->normals, mesh->colors, mesh->tangents, mesh->texcoords2,
        mesh->indices, mesh->boneIndices, mesh->boneWeights, mesh->animVertices, mesh->animNormals,
    };
    unsigned present = 0;
    for (unsigned i = 0; i < sizeof(channels)/sizeof(*channels); ++i) {
        if (channels[i]) present |= 1U << i;
    }
    return (MeshInfo){mesh->vertexCount, mesh->triangleCount, present};
}

bool brl_model_floats(const Mesh *mesh, int channel, float *out, size_t len) {
    if (!mesh || mesh->vertexCount < 0 || mesh->vertexCount > INT_MAX/16) return false;
    size_t n = mesh->vertexCount;
    switch (channel) {
        case 0: return copy_channel(out, len, mesh->vertices, 3*n, sizeof(float));
        case 1: return copy_channel(out, len, mesh->texcoords, 2*n, sizeof(float));
        case 2: return copy_channel(out, len, mesh->normals, 3*n, sizeof(float));
        case 4: return copy_channel(out, len, mesh->tangents, 4*n, sizeof(float));
        case 5: return copy_channel(out, len, mesh->texcoords2, 2*n, sizeof(float));
        case 8: return copy_channel(out, len, mesh->boneWeights, 4*n, sizeof(float));
        case 9: return copy_channel(out, len, mesh->animVertices, 3*n, sizeof(float));
        case 10: return copy_channel(out, len, mesh->animNormals, 3*n, sizeof(float));
        default: return false;
    }
}

bool brl_model_colors(const Mesh *mesh, unsigned char *colors, size_t nc, unsigned char *bones, size_t nb) {
    if (!mesh || mesh->vertexCount < 0 || mesh->vertexCount > INT_MAX/16) return false;
    return copy_channel(colors, nc, mesh->colors, 4*mesh->vertexCount, sizeof(*colors)) &&
           copy_channel(bones, nb, mesh->boneIndices, 4*mesh->vertexCount, sizeof(*bones));
}

bool brl_model_indices(const Mesh *mesh, unsigned short *out, size_t len) {
    if (!mesh || mesh->triangleCount < 0 || mesh->triangleCount > INT_MAX/6) return false;
    return copy_channel(out, len, mesh->indices, 3*mesh->triangleCount, sizeof(*out));
}

// All native format decoders use the default shader. Blood installs its own
// snapshot of that shader and imports the codec's map and parameter values.
void brl_model_material(const Model *model, int index, MaterialMap *maps, size_t n, float *params, size_t p) {
    if (!model || !model->materials || index < 0 || index >= model->materialCount) return;
    Material m = model->materials[index];
    copy_channel(maps, n, m.maps, MAX_MATERIAL_MAPS, sizeof(*maps));
    copy_channel(params, p, m.params, 4, sizeof(*params));
}

bool brl_model_skeleton(const Model *model, BoneInfo *bones, size_t nb, Transform *bind, size_t nt,
                        Transform *poses, size_t np, Matrix *matrices, size_t nm) {
    if (!model) return false;
    const size_t count = model->skeleton.boneCount;
    if (!count || !model->skeleton.bones || !model->skeleton.bindPose) return false;
    return copy_channel(bones, nb, model->skeleton.bones, count, sizeof(*bones)) &&
           copy_channel(bind, nt, model->skeleton.bindPose, count, sizeof(*bind)) &&
           copy_channel(poses, np, model->currentPose ? model->currentPose : model->skeleton.bindPose, count, sizeof(*poses)) &&
           (!model->boneMatrices || copy_channel(matrices, nm, model->boneMatrices, count, sizeof(*matrices)));
}

const ModelAnimation *brl_animation_at(const ModelAnimation *clips, int count, int index) {
    if (!clips || index < 0 || index >= count) return NULL;
    return &clips[index];
}

int brl_animation_info(const ModelAnimation *clip, unsigned char *name, size_t len, unsigned *bones) {
    if (!clip || !clip->keyframePoses || !copy_channel(name, len, clip->name, sizeof(clip->name), 1)) return 0;
    *bones = clip->boneCount;
    return clip->keyframeCount;
}

bool brl_animation_values(const ModelAnimation *clip, Transform *out, size_t len) {
    if (!clip) return false;
    size_t bones = clip->boneCount;
    if (!out || !clip->keyframePoses || !bones || clip->keyframeCount <= 0 ||
        len > SIZE_MAX/sizeof(*out) || len % bones || len/bones != (size_t)clip->keyframeCount) return false;
    for (int i = 0; i < clip->keyframeCount; ++i) {
        if (!clip->keyframePoses[i]) return false;
        memcpy(out + i*bones, clip->keyframePoses[i], bones*sizeof(*out));
    }
    return true;
}

typedef struct {
    float diffuse[3], specular[3], emission[3], shininess;
} MtlValues;

MtlValues brl_mtl_values(const tinyobj_material_t *materials, unsigned count, unsigned index) {
    MtlValues values = {0};
    if (!materials || index >= count) return values;
    memcpy(values.diffuse, materials[index].diffuse, sizeof(values.diffuse));
    memcpy(values.specular, materials[index].specular, sizeof(values.specular));
    memcpy(values.emission, materials[index].emission, sizeof(values.emission));
    values.shininess = materials[index].shininess;
    return values;
}

const char *brl_mtl_path(const tinyobj_material_t *materials, unsigned count, unsigned index, int channel) {
    if (!materials || index >= count) return NULL;
    switch (channel) {
        case MATERIAL_MAP_DIFFUSE: return materials[index].diffuse_texname;
        case MATERIAL_MAP_SPECULAR: return materials[index].specular_texname;
        case MATERIAL_MAP_NORMAL: return materials[index].bump_texname;
        case MATERIAL_MAP_HEIGHT: return materials[index].displacement_texname;
        default: return NULL;
    }
}

typedef struct { int points, triangles, has_texcoords; } ParInfo;

ParInfo brl_par_info(const par_shapes_mesh *shape) {
    if (!shape || !shape->points || !shape->triangles || !shape->normals ||
        shape->npoints <= 0 || shape->npoints > 65536 ||
        shape->ntriangles <= 0 || shape->ntriangles > INT_MAX/48) return (ParInfo){0};
    return (ParInfo){shape->npoints, shape->ntriangles, shape->tcoords != NULL};
}

bool brl_par_data(const par_shapes_mesh *shape, float *points, size_t np, float *normals, size_t nn,
                  float *coords, size_t nc, unsigned short *triangles, size_t nt) {
    ParInfo info = brl_par_info(shape);
    return info.points && copy_channel(points, np, shape->points, 3*info.points, sizeof(*points)) &&
           copy_channel(normals, nn, shape->normals, 3*info.points, sizeof(*normals)) &&
           copy_channel(coords, nc, shape->tcoords, 2*info.points, sizeof(*coords)) &&
           copy_channel(triangles, nt, shape->triangles, 3*info.triangles, sizeof(*triangles));
}
