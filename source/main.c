#include <3ds.h>
#include <citro3d.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "hq.h"
#include "hq_gfx.h"

static const char *zone_label(HQZone z) {
    switch (z) {
        case HQ_ZONE_HUB:           return "HQ-Zentrale";
        case HQ_ZONE_RANGE_TARGETS: return "Schiessstand: Pappziele";
        case HQ_ZONE_RANGE_DUMMIES: return "Schiessstand: Figuren";
        case HQ_ZONE_SKILLS:        return "Faehigkeiten-Station";
        default:                    return "Unbekannt";
    }
}

static float clamp_range_cam_z(float aim_distance) {
    /* Mapping von Zielentfernung (~5m..35m) auf Kameraposition im Stand */
    float z = 5.5f - ((aim_distance - 5.0f) * 0.14f);
    if (z < 0.2f) z = 0.2f;
    if (z > 5.8f) z = 5.8f;
    return z;
}

static void sync_gfx_from_hq(const HQState *hq, HqGfxState *gfx, int hit_slot, bool fired_shot) {
    gfx->active_weapon = (HqWeaponId)((int)hq->current_weapon % HQ_WEP_COUNT);
    gfx->selected_zone = (int)hq->active_zone;
    gfx->skill_health_lvl = hq->stats.skill_levels[SKILL_HEALTH];
    gfx->skill_stamina_lvl = hq->stats.skill_levels[SKILL_STAMINA];
    gfx->skill_combat_lvl = hq->stats.skill_levels[SKILL_COMBAT];

    switch (hq->active_zone) {
        case HQ_ZONE_RANGE_TARGETS:
            gfx->cam_x = -5.5f;
            gfx->cam_y = 1.65f;
            gfx->cam_z = clamp_range_cam_z(hq->aim_distance);
            gfx->cam_yaw = 0.0f;
            gfx->cam_pitch = -4.0f;
            break;
        case HQ_ZONE_RANGE_DUMMIES:
            gfx->cam_x = 5.5f;
            gfx->cam_y = 1.65f;
            gfx->cam_z = clamp_range_cam_z(hq->aim_distance);
            gfx->cam_yaw = 0.0f;
            gfx->cam_pitch = -4.0f;
            break;
        case HQ_ZONE_SKILLS:
            gfx->cam_x = 2.5f;
            gfx->cam_y = 1.75f;
            gfx->cam_z = 5.5f;
            gfx->cam_yaw = 22.0f;
            gfx->cam_pitch = -6.0f;
            break;
        case HQ_ZONE_HUB:
        default:
            gfx->cam_x = 0.0f;
            gfx->cam_y = 1.85f;
            gfx->cam_z = 8.2f;
            gfx->cam_yaw = 0.0f;
            gfx->cam_pitch = -8.0f;
            break;
    }

    if (fired_shot) {
        int idx = hit_slot % 3;
        if (idx < 0) idx = 0;

        const WeaponSpec *w = hq_get_weapon_spec(hq->current_weapon);
        bool is_melee = (w && w->max_range <= 3);

        gfx->shot_tracer_timer = is_melee ? 0.10f : 0.18f;
        gfx->shot_start[0] = gfx->cam_x + 0.25f;
        gfx->shot_start[1] = gfx->cam_y - 0.20f;
        gfx->shot_start[2] = gfx->cam_z - 0.8f;

        if (hq->active_zone == HQ_ZONE_RANGE_DUMMIES) {
            float dummy_x[3] = { 3.5f, 5.5f, 7.5f };
            gfx->shot_end[0] = dummy_x[idx];
            gfx->shot_end[1] = 1.25f;
            gfx->shot_end[2] = -8.5f;
            if (hq->dummy_knockdowns > 0 || hq->last_damage_dealt > 0) {
                gfx->dummy_tilt_deg[idx] = 68.0f;
            }
        } else if (hq->active_zone == HQ_ZONE_RANGE_TARGETS) {
            float target_x[3] = { -7.5f, -5.5f, -3.5f };
            gfx->shot_end[0] = target_x[idx];
            gfx->shot_end[1] = 1.45f;
            gfx->shot_end[2] = -8.5f;
            gfx->target_hit_flash[idx] = 1.0f;
        } else {
            float deg2rad = 3.14159265f / 180.0f;
            float reach = is_melee ? 1.8f : 10.0f;
            gfx->shot_end[0] = gfx->cam_x + sinf(gfx->cam_yaw * deg2rad) * reach;
            gfx->shot_end[1] = gfx->cam_y + sinf(gfx->cam_pitch * deg2rad) * reach;
            gfx->shot_end[2] = gfx->cam_z - cosf(gfx->cam_yaw * deg2rad) * reach;
        }
    }
}

