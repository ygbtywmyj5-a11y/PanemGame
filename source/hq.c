#include "hq.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const WeaponSpec WEAPON_SPECS[WEAPON_COUNT] = {
    [WEAPON_MESSER] = {
        .name = "Messer",
        .role_hint = "Schneller Nahkampf / kurzer Wurf, keine Munition",
        .base_damage = 38,
        .max_range = 4,
        .splash_radius = 0,
        .mag_size = 0,
        .max_reserve = 0,
        .fire_cooldown = 0.28f,
        .reload_time = 0.0f,
        .recoil_amount = 0.05f,
        .silent = true
    },
    [WEAPON_SPEER] = {
        .name = "Speer",
        .role_hint = "Kraeftiger Stoss/Wurf auf mittlere Distanz",
        .base_damage = 65,
        .max_range = 14,
        .splash_radius = 0,
        .mag_size = 1,
        .max_reserve = 3,
        .fire_cooldown = 0.65f,
        .reload_time = 0.70f,
        .recoil_amount = 0.22f,
        .silent = true
    },
    [WEAPON_BOGEN] = {
        .name = "Bogen",
        .role_hint = "Leiser Fernkampf, hohe Praezision, Pfeile auffuellbar",
        .base_damage = 48,
        .max_range = 35,
        .splash_radius = 0,
        .mag_size = 1,
        .max_reserve = 16,
        .fire_cooldown = 0.55f,
        .reload_time = 0.45f,
        .recoil_amount = 0.12f,
        .silent = true
    },
    [WEAPON_PISTOLE] = {
        .name = "Pistole",
        .role_hint = "Zuverlaessiger Fernkampf, schnelles Nachladen",
        .base_damage = 28,
        .max_range = 28,
        .splash_radius = 0,
        .mag_size = 12,
        .max_reserve = 48,
        .fire_cooldown = 0.22f,
        .reload_time = 0.95f,
        .recoil_amount = 0.35f,
        .silent = false
    },
    [WEAPON_GEWEHR] = {
        .name = "Gewehr",
        .role_hint = "Hoher Schaden & Reichweite, starker Rueckstoss",
        .base_damage = 56,
        .max_range = 50,
        .splash_radius = 0,
        .mag_size = 6,
        .max_reserve = 24,
        .fire_cooldown = 0.45f,
        .reload_time = 1.45f,
        .recoil_amount = 0.78f,
        .silent = false
    },
    [WEAPON_GRANATE] = {
        .name = "Granate",
        .role_hint = "Flaechenschaden, wirft mehrere Figuren gleichzeitig um",
        .base_damage = 90,
        .max_range = 24,
        .splash_radius = 7,
        .mag_size = 1,
        .max_reserve = 5,
        .fire_cooldown = 0.85f,
        .reload_time = 0.80f,
        .recoil_amount = 0.40f,
        .silent = false
    }
};

static void setup_range_objects(HQState *hq) {
    hq->target_count = 4;
    const float target_dists[4] = {10.0f, 18.0f, 28.0f, 40.0f};
    for (size_t i = 0; i < hq->target_count; ++i) {
        hq->targets[i].id = (int)(i + 1);
        hq->targets[i].pos_x = -4.5f + (float)i * 3.0f;
        hq->targets[i].pos_y = target_dists[i];
        hq->targets[i].max_hp = 100;
        hq->targets[i].hp = 100;
        hq->targets[i].hits_taken = 0;
        hq->targets[i].total_damage_taken = 0;
    }

    hq->dummy_count = 4;
    const float dummy_dists[4] = {4.0f, 8.0f, 14.0f, 22.0f};
    for (size_t i = 0; i < hq->dummy_count; ++i) {
        hq->dummies[i].id = (int)(i + 1);
        hq->dummies[i].pos_x = 3.0f + (float)i * 2.5f;
        hq->dummies[i].pos_y = dummy_dists[i];
        hq->dummies[i].max_hp = 80;
        hq->dummies[i].hp = 80;
        hq->dummies[i].knocked_down = false;
        hq->dummies[i].fall_angle = 0.0f;
        hq->dummies[i].respawn_timer = 0.0f;
        hq->dummies[i].respawn_duration = 3.5f;
    }
}

static void refill_all_weapons(HQState *hq) {
    for (int i = 0; i < WEAPON_COUNT; ++i) {
        hq->mag_ammo[i] = WEAPON_SPECS[i].mag_size;
        hq->reserve_ammo[i] = WEAPON_SPECS[i].max_reserve;
    }
    hq->weapon_cooldown_timer = 0.0f;
    hq->reload_timer = 0.0f;
    hq->is_reloading = false;
    hq->current_recoil = 0.0f;
}

