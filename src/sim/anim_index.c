#include "sim/anim_index.h"

#include "sim/melee.h"
#include "sim/riding.h"

#include <math.h>
#include <string.h>

bool anim_loops(const char *clip) {
    static const char *ONCE[] = { // los de una vez, de todos los esqueletos (bucle = no en assets/animaciones.tsv)
        "saltar", "aterrizar", "trepar_cima", "montar_subir", "montar_bajar", "jinete_arco", "tomar", "lanzar",
        "cambiar_empunadura", "enfundar", "desenfundar", "lanzar_trepa", "lanzar_lazo", "encender", "ensillar",
        "ataque_una_1", "ataque_una_2", "ataque_una_3", "ataque_dos_1", "ataque_dos_2", "ataque_dos_3", "estocada_lanza",
        "agarre", "derribo", "proyeccion", "ataque_pesado", "patada", "patada_carrera", "golpe_escudo", "carga_escudo",
        "enganchar_escudo", "parry", "desvio", "apunalar_espalda", "rematar", "derribado", "cambiar_mano", "disparar_arco",
        "disparar_ballesta", "recargar_ballesta", "disparar_mosquete", "recargar_mosquete", "recibir_golpe", "morir",
        "vendar", "celebrar", "encabritarse", "atacar", "aullar", "despegar", "atacar_picado", "disparar", "golpear",
        "abrir", "cerrar", "guardia_rota", "lanzar_lanza",
    };
    if (!clip) return true;
    for (size_t i = 0; i < sizeof(ONCE) / sizeof(ONCE[0]); i++)
        if (!strcmp(clip, ONCE[i])) return false;
    return true;
}

bool anim_on_ground(const char *clip) { return clip && (!strcmp(clip, "abatido") || !strcmp(clip, "derribado")); }

float anim_switch_start(const char *from, const char *to, float time) {
    return to && !strcmp(to, "morir") && anim_on_ground(from) ? time - ANIM_ENDED : time;
}

bool anim_is_stroke(const char *clip) {
    static const char *HITS[] = { "ataque_una_1", "ataque_una_2", "ataque_una_3", "ataque_dos_1", "ataque_dos_2", "ataque_dos_3",
                                  "estocada_lanza" };
    if (!clip) return false;
    for (size_t i = 0; i < sizeof(HITS) / sizeof(HITS[0]); i++)
        if (!strcmp(clip, HITS[i])) return true;
    for (int m = 0; m < MOVE_COUNT; m++)
        if (move_def((MeleeMove)m)->clip && !strcmp(move_def((MeleeMove)m)->clip, clip)) return true;
    return false;
}

const char *anim_for_action(ActionId a) {
    switch (a) {
    case ACTION_TAKE: return "tomar";
    case ACTION_THROW: return "lanzar";
    case ACTION_CHANGE_GRIP: return "cambiar_empunadura";
    case ACTION_SHEATHE: return "enfundar";
    case ACTION_PLACE_FIRE:
    case ACTION_PLACE_TENT: return "agacharse_trabajar";
    case ACTION_DIG_TRENCH: return "cavar";
    case ACTION_THROW_GRAPPLE: return "lanzar_trepa";
    case ACTION_THROW_LASSO: return "lanzar_lazo";
    case ACTION_LIGHT_TORCH: return "encender";
    case ACTION_SADDLE: return "ensillar";
    case ACTION_FILL_WATER:
    case ACTION_BOIL: return "agacharse_trabajar";
    case ACTION_MINE: return "forjar"; // el pico sobre la veta, golpe a golpe como el martillo en el yunque
    default: return ANIM_IDLE;
    }
}

const char *anim_grip(Grip g, bool sheathed) {
    if (sheathed) return ANIM_IDLE;
    switch (g) {
    case GRIP_ONE_HANDED: return "empunar_una";
    case GRIP_DUAL: return "empunar_doble";
    case GRIP_TWO_HANDED: return "empunar_dos_manos";
    case GRIP_WEAPON_SHIELD:
    case GRIP_SHIELD: return "empunar_escudo";
    default: return ANIM_IDLE;
    }
}

