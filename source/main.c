#include <3ds.h>
#include <stdio.h>
#include <stdbool.h>
#include "hq.h"

typedef enum {
    SCREEN_HQ = 0,
    SCREEN_UPGRADES,
    SCREEN_OTHER_MODES,
    MODE_SURVIVAL_SIM,
    MODE_WAVES_SIM
} AppState;

static void print_hq_hud(const Headquarters *hq, HqVec3 pos, HqInteractType near, AppState state) {
    consoleClear();
    printf("=== TRIBUTE VON PANEM (2DS) ===\n\n");
    printf("Pos: (%.1f, %.1f)\n", pos.x, pos.z);
    printf("Skillpunkte: %d\n", hq->skills.upgrade_points);
    printf("Survival-Save aktiv: %s\n\n", hq->has_active_survival_save ? "Ja" : "Nein");

    printf("Steuerkreuz: Bewegen\n");
    printf("A: Interagieren | X: +1 Skillpunkt\n");
    printf("SELECT: Tod simulieren | START: Exit\n\n");

    if (state == SCREEN_HQ) {
        switch (near) {
            case HQ_INTERACT_WEAPON_TEST:
                printf(">> [A] Waffentest-Bereich <<\n");
                break;
            case HQ_INTERACT_UPGRADES:
                printf(">> [A] Faehigkeiten-Station <<\n");
                break;
            case HQ_INTERACT_DOOR_SURVIVAL:
                printf(">> [A] Survival-Modus starten <<\n");
                break;
            case HQ_INTERACT_DOOR_OTHER_MODES:
                printf(">> [A] Andere Modi oeffnen <<\n");
                break;
            default:
                printf("Im Hauptquartier (kein Punkt in Reichweite)\n");
                break;
        }
    } else if (state == SCREEN_UPGRADES) {
        printf("--- FAEHIGKEITEN ---\n");
        printf("[A] Ausdauer:  Lv.%d\n", hq->skills.stamina_lvl);
        printf("Verfuegbare Punkte: %d\n", hq->skills.upgrade_points);
        printf("[B] Zurueck ins HQ\n");
    } else if (state == SCREEN_OTHER_MODES) {
        printf("--- ANDERE MODI ---\n");
        printf("[A] %s\n", hq_mode_name(HQ_MODE_WAVES));
        printf("[B] Zurueck ins HQ\n");
    } else if (state == MODE_SURVIVAL_SIM) {
        printf("--- SURVIVAL-MODUS AKTIV ---\n");
        printf("[SELECT] Sterben -> Zurueck ins HQ\n");
        printf("[B] Runde verlassen -> Zurueck ins HQ\n");
    } else if (state == MODE_WAVES_SIM) {
        printf("--- %s AKTIV ---\n", hq_mode_name(HQ_MODE_WAVES));
        printf("[SELECT] Sterben -> Zurueck ins HQ\n");
        printf("[B] Modus verlassen -> Zurueck ins HQ\n");
    }
}

int main(void) {
    gfxInitDefault();
    consoleInit(GFX_BOTTOM, NULL);

    Headquarters hq;
    HqVec3 player_pos;
    float player_yaw = 0.0f;
    AppState state = SCREEN_HQ;

    hq_init(&hq);
    hq_spawn_player(&hq, HQ_SPAWN_DEFAULT, &player_pos, &player_yaw);

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        u32 kHeld = hidKeysHeld();

        if (kDown & KEY_START) {
            break;
        }

        // Kleiner Test-Button auf X, um Skillpunkte zum Ausprobieren zu geben
        if (kDown & KEY_X) {
            hq.skills.upgrade_points++;
        }

        if (state == SCREEN_HQ) {
            float speed = 0.25f;
            if (kHeld & KEY_DUP)    player_pos.z -= speed;
            if (kHeld & KEY_DDOWN)  player_pos.z += speed;
            if (kHeld & KEY_DLEFT)  player_pos.x -= speed;
            if (kHeld & KEY_DRIGHT) player_pos.x += speed;

            HqInteractType near = hq_check_nearby(&hq, player_pos);

            if (kDown & KEY_A) {
                if (near == HQ_INTERACT_WEAPON_TEST) {
                    // Platzhalter fuer Waffentest-Logik
                } else if (near == HQ_INTERACT_UPGRADES) {
                    state = SCREEN_UPGRADES;
                } else if (near == HQ_INTERACT_DOOR_SURVIVAL) {
                    state = MODE_SURVIVAL_SIM;
                } else if (near == HQ_INTERACT_DOOR_OTHER_MODES) {
                    state = SCREEN_OTHER_MODES;
                }
            }
        } else if (state == SCREEN_UPGRADES) {
            if (kDown & KEY_A) {
                hq_try_upgrade_skill(&hq.skills, 0);
            }
            if (kDown & KEY_B) {
                state = SCREEN_HQ;
            }
        } else if (state == SCREEN_OTHER_MODES) {
            if (kDown & KEY_A) {
                state = MODE_WAVES_SIM;
            }
            if (kDown & KEY_B) {
                state = SCREEN_HQ;
            }
        } else if (state == MODE_SURVIVAL_SIM || state == MODE_WAVES_SIM) {
            if (kDown & KEY_SELECT) {
                state = SCREEN_HQ;
                hq_spawn_player(&hq, HQ_SPAWN_AFTER_DEATH, &player_pos, &player_yaw);
            } else if (kDown & KEY_B) {
                state = SCREEN_HQ;
                hq_spawn_player(&hq, HQ_SPAWN_FROM_MODE, &player_pos, &player_yaw);
            }
        }

        HqInteractType near_now = hq_check_nearby(&hq, player_pos);
        print_hq_hud(&hq, player_pos, near_now, state);

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    (void)player_yaw;
    gfxExit();
    return 0;
}