static void recompute_derived_stats(HQState *hq) {
    int hp_lvl = hq->stats.skill_levels[SKILL_HEALTH];
    int stam_lvl = hq->stats.skill_levels[SKILL_STAMINA];
    int comb_lvl = hq->stats.skill_levels[SKILL_COMBAT];

    hq->stats.max_hp = 100 + hp_lvl * 25;
    if (hq->stats.hp > hq->stats.max_hp) {
        hq->stats.hp = hq->stats.max_hp;
    }

    hq->stats.max_stamina = 100.0f + (float)stam_lvl * 20.0f;
    if (hq->stats.stamina > hq->stats.max_stamina) {
        hq->stats.stamina = hq->stats.max_stamina;
    }

    hq->stats.damage_mult = 1.0f + (float)comb_lvl * 0.12f;
    hq->stats.precision_bonus = (float)comb_lvl * 0.05f;
    if (hq->stats.precision_bonus > 0.35f) {
        hq->stats.precision_bonus = 0.35f;
    }
}

void hq_init(HQState *hq, HQSpawnPoint spawn) {
    memset(hq, 0, sizeof(*hq));

    hq->stats.skill_points = 3;
    hq->stats.skill_levels[SKILL_HEALTH] = 0;
    hq->stats.skill_levels[SKILL_STAMINA] = 0;
    hq->stats.skill_levels[SKILL_COMBAT] = 0;
    recompute_derived_stats(hq);
    hq->stats.hp = hq->stats.max_hp;
    hq->stats.stamina = hq->stats.max_stamina;

    hq->current_weapon = WEAPON_PISTOLE;
    hq->aim_distance = 12.0f;
    refill_all_weapons(hq);
    setup_range_objects(hq);

    hq->active_zone = HQ_ZONE_HUB;
    hq->pending_mode = HQ_NEXT_NONE;
    hq_set_spawn(hq, spawn);
}

void hq_set_spawn(HQState *hq, HQSpawnPoint spawn) {
    hq->last_spawn = spawn;
    recompute_derived_stats(hq);
    hq->stats.hp = hq->stats.max_hp;
    hq->stats.stamina = hq->stats.max_stamina;

    switch (spawn) {
        case HQ_SPAWN_AFTER_DEATH:
            snprintf(hq->status_line, sizeof(hq->status_line),
                     "HQ: Nach Ausfall zurueck. HP & Ausdauer aufgefrischt.");
            break;
        case HQ_SPAWN_AFTER_MODE:
            snprintf(hq->status_line, sizeof(hq->status_line),
                     "HQ: Rueckkehr aus Modus. Bereit fuer Test oder Upgrade.");
            break;
        case HQ_SPAWN_DEFAULT:
        default:
            snprintf(hq->status_line, sizeof(hq->status_line),
                     "HQ bereit: Waffentest, Figuren-Stand & Faehigkeiten.");
            break;
    }
}

void hq_set_zone(HQState *hq, HQZone zone) {
    hq->active_zone = zone;
    hq->is_reloading = false;
    hq->reload_timer = 0.0f;

    switch (zone) {
        case HQ_ZONE_RANGE_TARGETS:
            snprintf(hq->status_line, sizeof(hq->status_line),
                     "Schiessstand (Pappziele): Distanz %.0fm mit Steuerkreuz.",
                     hq->aim_distance);
            break;
        case HQ_ZONE_RANGE_DUMMIES:
            snprintf(hq->status_line, sizeof(hq->status_line),
                     "Figuren-Stand: Kippen nach Treffern & stehen neu auf.");
            break;
        case HQ_ZONE_SKILLS:
            snprintf(hq->status_line, sizeof(hq->status_line),
                     "Faehigkeiten-Station: %d Skillpunkt(e) verfuegbar.",
                     hq->stats.skill_points);
            break;
        case HQ_ZONE_HUB:
        default:
            snprintf(hq->status_line, sizeof(hq->status_line),
                     "Hauptquartier: Zone waehlen oder Modus starten.");
            break;
    }
}

