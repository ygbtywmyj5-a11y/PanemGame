#include "obj_loader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <3ds.h>

typedef struct {
    float x, y, z;
} Vec3f;

typedef struct {
    float u, v;
} Vec2f;

static bool s_romfs_ready = false;
static bool s_vshader_ready = false;
static DVLB_s* s_dvlb = NULL;
static shaderProgram_s s_program;

static const char s_vshader_src[] =
    "SBIN\0"
    "\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00";

static void add_tri(
    ObjVertex** verts, size_t* count, size_t* cap,
    Vec3f p0, Vec3f p1, Vec3f p2,
    Vec2f t0, Vec2f t1, Vec2f t2,
    float r, float g, float b
) {
    if (*count + 3 > *cap) {
        size_t next_cap = (*cap == 0) ? 256 : (*cap * 2);
        ObjVertex* next = (ObjVertex*)realloc(*verts, next_cap * sizeof(ObjVertex));
        if (!next) return;
        *verts = next;
        *cap = next_cap;
    }

    float ux = p1.x - p0.x, uy = p1.y - p0.y, uz = p1.z - p0.z;
    float vx = p2.x - p0.x, vy = p2.y - p0.y, vz = p2.z - p0.z;
    float nx = uy * vz - uz * vy;
    float ny = uz * vx - ux * vz;
    float nz = ux * vy - uy * vx;
    float len = sqrtf(nx * nx + ny * ny + nz * nz);
    if (len > 0.0001f) {
        nx /= len;
        ny /= len;
        nz /= len;
    } else {
        nx = 0.0f;
        ny = 1.0f;
        nz = 0.0f;
    }

    ObjVertex v[3] = {
        { p0.x, p0.y, p0.z, nx, ny, nz, t0.u, t0.v, r, g, b, 1.0f },
        { p1.x, p1.y, p1.z, nx, ny, nz, t1.u, t1.v, r, g, b, 1.0f },
        { p2.x, p2.y, p2.z, nx, ny, nz, t2.u, t2.v, r, g, b, 1.0f }
    };
    memcpy(&(*verts)[*count], v, sizeof(v));
    *count += 3;
}

static void add_box(
    ObjVertex** verts, size_t* count, size_t* cap,
    float cx, float cy, float cz,
    float w, float h, float d,
    float r, float g, float b
) {
    float hx = w * 0.5f, hy = h * 0.5f, hz = d * 0.5f;
    Vec3f p000 = { cx - hx, cy - hy, cz - hz };
    Vec3f p100 = { cx + hx, cy - hy, cz - hz };
    Vec3f p110 = { cx + hx, cy + hy, cz - hz };
    Vec3f p010 = { cx - hx, cy + hy, cz - hz };
    Vec3f p001 = { cx - hx, cy - hy, cz + hz };
    Vec3f p101 = { cx + hx, cy - hy, cz + hz };
    Vec3f p111 = { cx + hx, cy + hy, cz + hz };
    Vec3f p011 = { cx - hx, cy + hy, cz + hz };

    Vec2f uv0 = {0.0f, 0.0f}, uv1 = {1.0f, 0.0f}, uv2 = {1.0f, 1.0f}, uv3 = {0.0f, 1.0f};

    /* Front (+Z) */
    add_tri(verts, count, cap, p001, p101, p111, uv0, uv1, uv2, r, g, b);
    add_tri(verts, count, cap, p001, p111, p011, uv0, uv2, uv3, r, g, b);
    /* Back (-Z) */
    add_tri(verts, count, cap, p100, p000, p010, uv0, uv1, uv2, r, g, b);
    add_tri(verts, count, cap, p100, p010, p110, uv0, uv2, uv3, r, g, b);
    /* Left (-X) */
    add_tri(verts, count, cap, p000, p001, p011, uv0, uv1, uv2, r, g, b);
    add_tri(verts, count, cap, p000, p011, p010, uv0, uv2, uv3, r, g, b);
    /* Right (+X) */
    add_tri(verts, count, cap, p101, p100, p110, uv0, uv1, uv2, r, g, b);
    add_tri(verts, count, cap, p101, p110, p111, uv0, uv2, uv3, r, g, b);
    /* Top (+Y) */
    add_tri(verts, count, cap, p011, p111, p110, uv0, uv1, uv2, r, g, b);
    add_tri(verts, count, cap, p011, p110, p010, uv0, uv2, uv3, r, g, b);
    /* Bottom (-Y) */
    add_tri(verts, count, cap, p000, p100, p101, uv0, uv1, uv2, r, g, b);
    add_tri(verts, count, cap, p000, p101, p001, uv0, uv2, uv3, r, g, b);
}

