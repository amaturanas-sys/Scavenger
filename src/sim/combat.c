#include "combat.h"
#include "sim/lang.h"

#include <math.h>
#include <string.h>

static WeaponStats stats(float damage, float reach, float cooldown, WoundKind wound) {
    WeaponStats w;
    memset(&w, 0, sizeof(w));
    w.damage = damage, w.reach = reach, w.cooldown = cooldown, w.wound = wound;
    return w;
}

WeaponStats weapon_stats(const char *id) {
    WeaponStats unarmed = stats(6.0f, 1.1f, 0.7f, WOUND_BRUISE);
    if (!id || !id[0] || strncmp(id, "arma.", 5) != 0) return unarmed;
    WeaponStats w = stats(16.0f, 1.5f, 0.85f, WOUND_CUT);
    if (strstr(id, "daga_anillo")) w = stats(13.0f, 1.3f, 0.6f, WOUND_CUT), w.ring = true; // la sarmata
    else if (strstr(id, "cuchillo") || strstr(id, "daga")) w = stats(12.0f, 1.3f, 0.6f, WOUND_CUT);
    else if (strstr(id, "akinakes")) w = stats(15.0f, 1.4f, 0.7f, WOUND_CUT); // la espada corta recta de los escitas
    else if (strstr(id, "sable")) w = stats(18.0f, 1.6f, 0.8f, WOUND_CUT), w.clean_cut = true;
    else if (strstr(id, "sagaris_martillo")) w = stats(17.0f, 1.5f, 0.95f, WOUND_BRUISE), w.stun = true;
    else if (strstr(id, "sagaris")) w = stats(18.0f, 1.5f, 0.95f, WOUND_CUT), w.pierce = true; // el pico
    else if (strstr(id, "hacha")) w = stats(20.0f, 1.5f, 0.95f, WOUND_CUT);
    else if (strstr(id, "maza")) w = stats(20.0f, 1.5f, 1.0f, WOUND_BRUISE), w.crush = true;
    else if (strstr(id, "espada")) w = stats(24.0f, 1.9f, 1.0f, WOUND_CUT);
    else if (strstr(id, "lanza_pesada")) w = stats(26.0f, 3.6f, 1.4f, WOUND_CUT), w.spear = w.mounted_only = w.pierce = true; // 4 m
    else if (strstr(id, "lanza") || strstr(id, "pica") || strstr(id, "guja") || strstr(id, "alabarda"))
        w = stats(22.0f, 2.6f, 1.1f, WOUND_CUT), w.spear = true, w.pierce = strstr(id, "lanza") || strstr(id, "pica"); // la estocada: de punta
    else if (!strncmp(id, "arma.distancia.", 15)) return unarmed; // cuerpo a cuerpo, un arco no corta
    // El metal mejor corta mas: bronce y acero (el wootz, mas); las armas especiales, mas aun.
    if (strstr(id, "bronce")) w.damage *= 1.1f;
    if (strstr(id, "wootz")) w.damage *= 1.4f;
    else if (strstr(id, "acero") || strstr(id, "damasquinado")) w.damage *= 1.3f;
    if (!strncmp(id, "arma.especial.", 14)) w.damage *= 1.2f;
    // El temple (src/sim/forge.h): templada, filo duro y lomo flexible; fragil, pega algo mas y se quiebra.
    if (strstr(id, "_templad")) w.damage *= 1.15f;
    else if (strstr(id, "_fragil")) w.damage *= 1.1f, w.brittle = true;
    return w;
}

float enemy_parry_skill(EnemyKind k) {
    switch (k) {
    case ENEMY_SOLDIER: return 0.32f;
    case ENEMY_HEAVY_INFANTRY: return 0.28f;
    case ENEMY_BANDIT: return 0.22f;
    case ENEMY_CAPTOR: return 0.2f;
    case ENEMY_FANATIC: return 0.14f; // el trance: golpea, no se cuida
    case ENEMY_ARCHER:
    case ENEMY_ROYAL_ARCHER:
    case ENEMY_CROSSBOWMAN: return 0.1f;
    default: return 0.0f; // a caballo, el carro, la fiera y el bruto
    }
}