const char *anim_humanoid(const HumanoidState *s) {
    // De mayor a menor prioridad: lo que el cuerpo no puede dejar de hacer primero.
    if (s->dead) return "morir";
    if (s->thrown) return "caer"; // de la silla al suelo; al tocarlo, abatido o derribado
    if (s->down) return "abatido";
    if (s->knocked) return "derribado";
    if (s->held) return "rehen";
    // A caballo, las piernas siguen en los estribos: el golpe, el tiro o el que recibe, del torso para arriba.
    if (s->mounted && !s->climbing)
        return s->mount_speed > 6.0f ? "jinete_galope" : s->mount_speed > 0.3f ? "jinete_paso" : "jinete_idle";
    if (s->guard_broken) return "guardia_rota"; // sin aguante, el golpe le aparta el escudo
    if (s->hit) return "recibir_golpe";
    if (s->climbing) return s->climb_top ? "trepar_cima" : "trepar_cuerda";
    if (!s->grounded) return "caer";
    if (s->doing >= 0) return anim_for_action((ActionId)s->doing);
    // La lanza golpea de punta tambien en el golpe pesado: una estocada, no un tajo.
    if (s->spear && s->move == MOVE_HEAVY + 1) return "estocada_lanza";
    // patada, escudo, agarre, parry, desvio...: el clip de cada movimiento esta en su tabla (src/sim/melee.c)
    if (s->move > 1 && s->move <= MOVE_COUNT) return move_def((MeleeMove)(s->move - 1))->clip;
    if (s->attacking > 0) {
        static const char *one[] = { "ataque_una_1", "ataque_una_2", "ataque_una_3" };
        static const char *two[] = { "ataque_dos_1", "ataque_dos_2", "ataque_dos_3" };
        int k = (s->attacking - 1) % 3;
        if (s->spear) return "estocada_lanza";
        return s->grip == GRIP_TWO_HANDED ? two[k] : one[k];
    }
    if (s->swapping) return "cambiar_mano";
    if (s->holding) return "sujetar_rehen";
    if (s->javelin) return s->javelin == 2 ? "lanzar_lanza" : "apuntar_lanza"; // J con la lanza ligera: en alto y arrojarla
    if (s->ranged) return s->ranged == 2 ? "disparar_ballesta" : s->ranged == 3 ? "disparar_mosquete" : "disparar_arco";
    if (s->blocking) return "bloquear";
    if (s->hidden && !s->moving) return "acechar_idle";
    if (s->moving) {
        if (s->carrying) return "llevar";
        if (s->crouching) return "acechar"; // agachado (con sigilo, el mismo clip mas lento)
        if (s->limping) return "cojear";
        return s->running ? "correr" : "caminar"; // en sigilo de pie: caminar, mas despacio
    }
    if (s->forging) return "forjar";
    if (s->building >= 0) return "construir";
    if (s->carrying) return "llevar";
    if (s->crouching) return "acechar_idle";
    return anim_grip(s->grip, s->sheathed);
}

const char *anim_rider_layer(const HumanoidState *s, float *hold) {
    *hold = -1.0f;
    if (!s->mounted || s->dead || s->down || s->knocked || s->held) return NULL;
    if (s->hit) return "recibir_golpe";
    // El golpe: la lanza, de punta (tambien el de la carga, que es pesado); las demas, el tajo de su serie o el pesado.
    if (s->spear && (s->attacking > 0 || s->move == MOVE_HEAVY + 1)) return "estocada_lanza";
    if (s->move > 1 && s->move <= MOVE_COUNT) return move_def((MeleeMove)(s->move - 1))->clip;
    if (s->attacking > 0) {
        static const char *one[] = { "ataque_una_1", "ataque_una_2", "ataque_una_3" };
        static const char *two[] = { "ataque_dos_1", "ataque_dos_2", "ataque_dos_3" };
        int k = (s->attacking - 1) % 3;
        return s->grip == GRIP_TWO_HANDED ? two[k] : one[k];
    }
    if (s->couched) {
        *hold = RIDER_COUCH_HOLD;
        return "estocada_lanza";
    }
    if (s->javelin) return s->javelin == 2 ? "lanzar_lanza" : "apuntar_lanza";
    if (s->ranged) return s->ranged == 2 ? "disparar_ballesta" : s->ranged == 3 ? "disparar_mosquete" : "jinete_arco";
    if (s->charging) { // la lanza, en ristre; las demas, en alto
        bool two = s->grip == GRIP_TWO_HANDED;
        *hold = s->spear ? RIDER_COUCH_HOLD : two ? RIDER_RAISE2_HOLD : RIDER_RAISE_HOLD;
        return s->spear ? "estocada_lanza" : two ? "ataque_dos_1" : "ataque_una_1";
    }
    return NULL;
}