static bool finalize_model(ObjModel* model, ObjVertex* verts, size_t count, bool from_romfs) {
    if (!model || !verts || count < 3) {
        free(verts);
        return false;
    }

    void* vram_mem = linearAlloc(count * sizeof(ObjVertex));
    if (!vram_mem) {
        free(verts);
        return false;
    }

    memcpy(vram_mem, verts, count * sizeof(ObjVertex));
    free(verts);

    model->vertices = (ObjVertex*)vram_mem;
    model->vertex_count = count;
    model->loaded_from_romfs = from_romfs;
    model->valid = true;

    BufInfo_Init(&model->buf_info);
    BufInfo_Add(&model->buf_info, model->vertices, sizeof(ObjVertex), 4, 0x3210);
    return true;
}

void obj_loader_init_system(void) {
    if (!s_romfs_ready) {
        Result rc = romfsInit();
        s_romfs_ready = R_SUCCEEDED(rc);
    }
    (void)s_vshader_ready;
    (void)s_dvlb;
    (void)s_program;
}

void obj_loader_exit_system(void) {
    if (s_romfs_ready) {
        romfsExit();
        s_romfs_ready = false;
    }
}

static int parse_obj_index(const char* tok, int total) {
    int idx = atoi(tok);
    if (idx > 0) return idx - 1;
    if (idx < 0) return total + idx;
    return -1;
}

bool obj_load(ObjModel* model, const char* romfs_path, float r, float g, float b, float scale) {
    if (!model || !romfs_path) return false;
    memset(model, 0, sizeof(*model));

    if (!s_romfs_ready) {
        obj_loader_init_system();
    }
    if (!s_romfs_ready) return false;

    FILE* fp = fopen(romfs_path, "r");
    if (!fp) return false;

    size_t v_cap = 256, v_cnt = 0;
    size_t vt_cap = 256, vt_cnt = 0;
    Vec3f* positions = (Vec3f*)malloc(v_cap * sizeof(Vec3f));
    Vec2f* texcoords = (Vec2f*)malloc(vt_cap * sizeof(Vec2f));

    ObjVertex* out_verts = NULL;
    size_t out_cnt = 0, out_cap = 0;

    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        if (line[0] == 'v' && line[1] == ' ') {
            float x = 0.0f, y = 0.0f, z = 0.0f;
            if (sscanf(line + 2, "%f %f %f", &x, &y, &z) == 3) {
                if (v_cnt >= v_cap) {
                    v_cap *= 2;
                    positions = (Vec3f*)realloc(positions, v_cap * sizeof(Vec3f));
                }
                positions[v_cnt].x = x * scale;
                positions[v_cnt].y = y * scale;
                positions[v_cnt].z = z * scale;
                v_cnt++;
            }
        } else if (line[0] == 'v' && line[1] == 't' && line[2] == ' ') {
            float u = 0.0f, v = 0.0f;
            if (sscanf(line + 3, "%f %f", &u, &v) == 2) {
                if (vt_cnt >= vt_cap) {
                    vt_cap *= 2;
                    texcoords = (Vec2f*)realloc(texcoords, vt_cap * sizeof(Vec2f));
                }
                texcoords[vt_cnt].u = u;
                texcoords[vt_cnt].v = 1.0f - v;
                vt_cnt++;
            }
        } else if (line[0] == 'f' && line[1] == ' ') {
            int p_idx[32];
            int t_idx[32];
            int n_poly = 0;

            char* p = line + 2;
            while (*p && n_poly < 32) {
                while (*p == ' ' || *p == '\t') p++;
                if (*p == '\0' || *p == '\r' || *p == '\n') break;

                char tok[64];
                int tlen = 0;
                while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && tlen < 63) {
                    tok[tlen++] = *p++;
                }
                tok[tlen] = '\0';

                char v_str[24] = {0}, vt_str[24] = {0};
                char* slash1 = strchr(tok, '/');
                if (!slash1) {
                    strncpy(v_str, tok, sizeof(v_str) - 1);
                } else {
                    size_t len1 = (size_t)(slash1 - tok);
                    if (len1 >= sizeof(v_str)) len1 = sizeof(v_str) - 1;
                    memcpy(v_str, tok, len1);
                    v_str[len1] = '\0';

                    char* slash2 = strchr(slash1 + 1, '/');
                    size_t len2 = slash2 ? (size_t)(slash2 - (slash1 + 1)) : strlen(slash1 + 1);
                    if (len2 > 0) {
                        if (len2 >= sizeof(vt_str)) len2 = sizeof(vt_str) - 1;
                        memcpy(vt_str, slash1 + 1, len2);
                        vt_str[len2] = '\0';
                    }
                }

                int vi = parse_obj_index(v_str, (int)v_cnt);
                int vti = (vt_str[0] != '\0') ? parse_obj_index(vt_str, (int)vt_cnt) : -1;
                if (vi >= 0 && vi < (int)v_cnt) {
                    p_idx[n_poly] = vi;
                    t_idx[n_poly] = (vti >= 0 && vti < (int)vt_cnt) ? vti : -1;
                    n_poly++;
                }
            }

            for (int k = 1; k + 1 < n_poly; k++) {
                int i0 = p_idx[0], i1 = p_idx[k], i2 = p_idx[k + 1];
                int ti0 = t_idx[0], ti1 = t_idx[k], ti2 = t_idx[k + 1];
                Vec2f uv0 = (ti0 >= 0) ? texcoords[ti0] : (Vec2f){0.0f, 0.0f};
                Vec2f uv1 = (ti1 >= 0) ? texcoords[ti1] : (Vec2f){1.0f, 0.0f};
                Vec2f uv2 = (ti2 >= 0) ? texcoords[ti2] : (Vec2f){1.0f, 1.0f};
                add_tri(&out_verts, &out_cnt, &out_cap,
                        positions[i0], positions[i1], positions[i2],
                        uv0, uv1, uv2, r, g, b);
            }
        }
    }

    fclose(fp);
    free(positions);
    free(texcoords);

    return finalize_model(model, out_verts, out_cnt, true);
}

