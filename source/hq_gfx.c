#include "hq_gfx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static DVLB_s* s_vshader_dvlb = NULL;
static shaderProgram_s s_shader_prog;
static bool s_shader_ready = false;

static int s_uloc_proj = -1;
static int s_uloc_model = -1;
static C3D_Mtx s_proj_mtx;

static ObjModel s_wall_mesh;
static ObjModel s_divider_mesh;
static ObjModel s_zone_pad_mesh;
static ObjModel s_skill_pillar_mesh;
static bool s_env_built = false;

static void build_procedural_hq_room(ObjModel* room) {
    obj_build_fallback_box(room, 28.0f, 0.4f, 28.0f, 0.22f, 0.25f, 0.30f);
}

static void build_tracer_mesh(ObjModel* tracer) {
    obj_build_fallback_box(tracer, 0.08f, 0.08f, 1.0f, 1.0f, 0.85f, 0.25f);
}

static void build_hq_environment_meshes(void) {
    if (s_env_built) return;
    obj_build_fallback_box(&s_wall_mesh, 1.0f, 4.5f, 1.0f, 0.18f, 0.21f, 0.26f);
    obj_build_fallback_box(&s_divider_mesh, 0.25f, 2.2f, 6.5f, 0.34f, 0.30f, 0.25f);
    obj_build_fallback_box(&s_zone_pad_mesh, 2.6f, 0.06f, 2.6f, 0.20f, 0.45f, 0.65f);
    obj_build_fallback_box(&s_skill_pillar_mesh, 0.55f, 1.6f, 0.55f, 0.25f, 0.68f, 0.52f);
    s_env_built = true;
}

static void destroy_hq_environment_meshes(void) {
    if (!s_env_built) return;
    obj_free(&s_wall_mesh);
    obj_free(&s_divider_mesh);
    obj_free(&s_zone_pad_mesh);
    obj_free(&s_skill_pillar_mesh);
    s_env_built = false;
}

static bool hq_shader_init(void) {
    if (s_shader_ready) return true;

    const char* shader_paths[] = {
        "romfs:/shaders/vshader.shbin",
        "romfs:/vshader.shbin"
    };

    FILE* fp = NULL;
    for (int i = 0; i < 2 && !fp; i++) {
        fp = fopen(shader_paths[i], "rb");
    }

    if (!fp) {
        return false;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return false;
    }
    long fsize = ftell(fp);
    rewind(fp);

    if (fsize <= 0) {
        fclose(fp);
        return false;
    }

    u32* shbin_data = (u32*)linearAlloc((size_t)fsize);
    if (!shbin_data) {
        fclose(fp);
        return false;
    }

    size_t read_bytes = fread(shbin_data, 1, (size_t)fsize, fp);
    fclose(fp);

    if (read_bytes != (size_t)fsize) {
        linearFree(shbin_data);
        return false;
    }

    s_vshader_dvlb = DVLB_ParseFile(shbin_data, (u32)(fsize / 4));
    linearFree(shbin_data);

    if (!s_vshader_dvlb) {
        return false;
    }

    shaderProgramInit(&s_shader_prog);
    shaderProgramSetVsh(&s_shader_prog, &s_vshader_dvlb->DVLE[0]);
    C3D_BindProgram(&s_shader_prog);

    s_uloc_proj = shaderInstanceGetUniformLocation(s_shader_prog.vertexShader, "projection");
    s_uloc_model = shaderInstanceGetUniformLocation(s_shader_prog.vertexShader, "modelView");

    C3D_AttrInfo* attr_info = C3D_GetAttrInfo();
    AttrInfo_Init(attr_info);
    AttrInfo_AddLoader(attr_info, 0, GPU_FLOAT, 3);
    AttrInfo_AddLoader(attr_info, 1, GPU_FLOAT, 3);
    AttrInfo_AddLoader(attr_info, 2, GPU_FLOAT, 2);
    AttrInfo_AddLoader(attr_info, 3, GPU_FLOAT, 4);

    s_shader_ready = true;
    return true;
}

static void hq_shader_exit(void) {
    if (!s_shader_ready) return;
    shaderProgramFree(&s_shader_prog);
    if (s_vshader_dvlb) {
        DVLB_Free(s_vshader_dvlb);
        s_vshader_dvlb = NULL;
    }
    s_uloc_proj = -1;
    s_uloc_model = -1;
    s_shader_ready = false;
}