const EnemyDef *enemy_def(EnemyKind k) {
    static const EnemyDef defs[ENEMY_COUNT] = {
        [ENEMY_BANDIT] = { N_("Bandido"), "personaje.npc.bandido", false, 70.0f, 12.0f, 1.6f, 1.2f, 4.2f, 22.0f, WOUND_CUT, 0.2f,
                           NULL, { "armadura.torso.fieltro", "armadura.casco.fieltro" }, "arma.corta.sable", "escudo.mano.mimbre", 0.5f },
        [ENEMY_FANATIC] = { N_("Fanático del culto"), "personaje.npc.fanatico", false, 80.0f, 15.0f, 1.7f, 1.1f, 4.5f, 26.0f,
                            WOUND_CUT, 0.0f, NULL, { "armadura.torso.culto", "armadura.casco.mascara_culto" }, "arma.corta.hacha_mano", NULL, 0.0f },
        [ENEMY_CAPTOR] = { N_("Captor del culto"), "personaje.npc.captor_culto", false, 90.0f, 10.0f, 1.6f, 1.3f, 4.0f, 24.0f,
                           WOUND_BRUISE, 0.15f, NULL,
                           { "armadura.torso.culto", "armadura.faldar.culto", "armadura.grebas.culto", "armadura.casco.culto" },
                           "arma.corta.maza", "escudo.mano.cuero", 0.7f },
        [ENEMY_ARCHER] = { N_("Arquero bandido"), "personaje.npc.bandido", false, 60.0f, 7.0f, 1.3f, 1.0f, 4.4f, 34.0f,
                           WOUND_CUT, 0.3f, "arma.distancia.arco_simple", { "armadura.casco.fieltro" }, "arma.corta.daga", NULL, 0.0f },
        [ENEMY_RIDER] = { N_("Jinete bandido"), "personaje.npc.bandido", false, 75.0f, 14.0f, 2.0f, 1.1f, 8.5f, 40.0f, WOUND_CUT, 0.25f,
                          NULL, { "armadura.torso.laminar_cuero", "armadura.casco.laminar_cuero" }, "arma.corta.sable", NULL, 0.0f,
                          true },
        [ENEMY_HORSE_ARCHER] = { N_("Arquero a caballo"), "personaje.npc.bandido", false, 65.0f, 8.0f, 1.6f, 1.1f, 9.0f, 46.0f, WOUND_CUT,
                                 0.3f, "arma.distancia.arco_compuesto", { "armadura.casco.laminar_cuero", "armadura.torso.fieltro" },
                                 "arma.corta.daga_anillo", NULL, 0.0f, true }, // el arco reflejo y la daga sarmata
        [ENEMY_SOLDIER] = { N_("Soldado del reino"), "personaje.npc.lancero", false, 85.0f, 13.0f, 2.4f, 1.3f, 4.0f, 30.0f, WOUND_CUT, 0.15f,
                            NULL, { "armadura.casco.bronce", "armadura.torso.escamas_hierro", "armadura.faldar.laminar_cuero", "armadura.grebas.laminar_cuero" },
                            "arma.larga.lanza", "escudo.mano.lamina", 0.8f }, // lanza, escudo de laminas y escamas: la guardia de los campos
        [ENEMY_HEAVY_INFANTRY] = { N_("Infante pesado"), "personaje.npc.oficial", false, 120.0f, 15.0f, 2.6f, 1.4f, 3.4f, 30.0f, WOUND_CUT, 0.08f,
                                   NULL, { "armadura.casco.escamas_hierro", "armadura.torso.escamas_hierro", "armadura.faldar.escamas_hierro", "armadura.grebas.escamas_hierro" },
                                   "arma.larga.lanza", "escudo.grande.paves", 1.0f }, // el muro de paveses
        [ENEMY_ROYAL_ARCHER] = { N_("Arquero del reino"), "personaje.npc.lancero", false, 65.0f, 8.0f, 1.3f, 1.0f, 4.2f, 40.0f, WOUND_CUT, 0.25f,
                                 "arma.distancia.arco_compuesto", { "armadura.casco.laminar_cuero", "armadura.torso.fieltro" }, "arma.corta.daga", NULL, 0.0f },
        [ENEMY_CROSSBOWMAN] = { N_("Ballestero"), "personaje.npc.ballestero", false, 75.0f, 9.0f, 1.3f, 1.1f, 3.8f, 42.0f, WOUND_CUT, 0.2f,
                                "arma.distancia.ballesta", { "armadura.casco.bronce", "armadura.torso.laminar_cuero", "armadura.brazales.laminar_cuero" },
                                "arma.corta.daga", NULL, 0.0f },
        [ENEMY_CHARIOT] = { N_("Carro de guerra"), "personaje.npc.lancero", false, 130.0f, 13.0f, 2.6f, 1.2f, 10.0f, 50.0f, WOUND_CUT, 0.2f,
                            "arma.distancia.arco_compuesto", { "armadura.casco.bronce", "armadura.torso.escamas_hierro", "armadura.hombreras.escamas_hierro" },
                            "arma.larga.lanza", NULL, 0.0f, true }, // dos caballos, el conductor y el arquero (vida: la de los dos)
        // La fiera de la guarida (D8): estos numeros son los de una fiera mediana; el juego pone los de su especie.
        [ENEMY_BEAST] = { N_("Fiera"), "animal.salvaje.oso", true, 120.0f, 16.0f, 1.6f, 1.4f, 6.0f, 22.0f, WOUND_BITE, 0.0f, NULL, { NULL }, NULL, NULL, 0.0f },
        // El bruto de las tierras quemadas: el modelo es el primero de los del usuario; el juego pone el de cada uno
        // (quemada_bruto_id). Sin armadura que se le quite: la suya es parte de su cuerpo.
        [ENEMY_BRUTE] = { N_("Bruto"), "personaje.bruto.hoja", false, 400.0f, 30.0f, 2.6f, 2.4f, 3.0f, 30.0f, WOUND_BRUISE, 0.0f, NULL, { NULL }, NULL, NULL, 0.0f },
        // El guerrero legendario: el modelo es el primero de los de piel de lobo; el juego pone el de cada uno (su malla,
        // gente_leyendas). Mas vida y mas golpe que un infante pesado, y mas rapido; su piel es su armadura (no se le quita).
        // No huye. El sagaris y, la mitad de las veces, el escudo con umbo.
        [ENEMY_LEGEND] = { N_("Guerrero legendario"), "personaje.gente.p60", false, 220.0f, 22.0f, 1.7f, 1.1f, 4.6f, 30.0f, WOUND_CUT, 0.0f,
                           NULL, { NULL }, "arma.corta.sagaris", "escudo.mano.umbo", 0.5f },
    };
    return &defs[(unsigned)k < ENEMY_COUNT ? k : 0];
}