static void render_hud(const HQState *hq, const HqGfxContext *gfx) {
    consoleClear();
    printf("=== PANEM HQ (2DS HOMEBREW) ===\n");
    printf("Zone: %s\n", zone_label(hq->active_zone));
    printf("HP: %d/%d | Ausd: %.0f/%.0f | SP: %d\n",
           hq->stats.hp, hq->stats.max_hp,
           hq->stats.stamina, hq->stats.max_stamina,
           hq->stats.skill_points);
    printf("Werte: DMG x%.2f | Praez +%.0f%%\n",
           hq->stats.damage_mult, hq->stats.precision_bonus * 100.0f);

    const WeaponSpec *w = hq_get_weapon_spec(hq->current_weapon);
    printf("\nWaffe: %s | Distanz: %.0fm\n", w->name, hq->aim_distance);
    if (w->mag_size > 0) {
        printf("Mag: %d/%d | Reserve: %d | %s\n",
               hq->mag_ammo[hq->current_weapon], w->mag_size,
               hq->reserve_ammo[hq->current_weapon],
               hq->is_reloading ? "LAEDT..." : "BEREIT");
    } else {
        printf("Munition: Unbegrenzt | %s\n",
               hq->weapon_cooldown_timer > 0.0f ? "COOLDOWN" : "BEREIT");
    }

    printf("Punkte: %d | Figuren gekippt: %d\n",
           hq->range_score, hq->dummy_knockdowns);
    printf("3D-GFX: %s\n", (gfx && gfx->initialized) ? "AKTIV" : "AUS");

    printf("\nSkills: [HP:%d] [Ausd:%d] [Kampf:%d]\n",
           hq->stats.skill_levels[SKILL_HEALTH],
           hq->stats.skill_levels[SKILL_STAMINA],
           hq->stats.skill_levels[SKILL_COMBAT]);

    printf("\nStatus: %s\n", hq->status_line);
    printf("--------------------------------\n");
    printf("A: Schuss/Ausd+ | X: Nachladen\n");
    printf("Y: Waffe+ | B: Zone wechseln\n");
    printf("D-Pad L/R: Dist | U/D: HP/Kampf\n");
    printf("SELECT: +1 SP | START: Beenden\n");
}

int main(void) {
    gfxInitDefault();
    consoleInit(GFX_BOTTOM, NULL);
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);

    C3D_RenderTarget *top_target = C3D_RenderTargetCreate(
        240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8
    );
    C3D_RenderTargetSetOutput(top_target, GFX_TOP, GFX_LEFT, GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO));

    HQState hq;
    hq_init(&hq, HQ_SPAWN_DEFAULT);

    HqGfxState gfx_state;
    memset(&gfx_state, 0, sizeof(gfx_state));

    HqGfxContext gfx_ctx;
    hq_gfx_init(&gfx_ctx, top_target);
    sync_gfx_from_hq(&hq, &gfx_state, 0, false);

    int shot_cycle = 0;
    u64 last_ticks = svcGetSystemTick();

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();

        if (kDown & KEY_START) {
            break;
        }

        u64 now_ticks = svcGetSystemTick();
        float dt = (float)(now_ticks - last_ticks) / (float)SYSCLOCK_ARM11;
        last_ticks = now_ticks;
        if (dt > 0.1f) {
            dt = 0.1f;
        }

        hq_update(&hq, dt);
        hq_gfx_update(&gfx_ctx, &gfx_state, dt);

        bool fired = false;

        if (kDown & KEY_B) {
            HQZone next = (HQZone)((hq.active_zone + 1) % 4);
            hq_set_zone(&hq, next);
        }

        if (kDown & KEY_Y) {
            WeaponId next_w = (WeaponId)((hq.current_weapon + 1) % WEAPON_COUNT);
            hq_select_weapon(&hq, next_w);
        }

        if (kDown & KEY_DLEFT) {
            hq_adjust_aim_distance(&hq, -2.0f);
        }
        if (kDown & KEY_DRIGHT) {
            hq_adjust_aim_distance(&hq, 2.0f);
        }

        if (kDown & KEY_DUP) {
            if (hq.active_zone == HQ_ZONE_SKILLS) {
                hq_upgrade_skill(&hq, SKILL_HEALTH);
            } else {
                hq_adjust_aim_distance(&hq, 4.0f);
            }
        }
        if (kDown & KEY_DDOWN) {
            if (hq.active_zone == HQ_ZONE_SKILLS) {
                hq_upgrade_skill(&hq, SKILL_COMBAT);
            } else {
                hq_adjust_aim_distance(&hq, -4.0f);
            }
        }

        if (kDown & KEY_A) {
            if (hq.active_zone == HQ_ZONE_SKILLS) {
                hq_upgrade_skill(&hq, SKILL_STAMINA);
            } else {
                int prev_score = hq.range_score;
                int prev_knockdowns = hq.dummy_knockdowns;
                int prev_mag = hq.mag_ammo[hq.current_weapon];
                float prev_cd = hq.weapon_cooldown_timer;

                bool action_ok = hq_fire_weapon(&hq);
                bool state_changed =
                    (hq.range_score != prev_score) ||
                    (hq.dummy_knockdowns != prev_knockdowns) ||
                    (hq.mag_ammo[hq.current_weapon] != prev_mag) ||
                    (hq.weapon_cooldown_timer != prev_cd);

                if (action_ok || state_changed) {
                    fired = true;
                    shot_cycle = (shot_cycle + 1) % 3;
                }
            }
        }

        if (kDown & KEY_X) {
            hq_reload_weapon(&hq);
        }

        if (kDown & KEY_SELECT) {
            hq_grant_test_skill_points(&hq, 1);
        }

        sync_gfx_from_hq(&hq, &gfx_state, shot_cycle, fired);
        render_hud(&hq, &gfx_ctx);

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        hq_gfx_render(&gfx_ctx, &gfx_state, 0.0f);
        C3D_FrameEnd(0);

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    hq_gfx_exit(&gfx_ctx);
    C3D_RenderTargetDelete(top_target);
    C3D_Fini();
    gfxExit();
    return 0;
}