const char *anim_quadruped_fight(float speed, bool attacking, bool hit, bool dead) {
    if (dead) return "morir";
    if (hit) return "recibir_golpe";
    if (attacking) return "atacar";
    if (speed > 4.5f) return "galopar";
    if (speed > 2.0f) return "trotar";
    if (speed > 0.2f) return "caminar";
    return ANIM_IDLE;
}

const char *anim_quadruped(const Animal *a) {
    const SpeciesDef *d = species_def(a->species);
    // Muerto dormido a manos de una persona: el aullido de muerte dura ANIMAL_HOWL_SECONDS; despues, el de morir.
    if (a->state == ANIMAL_DEAD) return a->fleeing && species_canid(a->species) && a->corpse < ANIMAL_HOWL_SECONDS ? "aullar" : "morir";
    if (a->hit_anim > 0.0f) return "recibir_golpe";
    if (a->attack_anim > 0.0f) return "atacar";
    if (a->state == ANIMAL_BOUND) return "forcejear_lazo";
    if (a->mode == MODE_SLEEP) return "echarse";
    if (a->mode == MODE_LUNGE) return "saltar";
    if (a->mode == MODE_GRAPPLE) return "comer_presa"; // agarrado: muerde y tira, entre mordisco y mordisco
    // Montado, la marcha la da la velocidad que mide mount_follow (src/sim/riding.h): con sigilo trota; con W, galopa.
    if (a->ridden) return a->speed > RIDE_GALLOP ? "galopar" : a->speed > MOUNT_TROT ? "trotar" : a->speed > 0.3f ? "caminar" : "montado_idle";
    if (a->mode == MODE_STALK) return "acechar";
    if (a->fleeing || a->speed > 4.5f) return "galopar";
    if (a->speed > 2.0f) return "trotar";
    if (a->speed > 0.2f) return "caminar";
    if (a->mode == MODE_SHELTER) return "echarse"; // guarecido del tiempo duro
    if (a->mode == MODE_EAT) return "comer_presa";
    if (a->mode == MODE_DRINK) return "pastar"; // la cabeza baja al agua
    // Quieto: los herbivoros pastan, los cazadores esperan.
    return d->hunt_max > 0.0f || d->cls == CLASS_HOSTILE ? ANIM_IDLE : "pastar";
}

const char *anim_bird(const Animal *a) {
    if (a->state == ANIMAL_DEAD) return "morir";
    if (a->attack_anim > 0.0f || (a->mode == MODE_CHASE && a->alt < 3.0f)) return "atacar_picado";
    if (a->alt < 0.4f) return a->speed > 0.3f ? "aterrizar" : "posado";
    if (a->alt < 2.0f) return "despegar";
    // En el aire: aletea al ir deprisa (y a ratos); si no, planea.
    return a->speed > 6.0f || ((int)(a->clock / 3.0f) % 3 == 0) ? "volar" : "planear";
}

const char *anim_animal(const Animal *a) { return species_def(a->species)->flier ? anim_bird(a) : anim_quadruped(a); }

bool anim_hops(Species s, const char *clip) { return s == SPECIES_HARE && clip && !strcmp(clip, "caminar"); }

HopFrame anim_hop_frame(float cycle, float speed, float seconds) {
    HopFrame f = { 0.0f, 0.0f };
    if (speed <= 0.0f || seconds <= 0.0f) return f;
    cycle -= floorf(cycle);
    // La parte de la vuelta en el aire: el salto dura lo que dura en el clip; si a esa velocidad no le alcanza el
    // tiempo, la vuelta entera (salta sin sentarse, y el salto va mas rapido).
    float air = fminf(1.0f, (HOP_TO - HOP_FROM) * seconds * speed / HOP_STRIDE), sit = 1.0f - air;
    float u = cycle < sit ? 0.0f : fminf(1.0f, (cycle - sit) / air);
    float done = u * u * (3.0f - 2.0f * u); // lo que avanzo del salto: arranca y llega suave
    f.clip = cycle < sit ? 0.0f : HOP_FROM + (HOP_TO - HOP_FROM) * u;
    // En la vuelta, la simulacion avanzo HOP_STRIDE * cycle y el dibujo lo del salto; el medio de lo sentada, en su lugar.
    f.ahead = HOP_STRIDE * (done - cycle + 0.5f * sit);
    return f;
}