float mounted_momentum(float speed) { return 1.0f + fminf(fmaxf(speed, 0.0f), 12.0f) / 15.0f; }

// ---------------------------------------------------------------- el renombre (D8)
void renown_win(Renown *r) {
    r->wins++, r->streak++;
    if (r->streak > r->best) r->best = r->streak;
}

void renown_fall(Renown *r) { r->streak = 0; }

float renown_fear(const Renown *r) {
    float f = 0.05f * (float)(r->streak > 0 ? r->streak : 0) + 0.01f * (float)(r->wins > 0 ? r->wins : 0);
    return f < RENOWN_FEAR_MAX ? f : RENOWN_FEAR_MAX;
}

int renown_rank(const Renown *r) {
    float f = renown_fear(r);
    return r->wins <= 0 ? 0 : f < 0.2f ? 1 : f < 0.45f ? 2 : 3;
}

const char *renown_rank_name(int rank) {
    static const char *names[] = { N_("nadie te conoce"), N_("te conocen"), N_("te temen"), N_("eres leyenda") };
    return T(names[rank < 0 ? 0 : rank > 3 ? 3 : rank]);
}

float weapon_mounted_scale(const char *id, float speed) {
    WeaponStats w = weapon_stats(id);
    float m = mounted_momentum(speed);
    if (w.clean_cut) return m * (1.0f + 0.1f * fminf(1.0f, fmaxf(speed, 0.0f) / 6.0f)); // al galope (6 m/s), un 10 % mas
    if (w.spear) return m;
    return 1.0f + (m - 1.0f) * 0.5f;
}

float weapon_break_chance(const char *id, bool blocked) {
    if (!weapon_stats(id).brittle) return 0.0f;
    return blocked ? 0.12f : 0.05f;
}

float weapon_snag_chance(const char *id, float speed) {
    if (!id || !id[0] || strncmp(id, "arma.", 5) != 0 || speed < 3.0f) return 0.0f; // a puño limpio no se traba
    WeaponStats w = weapon_stats(id);
    if (w.clean_cut || w.spear || !strncmp(id, "arma.distancia.", 15)) return 0.0f;
    float k = fminf(1.0f, (speed - 3.0f) / 3.0f);       // del trote al galope
    return (w.wound == WOUND_BRUISE ? 0.15f : 0.25f) * k; // la maza rebota mas que se clava
}

