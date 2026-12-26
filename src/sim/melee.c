#include "sim/melee.h"
#include "sim/lang.h"

#include <math.h>
#include <string.h>

static const MoveDef MOVES[MOVE_COUNT] = {
    [MOVE_LIGHT] = { N_("Golpe"), "ataque_una_1", 0.0f, 0.0f, 0.0f, WOUND_CUT },
    [MOVE_HEAVY] = { N_("Golpe pesado"), "ataque_pesado", 0.0f, 0.0f, 1.3f, WOUND_CUT },
    [MOVE_KICK] = { N_("Patada"), "patada", 1.3f, 5.0f, 0.7f, WOUND_BRUISE },
    [MOVE_RUN_KICK] = { N_("Patada a la carrera"), "patada_carrera", 1.6f, 8.0f, 1.1f, WOUND_BRUISE },
    [MOVE_SHIELD_BASH] = { N_("Golpe de escudo"), "golpe_escudo", 1.2f, 4.0f, 0.8f, WOUND_BRUISE },
    [MOVE_SHIELD_CHARGE] = { N_("Carga con escudo"), "carga_escudo", 1.6f, 7.0f, 1.2f, WOUND_BRUISE },
    [MOVE_GRAPPLE] = { N_("Agarre"), "agarre", 1.1f, 6.0f, 1.2f, WOUND_BRUISE },
    [MOVE_HOOK] = { N_("Gancho al escudo"), "enganchar_escudo", 0.0f, 0.0f, 0.9f, WOUND_CUT },
    [MOVE_PARRY] = { N_("Parry"), "parry", 0.0f, 0.0f, 0.5f, WOUND_CUT },
    [MOVE_DEFLECT] = { N_("Desvío"), "desvio", 0.0f, 0.0f, 0.5f, WOUND_CUT },
    [MOVE_BACKSTAB] = { N_("Por la espalda"), "apunalar_espalda", 0.0f, 0.0f, 0.9f, WOUND_CUT },
    [MOVE_FINISH] = { N_("Rematar"), "rematar", 0.0f, 0.0f, 0.9f, WOUND_CUT },
};

const MoveDef *move_def(MeleeMove m) { return &MOVES[(unsigned)m < MOVE_COUNT ? m : 0]; }

static bool has(const char *id, const char *what) { return id && strstr(id, what); }

bool weapon_can_hook(const char *id) {
    return has(id, "hacha") || has(id, "guja") || has(id, "alabarda") || has(id, "gancho") || has(id, "bisarma") || has(id, "sagaris");
}

bool weapon_is_short(const char *id) {
    return has(id, "daga") || has(id, "cuchillo") || has(id, "sable") || has(id, "maza") || has(id, "akinakes") || !id || !id[0];
}

bool weapon_is_long(const char *id) {
    return has(id, "lanza") || has(id, "pica") || has(id, "guja") || has(id, "alabarda") || has(id, "espada");
}

float melee_combo_scale(int step) {
    static const float k[3] = { 1.0f, 1.15f, 1.45f }; // el tercero remata
    return k[(step < 1 ? 1 : step > 3 ? 3 : step) - 1];
}

float melee_combo_cooldown(const char *id, float base, int step) {
    float k = weapon_is_short(id) ? 0.65f : weapon_is_long(id) ? 1.0f : 0.85f;
    if (step >= 3) k *= 1.4f; // tras el remate, un respiro
    return base * k;
}

static float roll(Rng *rng) { return rng_float(rng); }

float melee_guard_cost(float force, bool heavy, bool shield) {
    if (force <= 0.0f) return 0.0f;
    // Unos 0,06 de aguante por un golpe de sable contra el escudo: unos quince seguidos lo agotan; el pesado, el doble.
    return force * (shield ? 0.0035f : 0.006f) * (heavy ? 1.5f : 1.0f);
}

