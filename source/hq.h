#ifndef HQ_H
#define HQ_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    HQ_SPAWN_DEFAULT = 0,
    HQ_SPAWN_AFTER_DEATH,
    HQ_SPAWN_FROM_MODE
} HqSpawnReason;

typedef enum {
    HQ_MODE_SURVIVAL = 0,
    HQ_MODE_WAVES,
    HQ_MODE_EXTRA_SLOT_2   // Platzhalter fuer den zweiten Zusatzmodus
} HqModeId;

typedef enum {
    HQ_INTERACT_NONE = 0,
    HQ_INTERACT_WEAPON_TEST,
    HQ_INTERACT_UPGRADES,
    HQ_INTERACT_DOOR_SURVIVAL,
    HQ_INTERACT_DOOR_OTHER_MODES
} HqInteractType;

typedef struct {
    float x, y, z;
    float yaw;
} HqVec3;

typedef struct {
    int stamina_lvl;
    int stealth_lvl;
    int aim_lvl;
    int carry_lvl;
    int survival_lvl;
    int upgrade_points;
} HqSkills;

typedef struct {
    HqVec3 spawn_default;
    HqVec3 spawn_after_death;
    HqVec3 spawn_from_mode;

    HqVec3 weapon_range_pos;
    float  weapon_range_radius;

    HqVec3 upgrade_station_pos;
    float  upgrade_station_radius;

    HqVec3 survival_point_pos;
    float  survival_point_radius;

    HqVec3 other_modes_point_pos;
    float  other_modes_point_radius;

    bool   has_active_survival_save;
    HqSkills skills;
} Headquarters;

void hq_init(Headquarters *hq);
void hq_spawn_player(Headquarters *hq, HqSpawnReason reason, HqVec3 *out_pos, float *out_yaw);
HqInteractType hq_check_nearby(const Headquarters *hq, HqVec3 player_pos);
bool hq_try_upgrade_skill(HqSkills *skills, int skill_index);
const char* hq_mode_name(HqModeId mode);

#endif // HQ_H