static void add(LootItem *out, int *n, int max, const char *id, int count, float cond) {
    if (*n < max && count > 0) out[(*n)++] = (LootItem){ id, count, cond };
}

int enemy_loot(EnemyKind k, bool armed, bool shield, Rng *rng, LootItem *out, int max) {
    const EnemyDef *d = enemy_def(k);
    int n = 0;
    float wear = 0.4f + 0.5f * rng_float(rng); // lo que llevaba, usado
    if (armed && d->weapon && rng_float(rng) < 0.7f) add(out, &n, max, d->weapon, 1, wear);
    if (shield && d->shield && rng_float(rng) < 0.6f) add(out, &n, max, d->shield, 1, 0.3f + 0.6f * rng_float(rng));
    switch (k) {
    case ENEMY_BANDIT:
        if (rng_float(rng) < 0.5f) add(out, &n, max, "utileria.consumible.carne_seca", 1 + rng_range(rng, 2), 1.0f);
        if (rng_float(rng) < 0.3f) add(out, &n, max, "utileria.consumible.hierbas", 1, 1.0f);
        if (rng_float(rng) < 0.06f) add(out, &n, max, "accesorio.amuleto.lobo", 1, 1.0f);
        if (rng_float(rng) < 0.25f) add(out, &n, max, "utileria.material.seda", 1, 1.0f); // de las caravanas que asaltan
        if (rng_float(rng) < 0.3f) add(out, &n, max, "utileria.consumible.cerveza", 1, 1.0f);
        break;
    case ENEMY_FANATIC:
        if (rng_float(rng) < 0.5f) add(out, &n, max, "utileria.consumible.hierbas", 2, 1.0f);
        if (rng_float(rng) < 0.15f) add(out, &n, max, "accesorio.amuleto.tigre_dragon", 1, 1.0f);
        if (rng_float(rng) < 0.1f) add(out, &n, max, "utileria.consumible.unguento", 1, 1.0f);
        break;
    case ENEMY_CAPTOR:
        if (rng_float(rng) < 0.7f) add(out, &n, max, "utileria.material.cuerda", 1 + rng_range(rng, 2), 1.0f);
        if (rng_float(rng) < 0.08f) add(out, &n, max, "accesorio.amuleto.oso", 1, 1.0f);
        break;
    case ENEMY_ARCHER:
        if (rng_float(rng) < 0.5f) add(out, &n, max, d->ranged, 1, wear);
        if (rng_float(rng) < 0.9f) add(out, &n, max, "proyectil.flecha.comun", 3 + rng_range(rng, 7), 1.0f);
        if (rng_float(rng) < 0.08f) add(out, &n, max, "accesorio.amuleto.aguila_ibice", 1, 1.0f);
        break;
    case ENEMY_HORSE_ARCHER:
        if (rng_float(rng) < 0.5f) add(out, &n, max, d->ranged, 1, wear);
        if (rng_float(rng) < 0.9f) add(out, &n, max, "proyectil.flecha.comun", 4 + rng_range(rng, 8), 1.0f);
        if (rng_float(rng) < 0.4f) add(out, &n, max, "utileria.objeto.aljaba", 1, 1.0f);
        if (rng_float(rng) < 0.5f) add(out, &n, max, "utileria.consumible.carne_seca", 2, 1.0f);
        if (rng_float(rng) < 0.12f) add(out, &n, max, "accesorio.amuleto.caballo", 1, 1.0f);
        break;
    case ENEMY_SOLDIER: // la paga y la racion del dia
        if (rng_float(rng) < 0.7f) add(out, &n, max, "utileria.material.plata", 2 + rng_range(rng, 5), 1.0f);
        if (rng_float(rng) < 0.5f) add(out, &n, max, "utileria.consumible.pan", 1 + rng_range(rng, 2), 1.0f);
        if (rng_float(rng) < 0.2f) add(out, &n, max, "utileria.consumible.vino", 1, 1.0f);
        break;
    case ENEMY_HEAVY_INFANTRY: // la paga de la campaña
        if (rng_float(rng) < 0.7f) add(out, &n, max, "utileria.material.plata", 3 + rng_range(rng, 6), 1.0f);
        if (rng_float(rng) < 0.5f) add(out, &n, max, "utileria.consumible.pan", 1 + rng_range(rng, 2), 1.0f);
        break;
    case ENEMY_ROYAL_ARCHER:
        if (rng_float(rng) < 0.5f) add(out, &n, max, d->ranged, 1, wear);
        if (rng_float(rng) < 0.9f) add(out, &n, max, "proyectil.flecha.comun", 4 + rng_range(rng, 8), 1.0f);
        if (rng_float(rng) < 0.4f) add(out, &n, max, "utileria.material.plata", 2 + rng_range(rng, 4), 1.0f);
        break;
    case ENEMY_CROSSBOWMAN:
        if (rng_float(rng) < 0.4f) add(out, &n, max, d->ranged, 1, wear);
        if (rng_float(rng) < 0.9f) add(out, &n, max, "proyectil.virote.comun", 4 + rng_range(rng, 8), 1.0f);
        if (rng_float(rng) < 0.5f) add(out, &n, max, "utileria.material.plata", 2 + rng_range(rng, 5), 1.0f);
        break;
    case ENEMY_CHARIOT:
        if (rng_float(rng) < 0.8f) add(out, &n, max, "utileria.material.plata", 4 + rng_range(rng, 7), 1.0f);
        if (rng_float(rng) < 0.6f) add(out, &n, max, "proyectil.flecha.comun", 4 + rng_range(rng, 8), 1.0f);
        if (rng_float(rng) < 0.3f) add(out, &n, max, "utileria.consumible.vino", 1, 1.0f);
        if (rng_float(rng) < 0.15f) add(out, &n, max, "accesorio.amuleto.caballo", 1, 1.0f);
        break;
    case ENEMY_BRUTE: // el bronce de sus escamas, sus huesos y, alguna vez, oro de la batalla en que murio
        if (rng_float(rng) < 0.7f) add(out, &n, max, "utileria.material.bronce", 1 + rng_range(rng, 3), 1.0f);
        if (rng_float(rng) < 0.5f) add(out, &n, max, "utileria.material.hueso", 2 + rng_range(rng, 3), 1.0f);
        if (rng_float(rng) < 0.15f) add(out, &n, max, "utileria.material.oro", 1, 1.0f);
        break;
    case ENEMY_LEGEND: // lo que junto en sus caminos (su piel, la de lobo o la de oso, la suma el juego: es de su malla)
        if (rng_float(rng) < 0.8f) add(out, &n, max, "utileria.material.plata", 4 + rng_range(rng, 8), 1.0f);
        if (rng_float(rng) < 0.3f) add(out, &n, max, "utileria.material.oro", 1 + rng_range(rng, 2), 1.0f);
        if (rng_float(rng) < 0.5f) add(out, &n, max, "utileria.consumible.carne_seca", 2, 1.0f);
        break;
    case ENEMY_RIDER:
        if (rng_float(rng) < 0.6f) add(out, &n, max, "utileria.consumible.carne_seca", 2, 1.0f);
        if (rng_float(rng) < 0.15f) add(out, &n, max, "accesorio.amuleto.caballo", 1, 1.0f);
        if (rng_float(rng) < 0.3f) add(out, &n, max, "utileria.material.seda", 1 + rng_range(rng, 2), 1.0f);
        if (rng_float(rng) < 0.3f) add(out, &n, max, "utileria.consumible.vino", 1, 1.0f);
        break;
    default: break;
    }
    return n;
}