MeleeResult melee_resolve(MeleeMove m, const Fighter *att, const Fighter *def, const char *weapon, int combo_step,
                          Rng *rng) {
    MeleeResult r;
    memset(&r, 0, sizeof(r));
    const MoveDef *md = move_def(m);
    r.wound = md->wound;
    bool front = def->facing > 0.35f;
    bool guard = def->blocking && !def->down && !def->staggered && front;
    bool shield_guard = guard && def->shield;
    float mass = 1.0f + def->weight / 40.0f; // la armadura pesa: cuesta mas tumbarlo
    float down_k = def->down ? 1.5f : 1.0f;
    switch (m) {
    case MOVE_LIGHT:
    case MOVE_HEAVY: {
        WeaponStats w = weapon_stats(weapon);
        bool heavy = m == MOVE_HEAVY;
        r.wound = w.wound;
        r.pierce = w.pierce, r.crush = w.crush;
        float dmg = w.damage * att->strength * (heavy ? 1.8f : melee_combo_scale(combo_step));
        r.landed = true;
        if (shield_guard) {
            r.blocked = heavy || roll(rng) < 0.85f;
            if (r.blocked) r.guard_cost = melee_guard_cost(dmg, heavy, true); // la fuerza del golpe, en el brazo
            if (heavy) r.staggered = true, dmg *= 0.3f; // el pesado rompe la guardia
            else if (r.blocked) dmg = 0.0f;
        } else if (guard) { // parada con el arma: aguanta la mitad y cansa; el pesado, ademas, desequilibra
            r.blocked = true;
            r.guard_cost = melee_guard_cost(dmg, heavy, false);
            dmg *= 0.5f;
            if (heavy) r.staggered = true;
        }
        r.damage = dmg * down_k;
        if (!r.blocked) {
            if (heavy) r.staggered = true;
            // El remate de un arma larga puede tumbar.
            if (!heavy && combo_step >= 3 && weapon_is_long(weapon) && roll(rng) < 0.3f / mass) r.knocked_down = true;
            if (heavy && roll(rng) < 0.2f / mass) r.knocked_down = true;
            // La maza abate mas de lo que mata; el martillo aturde.
            if (w.crush && !r.knocked_down && roll(rng) < (heavy ? 0.3f : 0.12f) / mass) r.knocked_down = true;
            if (w.stun) r.staggered = true;
        }
        break;
    }
    case MOVE_KICK:
        r.landed = true;
        if (shield_guard) { // contra el escudo: lo aparta y le quita la guardia, sin tumbarlo
            r.blocked = true;
            r.staggered = true;
            r.guard_cost = melee_guard_cost(2.0f * md->damage * att->strength, false, true); // el empujon, en el brazo
        } else {
            r.damage = md->damage * att->strength * down_k;
            r.staggered = true;
            r.knocked_down = roll(rng) < 0.35f / mass;
        }
        break;
    case MOVE_RUN_KICK: // la inercia tumba incluso con el escudo en guardia
        r.landed = true;
        r.damage = md->damage * att->strength * down_k * (shield_guard ? 0.5f : 1.0f);
        r.knocked_down = roll(rng) < (shield_guard ? 0.8f : 0.9f) / mass;
        r.staggered = !r.knocked_down;
        if (shield_guard) r.guard_cost = melee_guard_cost(2.0f * md->damage * att->strength, true, true);
        break;
    case MOVE_SHIELD_BASH:
        if (!att->shield) break;
        r.landed = true;
        if (shield_guard) { // escudo contra escudo: los dos se desequilibran
            r.blocked = r.staggered = r.attacker_staggered = true;
            r.guard_cost = melee_guard_cost(md->damage * att->strength, false, true);
        } else {
            r.damage = md->damage * att->strength * down_k;
            r.staggered = true;
            r.knocked_down = roll(rng) < 0.15f / mass;
        }
        break;
    case MOVE_SHIELD_CHARGE:
        if (!att->shield) break;
        r.landed = true;
        r.damage = md->damage * att->strength * down_k * (shield_guard ? 0.4f : 1.0f);
        r.knocked_down = roll(rng) < (shield_guard ? 0.35f : 0.65f) * att->strength / mass;
        r.staggered = true;
        if (shield_guard) r.guard_cost = melee_guard_cost(2.0f * md->damage * att->strength, true, true);
        break;
    case MOVE_GRAPPLE: {
        // Que agarra: el escudo con el que se cubre, el brazo con el que golpea, o una extremidad.
        r.grab = def->shield && def->blocking ? GRAB_SHIELD : def->attacking && def->armed ? GRAB_WEAPON_ARM : GRAB_LIMB;
        float a = att->strength * (0.6f + 0.6f * roll(rng)) * (0.5f + 0.5f * att->health) * (att->ring ? RING_GRAPPLE : 1.0f);
        float d = def->strength * (0.5f + 0.6f * roll(rng)) * (0.4f + 0.6f * def->health) * (1.0f + def->weight / 80.0f);
        if (def->staggered) d *= 0.6f;
        if (!def->down && a <= d) { // se zafa: el que agarra queda expuesto
            r.attacker_staggered = true;
            break;
        }
        r.landed = true;
        r.damage = md->damage * att->strength * down_k;
        if (r.grab == GRAB_SHIELD) {
            r.shield_dropped = true;
            r.staggered = true;
            r.knocked_down = roll(rng) < 0.3f;
        } else {
            r.disarmed = r.grab == GRAB_WEAPON_ARM;
            r.knocked_down = true; // la llave lo tumba
        }
        break;
    }
    case MOVE_HOOK: {
        if (!weapon_can_hook(weapon)) break;
        r.landed = true;
        if (!def->shield) { // sin escudo que enganchar: un tiron con el filo
            r.damage = weapon_stats(weapon).damage * 0.5f * att->strength * down_k;
            r.wound = WOUND_CUT;
            break;
        }
        float k = fminf(0.95f, 0.75f * att->strength / fmaxf(0.3f, def->strength));
        r.shield_dropped = roll(rng) < k;
        r.staggered = true;
        break;
    }
    default: break;
    }
    return r;
}