void hq_update(HQState *hq, float dt) {
    if (dt < 0.0f) {
        dt = 0.0f;
    }

    if (hq->weapon_cooldown_timer > 0.0f) {
        hq->weapon_cooldown_timer -= dt;
        if (hq->weapon_cooldown_timer < 0.0f) {
            hq->weapon_cooldown_timer = 0.0f;
        }
    }

    if (hq->current_recoil > 0.0f) {
        hq->current_recoil -= dt * 1.4f;
        if (hq->current_recoil < 0.0f) {
            hq->current_recoil = 0.0f;
        }
    }

    if (hq->is_reloading) {
        hq->reload_timer -= dt;
        if (hq->reload_timer <= 0.0f) {
            hq->reload_timer = 0.0f;
            hq->is_reloading = false;

            const WeaponSpec *spec = hq_get_weapon_spec(hq->current_weapon);
            if (spec->mag_size > 0) {
                int needed = spec->mag_size - hq->mag_ammo[hq->current_weapon];
                if (needed > 0 && hq->reserve_ammo[hq->current_weapon] > 0) {
                    int take = (needed < hq->reserve_ammo[hq->current_weapon])
                                   ? needed
                                   : hq->reserve_ammo[hq->current_weapon];
                    hq->mag_ammo[hq->current_weapon] += take;
                    hq->reserve_ammo[hq->current_weapon] -= take;
                }
            }

            // Im HQ-Schiessstand lassen sich Reserve-Pfeile/Bolzen/Granaten sauber nachfuellen
            if (spec->max_reserve > 0 && hq->reserve_ammo[hq->current_weapon] == 0) {
                hq->reserve_ammo[hq->current_weapon] = spec->max_reserve;
            }

            snprintf(hq->status_line, sizeof(hq->status_line),
                     "%s bereit (%d/%d).",
                     spec->name,
                     hq->mag_ammo[hq->current_weapon],
                     hq->reserve_ammo[hq->current_weapon]);
        }
    }

    // Ausdauer regeneriert im HQ langsam
    if (hq->stats.stamina < hq->stats.max_stamina) {
        hq->stats.stamina += dt * 15.0f;
        if (hq->stats.stamina > hq->stats.max_stamina) {
            hq->stats.stamina = hq->stats.max_stamina;
        }
    }

    // Menschliche Trainingsfiguren: nach hinten kippen und automatisch wieder aufrichten
    for (size_t i = 0; i < hq->dummy_count; ++i) {
        HumanDummy *d = &hq->dummies[i];
        if (d->knocked_down) {
            d->respawn_timer -= dt;
            if (d->fall_angle < 85.0f) {
                d->fall_angle += dt * 240.0f;
                if (d->fall_angle > 85.0f) {
                    d->fall_angle = 85.0f;
                }
            }
            if (d->respawn_timer <= 0.0f) {
                d->knocked_down = false;
                d->respawn_timer = 0.0f;
                d->fall_angle = 0.0f;
                d->hp = d->max_hp;
            }
        } else if (d->fall_angle > 0.0f) {
            d->fall_angle -= dt * 220.0f;
            if (d->fall_angle < 0.0f) {
                d->fall_angle = 0.0f;
            }
        }
    }
}

const WeaponSpec *hq_get_weapon_spec(WeaponId id) {
    if (id < 0 || id >= WEAPON_COUNT) {
        return &WEAPON_SPECS[WEAPON_PISTOLE];
    }
    return &WEAPON_SPECS[id];
}

void hq_select_weapon(HQState *hq, WeaponId id) {
    if (id < 0 || id >= WEAPON_COUNT) {
        return;
    }
    hq->current_weapon = id;
    hq->is_reloading = false;
    hq->reload_timer = 0.0f;

    const WeaponSpec *spec = hq_get_weapon_spec(id);
    if (spec->mag_size > 0) {
        snprintf(hq->status_line, sizeof(hq->status_line),
                 "Waffe: %s (%d/%d)",
                 spec->name, hq->mag_ammo[id], hq->reserve_ammo[id]);
    } else {
        snprintf(hq->status_line, sizeof(hq->status_line),
                 "Waffe: %s (unbegrenzt)", spec->name);
    }
}

void hq_adjust_aim_distance(HQState *hq, float delta) {
    hq->aim_distance += delta;
    if (hq->aim_distance < 2.0f) {
        hq->aim_distance = 2.0f;
    }
    if (hq->aim_distance > 50.0f) {
        hq->aim_distance = 50.0f;
    }
    snprintf(hq->status_line, sizeof(hq->status_line),
             "Zielentfernung: %.0fm", hq->aim_distance);
}