int combat_apply_strike(Health *h, Armor *a, Rng *rng, float damage, WoundKind kind, int part, bool pierce, bool crush,
                        float *absorbed, bool *broke) {
    int zone = part == PART_RANDOM ? health_pick_part(rng) : part;
    float left = damage;
    if (broke) *broke = false;
    if (a) {
        left = armor_absorb(a, (BodyPart)zone, &kind, pierce, damage, rng, broke);
        if (crush && zone == PART_HEAD) left += (damage - left) * 0.5f; // el casco se abolla: pasa la mitad
    }
    if (absorbed) *absorbed = damage - left;
    if (left < 0.5f) return -1; // la armadura lo paro
    return health_hit(h, rng, left, kind, zone);
}

int combat_apply_hit(Health *h, Armor *a, Rng *rng, float damage, WoundKind kind, int part, bool projectile,
                     float *absorbed, bool *broke) {
    return combat_apply_strike(h, a, rng, damage, kind, part, projectile, false, absorbed, broke);
}

float combat_block_chance(bool shield, float facing) {
    if (!shield || facing < 0.35f) return 0.0f; // el escudo cubre el frente (unos 140 grados)
    return 0.55f;
}

float combat_damage(float base, float strength, float attack_scale, bool blocked, Rng *rng) {
    float d = base * strength * attack_scale * (0.8f + 0.4f * rng_float(rng));
    return blocked ? d * 0.15f : d;
}