static void draw_model_transformed(
    const ObjModel* model,
    const C3D_Mtx* view_mtx,
    float tx, float ty, float tz,
    float rx_deg, float ry_deg, float rz_deg,
    float sx, float sy, float sz
) {
    if (!s_shader_ready || !model || !model->valid || model->vertex_count == 0) return;

    C3D_Mtx m;
    Mtx_Identity(&m);
    Mtx_Translate(&m, tx, ty, tz, true);

    float deg2rad = 3.14159265f / 180.0f;
    if (ry_deg != 0.0f) Mtx_RotateY(&m, ry_deg * deg2rad, true);
    if (rx_deg != 0.0f) Mtx_RotateX(&m, rx_deg * deg2rad, true);
    if (rz_deg != 0.0f) Mtx_RotateZ(&m, rz_deg * deg2rad, true);
    if (sx != 1.0f || sy != 1.0f || sz != 1.0f) Mtx_Scale(&m, sx, sy, sz);

    C3D_Mtx mv;
    Mtx_Multiply(&mv, view_mtx, &m);

    if (s_uloc_model >= 0) {
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, s_uloc_model, &mv);
    }

    C3D_SetBufInfo((C3D_BufInfo*)&model->buf_info);
    C3D_DrawArrays(GPU_TRIANGLES, 0, (int)model->vertex_count);
}

static void draw_hq_zones_and_architecture(const HqGfxContext* ctx, const HqGfxState* state, const C3D_Mtx* view) {
    /* Aussenwaende des HQ-Raums */
    draw_model_transformed(&s_wall_mesh, view,  0.0f, 0.0f, -13.5f, 0.0f,  0.0f, 0.0f, 27.0f, 1.0f, 0.6f);
    draw_model_transformed(&s_wall_mesh, view,  0.0f, 0.0f,  13.5f, 0.0f,  0.0f, 0.0f, 27.0f, 1.0f, 0.6f);
    draw_model_transformed(&s_wall_mesh, view, -13.5f, 0.0f,  0.0f, 0.0f, 90.0f, 0.0f, 27.0f, 1.0f, 0.6f);
    draw_model_transformed(&s_wall_mesh, view,  13.5f, 0.0f,  0.0f, 0.0f, 90.0f, 0.0f, 27.0f, 1.0f, 0.6f);

    /* Trennwand zwischen Pappziel-Stand (links) und Figuren-Stand (rechts) */
    draw_model_transformed(&s_divider_mesh, view, 0.0f, 0.0f, -5.5f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);

    /* Bodenfelder fuer die 4 Zonen (aktive Zone leicht angehoben) */
    float hub_y    = (state->selected_zone == 0) ? 0.04f : 0.0f;
    float range1_y = (state->selected_zone == 1) ? 0.04f : 0.0f;
    float range2_y = (state->selected_zone == 2) ? 0.04f : 0.0f;
    float skills_y = (state->selected_zone == 3) ? 0.04f : 0.0f;

    draw_model_transformed(&s_zone_pad_mesh, view,  0.0f, hub_y,    6.5f, 0.0f, 0.0f, 0.0f, 1.2f, 1.0f, 1.2f);
    draw_model_transformed(&s_zone_pad_mesh, view, -5.5f, range1_y, 1.5f, 0.0f, 0.0f, 0.0f, 1.3f, 1.0f, 1.4f);
    draw_model_transformed(&s_zone_pad_mesh, view,  5.5f, range2_y, 1.5f, 0.0f, 0.0f, 0.0f, 1.3f, 1.0f, 1.4f);
    draw_model_transformed(&s_zone_pad_mesh, view,  3.5f, skills_y, 4.5f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);

    /* Faehigkeiten-Station: 3 Saeulen fuer HP, Ausdauer und Kampf */
    float hp_scale     = 0.35f + 0.18f * (float)(state->skill_health_lvl  > 0 ? state->skill_health_lvl  : 1);
    float stam_scale   = 0.35f + 0.18f * (float)(state->skill_stamina_lvl > 0 ? state->skill_stamina_lvl : 1);
    float combat_scale = 0.35f + 0.18f * (float)(state->skill_combat_lvl  > 0 ? state->skill_combat_lvl  : 1);

    draw_model_transformed(&s_skill_pillar_mesh, view, 2.6f, 0.0f, 3.6f, 0.0f, 0.0f, 0.0f, 0.7f, hp_scale,     0.7f);
    draw_model_transformed(&s_skill_pillar_mesh, view, 3.5f, 0.0f, 3.6f, 0.0f, 0.0f, 0.0f, 0.7f, stam_scale,   0.7f);
    draw_model_transformed(&s_skill_pillar_mesh, view, 4.4f, 0.0f, 3.6f, 0.0f, 0.0f, 0.0f, 0.7f, combat_scale, 0.7f);

    /* Waffenstaender in der HQ-Zentrale */
    draw_model_transformed(&ctx->weapon_rack, view, -3.2f, 0.0f, 4.5f, 0.0f, 25.0f, 0.0f, 1.0f, 1.0f, 1.0f);
}