static int compute_hit_damage(const HQState *hq, const WeaponSpec *spec, float dist) {
    float range_factor = 1.0f;
    if (spec->max_range > 0 && dist > (float)spec->max_range * 0.7f) {
        float over = (dist - (float)spec->max_range * 0.7f) / (float)spec->max_range;
        range_factor = 1.0f - over * 0.45f;
        if (range_factor < 0.35f) {
            range_factor = 0.35f;
        }
    }
    float dmg = (float)spec->base_damage * hq->stats.damage_mult * range_factor;
    int rounded = (int)lroundf(dmg);
    return (rounded < 1) ? 1 : rounded;
}

bool hq_fire_weapon(HQState *hq) {
    if (hq->is_reloading || hq->weapon_cooldown_timer > 0.0f) {
        return false;
    }

    const WeaponSpec *spec = hq_get_weapon_spec(hq->current_weapon);

    // Nahkampf-Ausdauerpruefung fuer Messer & Speer
    if (hq->current_weapon == WEAPON_MESSER || hq->current_weapon == WEAPON_SPEER) {
        float stam_cost = (hq->current_weapon == WEAPON_MESSER) ? 6.0f : 12.0f;
        if (hq->stats.stamina < stam_cost) {
            snprintf(hq->status_line, sizeof(hq->status_line),
                     "Zu wenig Ausdauer fuer %s!", spec->name);
            return false;
        }
        hq->stats.stamina -= stam_cost;
    }

    // Munitions-/Vorratscheck
    if (spec->mag_size > 0) {
        if (hq->mag_ammo[hq->current_weapon] <= 0) {
            snprintf(hq->status_line, sizeof(hq->status_line),
                     "%s leer! [X] zum Nachladen.", spec->name);
            return false;
        }
        hq->mag_ammo[hq->current_weapon] -= 1;
    }

    hq->weapon_cooldown_timer = spec->fire_cooldown;
    hq->current_recoil = spec->recoil_amount * (1.0f - hq->stats.precision_bonus * 0.5f);
    hq->last_damage_dealt = 0;
    hq->last_targets_hit = 0;

    // Treffer-Auswertung je nach aktiver Zone
    if (hq->active_zone == HQ_ZONE_RANGE_DUMMIES) {
        for (size_t i = 0; i < hq->dummy_count; ++i) {
            HumanDummy *d = &hq->dummies[i];
            if (d->knocked_down) {
                continue;
            }
            float dist = fabsf(d->pos_y - hq->aim_distance);
            bool hit = false;

            if (spec->splash_radius > 0) {
                hit = (dist <= (float)spec->splash_radius + 4.0f);
            } else if (hq->current_weapon == WEAPON_MESSER) {
                hit = (hq->aim_distance <= 6.0f && dist <= 4.0f);
            } else {
                hit = (hq->aim_distance <= (float)spec->max_range && dist <= 5.0f);
            }

            if (hit) {
                int dmg = compute_hit_damage(hq, spec, hq->aim_distance);
                d->hp -= dmg;
                hq->last_damage_dealt += dmg;
                hq->last_targets_hit += 1;
                hq->range_score += dmg;

                if (d->hp <= 0) {
                    d->hp = 0;
                    d->knocked_down = true;
                    d->respawn_timer = d->respawn_duration;
                    hq->dummy_knockdowns += 1;
                }
            }
        }

        if (hq->last_targets_hit > 0) {
            snprintf(hq->status_line, sizeof(hq->status_line),
                     "%s: %d Figur(en) getroffen (%d Schaden).",
                     spec->name, hq->last_targets_hit, hq->last_damage_dealt);
        } else {
            snprintf(hq->status_line, sizeof(hq->status_line),
                     "%s eingesetzt (%.0fm) - kein Treffer.",
                     spec->name, hq->aim_distance);
        }
        return true;
    }

    // Standard: Pappziele (oder allgemeiner Test ausserhalb Figuren-Stand)
    for (size_t i = 0; i < hq->target_count; ++i) {
        PaperTarget *t = &hq->targets[i];
        float dist = fabsf(t->pos_y - hq->aim_distance);
        bool hit = false;

        if (spec->splash_radius > 0) {
            hit = (dist <= (float)spec->splash_radius + 5.0f);
        } else if (hq->current_weapon == WEAPON_MESSER) {
            hit = (hq->aim_distance <= 5.0f && dist <= 3.0f);
        } else {
            hit = (hq->aim_distance <= (float)spec->max_range && dist <= 4.5f);
        }

        if (hit) {
            int dmg = compute_hit_damage(hq, spec, hq->aim_distance);
            t->hits_taken += 1;
            t->total_damage_taken += dmg;
            t->hp -= dmg;
            if (t->hp <= 0) {
                t->hp = t->max_hp; // Pappziel im Test sofort wieder frisch
                hq->range_score += 25;
            }
            hq->range_score += dmg;
            hq->last_damage_dealt += dmg;
            hq->last_targets_hit += 1;
        }
    }

    if (hq->last_targets_hit > 0) {
        snprintf(hq->status_line, sizeof(hq->status_line),
                 "%s auf %.0fm: %d Pappziel(e), %d DMG.",
                 spec->name, hq->aim_distance, hq->last_targets_hit, hq->last_damage_dealt);
    } else {
        snprintf(hq->status_line, sizeof(hq->status_line),
                 "%s auf %.0fm: kein Pappziel im Bereich (max %dm).",
                 spec->name, hq->aim_distance, spec->max_range);
    }

    return true;
}

