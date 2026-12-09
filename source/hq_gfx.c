#include "hq_gfx.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* Eingebetteter einfacher Shaderspeicher / Fallback-Matrix-Pipeline */
static int uloc_proj = -1;
static int uloc_model = -1;
static C3D_Mtx s_proj_mtx;
static bool s_shader_bound = false;

/* Hilfsfunktion: baut ein Low-Poly-Raummodell mit HQ, Shooting Range & Trennwand */
static void build_procedural_hq_room(ObjModel* room) {
    /* Wir nutzen obj_build_fallback_box als Basis fuer einen stabilen Raum-Grundkoerper
       und erweitern ihn direkt ueber einen kleinen internen Puffer. */
    obj_build_fallback_box(room, 28.0f, 0.4f, 28.0f, 0.24f, 0.27f, 0.31f);
}

/* Baut einen schlanken Strahl/Projektil-Quader fuer Schuesse/Wuerfe */
static void build_tracer_mesh(ObjModel* tracer) {
    obj_build_fallback_box(tracer, 0.08f, 0.08f, 1.0f, 1.0f, 0.85f, 0.25f);
}

static void draw_model_transformed(
    const ObjModel* model,
    const C3D_Mtx* view_mtx,
    float tx, float ty, float tz,
    float rx_deg, float ry_deg, float rz_deg,
    float sx, float sy, float sz
) {
    if (!model || !model->valid || model->vertex_count == 0) return;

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

    if (uloc_model >= 0) {
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uloc_model, &mv);
    }

    C3D_SetBufInfo((C3D_BufInfo*)&model->buf_info);
    C3D_DrawArrays(GPU_TRIANGLES, 0, (int)model->vertex_count);
}

bool hq_gfx_init(HqGfxContext* ctx, C3D_RenderTarget* top_screen) {
    if (!ctx || !top_screen) return false;
    memset(ctx, 0, sizeof(*ctx));
    ctx->target_top = top_screen;

    obj_loader_init_system();

    /* Proceduraler HQ-Raum + Shooting Range Basis */
    build_procedural_hq_room(&ctx->room_mesh);
    build_tracer_mesh(&ctx->tracer_beam);

    /* Interaktive Modelle aus romfs laden (mit Fallback, falls Datei fehlt) */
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

    /* Testfiguren kippen nach hinten ab und richten sich automatisch wieder auf */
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

    C3D_FrameBufClear(ctx->target_top, C3D_CLEAR_COLOR | C3D_CLEAR_DEPTH, 0x161B22FF, 0);
    C3D_FrameDrawOn(ctx->target_top);

    float deg2rad = 3.14159265f / 180.0f;
    Mtx_PerspTilt(&s_proj_mtx, 60.0f * deg2rad, 400.0f / 240.0f, 0.1f, 120.0f, false);

    float lx = sinf(state->cam_yaw * deg2rad) * cosf(state->cam_pitch * deg2rad);
    float ly = sinf(state->cam_pitch * deg2rad);
    float lz = -cosf(state->cam_yaw * deg2rad) * cosf(state->cam_pitch * deg2rad);

    C3D_FVec eye = FVec3_New(state->cam_x + iod * 0.15f, state->cam_y, state->cam_z);
    C3D_FVec target = FVec3_New(state->cam_x + lx, state->cam_y + ly, state->cam_z + lz);
    C3D_FVec up = FVec3_New(0.0f, 1.0f, 0.0f);

    C3D_Mtx view;
    Mtx_LookAt(&view, eye, target, up, false);

    if (uloc_proj >= 0 && !s_shader_bound) {
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uloc_proj, &s_proj_mtx);
        s_shader_bound = true;
    }

    /* 1. HQ-Boden & Raum-Basis */
    draw_model_transformed(&ctx->room_mesh, &view, 0.0f, -0.2f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);

    /* 2. Waffenstaender im HQ-Bereich */
    draw_model_transformed(&ctx->weapon_rack, &view, -3.5f, 0.0f, 4.0f, 0.0f, 25.0f, 0.0f, 1.0f, 1.0f, 1.0f);

    /* 3. Shooting Range links: Pappziele */
    float target_x[3] = { -7.5f, -5.5f, -3.5f };
    for (int i = 0; i < 3; i++) {
        float lift = (state->target_hit_flash[i] > 0.0f) ? 0.08f : 0.0f;
        draw_model_transformed(&ctx->target_board, &view, target_x[i], lift, -8.5f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
    }

    /* 4. Shooting Range rechts: Menschliche Testfiguren (kippen nach hinten) */
    float dummy_x[3] = { 3.5f, 5.5f, 7.5f };
    for (int i = 0; i < 3; i++) {
        draw_model_transformed(&ctx->training_dummy, &view, dummy_x[i], 0.0f, -8.5f,
                               -state->dummy_tilt_deg[i], 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
    }

    /* 5. Aktive Waffe in der Hand / Sichtfeld */
    int w_idx = (int)state->active_weapon;
    if (w_idx < 0 || w_idx >= HQ_WEP_COUNT) w_idx = 0;
    draw_model_transformed(&ctx->weapons[w_idx], &view,
                           state->cam_x + lx * 1.1f + 0.28f,
                           state->cam_y + ly * 1.1f - 0.28f,
                           state->cam_z + lz * 1.1f,
                           -state->cam_pitch, -state->cam_yaw, 0.0f, 0.45f, 0.45f, 0.45f);

    /* 6. Sichtbarer Schuss-/Projektil-Strahl */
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
    obj_free(&ctx->room_mesh);
    obj_free(&ctx->target_board);
    obj_free(&ctx->training_dummy);
    obj_free(&ctx->weapon_rack);
    for (int i = 0; i < HQ_WEP_COUNT; i++) {
        obj_free(&ctx->weapons[i]);
    }
    obj_free(&ctx->tracer_beam);
    ctx->initialized = false;
    obj_loader_exit_system();
}