bool hq_gfx_init(HqGfxContext* ctx, C3D_RenderTarget* top_screen) {
    if (!ctx || !top_screen) return false;
    memset(ctx, 0, sizeof(*ctx));
    ctx->target_top = top_screen;

    obj_loader_init_system();
    hq_shader_init();

    build_procedural_hq_room(&ctx->room_mesh);
    build_tracer_mesh(&ctx->tracer_beam);
    build_hq_environment_meshes();

    if (!obj_load(&ctx->target_board, "romfs:/models/target_board.obj", 0.82f, 0.76f, 0.62f, 1.0f) &&
        !obj_load(&ctx->target_board, "romfs:/Zieltafel.obj", 0.82f, 0.76f, 0.62f, 1.0f)) {
        obj_build_fallback_target(&ctx->target_board, 0.85f, 0.80f, 0.68f);
    }

    if (!obj_load(&ctx->training_dummy, "romfs:/models/training_dummy.obj", 0.72f, 0.56f, 0.42f, 1.0f) &&
        !obj_load(&ctx->training_dummy, "romfs:/Dummy.obj", 0.72f, 0.56f, 0.42f, 1.0f)) {
        obj_build_fallback_human(&ctx->training_dummy, 0.75f, 0.58f, 0.44f);
    }

    if (!obj_load(&ctx->weapon_rack, "romfs:/models/weapon_rack.obj", 0.48f, 0.34f, 0.22f, 1.0f) &&
        !obj_load(&ctx->weapon_rack, "romfs:/waffenstaender.obj", 0.48f, 0.34f, 0.22f, 1.0f) &&
        !obj_load(&ctx->weapon_rack, "romfs:/Waffenständer.obj", 0.48f, 0.34f, 0.22f, 1.0f)) {
        obj_build_fallback_box(&ctx->weapon_rack, 2.2f, 1.4f, 0.7f, 0.48f, 0.34f, 0.22f);
    }

    const char* wep_paths[HQ_WEP_COUNT][3] = {
        { "romfs:/models/knife.obj",    "romfs:/knife.obj",       "romfs:/messer.obj" },
        { "romfs:/models/spear.obj",    "romfs:/spear.obj",       "romfs:/Speer.obj" },
        { "romfs:/models/bow.obj",      "romfs:/bow.obj",         "romfs:/Bogen.obj" },
        { "romfs:/models/pistol.obj",   "romfs:/pistol.obj",      "romfs:/pistole.obj" },
        { "romfs:/models/rifle.obj",    "romfs:/rifle.obj",       "romfs:/Sturmgewehr.obj" },
        { "romfs:/models/grenade.obj",  "romfs:/grenade.obj",     "romfs:/Granate.obj" }
    };

    const float wep_colors[HQ_WEP_COUNT][3] = {
        { 0.78f, 0.80f, 0.84f },
        { 0.65f, 0.48f, 0.30f },
        { 0.55f, 0.36f, 0.20f },
        { 0.32f, 0.34f, 0.38f },
        { 0.24f, 0.27f, 0.25f },
        { 0.35f, 0.46f, 0.28f }
    };

    for (int i = 0; i < HQ_WEP_COUNT; i++) {
        bool ok = false;
        for (int p = 0; p < 3 && !ok; p++) {
            ok = obj_load(&ctx->weapons[i], wep_paths[i][p],
                          wep_colors[i][0], wep_colors[i][1], wep_colors[i][2], 0.5f);
        }
        if (!ok) {
            obj_build_fallback_box(&ctx->weapons[i], 0.18f, 0.18f, 0.90f,
                                   wep_colors[i][0], wep_colors[i][1], wep_colors[i][2]);
        }
    }

    ctx->initialized = true;
    return true;
}

void hq_gfx_update(HqGfxContext* ctx, HqGfxState* state, float dt) {
    if (!ctx || !ctx->initialized || !state) return;

    for (int i = 0; i < 3; i++) {
        if (state->dummy_tilt_deg[i] > 0.0f) {
            state->dummy_tilt_deg[i] -= 32.0f * dt;
            if (state->dummy_tilt_deg[i] < 0.0f) {
                state->dummy_tilt_deg[i] = 0.0f;
            }
        }
        if (state->target_hit_flash[i] > 0.0f) {
            state->target_hit_flash[i] -= 2.5f * dt;
            if (state->target_hit_flash[i] < 0.0f) {
                state->target_hit_flash[i] = 0.0f;
            }
        }
    }

    if (state->shot_tracer_timer > 0.0f) {
        state->shot_tracer_timer -= dt;
        if (state->shot_tracer_timer < 0.0f) {
            state->shot_tracer_timer = 0.0f;
        }
    }
}

