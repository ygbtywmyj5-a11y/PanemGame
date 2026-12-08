#include <stdio.h>
#include <stdbool.h>
#include "hq.h"

typedef enum {
    STATE_HQ = 0,
    STATE_SURVIVAL,
    STATE_WAVES
} GameState;

int main(void) {
    Headquarters hq;
    HqVec3 player_pos;
    float player_yaw = 0.0f;
    GameState state = STATE_HQ;

    hq_init(&hq);
    hq_spawn_player(&hq, HQ_SPAWN_DEFAULT, &player_pos, &player_yaw);

    printf("Start im Hauptquartier bei (%.1f, %.1f, %.1f)\n",
           player_pos.x, player_pos.y, player_pos.z);

    // Beispiel-Ablauf zum Testen:
    // 1. Spieler geht zum Survival-Punkt
    player_pos = hq.survival_point_pos;
    if (hq_check_nearby(&hq, player_pos) == HQ_INTERACT_DOOR_SURVIVAL) {
        printf("Betrete Survival-Modus...\n");
        state = STATE_SURVIVAL;
    }

    // 2. Spieler stirbt im Survival-Modus -> zurueck ins HQ
    if (state == STATE_SURVIVAL) {
        printf("Spieler ausgeschieden -> Rueckkehr ins Hauptquartier.\n");
        state = STATE_HQ;
        hq_spawn_player(&hq, HQ_SPAWN_AFTER_DEATH, &player_pos, &player_yaw);
        printf("Neuer Spawn im HQ bei (%.1f, %.1f, %.1f)\n",
               player_pos.x, player_pos.y, player_pos.z);
    }

    // 3. Spieler geht zum Punkt fuer andere Modi -> Wellenmodus
    player_pos = hq.other_modes_point_pos;
    if (hq_check_nearby(&hq, player_pos) == HQ_INTERACT_DOOR_OTHER_MODES) {
        printf("Oeffne andere Modi -> Starte %s\n", hq_mode_name(HQ_MODE_WAVES));
        state = STATE_WAVES;
    }

    (void)state;
    (void)player_yaw;
    return 0;
}
