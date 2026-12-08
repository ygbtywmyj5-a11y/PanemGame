#include "hq.h"
#include <math.h>

static float dist_sq_xz(HqVec3 a, HqVec3 b) {
    float dx = a.x - b.x;
    float dz = a.z - b.z;
    return dx * dx + dz * dz;
}

static bool in_radius_xz(HqVec3 player, HqVec3 target, float radius) {
    return dist_sq_xz(player, target) <= (radius * radius);
}

void hq_init(Headquarters *hq) {
    if (!hq) return;

    // Zentrale Spawn-Punkte im Trainingszentrum / Hauptquartier
    hq->spawn_default     = (HqVec3){ 0.0f, 0.0f,  0.0f, 0.0f };
    hq->spawn_after_death = (HqVec3){ 0.0f, 0.0f,  2.0f, 0.0f };
    hq->spawn_from_mode   = (HqVec3){ 0.0f, 0.0f, -2.0f, 0.0f };

    // Stationen zum Testen und Verbessern
    hq->weapon_range_pos      = (HqVec3){ -8.0f, 0.0f,  4.0f, 0.0f };
    hq->weapon_range_radius   = 3.0f;

    hq->upgrade_station_pos   = (HqVec3){  8.0f, 0.0f,  4.0f, 0.0f };
    hq->upgrade_station_radius= 2.5f;

    // Zwei getrennte Modus-Einstiegspunkte
    hq->survival_point_pos      = (HqVec3){ -5.0f, 0.0f, -10.0f, 0.0f };
    hq->survival_point_radius   = 2.8f;

    hq->other_modes_point_pos   = (HqVec3){  5.0f, 0.0f, -10.0f, 0.0f };
    hq->other_modes_point_radius= 2.8f;

    hq->has_active_survival_save = false;

    hq->skills.stamina_lvl     = 1;
    hq->skills.stealth_lvl     = 1;
    hq->skills.aim_lvl         = 1;
    hq->skills.carry_lvl       = 1;
    hq->skills.survival_lvl    = 1;
    hq->skills.upgrade_points  = 0;
}

void hq_spawn_player(Headquarters *hq, HqSpawnReason reason, HqVec3 *out_pos, float *out_yaw) {
    if (!hq || !out_pos || !out_yaw) return;

    HqVec3 chosen = hq->spawn_default;
    if (reason == HQ_SPAWN_AFTER_DEATH) {
        chosen = hq->spawn_after_death;
    } else if (reason == HQ_SPAWN_FROM_MODE) {
        chosen = hq->spawn_from_mode;
    }

    *out_pos = chosen;
    *out_yaw = chosen.yaw;
}

HqInteractType hq_check_nearby(const Headquarters *hq, HqVec3 player_pos) {
    if (!hq) return HQ_INTERACT_NONE;

    if (in_radius_xz(player_pos, hq->weapon_range_pos, hq->weapon_range_radius)) {
        return HQ_INTERACT_WEAPON_TEST;
    }
    if (in_radius_xz(player_pos, hq->upgrade_station_pos, hq->upgrade_station_radius)) {
        return HQ_INTERACT_UPGRADES;
    }
    if (in_radius_xz(player_pos, hq->survival_point_pos, hq->survival_point_radius)) {
        return HQ_INTERACT_DOOR_SURVIVAL;
    }
    if (in_radius_xz(player_pos, hq->other_modes_point_pos, hq->other_modes_point_radius)) {
        return HQ_INTERACT_DOOR_OTHER_MODES;
    }

    return HQ_INTERACT_NONE;
}

bool hq_try_upgrade_skill(HqSkills *skills, int skill_index) {
    if (!skills || skills->upgrade_points <= 0) return false;

    int *target_lvl = NULL;
    switch (skill_index) {
        case 0: target_lvl = &skills->stamina_lvl;  break;
        case 1: target_lvl = &skills->stealth_lvl;  break;
        case 2: target_lvl = &skills->aim_lvl;      break;
        case 3: target_lvl = &skills->carry_lvl;    break;
        case 4: target_lvl = &skills->survival_lvl; break;
        default: return false;
    }

    if (*target_lvl >= 10) return false;

    (*target_lvl)++;
    skills->upgrade_points--;
    return true;
}

const char* hq_mode_name(HqModeId mode) {
    switch (mode) {
        case HQ_MODE_SURVIVAL:     return "Survival-Modus";
        case HQ_MODE_WAVES:        return "Wellenmodus";
        case HQ_MODE_EXTRA_SLOT_2: return "Zusatzmodus (offen)";
        default:                   return "Unbekannt";
    }
}