ParryKind melee_parry_kind(const char *weapon) {
    if (weapon_can_hook(weapon)) return PARRY_HOOK;
    if (!weapon || !weapon[0] || has(weapon, "daga") || has(weapon, "cuchillo")) return PARRY_GRAPPLE;
    return PARRY_DEFLECT;
}

bool melee_parry_in_window(float windup_left) { return windup_left > 0.0f && windup_left <= PARRY_WINDOW; }

static bool blade_stroke(MeleeMove m) { return m == MOVE_LIGHT || m == MOVE_HEAVY; }

bool melee_clash(MeleeMove mine, bool my_armed, MeleeMove theirs, bool their_armed, float their_windup_left) {
    return my_armed && their_armed && blade_stroke(mine) && blade_stroke(theirs) && their_windup_left > 0.0f &&
           their_windup_left <= CLASH_WINDOW;
}

int melee_clash_winner(MeleeMove mine, MeleeMove theirs) {
    if (mine == theirs) return 0;
    return mine == MOVE_HEAVY ? 1 : theirs == MOVE_HEAVY ? -1 : 0;
}

MeleeResult melee_parry(ParryKind k, const Fighter *me, const Fighter *foe, Rng *rng) {
    MeleeResult r;
    memset(&r, 0, sizeof(r));
    r.landed = true;
    r.wound = WOUND_BRUISE;
    switch (k) {
    case PARRY_HOOK: // el filo curvo se mete tras el escudo y tira; sin escudo, del arma
        r.staggered = true;
        if (foe->shield) r.shield_dropped = true;
        else r.disarmed = foe->armed && roll(rng) < 0.5f;
        break;
    case PARRY_GRAPPLE: { // le toma el brazo armado en mitad del golpe: casi siempre entra
        float a = me->strength * (0.9f + 0.6f * roll(rng)) * (0.5f + 0.5f * me->health) * (me->ring ? RING_GRAPPLE : 1.0f);
        float d = foe->strength * (0.3f + 0.4f * roll(rng)) * (0.4f + 0.6f * foe->health) * (1.0f + foe->weight / 80.0f);
        if (a <= d) { // se zafa: el que para queda expuesto
            r.landed = false;
            r.attacker_staggered = true;
            break;
        }
        r.grab = GRAB_WEAPON_ARM;
        r.disarmed = foe->armed;
        r.knocked_down = true;
        r.damage = move_def(MOVE_GRAPPLE)->damage * me->strength;
        break;
    }
    case PARRY_SHIELD: // el golpe resbala por el escudo y el canto lo sacude: queda aturdido
        r.staggered = true;
        r.damage = move_def(MOVE_SHIELD_BASH)->damage * 0.5f * me->strength;
        break;
    default: // el golpe resbala por el arma y el rival queda abierto
        r.staggered = true;
        break;
    }
    return r;
}

