#ifndef HQ_H
#define HQ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    HQ_SPAWN_DEFAULT = 0,
    HQ_SPAWN_AFTER_DEATH,
    HQ_SPAWN_AFTER_MODE
} HQSpawnPoint;

typedef enum {
    HQ_ZONE_HUB = 0,
    HQ_ZONE_RANGE_TARGETS,   // Klassischer Schiessstand mit Pappzielen
    HQ_ZONE_RANGE_DUMMIES,   // Menschliche Trainingsfiguren (kippen & stehen auf)
    HQ_ZONE_SKILLS           // Faehigkeiten-Station
} HQZone;

typedef enum {
    HQ_NEXT_NONE = 0,
    HQ_NEXT_SURVIVAL,
    HQ_NEXT_OTHER_MODES
} HQNextModeRequest;

typedef enum {
    WEAPON_MESSER = 0,
    WEAPON_SPEER,
    WEAPON_BOGEN,
    WEAPON_PISTOLE,
    WEAPON_GEWEHR,
    WEAPON_GRANATE,
    WEAPON_COUNT
} WeaponId;

typedef enum {
    SKILL_HEALTH = 0,
    SKILL_STAMINA,
    SKILL_COMBAT,
    SKILL_COUNT
} SkillId;

typedef struct {
    const char *name;
    const char *role_hint;
    int base_damage;
    int max_range;          // In Spiel-Einheiten (z. B. Meter/Schritte)
    int splash_radius;      // > 0 fuer Flaechenwirkung (Granate)
    int mag_size;           // 0 = kein Magazin / unbegrenzt
    int max_reserve;        // 0 = unbegrenzt
    float fire_cooldown;    // Sekunden zwischen Aktionen
    float reload_time;      // Sekunden zum Nachladen/Auffuellen
    float recoil_amount;    // Rueckstoss-Wert fuer Test-Feedback
    bool silent;            // Leise (Messer, Speer, Bogen)
} WeaponSpec;

typedef struct {
    int id;
    float pos_x;
    float pos_y;            // Hoehe / Distanz-Marke im Stand
    int hp;
    int max_hp;
    int hits_taken;
    int total_damage_taken;
} PaperTarget;

typedef struct {
    int id;
    float pos_x;
    float pos_y;
    int hp;
    int max_hp;
    bool knocked_down;      // Nach hinten gekippt
    float fall_angle;       // 0.0 = aufrecht, ~85.0 = nach hinten gekippt
    float respawn_timer;    // Restzeit bis zum automatischen Aufrichten
    float respawn_duration; // Dauer bis zum Aufrichten (Sekunden)
} HumanDummy;

typedef struct {
    int max_hp;
    int hp;
    float max_stamina;
    float stamina;
    float damage_mult;      // z. B. 1.00 = 100%
    float precision_bonus;  // z. B. 0.00 bis +0.30
    int skill_points;
    int skill_levels[SKILL_COUNT];
} PlayerHQStats;

typedef struct {
    HQSpawnPoint last_spawn;
    HQZone active_zone;
    HQNextModeRequest pending_mode;

    PlayerHQStats stats;

    WeaponId current_weapon;
    int mag_ammo[WEAPON_COUNT];
    int reserve_ammo[WEAPON_COUNT];
    float weapon_cooldown_timer;
    float reload_timer;
    bool is_reloading;
    float current_recoil;
    float aim_distance;         // Aktuelle Zielentfernung im Schiessstand

    PaperTarget targets[4];
    size_t target_count;

    HumanDummy dummies[4];
    size_t dummy_count;

    int range_score;
    int dummy_knockdowns;
    int last_damage_dealt;
    int last_targets_hit;
    char status_line[96];
} HQState;

void hq_init(HQState *hq, HQSpawnPoint spawn);
void hq_set_spawn(HQState *hq, HQSpawnPoint spawn);
void hq_set_zone(HQState *hq, HQZone zone);
void hq_update(HQState *hq, float dt);

const WeaponSpec *hq_get_weapon_spec(WeaponId id);
void hq_select_weapon(HQState *hq, WeaponId id);
void hq_adjust_aim_distance(HQState *hq, float delta);
bool hq_fire_weapon(HQState *hq);
bool hq_reload_weapon(HQState *hq);
void hq_reset_range_targets(HQState *hq);

int hq_get_skill_cost(SkillId skill);
const char *hq_get_skill_name(SkillId skill);
bool hq_upgrade_skill(HQState *hq, SkillId skill);
void hq_grant_test_skill_points(HQState *hq, int points);

void hq_request_mode(HQState *hq, HQNextModeRequest req);
void hq_clear_mode_request(HQState *hq);

#endif // HQ_H
