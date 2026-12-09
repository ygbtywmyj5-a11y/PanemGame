#ifndef HQ_GFX_H
#define HQ_GFX_H

#include <stdbool.h>
#include <citro3d.h>
#include "obj_loader.h"

typedef enum {
    HQ_WEP_KNIFE = 0,
    HQ_WEP_SPEAR,
    HQ_WEP_BOW,
    HQ_WEP_PISTOL,
    HQ_WEP_RIFLE,
    HQ_WEP_GRENADE,
    HQ_WEP_COUNT
} HqWeaponId;

typedef struct {
    float cam_x, cam_y, cam_z;
    float cam_yaw, cam_pitch;
    HqWeaponId active_weapon;
    int selected_zone;         /* 0 = HQ-Zentrum, 1 = Pappziel-Bahn, 2 = Figuren-Bahn, 3 = Skill-Station */
    float dummy_tilt_deg[3];   /* Kippwinkel nach hinten fuer Testfiguren */
    float target_hit_flash[3]; /* Treffer-Feedback fuer Pappziele */
    float shot_tracer_timer;   /* Sichtbare Schuss-/Projektil-Linie */
    float shot_start[3];
    float shot_end[3];
    int skill_health_lvl;
    int skill_stamina_lvl;
    int skill_combat_lvl;
} HqGfxState;

typedef struct {
    C3D_RenderTarget* target_top;
    ObjModel room_mesh;
    ObjModel target_board;
    ObjModel training_dummy;
    ObjModel weapon_rack;
    ObjModel weapons[HQ_WEP_COUNT];
    ObjModel tracer_beam;
    bool initialized;
} HqGfxContext;

bool hq_gfx_init(HqGfxContext* ctx, C3D_RenderTarget* top_screen);
void hq_gfx_update(HqGfxContext* ctx, HqGfxState* state, float dt);
void hq_gfx_render(HqGfxContext* ctx, const HqGfxState* state, float iod);
void hq_gfx_exit(HqGfxContext* ctx);

#endif