void hq_gfx_render(HqGfxContext* ctx, const HqGfxState* state, float iod) {
    if (!ctx || !ctx->initialized || !state || !ctx->target_top) return;

    C3D_FrameBufClear(&ctx->target_top->frameBuf, C3D_CLEAR_COLOR | C3D_CLEAR_DEPTH, 0x161B22FF, 0);
    C3D_FrameDrawOn(ctx->target_top);

    if (!s_shader_ready) return;

    C3D_BindProgram(&s_shader_prog);

    float deg2rad = 3.14159265f / 180.0f;
    Mtx_PerspTilt(&s_proj_mtx, 60.0f * deg2rad, 400.0f / 240.0f, 0.1f, 120.0f, false);

    if (s_uloc_proj >= 0) {
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, s_uloc_proj, &s_proj_mtx);
    }

    float lx = sinf(state->cam_yaw * deg2rad) * cosf(state->cam_pitch * deg2rad);
    float ly = sinf(state->cam_pitch * deg2rad);
    float lz = -cosf(state->cam_yaw * deg2rad) * cosf(state->cam_pitch * deg2rad);

    C3D_FVec eye = FVec3_New(state->cam_x + iod * 0.15f, state->cam_y, state->cam_z);
    C3D_FVec target = FVec3_New(state->cam_x + lx, state->cam_y + ly, state->cam_z + lz);
    C3D_FVec up = FVec3_New(0.0f, 1.0f, 0.0f);

    C3D_Mtx view;
    Mtx_LookAt(&view, eye, target, up, false);

    draw_model_transformed(&ctx->room_mesh, &view, 0.0f, -0.2f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
    draw_hq_zones_and_architecture(ctx, state, &view);

    float target_x[3] = { -7.5f, -5.5f, -3.5f };
    for (int i = 0; i < 3; i++) {
        float lift = (state->target_hit_flash[i] > 0.0f) ? 0.08f : 0.0f;
        draw_model_transformed(&ctx->target_board, &view, target_x[i], lift, -8.5f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
    }

    float dummy_x[3] = { 3.5f, 5.5f, 7.5f };
    for (int i = 0; i < 3; i++) {
        draw_model_transformed(&ctx->training_dummy, &view, dummy_x[i], 0.0f, -8.5f,
                               -state->dummy_tilt_deg[i], 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
    }

    int w_idx = (int)state->active_weapon;
    if (w_idx < 0 || w_idx >= HQ_WEP_COUNT) w_idx = 0;
    draw_model_transformed(&ctx->weapons[w_idx], &view,
                           state->cam_x + lx * 1.1f + 0.28f,
                           state->cam_y + ly * 1.1f - 0.28f,
                           state->cam_z + lz * 1.1f,
                           -state->cam_pitch, -state->cam_yaw, 0.0f, 0.45f, 0.45f, 0.45f);

    if (state->shot_tracer_timer > 0.0f) {
        float mx = (state->shot_start[0] + state->shot_end[0]) * 0.5f;
        float my = (state->shot_start[1] + state->shot_end[1]) * 0.5f;
        float mz = (state->shot_start[2] + state->shot_end[2]) * 0.5f;
        float dx = state->shot_end[0] - state->shot_start[0];
        float dy = state->shot_end[1] - state->shot_start[1];
        float dz = state->shot_end[2] - state->shot_start[2];
        float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dist < 0.05f) dist = 0.05f;
        float yaw_deg = atan2f(dx, dz) * (180.0f / 3.14159265f);
        draw_model_transformed(&ctx->tracer_beam, &view, mx, my, mz, 0.0f, yaw_deg, 0.0f, 1.0f, 1.0f, dist);
    }
}

void hq_gfx_exit(HqGfxContext* ctx) {
    if (!ctx) return;
    destroy_hq_environment_meshes();
    obj_free(&ctx->room_mesh);
    obj_free(&ctx->target_board);
    obj_free(&ctx->training_dummy);
    obj_free(&ctx->weapon_rack);
    for (int i = 0; i < HQ_WEP_COUNT; i++) {
        obj_free(&ctx->weapons[i]);
    }
    obj_free(&ctx->tracer_beam);
    hq_shader_exit();
    ctx->initialized = false;
    obj_loader_exit_system();
}
