#ifndef OBJ_LOADER_H
#define OBJ_LOADER_H

#include <stdbool.h>
#include <stddef.h>
#include <citro3d.h>

typedef struct {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    float r, g, b, a;
} ObjVertex;

typedef struct {
    ObjVertex* vertices;
    size_t vertex_count;
    C3D_BufInfo buf_info;
    bool loaded_from_romfs;
    bool valid;
} ObjModel;

void obj_loader_init_system(void);
void obj_loader_exit_system(void);

bool obj_load(ObjModel* model, const char* romfs_path, float r, float g, float b, float scale);
void obj_build_fallback_box(ObjModel* model, float w, float h, float d, float r, float g, float b);
void obj_build_fallback_human(ObjModel* model, float r, float g, float b);
void obj_build_fallback_target(ObjModel* model, float r, float g, float b);
void obj_free(ObjModel* model);

#endif