bool hq_reload_weapon(HQState *hq) {
    if (hq->is_reloading) {
        return false;
    }
    const WeaponSpec *spec = hq_get_weapon_spec(hq->current_weapon);
    if (spec->mag_size <= 0) {
        snprintf(hq->status_line, sizeof(hq->status_line),
                 "%s benoetigt kein Nachladen.", spec->name);
        return false;
    }
    if (hq->mag_ammo[hq->current_weapon] >= spec->mag_size) {
        snprintf(hq->status_line, sizeof(hq->status_line),
                 "%s ist bereits voll.", spec->name);
        return false;
    }

    // Im HQ-Schiessstand Vorrat automatisch auffuellen, falls leer
    if (hq->reserve_ammo[hq->current_weapon] <= 0 && spec->max_reserve > 0) {
        hq->reserve_ammo[hq->current_weapon] = spec->max_reserve;
    }
    if (hq->reserve_ammo[hq->current_weapon] <= 0) {
        snprintf(hq->status_line, sizeof(hq->status_line),
                 "Keine Reserve fuer %s.", spec->name);
        return false;
    }

    hq->is_reloading = true;
    hq->reload_timer = spec->reload_time;
    snprintf(hq->status_line, sizeof(hq->status_line),
             "Lade %s nach...", spec->name);
    return true;
}

void hq_reset_range_targets(HQState *hq) {
    setup_range_objects(hq);
    hq->range_score = 0;
    hq->dummy_knockdowns = 0;
    snprintf(hq->status_line, sizeof(hq->status_line),
             "Schiessstand & Figuren zurueckgesetzt.");
}

int hq_get_skill_cost(SkillId skill) {
    switch (skill) {
        case SKILL_HEALTH:
        case SKILL_STAMINA:
        case SKILL_COMBAT:
        default:
            return 1;
    }
}

const char *hq_get_skill_name(SkillId skill) {
    switch (skill) {
        case SKILL_HEALTH:  return "Gesundheit (Max-HP)";
        case SKILL_STAMINA: return "Ausdauer";
        case SKILL_COMBAT:  return "Kampf & Praezision";
        default:            return "Unbekannt";
    }
}

bool hq_upgrade_skill(HQState *hq, SkillId skill) {
    if (skill < 0 || skill >= SKILL_COUNT) {
        return false;
    }
    int cost = hq_get_skill_cost(skill);
    if (hq->stats.skill_points < cost) {
        snprintf(hq->status_line, sizeof(hq->status_line),
                 "Nicht genug Skillpunkte fuer %s.", hq_get_skill_name(skill));
        return false;
    }

    hq->stats.skill_points -= cost;
    hq->stats.skill_levels[skill] += 1;
    recompute_derived_stats(hq);

    if (skill == SKILL_HEALTH) {
        hq->stats.hp = hq->stats.max_hp;
    } else if (skill == SKILL_STAMINA) {
        hq->stats.stamina = hq->stats.max_stamina;
    }

    snprintf(hq->status_line, sizeof(hq->status_line),
             "%s auf Stufe %d erhoeht!",
             hq_get_skill_name(skill), hq->stats.skill_levels[skill]);
    return true;
}

void hq_grant_test_skill_points(HQState *hq, int points) {
    if (points <= 0) {
        return;
    }
    hq->stats.skill_points += points;
    snprintf(hq->status_line, sizeof(hq->status_line),
             "+%d Skillpunkt(e) erhalten (gesamt: %d).",
             points, hq->stats.skill_points);
}

void hq_request_mode(HQState *hq, HQNextModeRequest req) {
    hq->pending_mode = req;
}

void hq_clear_mode_request(HQState *hq) {
    hq->pending_mode = HQ_NEXT_NONE;
}