float melee_parry_quality(float windup_left) {
    if (!melee_parry_in_window(windup_left)) return 0.0f;
    return fminf(1.0f, fmaxf(0.0f, 1.0f - windup_left / PARRY_WINDOW));
}

void melee_parry_perfect(MeleeResult *r, const Fighter *foe, float quality) {
    if (quality >= PARRY_PERFECT && r->landed && foe->armed) r->disarmed = true;
}

float melee_npc_parry(const Fighter *def, MeleeMove incoming, float skill, Rng *rng) {
    if (!blade_stroke(incoming) || skill <= 0.0f || !def->armed || def->down || def->staggered || def->attacking || def->facing < 0.5f)
        return 0.0f; // de espaldas o de costado no lo ve venir
    if (roll(rng) >= skill) return 0.0f;
    return fmaxf(0.01f, roll(rng));
}

ParryKind hands_parry_kind(const Hands *h) {
    const char *w = hands_attack_weapon(h, 1, NULL);
    if (w[0]) return melee_parry_kind(w); // con el arma fuera, para el arma (aunque lleve escudo)
    if (hands_out(h, HAND_LEFT) && h->left.kind == INV_HANDS_SHIELD) return PARRY_SHIELD; // solo el escudo
    return PARRY_GRAPPLE; // las manos: la llave
}

bool hands_swap(Hands *h) {
    if (h->right.kind == INV_HANDS_TWO || h->right.kind == INV_HANDS_SHIELD || h->left.kind == INV_HANDS_SHIELD) return false;
    if (!h->right.id[0] && !h->left.id[0]) return false;
    Held t = h->right;
    h->right = h->left;
    h->left = t;
    bool away = h->right_away; // lo guardado va con su mano
    h->right_away = h->left_away;
    h->left_away = away;
    return true;
}

const char *hands_attack_weapon(const Hands *h, int combo_step, bool *off_hand) {
    if (off_hand) *off_hand = false;
    // Solo lo que esta fuera: la espada enfundada no golpea aunque el escudo siga en el brazo.
    bool right_weapon = hands_out(h, HAND_RIGHT) && h->right.kind != INV_HANDS_SHIELD;
    bool left_weapon = hands_out(h, HAND_LEFT) && h->left.kind == INV_HANDS_ONE;
    // Con un arma en cada mano, los golpes del combo alternan (derecha, izquierda, derecha).
    if (right_weapon && left_weapon && combo_step % 2 == 0) {
        if (off_hand) *off_hand = true;
        return h->left.id;
    }
    if (right_weapon) return h->right.id;
    if (left_weapon) {
        if (off_hand) *off_hand = true; // solo en la izquierda: la mano torpe
        return h->left.id;
    }
    return "";
}