void obj_build_fallback_box(ObjModel* model, float w, float h, float d, float r, float g, float b) {
    if (!model) return;
    memset(model, 0, sizeof(*model));
    ObjVertex* verts = NULL;
    size_t cnt = 0, cap = 0;
    add_box(&verts, &cnt, &cap, 0.0f, h * 0.5f, 0.0f, w, h, d, r, g, b);
    finalize_model(model, verts, cnt, false);
}

void obj_build_fallback_target(ObjModel* model, float r, float g, float b) {
    if (!model) return;
    memset(model, 0, sizeof(*model));
    ObjVertex* verts = NULL;
    size_t cnt = 0, cap = 0;

    /* Standfuß */
    add_box(&verts, &cnt, &cap, 0.0f, 0.08f, 0.0f, 0.75f, 0.16f, 0.45f, 0.35f, 0.25f, 0.18f);
    /* Pfosten */
    add_box(&verts, &cnt, &cap, 0.0f, 0.75f, 0.0f, 0.12f, 1.35f, 0.12f, 0.42f, 0.30f, 0.20f);
    /* Pappziel-Tafel */
    add_box(&verts, &cnt, &cap, 0.0f, 1.55f, 0.0f, 0.95f, 1.15f, 0.08f, r, g, b);
    /* Innerer Trefferring */
    add_box(&verts, &cnt, &cap, 0.0f, 1.55f, 0.05f, 0.42f, 0.42f, 0.03f, 0.85f, 0.20f, 0.20f);

    finalize_model(model, verts, cnt, false);
}

void obj_build_fallback_human(ObjModel* model, float r, float g, float b) {
    if (!model) return;
    memset(model, 0, sizeof(*model));
    ObjVertex* verts = NULL;
    size_t cnt = 0, cap = 0;

    /* Sockel am Boden */
    add_box(&verts, &cnt, &cap, 0.0f, 0.06f, 0.0f, 0.70f, 0.12f, 0.55f, 0.28f, 0.28f, 0.32f);
    /* Beine */
    add_box(&verts, &cnt, &cap, -0.18f, 0.52f, 0.0f, 0.22f, 0.82f, 0.24f, r * 0.75f, g * 0.75f, b * 0.75f);
    add_box(&verts, &cnt, &cap,  0.18f, 0.52f, 0.0f, 0.22f, 0.82f, 0.24f, r * 0.75f, g * 0.75f, b * 0.75f);
    /* Torso */
    add_box(&verts, &cnt, &cap,  0.0f, 1.28f, 0.0f, 0.64f, 0.74f, 0.30f, r, g, b);
    /* Arme */
    add_box(&verts, &cnt, &cap, -0.46f, 1.26f, 0.0f, 0.20f, 0.68f, 0.20f, r * 0.85f, g * 0.85f, b * 0.85f);
    add_box(&verts, &cnt, &cap,  0.46f, 1.26f, 0.0f, 0.20f, 0.68f, 0.20f, r * 0.85f, g * 0.85f, b * 0.85f);
    /* Kopf */
    add_box(&verts, &cnt, &cap,  0.0f, 1.86f, 0.0f, 0.36f, 0.36f, 0.36f, 0.90f, 0.72f, 0.58f);

    finalize_model(model, verts, cnt, false);
}

void obj_free(ObjModel* model) {
    if (!model) return;
    if (model->vertices) {
        linearFree(model->vertices);
        model->vertices = NULL;
    }
    model->vertex_count = 0;
    model->valid = false;
}
