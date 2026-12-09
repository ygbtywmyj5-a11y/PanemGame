#include <3ds.h>
#include <stdbool.h>
#include <stdio.h>
#include "hq.h"

static const char *zone_label(HQZone z) {
    switch (z) {
        case HQ_ZONE_HUB:           return "HQ-Zentrale";
        case HQ_ZONE_RANGE_TARGETS: return "Schiessstand: Pappziele";
        case HQ_ZONE_RANGE_DUMMIES: return "Schiessstand: Figuren";
        case HQ_ZONE_SKILLS:        return "Faehigkeiten-Station";
        default:                    return "Unbekannt";
    }
}

static void render_hud(const HQState *hq) {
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

    printf("\nSkills: [HP:%d] [Ausd:%d] [Kampf:%d]\n",
           hq->stats.skill_levels[SKILL_HEALTH],
           hq->stats.skill_levels[SKILL_STAMINA],
           hq->stats.skill_levels[SKILL_COMBAT]);

    printf("\nStatus: %s\n", hq->status_line);
    printf("--------------------------------\n");
    printf("A: Aktion/Schuss | X: Nachladen\n");
    printf("Y: Waffe+ | B: Zone wechseln\n");
    printf("D-Pad L/R: Dist | U/D: Skill/Test\n");
    printf("SELECT: +1 SP | START: Beenden\n");
}

int main(void) {
    gfxInitDefault();
    consoleInit(GFX_BOTTOM, NULL);

    HQState hq;
    hq_init(&hq, HQ_SPAWN_DEFAULT);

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
                hq_fire_weapon(&hq);
            }
        }

        if (kDown & KEY_X) {
            hq_reload_weapon(&hq);
        }

        if (kDown & KEY_SELECT) {
            hq_grant_test_skill_points(&hq, 1);
        }

        render_hud(&hq);

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    gfxExit();
    return 0;
}
