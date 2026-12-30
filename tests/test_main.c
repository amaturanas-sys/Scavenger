// Tests del nucleo de simulacion. Arnes minimo, sin dependencias.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/sim/actions.h"
#include "../src/sim/anim_index.h"
#include "../src/sim/pose.h"
#include "../src/sim/recinto.h"
#include "../src/sim/skin.h"
#include "../src/sim/sweep.h"
#include "../src/sim/particles.h"
#include "../src/sim/nav.h"
#include "../src/sim/ik.h"
#include "../src/sim/animals.h"
#include "../src/sim/coats.h"
#include "../src/sim/gente.h"
#include "../src/sim/mudas.h"
#include "../src/sim/voxel.h"
#include "../src/sim/voxmat.h"
#include "../src/sim/economy.h"
#include "../src/sim/champion.h"
#include "../src/sim/climate.h"
#include "../src/sim/corriente.h"
#include "../src/sim/flotacion.h"
#include "../src/sim/hazards.h"
#include "../src/sim/health.h"
#include "../src/sim/combat.h"
#include "../src/sim/apparel.h"
#include "../src/sim/armor.h"
#include "../src/sim/ballistics.h"
#include "../src/sim/body.h"
#include "../src/sim/ancient.h"
#include "../src/sim/buildkit.h"
#include "../src/sim/clock.h"
#include "../src/sim/inventory.h"
#include "../src/sim/loadout.h"
#include "../src/sim/camps.h"
#include "../src/sim/jewelry.h"
#include "../src/sim/lang.h"
#include "../src/sim/talents.h"
#include "../src/sim/memory_map.h"
#include "../src/sim/noise.h"
#include "../src/sim/placement.h"
#include "../src/sim/rng.h"
#include "../src/sim/save_format.h"
#include "../src/sim/sonido.h"
#include "../src/sim/keymap.h"
#include "../src/sim/camview.h"
#include "../src/sim/targeting.h"
#include "../src/sim/stealth.h"
#include "../src/sim/squad.h"
#include "../src/sim/swarms.h"
#include "../src/sim/fire.h"
#include "../src/sim/flora.h"
#include "../src/sim/decor.h"
#include "../src/sim/murallas.h"
#include "../src/sim/quemadas.h"
#include "../src/sim/naufragios.h"
#include "../src/sim/forge.h"
#include "../src/sim/city.h"
#include "../src/sim/army.h"
#include "../src/sim/melee.h"
#include "../src/sim/storage.h"
#include "../src/sim/riding.h"
#include "../src/sim/trade.h"
#include "../src/sim/travel.h"
#include "../src/sim/cave_cine.h"
#include "../src/sim/troop.h"
#include "../src/sim/water.h"
#include "../src/sim/world.h"
#include "../src/sim/hydro.h"
#include "../src/sim/voxfile.h"

static int g_failed = 0, g_checks = 0;

#define CHECK(cond)                                                                 \
    do {                                                                            \
        g_checks++;                                                                 \
        if (!(cond)) {                                                              \
            g_failed++;                                                             \
            fprintf(stderr, "  FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
        }                                                                           \
    } while (0)

#define RUN(fn)                     \
    do {                            \
        int before = g_failed;      \
        fn();                       \
        printf("%s %s\n", g_failed == before ? "ok  " : "FAIL", #fn); \
    } while (0)

// ---------------------------------------------------------------- tropa
static void test_recruit_and_roles(void) {
    Troop t;
    troop_init(&t, NULL);
    int a = troop_recruit(&t, "Batu", 0);
    int p = troop_take_prisoner(&t, "Cautivo", 0);
    CHECK(a > 0 && p > 0 && a != p);
    CHECK(troop_count_with_status(&t, STATUS_ACTIVE) == 1);
    CHECK(troop_count_with_status(&t, STATUS_PRISONER) == 1);
    CHECK(troop_assign_role(&t, a, ROLE_SCOUT));
    CHECK(troop_find(&t, a)->role == ROLE_SCOUT);
    CHECK(!troop_assign_role(&t, p, ROLE_GUARD)); // un prisionero no recibe funciones
    CHECK(!troop_assign_role(&t, 999, ROLE_GUARD));
}

static void test_banish_removes_from_active(void) {
    Troop t;
    troop_init(&t, NULL);
    int a = troop_recruit(&t, "Batu", 0);
    troop_assign_role(&t, a, ROLE_COOK);
    CHECK(troop_banish(&t, a));
    CHECK(troop_find(&t, a)->status == STATUS_BANISHED);
    CHECK(troop_find(&t, a)->role == ROLE_NONE);
    CHECK(!troop_banish(&t, a)); // no se destierra dos veces
}

static void test_execution_hits_morale_by_trait(void) {
    Troop t;
    troop_init(&t, NULL);
    int merciful = troop_recruit(&t, "Compasiva", TRAIT_MERCIFUL);
    int brute = troop_recruit(&t, "Sanguinario", TRAIT_BLOODTHIRSTY);
    int victim = troop_recruit(&t, "Condenado", 0);
    float m0 = troop_find(&t, merciful)->morale;
    float b0 = troop_find(&t, brute)->morale;
    CHECK(troop_execute(&t, victim));
    CHECK(troop_find(&t, victim)->status == STATUS_EXECUTED);
    CHECK(troop_find(&t, merciful)->morale < m0 - 10.0f); // la compasiva lo sufre mucho
    CHECK(troop_find(&t, brute)->morale < b0);            // aun asi pesa...
    CHECK(b0 - troop_find(&t, brute)->morale < m0 - troop_find(&t, merciful)->morale); // ...mucho menos
    CHECK(!troop_execute(&t, victim)); // ya ejecutado
}

static void test_kingdom_reacts_to_its_values(void) {
    Kingdom iron, jade;
    kingdom_init_iron_khanate(&iron);
    kingdom_init_jade_dynasty(&jade);
    Troop a, b;
    troop_init(&a, &iron);
    troop_init(&b, &jade);
    int pa = troop_take_prisoner(&a, "X", 0);
    int pb = troop_take_prisoner(&b, "X", 0);
    float iron0 = iron.relation, jade0 = jade.relation;
    troop_execute(&a, pa);
    troop_execute(&b, pb);
    CHECK(iron.relation > iron0); // el kanato de mano dura lo aprueba
    CHECK(jade.relation < jade0); // la dinastia piadosa lo castiga
}

static void test_release_prisoner(void) {
    Kingdom jade;
    kingdom_init_jade_dynasty(&jade);
    Troop t;
    troop_init(&t, &jade);
    int p = troop_take_prisoner(&t, "X", 0);
    float r0 = jade.relation;
    CHECK(troop_release_prisoner(&t, p));
    CHECK(jade.relation > r0);
    CHECK(!troop_release_prisoner(&t, p));
}

static void test_desertion_only_when_unhappy(void) {
    Member m = { .status = STATUS_ACTIVE, .morale = 80, .loyalty = 80 };
    CHECK(troop_desertion_chance(&m) == 0.0f);
    m.morale = 10;
    m.loyalty = 10;
    float p = troop_desertion_chance(&m);
    CHECK(p > 0.2f && p <= 0.9f);
    m.status = STATUS_PRISONER;
    CHECK(troop_desertion_chance(&m) == 0.0f); // los prisioneros no "desertan"
}

static void test_rebellion_grows_as_morale_falls(void) {
    Troop t;
    troop_init(&t, NULL);
    for (int i = 0; i < 4; i++) troop_recruit(&t, "G", i == 0 ? TRAIT_AMBITIOUS : 0);
    CHECK(troop_rebellion_chance(&t) == 0.0f); // tropa contenta
    for (int i = 0; i < t.count; i++) t.members[i].morale = 30.0f;
    float mid = troop_rebellion_chance(&t);
    for (int i = 0; i < t.count; i++) t.members[i].morale = 5.0f;
    float low = troop_rebellion_chance(&t);
    CHECK(mid > 0.0f && low > mid);
    t.members[0].loyalty = 10.0f; // ambicioso desleal: atiza la revuelta
    CHECK(troop_rebellion_chance(&t) > low);
}

static void test_process_day_is_deterministic(void) {
    Troop a, b;
    troop_init(&a, NULL);
    for (int i = 0; i < 10; i++) troop_recruit(&a, "G", i % 3 == 0 ? TRAIT_AMBITIOUS : 0);
    for (int i = 0; i < a.count; i++) { a.members[i].morale = 15; a.members[i].loyalty = 15; }
    b = a;
    Rng r1, r2;
    rng_seed(&r1, 42);
    rng_seed(&r2, 42);
    DayReport d1 = troop_process_day(&a, &r1);
    DayReport d2 = troop_process_day(&b, &r2);
    CHECK(d1.deserted == d2.deserted && d1.rebellion == d2.rebellion);
    CHECK(d1.deserted > 0); // con moral y lealtad tan bajas, alguien se va
    CHECK(troop_count_with_status(&a, STATUS_DESERTED) == d1.deserted);
}

static void test_share_loot_lifts_spirits(void) {
    Troop t;
    troop_init(&t, NULL);
    int g = troop_recruit(&t, "G", 0);
    float m0 = troop_find(&t, g)->morale, l0 = troop_find(&t, g)->loyalty;
    troop_share_loot(&t);
    CHECK(troop_find(&t, g)->morale > m0 && troop_find(&t, g)->loyalty > l0);
}

// ---------------------------------------------------------------- equipo
static void test_amulets_swap_and_stack(void) {
    Loadout l;
    loadout_init(&l);
    Charm wolf = charm_make("amuleto_lobo");
    charm_add_buff(&wolf, "sigilo", BUFF_PASSIVE, STAT_STEALTH, 0.2f);
    Charm bear = charm_make("amuleto_oso");
    charm_add_buff(&bear, "agarre", BUFF_PASSIVE, STAT_GRAPPLE_POWER, 0.3f);
    CHECK(loadout_equip_amulet(&l, 0, &wolf));
    CHECK(fabsf(loadout_stat(&l, STAT_STEALTH) - 0.2f) < 1e-6f);
    CHECK(loadout_equip_amulet(&l, 0, &bear)); // reemplaza en el mismo espacio
    CHECK(loadout_stat(&l, STAT_STEALTH) == 0.0f);
    CHECK(fabsf(loadout_stat(&l, STAT_GRAPPLE_POWER) - 0.3f) < 1e-6f);
    CHECK(loadout_unequip_amulet(&l, 0));
    CHECK(loadout_stat(&l, STAT_GRAPPLE_POWER) == 0.0f);
    CHECK(!loadout_equip_amulet(&l, AMULET_SLOTS, &wolf)); // espacio inexistente
}

static void test_tattoos_are_permanent(void) {
    Loadout l;
    loadout_init(&l);
    Charm eagle = charm_make("tatuaje_aguila");
    charm_add_buff(&eagle, "vista", BUFF_PASSIVE, STAT_ARCHERY, 0.15f);
    CHECK(loadout_apply_tattoo(&l, &eagle));
    CHECK(!loadout_apply_tattoo(&l, &eagle)); // no se duplica
    // Cambiar amuletos no toca los tatuajes.
    Charm any = charm_make("amuleto_x");
    loadout_equip_amulet(&l, 1, &any);
    loadout_unequip_amulet(&l, 1);
    CHECK(fabsf(loadout_stat(&l, STAT_ARCHERY) - 0.15f) < 1e-6f);
    CHECK(l.tattoo_count == 1);
}

static void test_active_buffs_and_skill_tree(void) {
    Loadout l;
    loadout_init(&l);
    Charm horse = charm_make("amuleto_caballo");
    charm_add_buff(&horse, "carga", BUFF_ACTIVE, STAT_RIDING, 1.0f);
    charm_add_buff(&horse, "jinete", BUFF_PASSIVE, STAT_RIDING, 0.1f);
    SkillNode charge = { .id = "carga_montada", .requires_charm = "amuleto_caballo" };
    SkillNode base = { .id = "golpe_basico", .requires_charm = "" };
    CHECK(skill_unlocked(&l, &base));
    CHECK(!skill_unlocked(&l, &charge));
    loadout_equip_amulet(&l, 2, &horse);
    CHECK(skill_unlocked(&l, &charge));
    const Buff *act[4];
    CHECK(loadout_active_buffs(&l, act, 4) == 1);
    CHECK(strcmp(act[0]->id, "carga") == 0);
}

// ---------------------------------------------------------------- terreno
static void test_noise_is_deterministic_and_bounded(void) {
    float a = fbm2d(12.3f, -4.5f, 7, 5);
    float b = fbm2d(12.3f, -4.5f, 7, 5);
    CHECK(a == b);
    CHECK(fbm2d(12.3f, -4.5f, 8, 5) != a); // otra semilla, otro mundo
    for (int i = 0; i < 1000; i++) {
        float v = fbm2d(i * 0.37f, i * -0.21f, 1, 5);
        CHECK(v >= -1.0f && v <= 1.0f);
    }
    // Continuidad: puntos vecinos dan alturas vecinas (sin costuras entre chunks).
    CHECK(fabsf(noise2d(10.0f, 10.0f, 3) - noise2d(10.001f, 10.0f, 3)) < 0.01f);
}

// ---------------------------------------------------------------- mapa de memoria
static void walk(MemoryMap *m, float x, float z, float seconds, float *now) {
    for (float t = 0.0f; t < seconds; t += 0.1f) {
        *now += 0.1f;
        memmap_visit(m, x, z, 0.1f, *now);
    }
}

static void test_memmap_starts_dark_and_lights_gradually(void) {
    MemoryMap m;
    memmap_init(&m);
    float now = 0.0f;
    CHECK(memmap_light(&m, 0, 0, now) == 0.0f);
    walk(&m, 0, 0, 1.0f, &now);
    float early = memmap_light(&m, 0, 0, now);
    CHECK(early > 0.0f && early < 0.3f); // se ilumina poco a poco
    walk(&m, 0, 0, 10.0f, &now);
    CHECK(memmap_light(&m, 0, 0, now) > early);
    CHECK(memmap_light(&m, 100.0f, 0, now) == 0.0f); // lo no visto sigue negro
    // El borde de la vista se memoriza menos que donde se pisa.
    CHECK(memmap_light(&m, 18.0f, 0, now) < memmap_light(&m, 0, 0, now));
    memmap_free(&m);
}

static void test_memmap_frequent_places_are_brighter(void) {
    MemoryMap m;
    memmap_init(&m);
    float now = 0.0f;
    walk(&m, -200.0f, 0, 20.0f, &now);  // una pasada breve
    walk(&m, 200.0f, 0, 600.0f, &now);  // diez minutos en el mismo lugar
    float rare = memmap_light(&m, -200.0f, 0, now + 1.0f);
    float frequent = memmap_light(&m, 200.0f, 0, now + 1.0f);
    CHECK(frequent > rare);
    CHECK(frequent > 0.6f);
    CHECK(memmap_familiarity(&m, 200.0f, 0) > memmap_familiarity(&m, -200.0f, 0));
    memmap_free(&m);
}

static void test_memmap_forgets_over_days(void) {
    MemoryMap m;
    memmap_init(&m);
    float now = 0.0f;
    walk(&m, -200.0f, 0, 20.0f, &now);
    walk(&m, 200.0f, 0, 600.0f, &now);
    float rare0 = memmap_light(&m, -200.0f, 0, now);
    float freq0 = memmap_light(&m, 200.0f, 0, now);
    // Unas horas de juego apenas cambian nada: el olvido se mide en dias.
    CHECK(memmap_light(&m, -200.0f, 0, now + GAME_SECONDS_PER_DAY * 0.1f) > rare0 * 0.95f);
    float later = now + 3.0f * GAME_SECONDS_PER_DAY;
    float rare1 = memmap_light(&m, -200.0f, 0, later);
    float freq1 = memmap_light(&m, 200.0f, 0, later);
    CHECK(rare1 < rare0 * 0.6f && freq1 < freq0); // todo se olvida
    CHECK(freq1 / freq0 > rare1 / rare0);          // lo familiar, mas despacio
    CHECK(memmap_light(&m, -200.0f, 0, now + 60.0f * GAME_SECONDS_PER_DAY) < 0.01f);
    memmap_free(&m);
}

static void test_clock_seasonal_day_night(void) {
    // Ciclo completo de 30 minutos; dia y noche suman siempre el ciclo.
    CHECK(GAME_SECONDS_PER_DAY == 1800.0f);
    for (int d = 1; d <= 2 * DAYS_PER_YEAR; d++) {
        float light = clock_daylight_seconds(d), night = clock_night_seconds(d);
        CHECK(fabsf(light + night - GAME_SECONDS_PER_DAY) < 0.01f);
        CHECK(light >= 600.0f - 0.5f && light <= 1200.0f + 0.5f);
    }
    // Estaciones: primavera, verano, otono, invierno; el ano se repite.
    CHECK(clock_season(1) == SEASON_SPRING);
    CHECK(clock_season(1 + DAYS_PER_SEASON) == SEASON_SUMMER);
    CHECK(clock_season(1 + 2 * DAYS_PER_SEASON) == SEASON_AUTUMN);
    CHECK(clock_season(1 + 3 * DAYS_PER_SEASON) == SEASON_WINTER);
    CHECK(clock_season(1 + DAYS_PER_YEAR) == SEASON_SPRING);
    CHECK(clock_day_of_season(DAYS_PER_SEASON) == DAYS_PER_SEASON && clock_day_of_season(DAYS_PER_SEASON + 1) == 1);
    // Pleno verano: 20 min de dia y 10 de noche. Pleno invierno: al reves.
    int mid_summer = 1 + DAYS_PER_SEASON + DAYS_PER_SEASON / 2;
    int mid_winter = 1 + 3 * DAYS_PER_SEASON + DAYS_PER_SEASON / 2;
    CHECK(clock_season(mid_summer) == SEASON_SUMMER && clock_season(mid_winter) == SEASON_WINTER);
    CHECK(fabsf(clock_daylight_seconds(mid_summer) - 1200.0f) < 1.0f);
    CHECK(fabsf(clock_night_seconds(mid_winter) - 1200.0f) < 1.0f);
    // Equinoccios (mitad de primavera y de otono): parejo.
    int mid_spring = 1 + DAYS_PER_SEASON / 2, mid_autumn = 1 + 2 * DAYS_PER_SEASON + DAYS_PER_SEASON / 2;
    CHECK(fabsf(clock_daylight_seconds(mid_spring) - 900.0f) < 60.0f);
    CHECK(fabsf(clock_daylight_seconds(mid_autumn) - 900.0f) < 60.0f);
    // El verano es mas largo de dia que la primavera, y la primavera que el invierno.
    CHECK(clock_daylight_seconds(mid_summer) > clock_daylight_seconds(mid_spring));
    CHECK(clock_daylight_seconds(mid_spring) > clock_daylight_seconds(mid_winter));

    // Dentro de un dia de invierno: amanece al empezar, mediodia a 5 min, noche cerrada despues.
    float t0 = (float)(mid_winter - 1) * GAME_SECONDS_PER_DAY, dl = clock_daylight_seconds(mid_winter);
    CHECK(clock_day(t0 + 1.0f) == mid_winter);
    CHECK(clock_phase(t0 + 1.0f) == PHASE_DAWN);
    CHECK(clock_phase(t0 + dl * 0.5f) == PHASE_DAY && clock_light(t0 + dl * 0.5f) == 1.0f);
    CHECK(fabsf(clock_sun_height(t0 + dl * 0.5f) - 1.0f) < 1e-3f);
    CHECK(clock_phase(t0 + dl) == PHASE_DUSK && fabsf(clock_light(t0 + dl) - 0.5f) < 1e-3f);
    float midnight = t0 + dl + 0.5f * (GAME_SECONDS_PER_DAY - dl);
    CHECK(clock_phase(midnight) == PHASE_NIGHT && clock_light(midnight) == 0.0f && clock_is_night(midnight));
    CHECK(fabsf(clock_sun_height(midnight) + 1.0f) < 1e-3f);
    CHECK(clock_phase(t0 + GAME_SECONDS_PER_DAY - 1.0f) == PHASE_DAWN); // antes del alba siguiente
    CHECK(!clock_is_night(t0 + dl * 0.5f));
    // La luz es continua: sin saltos bruscos de un segundo al siguiente.
    float prev = clock_light(t0);
    for (float t = t0 + 1.0f; t < t0 + 2.0f * GAME_SECONDS_PER_DAY; t += 1.0f) {
        float l = clock_light(t);
        CHECK(fabsf(l - prev) < 0.05f);
        prev = l;
    }
    CHECK(fabsf(clock_phase_progress(t0 + dl * 0.25f) - 0.25f) < 1e-3f);
    CHECK(!strcmp(season_name(SEASON_AUTUMN), "otoño") && !strcmp(phase_name(PHASE_DAY), "día"));
}

static float day_time(int day, float minute) { return (float)(day - 1) * GAME_SECONDS_PER_DAY + minute * 60.0f; }

static void test_climate_seasons_and_weather(void) {
    const uint32_t seed = 1206u;
    int mid_spring = 1 + DAYS_PER_SEASON / 2, mid_summer = mid_spring + DAYS_PER_SEASON;
    int mid_autumn = mid_summer + DAYS_PER_SEASON, mid_winter = mid_autumn + DAYS_PER_SEASON;
    int late_summer = 2 * DAYS_PER_SEASON; // ultimo dia del verano
    // Determinista: misma semilla, mismo clima.
    Climate a = climate_at(12345.0f, seed), b = climate_at(12345.0f, seed);
    CHECK(a.weather == b.weather && a.snow_cover == b.snow_cover && a.water_level == b.water_level);

    Climate sp = climate_at(day_time(mid_spring, 5), seed), su = climate_at(day_time(mid_summer, 5), seed);
    Climate au = climate_at(day_time(mid_autumn, 5), seed), wi = climate_at(day_time(mid_winter, 5), seed);
    Climate ls = climate_at(day_time(late_summer, 5), seed);
    // Temperatura: calor en verano, helada en invierno.
    CHECK(su.temp_mean > 18.0f && wi.temp_mean < -12.0f);
    // Nieve en el suelo todo el invierno; nada en pleno verano.
    CHECK(wi.snow_cover > 0.95f && su.snow_cover < 0.01f);
    // Lagos congelados en invierno, agua libre en verano; crecida de deshielo en primavera.
    CHECK(wi.ice > 0.9f && su.ice == 0.0f);
    CHECK(climate_at(day_time(mid_spring + 2, 5), seed).water_level > ls.water_level + 2.0f);
    // Glaciares: la nieve permanente baja en invierno.
    CHECK(su.snowline - wi.snowline > 20.0f);
    // Vegetacion: verde en primavera, seca al final del verano, ocre solo en otono.
    CHECK(climate_at(day_time(DAYS_PER_SEASON, 5), seed).greenness > ls.greenness + 0.3f); // fin de la primavera
    CHECK(au.autumn > 0.5f && sp.autumn == 0.0f && su.autumn < 0.2f);

    // Tiempo por estacion, sobre varios anos de bloques.
    int counts[SEASON_COUNT][WEATHER_COUNT] = { { 0 } };
    const int blocks = (int)(4.0f * DAYS_PER_YEAR * GAME_SECONDS_PER_DAY / WEATHER_BLOCK_SECONDS);
    for (int bl = 0; bl < blocks; bl++) {
        int day = clock_day(((float)bl + 0.5f) * WEATHER_BLOCK_SECONDS);
        counts[clock_season(day)][climate_block_weather(bl, seed)]++;
    }
    CHECK(counts[SEASON_WINTER][WEATHER_RAIN] + counts[SEASON_WINTER][WEATHER_STORM] == 0); // en invierno no llueve
    CHECK(counts[SEASON_WINTER][WEATHER_SNOW] + counts[SEASON_WINTER][WEATHER_BLIZZARD] > 0);
    CHECK(counts[SEASON_SUMMER][WEATHER_SNOW] + counts[SEASON_SUMMER][WEATHER_BLIZZARD] == 0);
    CHECK(counts[SEASON_SUMMER][WEATHER_STORM] > 0 && counts[SEASON_AUTUMN][WEATHER_RAIN] > 0);
    for (int s = 0; s < SEASON_COUNT; s++) CHECK(counts[s][WEATHER_CLEAR] > 0);
    // Con lluvia o nieve fuertes, el cielo esta cubierto.
    for (int bl = 0; bl < blocks; bl += 7) {
        Climate c = climate_at(((float)bl + 0.2f) * WEATHER_BLOCK_SECONDS, seed);
        if (c.rain > 0.4f || c.snow > 0.4f) CHECK(c.clouds > 0.6f);
        CHECK(c.snow_cover >= 0.0f && c.snow_cover <= 1.0f && c.wetness >= 0.0f && c.wetness <= 1.0f);
    }
    // Transiciones suaves: sin saltos de un segundo al siguiente.
    float prev_clouds = climate_at(0.0f, seed).clouds, prev_level = climate_at(0.0f, seed).water_level;
    for (float t = 1.0f; t < 3.0f * GAME_SECONDS_PER_DAY; t += 1.0f) {
        Climate c = climate_at(t, seed);
        CHECK(fabsf(c.clouds - prev_clouds) < 0.05f);
        CHECK(fabsf(c.water_level - prev_level) < 0.05f);
        prev_clouds = c.clouds;
        prev_level = c.water_level;
    }
    CHECK(!strcmp(weather_name(WEATHER_BLIZZARD), "ventisca"));
}

static void test_hazards_cold_mud_ice(void) {
    // Frio: a -18 con viento se pierde calor; junto al fuego se recupera.
    Warmth w = { .heat = 100.0f, .wet = 0.0f };
    float feels = hazard_feels_like(-18.0f, 0.5f, 0.0f, 10.0f, 0.0f);
    CHECK(feels < -10.0f);
    float t = 0.0f;
    while (w.heat > 0.0f && t < 3600.0f) {
        warmth_update(&w, feels, 0.0f, false, 1.0f);
        t += 1.0f;
    }
    CHECK(t > 120.0f && t < 600.0f); // entre 2 y 10 minutos a la intemperie
    CHECK(warmth_level(&w) == COLD_HYPOTHERMIA && warmth_speed_scale(&w) < 0.65f);
    float warm = hazard_feels_like(-18.0f, 0.5f, 0.0f, 10.0f, 30.0f);
    for (int i = 0; i < 120; i++) warmth_update(&w, warm, 0.0f, true, 1.0f);
    CHECK(w.heat > 45.0f && warmth_speed_scale(&w) == 1.0f);
    // Mojarse enfria: la misma temperatura se siente peor.
    CHECK(hazard_feels_like(2.0f, 0.2f, 1.0f, 10.0f, 0.0f) < hazard_feels_like(2.0f, 0.2f, 0.0f, 10.0f, 0.0f) - 9.0f);
    Warmth rain = { 80.0f, 0.0f };
    for (int i = 0; i < 60; i++) warmth_update(&rain, 15.0f, 1.0f, false, 1.0f);
    CHECK(rain.wet > 0.9f);
    for (int i = 0; i < 30; i++) warmth_update(&rain, 15.0f, 0.0f, true, 1.0f);
    CHECK(rain.wet < 0.1f); // el fuego seca
    CHECK(!strcmp(cold_name(COLD_COLD), "frío"));

    // Barro: frena con suelo mojado, no bajo la nieve.
    CHECK(hazard_mud_scale(0.0f, 0.0f) == 1.0f);
    CHECK(hazard_mud_scale(1.0f, 0.0f) < 0.65f && hazard_mud_scale(1.0f, 1.0f) == 1.0f);

    // Hielo: no aguanta si no esta congelado; correr y montar rompen mas.
    CHECK(!hazard_ice_walkable(0.3f) && hazard_ice_break_chance(0.3f, 0.0f, 1.0f) == 1.0f);
    float walk = hazard_ice_break_chance(1.0f, 4.0f, 1.0f), run = hazard_ice_break_chance(1.0f, 7.5f, 1.0f);
    float ride = hazard_ice_break_chance(1.0f, 4.0f, 2.5f), thin = hazard_ice_break_chance(0.55f, 4.0f, 1.0f);
    CHECK(walk > 0.0f && walk < 0.01f && run > walk * 2.0f && ride > walk * 2.0f && thin > walk * 3.0f);
    CHECK(hazard_ice_break_chance(1.0f, 0.0f, 1.0f) < walk); // quieto, menos riesgo

    // Agua: hasta el tobillo es suelo seco; hasta el pecho se vadea; mas hondo se nada; el hielo firme se camina.
    CHECK(hazard_water_step(0.1f, 0.0f, WADE_PERSON) == WSTEP_DRY && hazard_water_step(0.8f, 0.0f, WADE_PERSON) == WSTEP_WADE);
    CHECK(hazard_water_step(2.0f, 0.0f, WADE_PERSON) == WSTEP_SWIM && hazard_water_step(2.0f, 1.0f, WADE_PERSON) == WSTEP_ICE);
    CHECK(hazard_water_step(2.0f, 0.3f, WADE_PERSON) == WSTEP_SWIM); // hielo delgado: no aguanta, se nada
    CHECK(hazard_water_step(0.8f, 0.0f, 0.5f) == WSTEP_SWIM);        // un animal chico nada donde una persona vadea
    CHECK(hazard_water_speed(WSTEP_DRY) == 1.0f && hazard_water_speed(WSTEP_ICE) == 1.0f);
    CHECK(hazard_water_speed(WSTEP_SWIM) < hazard_water_speed(WSTEP_WADE) && hazard_water_speed(WSTEP_WADE) < 1.0f);

    // Pesca en el hielo: sin peces o muy lejos no pica; cerca, un banco grande y la lanza ayudan.
    CHECK(hazard_ice_fish_chance(0, 1.0f, true) == 0.0f && hazard_ice_fish_chance(8, ICE_FISH_REACH + 1.0f, true) == 0.0f);
    float near = hazard_ice_fish_chance(8, 2.0f, false), far = hazard_ice_fish_chance(8, ICE_FISH_REACH - 1.0f, false);
    CHECK(near > far && far > 0.0f && near <= 0.4f);
    CHECK(hazard_ice_fish_chance(8, 2.0f, true) > near && hazard_ice_fish_chance(2, 2.0f, false) < near);
    CHECK(hazard_ice_fish_chance(30, 0.0f, true) <= 0.55f); // nunca seguro
}

static void test_hazards_sinkholes_and_desert(void) {
    const uint32_t seed = 1206u;
    // El desierto nunca toca el campamento, pero existe lejos.
    CHECK(biome_desert(seed, 0, 0) == 0.0f && biome_desert(seed, 150.0f, 100.0f) == 0.0f);
    int desert = 0;
    for (float x = -2000; x <= 2000; x += 80)
        for (float z = -2000; z <= 2000; z += 80) desert += biome_desert(seed, x, z) > 0.6f;
    CHECK(desert > 20);
    // Socavones: deterministas, dentro de su celda, y cambian de un dia al siguiente.
    int found = 0, moved = 0;
    for (int cx = -10; cx < 10; cx++)
        for (int cz = -10; cz < 10; cz++) {
            Sinkhole a, b, c;
            bool ha = hazard_sinkhole_cell(seed, 3, cx, cz, &a), hb = hazard_sinkhole_cell(seed, 3, cx, cz, &b);
            CHECK(ha == hb);
            if (!ha) continue;
            found++;
            CHECK(a.x == b.x && a.z == b.z && a.radius >= 1.8f && a.radius <= 3.2f);
            CHECK(a.x > cx * SINK_CELL && a.x < (cx + 1) * SINK_CELL && a.z > cz * SINK_CELL && a.z < (cz + 1) * SINK_CELL);
            if (!hazard_sinkhole_cell(seed, 4, cx, cz, &c) || fabsf(c.x - a.x) > 0.5f) moved++;
        }
    CHECK(found > 400 * SINK_CHANCE * 0.6f && found < 400 * SINK_CHANCE * 1.4f);
    CHECK(moved > found * 3 / 4);
    CHECK(!strcmp(sink_name(SINK_QUICKSAND), "arena movediza"));
}

static void test_hazards_qte(void) {
    Rng rng;
    rng_seed(&rng, 77u);
    Qte q;
    qte_start(&q, &rng, 7, 1.2f, 2);
    CHECK(q.state == QTE_RUNNING && q.len == 7);
    for (int i = 1; i < q.len; i++) CHECK(q.keys[i] != q.keys[i - 1] && q.keys[i] >= 0 && q.keys[i] < QTE_KEYS);
    // Acertar todo a tiempo gana.
    for (int i = 0; i < 7; i++) {
        qte_update(&q, 0.5f);
        CHECK(qte_press(&q, q.keys[q.pos]));
    }
    CHECK(q.state == QTE_WON && qte_progress(&q) == 1.0f && q.per_key < 1.2f);
    // Errores y demoras: con mas de max_mistakes se pierde.
    qte_start(&q, &rng, 7, 1.2f, 2);
    CHECK(!qte_press(&q, (q.keys[0] + 1) % QTE_KEYS) && q.mistakes == 1 && q.pos == 0);
    qte_update(&q, 1.3f); // se acabo el tiempo de la tecla
    CHECK(q.mistakes == 2 && q.state == QTE_RUNNING);
    qte_press(&q, (q.keys[0] + 1) % QTE_KEYS);
    CHECK(q.state == QTE_LOST && !qte_press(&q, q.keys[q.pos]));
}

static bool is_limb_part(int p) { return part_is_arm((BodyPart)p) || part_is_leg((BodyPart)p); }

static void test_health_wounds_bleeding_healing(void) {
    Rng rng;
    rng_seed(&rng, 42u);
    Health h;
    health_init(&h, 100.0f);
    CHECK(!strcmp(health_state_name(&h), "sano") && health_speed_scale(&h) == 1.0f);
    // Un corte serio en el muslo: sangra (femoral), frena y resta vida segun la zona.
    int w = health_hit(&h, &rng, 30.0f, WOUND_CUT, PART_THIGH_L);
    CHECK(w >= 0 && h.wounds[w].bleeding && fabsf(h.hp - (100.0f - 30.0f * part_damage_scale(PART_THIGH_L))) < 0.01f);
    CHECK(health_bleeding(&h) && health_speed_scale(&h) < 1.0f && health_attack_scale(&h) == 1.0f);
    char desc[96];
    wound_describe(&h.wounds[w], false, desc, sizeof(desc));
    CHECK(strstr(desc, "Corte en el muslo izquierdo") && strstr(desc, "sangra"));
    // Sin vendar, la sangre se va.
    float blood0 = h.blood;
    for (int i = 0; i < 60; i++) health_update(&h, &rng, 1.0f, false, 0.0f);
    CHECK(h.blood < blood0);
    // Vendar detiene el sangrado; en reposo la sangre y la vida vuelven y la herida cierra.
    CHECK(health_treat(&h) == 1 && !health_bleeding(&h) && h.wounds[w].treated);
    float blood1 = h.blood, hp1 = h.hp;
    for (int i = 0; i < 1200 && h.wound_count; i++) health_update(&h, &rng, 1.0f, true, 0.5f);
    CHECK(h.wound_count == 0 && h.blood > blood1 && h.hp > hp1);

    // Un golpe fuerte en el antebrazo lo rompe; la fractura no sana sin entablillar.
    Health f;
    health_init(&f, 100.0f);
    int fr = health_hit(&f, &rng, 60.0f, WOUND_BRUISE, PART_FOREARM_R);
    CHECK(f.wounds[fr].kind == WOUND_FRACTURE && health_attack_scale(&f) < 0.7f);
    float sev = f.wounds[fr].severity;
    for (int i = 0; i < 600; i++) health_update(&f, &rng, 1.0f, true, 0.0f);
    CHECK(f.wound_count == 1 && f.wounds[0].severity == sev);
    health_daily(&f, 0.0f);
    CHECK(f.wounds[0].severity == sev); // ni con un dia de descanso
    health_daily(&f, 0.5f);              // el curandero la entablilla
    CHECK(f.wounds[0].treated && f.wounds[0].severity < sev);

    // Zonas: el mismo golpe pesa distinto segun donde cae.
    CHECK(part_damage_scale(PART_NECK) > part_damage_scale(PART_HEAD));
    CHECK(part_damage_scale(PART_HEAD) > part_damage_scale(PART_THORAX));
    CHECK(part_damage_scale(PART_THORAX) > part_damage_scale(PART_THIGH_L));
    CHECK(part_damage_scale(PART_UPPER_ARM_L) > part_damage_scale(PART_FOREARM_L));
    CHECK(part_bleed_scale(PART_NECK) > part_bleed_scale(PART_FOREARM_R));
    Health hn, ha;
    health_init(&hn, 100.0f);
    health_init(&ha, 100.0f);
    health_hit(&hn, &rng, 20.0f, WOUND_CUT, PART_NECK);
    health_hit(&ha, &rng, 20.0f, WOUND_CUT, PART_FOREARM_L);
    CHECK(hn.hp < ha.hp - 25.0f && hn.wounds[0].severity > ha.wounds[0].severity);
    for (int i = 0; i < 20; i++) health_update(&hn, &rng, 1.0f, false, 0.0f), health_update(&ha, &rng, 1.0f, false, 0.0f);
    CHECK(hn.blood < ha.blood); // el cuello sangra mucho mas
    CHECK(part_is_arm(PART_FOREARM_R) && part_is_leg(PART_SHIN_L) && !part_is_arm(PART_NECK));
    for (int i = 0; i < 20; i++) CHECK(is_limb_part(health_random_limb(&rng)));

    // La misma herida sin tratar empeora en vez de duplicarse.
    Health g;
    health_init(&g, 100.0f);
    health_hit(&g, &rng, 10.0f, WOUND_BITE, PART_THORAX);
    health_hit(&g, &rng, 10.0f, WOUND_BITE, PART_THORAX);
    CHECK(g.wound_count == 1 && g.wounds[0].severity > 0.18f);
    // Fieras: las mismas zonas con nombres de animal.
    Health b;
    health_init_beast(&b, 60.0f);
    int bw = health_hit(&b, &rng, 10.0f, WOUND_CUT, PART_SHIN_R);
    wound_describe(&b.wounds[bw], b.beast, desc, sizeof(desc));
    CHECK(strstr(desc, "pata trasera derecha") != NULL);

    // Abatido al quedarse sin vida; muerto si se desangra.
    Health d;
    health_init(&d, 50.0f);
    health_hit(&d, &rng, 50.0f, WOUND_CUT, PART_THORAX);
    CHECK(d.down && !d.dead && health_speed_scale(&d) == 0.0f && !strcmp(health_state_name(&d), "abatido"));
    for (int i = 0; i < 2000 && !d.dead; i++) health_update(&d, &rng, 1.0f, false, 0.0f);
    CHECK(d.dead && !strcmp(health_state_name(&d), "muerto"));
    // Revivir a un abatido que no murio.
    Health r;
    health_init(&r, 100.0f);
    health_hit(&r, &rng, 90.0f, WOUND_BRUISE, PART_THORAX);
    CHECK(r.down && !r.dead);
    health_revive(&r);
    CHECK(!r.down && r.hp > 25.0f);
    // Las zonas al azar caen sobre todo en el tronco.
    int trunk = 0;
    for (int i = 0; i < 400; i++) {
        Health x;
        health_init(&x, 100.0f);
        int k = health_hit(&x, &rng, 5.0f, WOUND_BRUISE, PART_RANDOM);
        BodyPart pp = x.wounds[k].part;
        trunk += pp == PART_THORAX || pp == PART_ABDOMEN || pp == PART_PELVIS;
    }
    CHECK(trunk > 140 && trunk < 240);
}

static void test_troop_name_is_woman(void) {
    // Las de la tribu inicial (main.c) y las de las listas de reclutas, rescatados y grandes guerreros.
    CHECK(troop_name_is_woman("Borte") && troop_name_is_woman("Altani") && troop_name_is_woman("Temulun"));
    CHECK(troop_name_is_woman("Khulan") && troop_name_is_woman("Tsetseg") && troop_name_is_woman("Khutulun"));
    CHECK(!troop_name_is_woman("Subotai") && !troop_name_is_woman("Jebe") && !troop_name_is_woman("Batu"));
    CHECK(!troop_name_is_woman("Bandido 12") && !troop_name_is_woman("") && !troop_name_is_woman(NULL));
}

static AmbIn amb_base(void) {
    AmbIn in = {0};
    in.rio = in.cascada = in.mar = in.fuego = AMB_LEJOS;
    in.luz = 1.0f;
    return in;
}

static void test_sonido_ambiente(void) {
    float o[AMB_COUNT];
    // La estepa a mediodia, despejada: solo el viento, y mas con viento fuerte.
    AmbIn in = amb_base();
    in.abierto = 1.0f;
    in.viento = 0.2f;
    amb_mix(&in, o);
    float calmo = o[AMB_VIENTO];
    CHECK(calmo > 0.3f && o[AMB_BOSQUE_DIA] == 0.0f && o[AMB_RIO] == 0.0f && o[AMB_CUEVA] == 0.0f);
    CHECK(o[AMB_FUEGO] == 0.0f && o[AMB_LLUVIA] == 0.0f && o[AMB_TORMENTA] == 0.0f && o[AMB_MAR] == 0.0f);
    in.viento = 1.0f;
    amb_mix(&in, o);
    CHECK(o[AMB_VIENTO] > calmo && o[AMB_VIENTO] <= 1.0f);
    // El bosque: de dia los pajaros, de noche los grillos; frena el viento.
    in = amb_base();
    in.bosque = 1.0f;
    in.viento = 0.2f;
    amb_mix(&in, o);
    CHECK(o[AMB_BOSQUE_DIA] > 0.99f && o[AMB_BOSQUE_NOCHE] == 0.0f && o[AMB_VIENTO] < calmo * 0.5f);
    in.luz = 0.0f;
    amb_mix(&in, o);
    CHECK(o[AMB_BOSQUE_NOCHE] > 0.99f && o[AMB_BOSQUE_DIA] == 0.0f);
    // Con lluvia, el bosque calla a medias; la tormenta reemplaza a la lluvia.
    in.luz = 1.0f;
    in.lluvia = 1.0f;
    amb_mix(&in, o);
    CHECK(o[AMB_LLUVIA] > 0.99f && o[AMB_BOSQUE_DIA] < 0.35f && o[AMB_BOSQUE_DIA] > 0.0f);
    in.tormenta = 1.0f;
    amb_mix(&in, o);
    CHECK(o[AMB_TORMENTA] > 0.99f && o[AMB_LLUVIA] == 0.0f);
    // La ventisca: el viento entero en lo abierto; en el bosque, menos, pero mas que cualquier viento de bosque.
    in = amb_base();
    in.abierto = 1.0f;
    in.ventisca = 1.0f;
    amb_mix(&in, o);
    CHECK(o[AMB_VIENTO] > 0.99f);
    in = amb_base();
    in.bosque = 1.0f;
    in.viento = 1.0f;
    amb_mix(&in, o);
    float bosque_ventoso = o[AMB_VIENTO];
    in.ventisca = 1.0f;
    amb_mix(&in, o);
    CHECK(o[AMB_VIENTO] > 0.55f && o[AMB_VIENTO] < 0.65f && o[AMB_VIENTO] > 3.0f * bosque_ventoso);
    // El rio: entero de cerca, nada de lejos, y baja sin saltos al alejarse.
    in = amb_base();
    float antes = 2.0f;
    bool baja = true;
    for (float d = 0.0f; d <= 60.0f; d += 0.5f) {
        in.rio = d;
        amb_mix(&in, o);
        baja &= o[AMB_RIO] <= antes && antes - o[AMB_RIO] < 0.06f + (d == 0.0f);
        antes = o[AMB_RIO];
        if (d == 3.0f) CHECK(o[AMB_RIO] == 1.0f);
        if (d == 25.0f) CHECK(o[AMB_RIO] > 0.2f && o[AMB_RIO] < 0.8f);
    }
    CHECK(baja && antes == 0.0f);
    // La cascada se oye de mas lejos que el rio, y el mar de mas lejos que la cascada.
    in = amb_base();
    in.rio = in.cascada = in.mar = 40.0f;
    amb_mix(&in, o);
    CHECK(o[AMB_RIO] < o[AMB_CASCADA] && o[AMB_CASCADA] < o[AMB_MAR]);
    // En la cueva, solo la cueva y la fogata: ni el viento, ni la lluvia, ni el rio de afuera.
    in = amb_base();
    in.cueva = true;
    in.abierto = in.viento = in.lluvia = in.bosque = 1.0f;
    in.rio = 1.0f;
    in.fuego = 5.0f;
    amb_mix(&in, o);
    CHECK(o[AMB_CUEVA] == 1.0f && o[AMB_FUEGO] > 0.5f);
    CHECK(o[AMB_VIENTO] == 0.0f && o[AMB_LLUVIA] == 0.0f && o[AMB_RIO] == 0.0f && o[AMB_BOSQUE_DIA] == 0.0f);
    // Cualquier entrada da volumenes en [0, 1] (aun fuera de rango).
    Rng rng;
    rng_seed(&rng, 77u);
    bool rango = true;
    for (int i = 0; i < 2000; i++) {
        AmbIn r;
        float *campo[] = {&r.bosque, &r.abierto, &r.luz, &r.viento, &r.lluvia, &r.tormenta, &r.ventisca};
        for (int k = 0; k < 7; k++) *campo[k] = -1.0f + 3.0f * rng_float(&rng);
        float *dist[] = {&r.rio, &r.cascada, &r.mar, &r.fuego};
        for (int k = 0; k < 4; k++) *dist[k] = -5.0f + 205.0f * rng_float(&rng);
        r.cueva = rng_next(&rng) & 1u;
        amb_mix(&r, o);
        for (int k = 0; k < AMB_COUNT; k++) rango &= o[k] >= 0.0f && o[k] <= 1.0f;
    }
    CHECK(rango);
    // El volumen sigue al objetivo sin pasarse; tau 0 salta, dt 0 se queda.
    float v = 0.0f;
    for (int i = 0; i < 120; i++) v = amb_follow(v, 1.0f, 1.0f / 60.0f, 0.5f);
    CHECK(v > 0.85f && v < 1.0f);
    CHECK(fabsf(amb_follow(0.0f, 1.0f, 0.5f, 0.5f) - (1.0f - expf(-1.0f))) < 1e-5f);
    CHECK(amb_follow(0.3f, 1.0f, 0.1f, 0.0f) == 1.0f && amb_follow(0.3f, 1.0f, 0.0f, 0.5f) == 0.3f);
    // Los pasos: el agua manda sobre la madera, la madera sobre la roca.
    CHECK(amb_suelo(true, true, true) == SUELO_AGUA && amb_suelo(false, true, true) == SUELO_MADERA);
    CHECK(amb_suelo(false, false, true) == SUELO_PIEDRA && amb_suelo(false, false, false) == SUELO_TIERRA);
    CHECK(amb_paso_cada(true) < amb_paso_cada(false) && fabsf(amb_paso_cada(false) - 0.6665f) < 0.01f);
    // El eco de los pasos (D11): afuera no vuelve; en la cueva, cada vez mas tarde y mas bajo, y el de la piedra, con mas
    // cola que el de la tierra.
    float ed[AMB_ECOS_MAX], eg[AMB_ECOS_MAX];
    CHECK(amb_eco(SUELO_PIEDRA, false, ed, eg, AMB_ECOS_MAX) == 0 && amb_eco(SUELO_TIERRA, false, ed, eg, AMB_ECOS_MAX) == 0);
    int ne_tierra = amb_eco(SUELO_TIERRA, true, ed, eg, AMB_ECOS_MAX), ne = amb_eco(SUELO_PIEDRA, true, ed, eg, AMB_ECOS_MAX);
    CHECK(ne_tierra >= 1 && ne > ne_tierra && ne <= AMB_ECOS_MAX && amb_eco(SUELO_PIEDRA, true, ed, eg, 2) == 2);
    for (int i = 0; i < ne; i++) {
        CHECK(ed[i] > 0.05f && ed[i] < 1.0f && eg[i] > 0.0f && eg[i] < 0.5f);
        if (i) CHECK(ed[i] > ed[i - 1] && eg[i] < eg[i - 1]);
    }
}

static void test_troop_health_daily(void) {
    Kingdom k;
    kingdom_init_iron_khanate(&k);
    Troop t;
    troop_init(&t, &k);
    int a = troop_recruit(&t, "Herido", 0);
    int healer = troop_recruit(&t, "Curandera", 0);
    Rng rng;
    rng_seed(&rng, 9u);
    CHECK(troop_healer_skill(&t) == 0.0f);
    troop_assign_role(&t, healer, ROLE_HEALER);
    CHECK(troop_healer_skill(&t) == 0.5f);
    Member *m = troop_find(&t, a);
    CHECK(m->health.hp_max == 100.0f && !m->health.down);
    health_hit(&m->health, &rng, 40.0f, WOUND_CUT, PART_UPPER_ARM_L);
    CHECK(health_bleeding(&m->health));
    troop_process_day(&t, &rng);
    m = troop_find(&t, a);
    CHECK(!health_bleeding(&m->health) && m->health.hp > 70.0f); // el curandero lo vendo
    // Un gran guerrero aguanta mas.
    Champion c;
    champion_generate(&c, &rng);
    int ch = troop_add_champion(&t, &c, STATUS_ACTIVE);
    CHECK(fabsf(troop_find(&t, ch)->health.hp_max - 100.0f * c.stats.size * c.stats.endurance) < 0.01f);
}

static void test_combat_weapons_and_enemies(void) {
    WeaponStats fist = weapon_stats(""), sable = weapon_stats("arma.corta.sable");
    WeaponStats steel = weapon_stats("arma.corta.sable_acero"), spear = weapon_stats("arma.larga.lanza");
    WeaponStats bow = weapon_stats("arma.distancia.arco_compuesto"), mace = weapon_stats("arma.corta.maza");
    CHECK(fist.wound == WOUND_BRUISE && fist.damage < sable.damage && steel.damage > sable.damage);
    CHECK(spear.spear && spear.reach > sable.reach && mace.wound == WOUND_BRUISE && bow.damage == fist.damage);
    CHECK(weapon_stats("utileria.objeto.antorcha").damage == fist.damage);
    // Enemigos: todos con modelo del inventario; los fanaticos no huyen (las fieras son fauna: src/sim/animals.h).
    for (int k = 0; k < ENEMY_COUNT; k++) {
        const EnemyDef *d = enemy_def((EnemyKind)k);
        CHECK(d->hp > 0 && d->damage > 0 && d->model && d->model[0]);
    }
    CHECK(enemy_def(ENEMY_FANATIC)->flee_at == 0.0f && !enemy_def(ENEMY_BANDIT)->beast);
    // Escudo: solo de frente.
    CHECK(combat_block_chance(true, 0.9f) > 0.5f && combat_block_chance(true, -0.5f) == 0.0f);
    CHECK(combat_block_chance(false, 1.0f) == 0.0f);
    Rng rng;
    rng_seed(&rng, 5u);
    for (int i = 0; i < 50; i++) {
        float d = combat_damage(20.0f, 1.0f, 1.0f, false, &rng);
        CHECK(d >= 16.0f && d <= 24.0f);
        CHECK(combat_damage(20.0f, 1.0f, 1.0f, true, &rng) <= 24.0f * 0.15f);
        CHECK(combat_damage(20.0f, 1.0f, 0.5f, false, &rng) <= 12.0f); // brazo herido: golpea menos
    }
}

// El renombre (D8): sin combates ganados, nadie huye (a muerte); cada combate ganado suma a la racha y a los ganados, y
// con ellos el miedo, hasta su tope; caer corta la racha (no los ganados ni la mejor). La fiera de la guarida es fiera.
static void test_renown(void) {
    Renown r = { 0 };
    CHECK(renown_fear(&r) == 0.0f && renown_rank(&r) == 0);
    float last = 0.0f;
    for (int i = 1; i <= 30; i++) {
        renown_win(&r);
        float f = renown_fear(&r);
        CHECK(r.wins == i && r.streak == i && r.best == i && f >= last && f <= RENOWN_FEAR_MAX);
        CHECK(i > 1 || (f > 0.0f && renown_rank(&r) == 1));
        last = f;
    }
    CHECK(last == RENOWN_FEAR_MAX && renown_rank(&r) == 3);
    renown_fall(&r);
    CHECK(r.streak == 0 && r.wins == 30 && r.best == 30 && renown_fear(&r) < last && renown_fear(&r) > 0.0f);
    Renown s = { 0 }, t = { 0 };
    for (int i = 0; i < 4; i++) renown_win(&s), renown_win(&t);
    renown_fall(&t);
    renown_win(&t);
    CHECK(renown_fear(&s) > renown_fear(&t)); // la racha pesa mas que los ganados
    for (int k = 0; k < 4; k++) CHECK(renown_rank_name(k) && renown_rank_name(k)[0]);
    CHECK(enemy_def(ENEMY_BEAST)->beast && enemy_def(ENEMY_BEAST)->flee_at == 0.0f && !enemy_def(ENEMY_BEAST)->ranged);
}

static void test_body_zones_raycast(void) {
    BodyPose b;
    BodyPoseParams pp = { .scale = 1.0f };
    body_pose(&b, &pp);
    // Un rayo horizontal de frente (desde +Z hacia -Z) a cada altura da en su zona.
    struct { float y, x; int part; } shots[] = {
        { 1.64f, 0.0f, PART_HEAD },        { 1.49f, 0.0f, PART_NECK },        { 1.30f, 0.0f, PART_THORAX },
        { 1.06f, 0.0f, PART_ABDOMEN },     { 0.90f, 0.0f, PART_PELVIS },      { 1.25f, 0.22f, PART_UPPER_ARM_L },
        { 0.95f, 0.24f, PART_FOREARM_L },  { 0.65f, 0.10f, PART_THIGH_L },    { 0.25f, -0.10f, PART_SHIN_R },
    };
    for (size_t i = 0; i < sizeof(shots) / sizeof(shots[0]); i++) {
        float t = 0.0f;
        int hit = body_raycast(&b, (V3){ shots[i].x, shots[i].y, 5.0f }, (V3){ 0, 0, -10.0f }, 1.0f, &t);
        CHECK(hit == shots[i].part);
        CHECK(t > 0.4f && t < 0.5f); // el cuerpo esta en z ~ 0
    }
    // Por encima de la cabeza o al costado no da en nada.
    CHECK(body_raycast(&b, (V3){ 0, 2.0f, 5.0f }, (V3){ 0, 0, -10.0f }, 1.0f, NULL) == -1);
    CHECK(body_raycast(&b, (V3){ 1.0f, 1.3f, 5.0f }, (V3){ 0, 0, -10.0f }, 1.0f, NULL) == -1);
    // Un rayo corto que no llega tampoco.
    CHECK(body_raycast(&b, (V3){ 0, 1.3f, 5.0f }, (V3){ 0, 0, -1.0f }, 1.0f, NULL) == -1);
    // Tendido: a la altura del pecho de pie no hay nada; a ras de suelo, si.
    BodyPoseParams down = { .down = true, .scale = 1.0f };
    BodyPose d;
    body_pose(&d, &down);
    CHECK(body_raycast(&d, (V3){ 0, 1.3f, 5.0f }, (V3){ 0, 0, -10.0f }, 1.0f, NULL) == -1);
    CHECK(body_raycast(&d, (V3){ 0, 3.0f, 0.0f }, (V3){ 0, -5.0f, 0 }, 1.0f, NULL) >= 0);
    // Andar mueve las piernas; golpear sube el brazo derecho.
    BodyPoseParams walk = { .walk = 1.0f, .walk_phase = 1.57f, .scale = 1.0f };
    BodyPose w;
    body_pose(&w, &walk);
    CHECK(w.seg[PART_SHIN_L].b.z > 0.2f && w.seg[PART_SHIN_R].b.z < -0.1f);
    BodyPoseParams atk = { .attack = 1.0f, .scale = 1.0f };
    BodyPose a;
    body_pose(&a, &atk);
    CHECK(a.seg[PART_FOREARM_R].b.y > b.seg[PART_FOREARM_R].b.y + 0.5f);
    // Mundo <-> local: un punto delante del cuerpo queda en +Z local.
    V3 l = body_to_local((V3){ 10.0f + sinf(0.7f) * 2.0f, 1.0f, 5.0f + cosf(0.7f) * 2.0f }, (V3){ 10, 0, 5 }, 0.7f);
    CHECK(fabsf(l.z - 2.0f) < 1e-3f && fabsf(l.x) < 1e-3f && fabsf(l.y - 1.0f) < 1e-3f);
    V3 back = body_to_world(l, (V3){ 10, 0, 5 }, 0.7f);
    CHECK(fabsf(back.x - (10.0f + sinf(0.7f) * 2.0f)) < 1e-3f);
}

static void test_armor_pieces_materials(void) {
    Rng rng;
    rng_seed(&rng, 3u);
    Armor a;
    memset(&a, 0, sizeof(a));
    CHECK(!armor_equip(&a, "arma.corta.sable") && !armor_equip(&a, "armadura.montura.barda_cuero"));
    CHECK(armor_equip(&a, "armadura.casco.escamas_hierro") && a.slot[SLOT_HELMET].material == MAT_IRON);
    CHECK(armor_equip(&a, "armadura.torso.fieltro") && a.slot[SLOT_TORSO].material == MAT_FELT);
    CHECK(armor_equip(&a, "armadura.grebas.culto") && a.slot[SLOT_GREAVES].material == MAT_BRONZE);
    CHECK(armor_equip(&a, "armadura.cuello.malla") && a.slot[SLOT_NECK].mail);
    // Solo protege las zonas que cubre.
    CHECK(armor_protection(&a, PART_HEAD) > 0.4f && armor_protection(&a, PART_FOREARM_L) == 0.0f);
    CHECK(armor_protection(&a, PART_HEAD) > armor_protection(&a, PART_THORAX)); // hierro > fieltro
    // Un golpe en el casco de hierro: llega mucho menos, y el corte llega como golpe.
    float total = 0.0f;
    int bruised = 0;
    for (int i = 0; i < 100; i++) {
        Armor fresh;
        memset(&fresh, 0, sizeof(fresh));
        armor_equip(&fresh, "armadura.casco.escamas_hierro");
        WoundKind k = WOUND_CUT;
        total += armor_absorb(&fresh, PART_HEAD, &k, false, 20.0f, &rng, NULL);
        bruised += k == WOUND_BRUISE;
    }
    CHECK(total / 100.0f < 11.0f && bruised > 60);
    // Sin pieza en la zona: pasa todo.
    WoundKind k = WOUND_CUT;
    CHECK(armor_absorb(&a, PART_FOREARM_R, &k, false, 20.0f, &rng, NULL) == 20.0f && k == WOUND_CUT);
    // Durabilidad: los golpes la gastan y al final se rompe; rota no protege.
    Armor w;
    memset(&w, 0, sizeof(w));
    armor_equip(&w, "armadura.casco.fieltro");
    bool broke = false;
    for (int i = 0; i < 200 && !broke; i++) {
        WoundKind kk = WOUND_CUT;
        armor_absorb(&w, PART_HEAD, &kk, false, 25.0f, &rng, &broke);
    }
    CHECK(broke && w.slot[SLOT_HELMET].durability == 0.0f && armor_protection(&w, PART_HEAD) == 0.0f);
    armor_repair(&w, 0.5f);
    CHECK(w.slot[SLOT_HELMET].durability == 30.0f && armor_protection(&w, PART_HEAD) > 0.0f);
    // El hierro dura mas que el fieltro con los mismos golpes.
    Armor fe, fl;
    memset(&fe, 0, sizeof(fe));
    memset(&fl, 0, sizeof(fl));
    armor_equip(&fe, "armadura.torso.escamas_hierro");
    armor_equip(&fl, "armadura.torso.fieltro");
    for (int i = 0; i < 6; i++) {
        WoundKind k1 = WOUND_CUT, k2 = WOUND_CUT;
        rng_seed(&rng, 100u + (unsigned)i);
        armor_absorb(&fe, PART_THORAX, &k1, false, 20.0f, &rng, NULL);
        rng_seed(&rng, 100u + (unsigned)i);
        armor_absorb(&fl, PART_THORAX, &k2, false, 20.0f, &rng, NULL);
    }
    CHECK(fe.slot[SLOT_TORSO].durability / fe.slot[SLOT_TORSO].durability_max >
          fl.slot[SLOT_TORSO].durability / fl.slot[SLOT_TORSO].durability_max);
    // La malla para menos las flechas que el filo.
    CHECK(armor_speed_scale(&a) < 1.0f && armor_speed_scale(&a) > 0.6f);
    // Impacto completo con armadura: menos vida perdida que sin ella.
    Health h1, h2;
    health_init(&h1, 100.0f);
    health_init(&h2, 100.0f);
    Armor full;
    memset(&full, 0, sizeof(full));
    armor_equip(&full, "armadura.torso.escamas_hierro");
    float absorbed = 0.0f;
    float lost1 = 0.0f, lost2 = 0.0f;
    for (int i = 0; i < 20; i++) {
        float hp1 = h1.hp, hp2 = h2.hp;
        combat_apply_hit(&h1, &full, &rng, 10.0f, WOUND_CUT, PART_THORAX, false, &absorbed, NULL);
        combat_apply_hit(&h2, NULL, &rng, 10.0f, WOUND_CUT, PART_THORAX, false, NULL, NULL);
        lost1 += hp1 - h1.hp, lost2 += hp2 - h2.hp;
        armor_repair(&full, 1.0f);
    }
    CHECK(lost1 < lost2 * 0.7f);
}

static void test_ballistics_trajectories(void) {
    const RangedDef *bow = ranged_def("arma.distancia.arco_simple");
    const RangedDef *xbow = ranged_def("arma.distancia.ballesta");
    const RangedDef *sling = ranged_def("arma.distancia.honda");
    CHECK(bow && xbow && sling && !ranged_def("arma.corta.sable") && !ranged_def(""));
    // v = sqrt(2E/m): mas potencia, mas rapido; mas masa, mas lento.
    float vb = ranged_muzzle_speed(bow, 1.0f), vx = ranged_muzzle_speed(xbow, 1.0f), vs = ranged_muzzle_speed(sling, 1.0f);
    CHECK(fabsf(vb - sqrtf(2.0f * 75.0f / 0.030f)) < 0.01f);
    CHECK(ranged_muzzle_speed(ranged_def("arma.distancia.arco_compuesto"), 1.0f) > vb); // el reflejo: mas tension
    CHECK(vx < vb && vs < vx);                                   // el virote pesa el doble
    CHECK(ranged_muzzle_speed(bow, 0.3f) < vb * 0.6f);            // poco tenso, poca velocidad
    CHECK(ranged_muzzle_speed(xbow, 0.0f) == vx);                 // la ballesta no se tensa a mano
    // Curva: un tiro horizontal cae con la distancia, y mas cuanto mas lento.
    V3 pts[400];
    int n = ballistic_trace(PROJ_ARROW, (V3){ 0, 1.5f, 0 }, 0.0f, 0.0f, vb, 0.02f, -50.0f, pts, 400);
    CHECK(n > 10);
    float drop30 = 0.0f, drop60 = 0.0f;
    for (int i = 1; i < n; i++) {
        if (pts[i - 1].z < 30.0f && pts[i].z >= 30.0f) drop30 = 1.5f - pts[i].y;
        if (pts[i - 1].z < 60.0f && pts[i].z >= 60.0f) drop60 = 1.5f - pts[i].y;
    }
    CHECK(drop30 > 0.5f && drop60 > drop30 * 3.0f);
    // La resistencia del aire frena: llega con menos energia de la que salio.
    Projectile p;
    projectile_launch(&p, PROJ_ARROW, (V3){ 0, 1.5f, 0 }, 0.0f, 0.05f, vb);
    float e0 = projectile_energy(&p), d0 = projectile_damage(&p);
    for (int i = 0; i < 100; i++) projectile_step(&p, 0.01f);
    CHECK(projectile_energy(&p) < e0 && projectile_damage(&p) < d0);
    CHECK(d0 > 20.0f && d0 < 35.0f); // una flecha tensa hiere como un sable
    // El mosquete pega mucho mas fuerte.
    Projectile m;
    projectile_launch(&m, PROJ_BALL, (V3){ 0, 0, 0 }, 0.0f, 0.0f, ranged_muzzle_speed(ranged_def("arma.distancia.mosquete"), 1));
    CHECK(projectile_damage(&m) > 100.0f);
    // A igual velocidad, el proyectil pesado conserva mas su velocidad.
    Projectile light, heavy;
    projectile_launch(&light, PROJ_ARROW, (V3){ 0, 0, 0 }, 0.0f, 0.0f, 60.0f);
    projectile_launch(&heavy, PROJ_BOLT, (V3){ 0, 0, 0 }, 0.0f, 0.0f, 60.0f);
    for (int i = 0; i < 100; i++) projectile_step(&light, 0.01f), projectile_step(&heavy, 0.01f);
    CHECK(heavy.vel.z > light.vel.z);
    // Puntería balistica: el angulo resuelto da en el blanco.
    V3 from = { 0, 1.5f, 0 }, target = { 20.0f, 1.2f, 30.0f };
    float pitch = 0.0f;
    CHECK(ballistic_solve(PROJ_ARROW, from, target, vb, &pitch));
    float yaw = atan2f(target.x - from.x, target.z - from.z);
    Projectile s;
    projectile_launch(&s, PROJ_ARROW, from, yaw, pitch, vb);
    float best = 1e9f, dist_t = sqrtf(20.0f * 20.0f + 30.0f * 30.0f);
    for (int i = 0; i < 400; i++) {
        projectile_step(&s, 0.005f);
        float dd = sqrtf(s.pos.x * s.pos.x + s.pos.z * s.pos.z);
        if (fabsf(dd - dist_t) < 0.5f) best = fminf(best, fabsf(s.pos.y - target.y));
    }
    CHECK(best < 0.3f);
    // Fuera de alcance no hay solucion.
    CHECK(!ballistic_solve(PROJ_STONE, from, (V3){ 0, 0, 2000.0f }, vs, &pitch));
}

// La lanza ligera tambien se arroja (J con ella en la mano): no es un arma a distancia (en la mano pelea cuerpo a
// cuerpo), sale despacio, pega mas fuerte que una flecha y llega mas cerca; su municion es ella misma.
static void test_ballistics_javelin(void) {
    const RangedDef *jv = throw_def("arma.larga.lanza");
    CHECK(jv && jv->projectile == PROJ_JAVELIN && throw_def("arma.larga.lanza_acero") && throw_def("arma.larga.lanza_bronce"));
    CHECK(!throw_def("arma.larga.lanza_pesada") && !throw_def("arma.larga.guja") && !throw_def("arma.corta.sable") && !throw_def("") &&
          !throw_def(NULL));
    CHECK(!ranged_def("arma.larga.lanza") && !strcmp(projectile_def(PROJ_JAVELIN)->ammo, "arma.larga.lanza"));
    float v = ranged_muzzle_speed(jv, 1.0f), va = ranged_muzzle_speed(ranged_def("arma.distancia.arco_simple"), 1.0f);
    CHECK(v > 15.0f && v < 30.0f && v < va * 0.5f);
    Projectile jav, arrow;
    projectile_launch(&jav, PROJ_JAVELIN, (V3){ 0, 1.5f, 0 }, 0.0f, 0.0f, v);
    projectile_launch(&arrow, PROJ_ARROW, (V3){ 0, 1.5f, 0 }, 0.0f, 0.0f, va);
    CHECK(projectile_damage(&jav) > projectile_damage(&arrow));
    CHECK(ranged_muzzle_speed(jv, 0.2f) < v * 0.6f); // sin preparar el tiro, sale floja
    // A 30 grados cae entre 20 y 55 m; con la mira, da a un blanco a 18 m; a 90 m no llega.
    V3 pts[400];
    int n = ballistic_trace(PROJ_JAVELIN, (V3){ 0, 1.5f, 0 }, 0.0f, 0.52f, v, 0.02f, 0.0f, pts, 400);
    CHECK(n > 2 && pts[n - 1].z > 20.0f && pts[n - 1].z < 55.0f);
    float pitch = 0.0f;
    CHECK(ballistic_solve(PROJ_JAVELIN, (V3){ 0, 1.5f, 0 }, (V3){ 0, 1.2f, 18.0f }, v, &pitch) && pitch > 0.0f && pitch < 0.6f);
    CHECK(!ballistic_solve(PROJ_JAVELIN, (V3){ 0, 1.5f, 0 }, (V3){ 0, 1.2f, 90.0f }, v, &pitch));
    // La estocada de la lanza y de la pica entra de punta (la armadura la para como a un proyectil); la guja y la
    // alabarda cortan.
    CHECK(weapon_stats("arma.larga.lanza").pierce && weapon_stats("arma.larga.lanza_pesada").pierce);
    CHECK(weapon_stats("arma.larga.lanza").spear && !weapon_stats("arma.larga.guja").pierce && weapon_stats("arma.larga.guja").spear);
}

static void test_memmap_markers_toggle(void) {
    MemoryMap m;
    memmap_init(&m);
    CHECK(memmap_toggle_marker(&m, 10.0f, 5.0f, MARKER_INTEREST, 6.0f));
    CHECK(m.marker_count == 1);
    CHECK(!memmap_toggle_marker(&m, 12.0f, 6.0f, MARKER_INTEREST, 6.0f)); // cerca: la quita
    CHECK(m.marker_count == 0);
    for (int i = 0; i < MEMMAP_MAX_MARKERS; i++) memmap_toggle_marker(&m, i * 50.0f, 0, MARKER_DANGER, 6.0f);
    CHECK(m.marker_count == MEMMAP_MAX_MARKERS);
    CHECK(!memmap_toggle_marker(&m, 0, 900.0f, MARKER_DANGER, 6.0f)); // lleno
    memmap_free(&m);
}

static void test_memmap_covers_whole_world_sparsely(void) {
    MemoryMap m;
    memmap_init(&m);
    float now = 0.0f;
    // Muy lejos del origen y en coordenadas negativas: funciona igual.
    walk(&m, 50000.0f, -80000.0f, 2.0f, &now);
    walk(&m, -123456.0f, 98765.0f, 2.0f, &now);
    CHECK(memmap_light(&m, 50000.0f, -80000.0f, now) > 0.0f);
    CHECK(memmap_light(&m, -123456.0f, 98765.0f, now) > 0.0f);
    CHECK(memmap_light(&m, 0, 0, now) == 0.0f);
    // Solo se guardan las zonas visitadas (como mucho 4 paginas por visita).
    CHECK(m.page_count >= 2 && m.page_count <= 8);
    // Un recorrido largo agranda la tabla sin perder lo aprendido.
    for (int i = 0; i < 200; i++) walk(&m, i * 130.0f, 0, 0.2f, &now);
    CHECK(m.page_count > 64);
    CHECK(memmap_light(&m, 50000.0f, -80000.0f, now) > 0.0f);
    memmap_free(&m);
}

// ---------------------------------------------------------------- grandes guerreros
static void test_champions_are_scarce(void) {
    Rng r;
    rng_seed(&r, 99);
    int hits = 0;
    for (int i = 0; i < 20000; i++) hits += champion_appears(&r, CHAMPION_DEFAULT_CHANCE);
    CHECK(hits > 20000 * 0.03f && hits < 20000 * 0.05f); // ~4 %: escasos, pero sin limite
}

static void test_champion_generation_is_deterministic(void) {
    Rng a, b;
    rng_seed(&a, 7);
    rng_seed(&b, 7);
    Champion ca, cb;
    champion_generate(&ca, &a);
    champion_generate(&cb, &b);
    CHECK(memcmp(&ca, &cb, sizeof(ca)) == 0);
}

static void test_champion_gifts_shape_stats(void) {
    Rng r;
    rng_seed(&r, 2024);
    unsigned seen_gifts = 0;
    int origins[8] = { 0 }, aspirations[8] = { 0 };
    for (int i = 0; i < 400; i++) {
        Champion c;
        champion_generate(&c, &r);
        int n = champion_gift_count(&c);
        CHECK(n >= 1 && n <= 3);
        CHECK(c.name[0] && c.epithet[0]);
        CHECK(c.traits != 0); // la aspiracion fija un rasgo de tropa
        seen_gifts |= c.gifts;
        origins[c.origin]++;
        aspirations[c.aspiration]++;
        if (c.gifts & GIFT_TALL) CHECK(c.stats.size >= 1.2f);
        else CHECK(c.stats.size == 1.0f);
        if (c.gifts & GIFT_SWIFT) CHECK(c.stats.speed > 1.1f);
        if (c.gifts & GIFT_STRONG) CHECK(c.stats.strength >= 1.3f);
        if (c.gifts & GIFT_ENDURING) CHECK(c.stats.endurance >= 1.3f);
        if (c.gifts & GIFT_MARKSMAN) CHECK(c.stats.aim >= 1.3f);
        if (c.gifts & GIFT_RIDER) CHECK(c.stats.riding >= 1.3f);
        CHECK((c.gifts & GIFT_HEALER) ? c.stats.healing > 0.0f : c.stats.healing == 0.0f);
        CHECK((c.gifts & GIFT_WEAPON) ? champion_weapon_name(c.weapon)[0] != 0 : c.weapon == -1);
        char story[256];
        int len = champion_story(&c, story, sizeof(story));
        CHECK(len > 40 && len < (int)sizeof(story));
        CHECK(strncmp(story, "Nació ", 7) == 0);
    }
    CHECK(seen_gifts == (1u << GIFT_COUNT) - 1); // todos los dones aparecen
    for (int i = 0; i < 8; i++) CHECK(origins[i] > 0 && aspirations[i] > 0);
}

static void test_champion_in_troop(void) {
    Troop t;
    troop_init(&t, NULL);
    Rng r;
    rng_seed(&r, 5);
    Champion c;
    champion_generate(&c, &r);
    int a = troop_recruit(&t, "Comun", 0);
    int g = troop_add_champion(&t, &c, STATUS_ACTIVE);
    int p = troop_add_champion(&t, &c, STATUS_PRISONER);
    CHECK(g > 0 && p > 0);
    CHECK(troop_champion(&t, a) == NULL);
    CHECK(troop_champion(&t, g) != NULL && strcmp(troop_champion(&t, g)->epithet, c.epithet) == 0);
    CHECK(troop_find(&t, p)->status == STATUS_PRISONER);
    CHECK(troop_add_champion(&t, &c, STATUS_DESERTED) == -1);
}

static void test_champion_desertion_weighs_on_troop(void) {
    Troop t;
    troop_init(&t, NULL);
    Rng r;
    rng_seed(&r, 11);
    Champion c;
    champion_generate(&c, &r);
    int a = troop_recruit(&t, "Fiel", 0);
    int b = troop_recruit(&t, "Fiel 2", 0);
    int g = troop_add_champion(&t, &c, STATUS_ACTIVE);
    troop_find(&t, a)->morale = troop_find(&t, b)->morale = 80.0f;
    troop_find(&t, a)->loyalty = troop_find(&t, b)->loyalty = 80.0f;
    troop_find(&t, g)->morale = troop_find(&t, g)->loyalty = 0.0f; // a punto de irse
    DayReport rep = { 0 };
    for (int day = 0; day < 50 && !rep.champions_deserted; day++) rep = troop_process_day(&t, &r);
    CHECK(rep.champions_deserted == 1 && rep.deserted == 1);
    CHECK(troop_find(&t, g)->status == STATUS_DESERTED);
    CHECK(troop_find(&t, a)->morale == 75.0f); // su perdida pesa en los demas
}

// ---------------------------------------------------------------- acciones
static InvItem make_item(const char *id, InvHands hands) {
    InvItem it;
    memset(&it, 0, sizeof(it));
    snprintf(it.id, sizeof(it.id), "%s", id);
    it.hands = hands;
    return it;
}

static void test_hands_grips(void) {
    InvItem sable = make_item("arma.corta.sable", INV_HANDS_ONE), daga = make_item("arma.corta.daga", INV_HANDS_ONE);
    InvItem guja = make_item("arma.larga.guja", INV_HANDS_TWO), escudo = make_item("escudo.mano.mimbre", INV_HANDS_SHIELD);
    InvItem roca = make_item("mapa.roca.pequena", INV_HANDS_NONE);
    Hands h;
    hands_init(&h);
    CHECK(hands_grip(&h) == GRIP_EMPTY);
    CHECK(!hands_equip(&h, &roca, HAND_RIGHT)); // no se empuna
    CHECK(hands_equip(&h, &sable, HAND_RIGHT) && hands_grip(&h) == GRIP_ONE_HANDED);
    CHECK(hands_equip(&h, &daga, HAND_LEFT) && hands_grip(&h) == GRIP_DUAL);
    CHECK(hands_equip(&h, &escudo, HAND_RIGHT) && hands_grip(&h) == GRIP_WEAPON_SHIELD); // el escudo va a la izquierda
    CHECK(!strcmp(h.left.id, "escudo.mano.mimbre") && !strcmp(h.right.id, "arma.corta.sable"));
    CHECK(hands_equip(&h, &guja, HAND_RIGHT) && hands_grip(&h) == GRIP_TWO_HANDED);
    CHECK(h.left.id[0] == '\0'); // a dos manos suelta el escudo
    CHECK(hands_equip(&h, &escudo, HAND_LEFT) && hands_grip(&h) == GRIP_SHIELD); // y el escudo suelta la guja
    CHECK(h.right.id[0] == '\0');
}

static void test_hands_sheathe_take_throw(void) {
    InvItem sable = make_item("arma.corta.sable", INV_HANDS_ONE), escudo = make_item("escudo.mano.mimbre", INV_HANDS_SHIELD);
    Hands h;
    hands_init(&h);
    CHECK(!hands_toggle_sheathe(&h)); // nada que enfundar
    hands_equip(&h, &sable, HAND_RIGHT);
    hands_equip(&h, &escudo, HAND_LEFT);
    CHECK(hands_holding(&h, "arma.corta.sable"));
    CHECK(!hands_can_take(&h)); // ambas manos ocupadas
    CHECK(!hands_take(&h, "utileria.objeto.cofre"));
    CHECK(hands_toggle_sheathe(&h) && h.sheathed);
    CHECK(!hands_holding(&h, "arma.corta.sable")); // enfundada
    CHECK(hands_take(&h, "utileria.objeto.antorcha"));
    CHECK(!hands_take(&h, "utileria.objeto.cofre")); // ya lleva algo
    char thrown[INV_ID_LEN];
    CHECK(hands_throw(&h, thrown, sizeof(thrown)) && !strcmp(thrown, "utileria.objeto.antorcha"));
    CHECK(!hands_throw(&h, thrown, sizeof(thrown)));
    CHECK(hands_toggle_sheathe(&h) && !h.sheathed);
    hands_equip(&h, &sable, HAND_RIGHT);
    hands_clear(&h, HAND_LEFT);
    CHECK(hands_can_take(&h)); // la izquierda quedo libre
}

// A1 (v0.12.0, docs/PLAN_TACTICO_Y_CUEVAS.md): el arma y el escudo se guardan por separado, como en las
// hojas (1 enfunda la espada, 2 guarda el escudo), y el parry depende de lo que queda fuera.
static void test_hands_each_hand(void) {
    InvItem sable = make_item("arma.corta.sable", INV_HANDS_ONE), escudo = make_item("escudo.mano.mimbre", INV_HANDS_SHIELD);
    InvItem arco = make_item("arma.distancia.arco_simple", INV_HANDS_TWO), antorcha = make_item("utileria.objeto.antorcha", INV_HANDS_ONE);
    InvItem daga = make_item("arma.corta.daga", INV_HANDS_ONE);
    Hands h;
    hands_init(&h);
    CHECK(!hands_toggle_hand(&h, HAND_RIGHT) && !hands_toggle_hand(&h, HAND_LEFT)); // nada que guardar
    hands_equip(&h, &sable, HAND_RIGHT);
    hands_equip(&h, &escudo, HAND_LEFT);
    CHECK(hands_out(&h, HAND_RIGHT) && hands_out(&h, HAND_LEFT));
    // 1: enfunda la espada; el escudo sigue en el brazo y el parry es con el escudo.
    CHECK(hands_toggle_hand(&h, HAND_RIGHT) && !hands_out(&h, HAND_RIGHT) && hands_out(&h, HAND_LEFT) && !h.sheathed);
    CHECK(!strcmp(hands_attack_weapon(&h, 1, NULL), "") && hands_parry_kind(&h) == PARRY_SHIELD);
    Hands d = hands_drawn(&h);
    CHECK(!d.right.id[0] && !strcmp(d.left.id, "escudo.mano.mimbre") && hands_grip(&d) == GRIP_SHIELD && !d.sheathed);
    CHECK(!hands_holding(&h, "arma.corta.sable") && hands_holding(&h, "escudo.mano.mimbre"));
    CHECK(hands_can_take(&h)); // la mano del arma, libre
    // 2: guarda tambien el escudo: todo adentro, como enfundar todo; las manos, la llave.
    CHECK(hands_toggle_hand(&h, HAND_LEFT) && h.sheathed && !hands_out(&h, HAND_LEFT));
    CHECK(hands_parry_kind(&h) == PARRY_GRAPPLE && hands_drawn(&h).sheathed);
    // 1 otra vez: la espada fuera, el escudo sigue a la espalda.
    CHECK(hands_toggle_hand(&h, HAND_RIGHT) && hands_out(&h, HAND_RIGHT) && !hands_out(&h, HAND_LEFT) && !h.sheathed);
    CHECK(!strcmp(hands_attack_weapon(&h, 1, NULL), "arma.corta.sable") && hands_parry_kind(&h) == PARRY_DEFLECT);
    d = hands_drawn(&h);
    CHECK(hands_grip(&d) == GRIP_ONE_HANDED && !d.left.id[0]);
    // 2: el escudo al brazo; con los dos fuera, el parry es el del arma.
    CHECK(hands_toggle_hand(&h, HAND_LEFT) && hands_out(&h, HAND_LEFT) && hands_parry_kind(&h) == PARRY_DEFLECT);
    // Enfundar todo guarda los dos; otra vez, los saca; con uno guardado, guarda el que quedaba.
    CHECK(hands_toggle_sheathe(&h) && h.sheathed && !hands_out(&h, HAND_RIGHT) && !hands_out(&h, HAND_LEFT));
    CHECK(hands_toggle_sheathe(&h) && hands_out(&h, HAND_RIGHT) && hands_out(&h, HAND_LEFT));
    hands_toggle_hand(&h, HAND_LEFT);
    CHECK(hands_toggle_sheathe(&h) && h.sheathed);
    // Empuñar algo saca solo eso: la antorcha en la izquierda no desenfunda la espada.
    CHECK(hands_equip(&h, &antorcha, HAND_LEFT) && hands_out(&h, HAND_LEFT) && !hands_out(&h, HAND_RIGHT));
    // Las partidas de antes (sin right_away ni left_away): las dos manos siguen a sheathed.
    Hands old;
    hands_init(&old);
    hands_equip(&old, &sable, HAND_RIGHT);
    hands_equip(&old, &escudo, HAND_LEFT);
    old.right_away = old.left_away = false, old.sheathed = true;
    CHECK(!hands_out(&old, HAND_RIGHT) && !hands_out(&old, HAND_LEFT));
    old.sheathed = false;
    CHECK(hands_out(&old, HAND_RIGHT) && hands_out(&old, HAND_LEFT));
    // El arco (a dos manos) deja libres las dos manos; el escudo despues lo aparta.
    CHECK(hands_equip(&old, &arco, HAND_RIGHT) && hands_out(&old, HAND_RIGHT) && !old.left.id[0]);
    CHECK(hands_equip(&old, &escudo, HAND_LEFT) && !old.right.id[0] && hands_out(&old, HAND_LEFT));
    // Pasar el arma a la otra mano lleva consigo lo guardado.
    Hands sw;
    hands_init(&sw);
    hands_equip(&sw, &sable, HAND_RIGHT);
    hands_equip(&sw, &daga, HAND_LEFT);
    hands_toggle_hand(&sw, HAND_LEFT); // la daga, guardada
    CHECK(hands_swap(&sw) && !strcmp(sw.left.id, "arma.corta.sable") && hands_out(&sw, HAND_LEFT) && !hands_out(&sw, HAND_RIGHT));
    CHECK(hands_slot_of(&sw, "arma.corta.daga") == HAND_RIGHT && hands_slot_of(&sw, "escudo.mano.mimbre") == -1);
    // El parry con el escudo: lo desvia y lo aturde con el canto (un poco de daño, sin tumbarlo).
    Rng rng;
    rng_seed(&rng, 3);
    Fighter me = { .shield = true, .strength = 1.0f, .health = 1.0f }, foe = { .armed = true, .strength = 1.0f, .health = 1.0f };
    MeleeResult r = melee_parry(PARRY_SHIELD, &me, &foe, &rng);
    CHECK(r.landed && r.staggered && r.damage > 0.0f && !r.knocked_down && !r.disarmed && !r.shield_dropped);
}

static void test_action_catalog(void) {
    for (int a = 0; a < ACTION_COUNT; a++) {
        const ActionDef *d = action_def((ActionId)a);
        CHECK(d && d->name && d->seconds > 0.0f);
        CHECK(d->actors & ACTOR_PLAYER);
        CHECK(d->actors & ACTOR_NPC); // todas sirven tambien a los NPCs
    }
    CHECK(action_def(ACTION_COUNT) == NULL);
    CHECK(!strcmp(action_def(ACTION_THROW_LASSO)->requires, "arma.distancia.lazo"));
    CHECK(!strcmp(action_def(ACTION_ICE_HOLE)->requires, "utileria.herramienta.picahielo")); // el agujero, con picahielo
    CHECK(action_def(ACTION_ICE_FISH)->requires == NULL && action_def(ACTION_ICE_FISH)->seconds > action_def(ACTION_ICE_HOLE)->seconds);
    for (int b = 0; b < BUILD_COUNT; b++) {
        const BuildDef *d = build_def((BuildId)b);
        CHECK(d && d->work > 0.0f && d->min_workers >= 2 && d->max_workers >= d->min_workers); // siempre en grupo
    }
}

static int add_worker(Troop *t, Role role, float morale) {
    int id = troop_recruit(t, "Obrero", 0);
    troop_assign_role(t, id, role);
    troop_find(t, id)->morale = morale;
    return id;
}

static void test_build_needs_crew_and_skills(void) {
    Troop t;
    troop_init(&t, NULL);
    const BuildDef *oven = build_def(BUILD_OVEN), *furnace = build_def(BUILD_FURNACE_BRONZE);
    add_worker(&t, ROLE_NONE, 60.0f);
    CrewPlan p = build_plan(oven, &t, false);
    CHECK(p.check == BUILD_FEW_WORKERS && p.rate == 0.0f); // una persona no basta
    p = build_plan(oven, &t, true);                         // el jugador ayuda
    CHECK(p.check == BUILD_READY && p.workers == 2 && p.rate == 2.0f);
    add_worker(&t, ROLE_NONE, 60.0f);
    add_worker(&t, ROLE_NONE, 60.0f);
    p = build_plan(furnace, &t, true);
    CHECK(p.check == BUILD_MISSING_ROLE && p.rate == 0.0f); // sin herrero no hay fundicion
    add_worker(&t, ROLE_SMITH, 60.0f);
    p = build_plan(furnace, &t, false);
    CHECK(p.check == BUILD_READY && p.workers == 4 && p.rate == 5.0f); // el herrero trabaja el doble
    // La habilidad cuenta: un cocinero acelera el horno de cocina.
    float before = build_plan(oven, &t, false).rate;
    add_worker(&t, ROLE_COOK, 60.0f);
    CHECK(build_plan(oven, &t, false).rate > before);
    // Tope de trabajadores: mas gente no acelera.
    for (int i = 0; i < 10; i++) add_worker(&t, ROLE_NONE, 60.0f);
    CHECK(build_plan(oven, &t, false).workers == oven->max_workers);
}

static void test_build_skill_morale_and_champions(void) {
    Troop t;
    troop_init(&t, NULL);
    const BuildDef *wall = build_def(BUILD_PALISADE);
    int sad = add_worker(&t, ROLE_NONE, 10.0f);
    CHECK(build_worker_skill(wall, &t, troop_find(&t, sad)) == 0.5f); // desganado
    int builder = add_worker(&t, ROLE_BUILDER, 60.0f);
    CHECK(build_worker_skill(wall, &t, troop_find(&t, builder)) == 2.0f);
    Champion c;
    memset(&c, 0, sizeof(c));
    snprintf(c.name, sizeof(c.name), "Fuerte");
    c.gifts = GIFT_STRONG;
    c.weapon = -1;
    int g = troop_add_champion(&t, &c, STATUS_ACTIVE);
    troop_find(&t, g)->morale = 60.0f;
    CHECK(build_worker_skill(wall, &t, troop_find(&t, g)) == 1.5f);
    int p = troop_add_champion(&t, &c, STATUS_PRISONER);
    (void)p;
    CHECK(build_plan(wall, &t, false).workers == 3); // los prisioneros no trabajan
}

static void test_build_advance(void) {
    BuildProject p = { BUILD_BONFIRE, 0, 0, 0.0f, false, 0.0f };
    float work = build_def(BUILD_BONFIRE)->work;
    CHECK(!build_advance(&p, 0.0f, 10.0f) && p.progress == 0.0f); // sin cuadrilla no avanza
    CHECK(!build_advance(&p, 2.0f, work / 4.0f) && p.progress > 0.49f && p.progress < 0.51f);
    CHECK(build_advance(&p, 2.0f, work / 4.0f) && p.done && p.progress == 1.0f);
    CHECK(!build_advance(&p, 2.0f, 1.0f)); // ya terminada
}

// ---------------------------------------------------------------- economia
static void test_stockpile(void) {
    Stockpile s;
    stock_init(&s);
    CHECK(stock_count(&s, "utileria.material.piedra") == 0);
    CHECK(stock_add(&s, "utileria.material.piedra", 5) && stock_add(&s, "utileria.material.piedra", 2));
    CHECK(stock_count(&s, "utileria.material.piedra") == 7);
    CHECK(!stock_take(&s, "utileria.material.piedra", 8) && stock_count(&s, "utileria.material.piedra") == 7);
    const Ingredient need[] = { { "utileria.material.piedra", 4 }, { "utileria.material.barro", 2 }, { NULL, 0 } };
    CHECK(!stock_has_all(&s, need));
    CHECK(!strcmp(stock_first_missing(&s, need)->id, "utileria.material.barro"));
    CHECK(!stock_take_all(&s, need) && stock_count(&s, "utileria.material.piedra") == 7); // todo o nada
    stock_add(&s, "utileria.material.barro", 2);
    CHECK(stock_take_all(&s, need) && stock_count(&s, "utileria.material.piedra") == 3 &&
          stock_count(&s, "utileria.material.barro") == 0);
}

static void test_daily_upkeep_food_and_gathering(void) {
    Troop t;
    troop_init(&t, NULL);
    Stockpile s;
    stock_init(&s);
    for (int i = 0; i < 3; i++) troop_recruit(&t, "Comun", 0);
    int hunter = troop_recruit(&t, "Cazador", 0);
    troop_assign_role(&t, hunter, ROLE_HUNTER);
    // Sin comida: el cazador trae 3, comen 4 -> uno se queda sin racion.
    float before = troop_avg_morale(&t);
    UpkeepReport r = economy_daily_upkeep(&s, &t);
    CHECK(r.eaten == 3 && r.hungry == 1);
    CHECK(troop_avg_morale(&t) < before); // el hambre baja la moral
    CHECK(stock_count(&s, "utileria.objeto.lena") == 3); // los que no tienen funcion recolectan
    CHECK(stock_count(&s, "utileria.material.pieles") == 1);
    // Con cocinero se come menos.
    stock_add(&s, FOOD_ID, 20);
    int cook = troop_recruit(&t, "Cocinero", 0);
    troop_assign_role(&t, cook, ROLE_COOK);
    int food = stock_count(&s, FOOD_ID);
    r = economy_daily_upkeep(&s, &t);
    CHECK(r.hungry == 0 && r.eaten == 5 - 5 / 3);
    CHECK(stock_count(&s, FOOD_ID) == food + 3 - r.eaten);
    // La carne fresca y la leche se comen antes; lo fresco que sobra se seca o se cuaja.
    int dried = stock_count(&s, FOOD_ID), cheese = stock_count(&s, "utileria.consumible.queso_seco");
    stock_add(&s, FRESH_MEAT_ID, 6);
    stock_add(&s, MILK_ID, 4);
    r = economy_daily_upkeep(&s, &t); // comen 4: carne fresca; sobran 2 de carne y 4 de leche
    CHECK(r.eaten == 4 && stock_count(&s, FRESH_MEAT_ID) == 0 && stock_count(&s, MILK_ID) == 0);
    CHECK(stock_count(&s, FOOD_ID) == dried + 3 + 1);
    CHECK(stock_count(&s, "utileria.consumible.queso_seco") == cheese + 2);
}

static void test_camp_effects(void) {
    const char *none[] = { "estructura.vivienda.yurta_comun" };
    CampEffects e = camp_effects(none, 1);
    CHECK(e.morale_per_day == 0.0f && e.rebellion_scale == 1.0f && e.shelters == 4 && e.reveal_radius == 0.0f);
    const char *all[] = { "estructura.campamento.hoguera", "estructura.campamento.horno_cocina",
                          "totem.proteccion.guardian", "estructura.campamento.atalaya",
                          "estructura.campamento.fogata", "estructura.campamento.fogata", "estructura.campamento.fogata",
                          "estructura.campamento.refugio" };
    e = camp_effects(all, 8);
    CHECK(e.morale_per_day == 3.0f + 2.0f + 2.0f); // hoguera + horno + fogatas (tope 2)
    CHECK(e.rebellion_scale == 0.5f && e.reveal_radius > 0.0f && e.shelters == 1);
    // El totem baja el riesgo de rebelion de la tropa.
    Troop t;
    troop_init(&t, NULL);
    for (int i = 0; i < 4; i++) troop_find(&t, troop_recruit(&t, "Triste", TRAIT_AMBITIOUS))->morale = 10.0f;
    float p = troop_rebellion_chance(&t);
    t.rebellion_scale = e.rebellion_scale;
    CHECK(p > 0.0f && troop_rebellion_chance(&t) < p);
}

static void test_crafting(void) {
    Troop t;
    troop_init(&t, NULL);
    const CraftDef *c = craft_def(CRAFT_SABLE_BRONZE);
    CHECK(craft_seconds(c, &t) < 0.0f); // sin herrero no se forja
    troop_assign_role(&t, troop_recruit(&t, "Herrero", 0), ROLE_SMITH);
    CHECK(craft_seconds(c, &t) == c->work);
    troop_assign_role(&t, troop_recruit(&t, "Herrero 2", 0), ROLE_SMITH);
    CHECK(craft_seconds(c, &t) == c->work / 2.0f);
    for (int i = 0; i < CRAFT_COUNT; i++) CHECK(craft_def((CraftId)i)->mats[0].id != NULL);
}

static void test_build_materials_and_crew_presence(void) {
    for (int b = 0; b < BUILD_COUNT; b++) CHECK(build_def((BuildId)b)->mats[0].id != NULL); // toda obra cuesta algo
    Troop t;
    troop_init(&t, NULL);
    int a = add_worker(&t, ROLE_NONE, 60.0f), b = add_worker(&t, ROLE_BUILDER, 60.0f);
    add_worker(&t, ROLE_NONE, 60.0f);
    const BuildDef *wall = build_def(BUILD_PALISADE);
    CrewPlan plan = build_plan(wall, &t, false);
    CHECK(plan.check == BUILD_READY && plan.workers == 3 && plan.ids[0] == b); // el constructor primero
    bool present[TROOP_MAX + 1] = { true, true, false };
    CHECK(build_rate_present(wall, &plan, present) == 0.0f); // faltan manos en la obra: espera
    present[2] = true;
    CHECK(build_rate_present(wall, &plan, present) == plan.rate);
    // Un integrante ocupado en otra obra no cuenta.
    int busy[] = { a };
    CHECK(build_plan_excluding(wall, &t, false, busy, 1).check == BUILD_FEW_WORKERS);
    CHECK(build_plan_excluding(wall, &t, true, busy, 1).ids[2] == -1); // el jugador completa la cuadrilla
}

// ---------------------------------------------------------------- animales
static float an_dist(const Animal *a, float x, float z) { return sqrtf((a->x - x) * (a->x - x) + (a->z - z) * (a->z - z)); }

// Las clases: quien se monta, quien se doma peleando, quien nunca, quien se caza, quien se pastorea.
static void test_animals_classes(void) {
    const Species mounts[] = { SPECIES_HORSE, SPECIES_MULE, SPECIES_DONKEY, SPECIES_OX, SPECIES_CAMEL, SPECIES_ELEPHANT };
    const Species tame[] = { SPECIES_WOLF, SPECIES_DOG, SPECIES_TIGER, SPECIES_PUMA, SPECIES_FALCON, SPECIES_RAVEN };
    const Species hostile[] = { SPECIES_BEAR, SPECIES_HYENA, SPECIES_COYOTE, SPECIES_BOAR };
    const Species prey[] = { SPECIES_ANTELOPE, SPECIES_REINDEER, SPECIES_GAZELLE, SPECIES_DEER, SPECIES_HARE };
    for (int i = 0; i < 6; i++) {
        const SpeciesDef *d = species_def(mounts[i]);
        CHECK(d->cls == CLASS_MOUNT && d->rideable && d->ride_speed > 1.0f && d->tame_chance > 0.0f);
        CHECK(species_def(tame[i])->cls == CLASS_TAMEABLE && !species_def(tame[i])->rideable);
    }
    for (int i = 0; i < 4; i++) CHECK(species_def(hostile[i])->cls == CLASS_HOSTILE && species_def(hostile[i])->damage > 0);
    for (int i = 0; i < 5; i++)
        CHECK(species_def(prey[i])->cls == CLASS_PREY && species_is_prey(prey[i]) && species_def(prey[i])->meat > 0);
    CHECK(species_def(SPECIES_GOAT)->cls == CLASS_LIVESTOCK && species_def(SPECIES_GOAT)->milk > 0);
    CHECK(species_def(SPECIES_CALF)->cls == CLASS_LIVESTOCK && species_def(SPECIES_CALF)->meat > 0);
    CHECK(species_def(SPECIES_SHEEP)->cls == CLASS_LIVESTOCK && species_def(SPECIES_SHEEP)->milk > 0 &&
          species_def(SPECIES_SHEEP)->social && species_find("oveja") == SPECIES_SHEEP);
    CHECK(species_def(SPECIES_FALCON)->flier && species_def(SPECIES_RAVEN)->flier && !species_def(SPECIES_WOLF)->flier);
    // Sociales y solitarios.
    CHECK(species_def(SPECIES_WOLF)->social && species_def(SPECIES_HYENA)->social && species_def(SPECIES_DEER)->social);
    CHECK(!species_def(SPECIES_TIGER)->social && !species_def(SPECIES_PUMA)->social && !species_def(SPECIES_BEAR)->social);
    CHECK(species_find("lobo") == SPECIES_WOLF && species_find("jabali") == SPECIES_BOAR && species_find("nada") < 0);
    for (int s = 0; s < SPECIES_COUNT; s++) {
        const SpeciesDef *d = species_def((Species)s);
        CHECK(d->hp > 0 && d->speed > d->walk && d->group_min >= 1 && d->group_max >= d->group_min && d->habitat);
    }
}

// Las tallas son las de los ejemplares mas grandes de cada especie (cabeza y cuerpo, docs/TAMANOS.md) y, con ellas,
// cada depredador caza las mismas presas que antes; el coyote ya no caza la tortuga marina adulta (la laud, 1.8 m).
static void test_animals_tallas(void) {
    CHECK(species_def(SPECIES_BEAR)->size > species_def(SPECIES_TIGER)->size); // el Kodiak, mas largo que el tigre
    CHECK(species_def(SPECIES_DEER)->size > species_def(SPECIES_WOLF)->size);
    CHECK(species_def(SPECIES_ELEPHANT)->size >= 6.0f && species_def(SPECIES_CROCODILE)->size >= 5.0f);
    const struct {
        Species pred, prey;
        bool caza;
    } casos[] = {
        { SPECIES_WOLF, SPECIES_DEER, true },       { SPECIES_WOLF, SPECIES_HORSE, true },
        { SPECIES_WOLF, SPECIES_MULE, true },       { SPECIES_WOLF, SPECIES_OX, false },
        { SPECIES_DOG, SPECIES_DONKEY, true },      { SPECIES_DOG, SPECIES_DEER, false },
        { SPECIES_TIGER, SPECIES_CAMEL, true },     { SPECIES_TIGER, SPECIES_ELEPHANT, false },
        { SPECIES_PUMA, SPECIES_HORSE, true },      { SPECIES_PUMA, SPECIES_OX, false },
        { SPECIES_BEAR, SPECIES_DEER, true },       { SPECIES_BEAR, SPECIES_OX, false },
        { SPECIES_HYENA, SPECIES_HORSE, true },     { SPECIES_HYENA, SPECIES_OX, false },
        { SPECIES_CROCODILE, SPECIES_MULE, true },  { SPECIES_CROCODILE, SPECIES_OX, false },
        { SPECIES_COYOTE, SPECIES_GOAT, true },     { SPECIES_COYOTE, SPECIES_GAZELLE, true },
        { SPECIES_COYOTE, SPECIES_ANTELOPE, false }, { SPECIES_COYOTE, SPECIES_TURTLE, false },
        { SPECIES_FALCON, SPECIES_HARE, true },     { SPECIES_FALCON, SPECIES_GAZELLE, false },
        { SPECIES_EAGLE, SPECIES_HARE, true },      { SPECIES_EAGLE, SPECIES_GOAT, false },
    };
    for (size_t i = 0; i < sizeof casos / sizeof casos[0]; i++)
        CHECK((species_def(casos[i].prey)->size <= species_def(casos[i].pred)->hunt_max) == casos[i].caza);
}

static void test_animals_flee_and_wander(void) {
    Rng r;
    rng_seed(&r, 3);
    Animal a;
    animal_init(&a, SPECIES_DEER, 0, 0);
    for (int i = 0; i < 100; i++) animal_update(&a, 0.1f, 1000.0f, 1000.0f, &r); // jugador lejos: deambula
    CHECK(!a.fleeing && sqrtf(a.x * a.x + a.z * a.z) < 20.0f);
    // Una persona cerca que no le hizo nada: no huye.
    for (int i = 0; i < 10; i++) animal_update(&a, 0.1f, a.x + 3.0f, a.z, &r);
    CHECK(!a.fleeing);
    // Herida por una persona: huye de ella, y su grupo tambien.
    Animal herd[3];
    for (int i = 0; i < 3; i++) animal_init(&herd[i], SPECIES_DEER, (float)i * 2.0f, 0), herd[i].group = 7;
    FaunaHuman hu = { 5.0f, 0.0f, false, false, false, false, false };
    FaunaCtx c = { &hu, 1, 5.0f, 0.0f, false, 100.0f, 100.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    animal_hurt(herd, 3, 2, &r, 10.0f, WOUND_CUT, PART_THORAX, true, 0);
    CHECK(herd[2].fear_humans > 0.0f && herd[0].fear_humans > 0.0f && herd[1].fear_humans > 0.0f);
    float before = an_dist(&herd[0], 5.0f, 0.0f);
    for (int i = 0; i < 20; i++) fauna_update(herd, 3, &c, &r, 0.1f, NULL);
    CHECK(herd[0].fleeing && herd[2].fleeing && an_dist(&herd[0], 5.0f, 0.0f) > before);
}

// Aves: nunca atacan a las personas; las rapaces caen en picado sobre una presa chica y se
// la llevan; los cuervos bajan a un cadaver y rondan a los heridos.
static void test_animals_birds(void) {
    Rng r;
    rng_seed(&r, 33);
    // Junto a una persona, ningun ave muerde (ni hambrienta, ni herida por ella).
    for (int s = 0; s < 3; s++) {
        Species sp = s == 0 ? SPECIES_RAVEN : s == 1 ? SPECIES_FALCON : SPECIES_EAGLE;
        Animal b;
        animal_init(&b, sp, 0, 0);
        b.hunger = 1.0f;
        FaunaHuman hu = { 1.0f, 0.0f, false, false, false, true, false };
        FaunaCtx c = { &hu, 1, 1.0f, 0.0f, false, 0, 0, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
        FaunaEvents ev = { .n = 0 };
        int bites = 0;
        for (int i = 0; i < 600; i++) {
            if (i == 100) animal_hurt(&b, 1, 0, &r, 2.0f, WOUND_CUT, PART_THORAX, true, 0);
            ev.n = 0;
            fauna_update(&b, 1, &c, &r, 0.1f, &ev);
            for (int k = 0; k < ev.n; k++) bites += ev.ev[k].kind == FEV_BITE_HUMAN;
        }
        CHECK(bites == 0);
    }
    // El aguila caza una liebre: picado, la arrebata (muere) y se la lleva (sale del mundo).
    Animal z[2];
    animal_init(&z[0], SPECIES_EAGLE, 0, 0);
    animal_init(&z[1], SPECIES_HARE, 25.0f, 0);
    z[0].hunger = 1.0f;
    FaunaHuman far = { 500.0f, 500.0f, false, false, false, false, false };
    FaunaCtx c = { &far, 1, 500.0f, 500.0f, false, 0, 0, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    bool dived = false, killed = false, carried = false;
    for (int i = 0; i < 900 && z[1].used; i++) {
        fauna_update(z, 2, &c, &r, 0.05f, NULL);
        dived |= z[0].mode == MODE_CHASE && z[0].alt < 5.0f;
        killed |= z[1].state == ANIMAL_DEAD;
        carried |= z[1].state == ANIMAL_DEAD && z[1].alt > 2.0f;
    }
    CHECK(dived && killed && carried && !z[1].used);
    // El cuervo baja al cadaver y come; con una persona herida cerca, la ronda sin morder.
    Animal k[2];
    animal_init(&k[0], SPECIES_RAVEN, 0, 0);
    animal_init(&k[1], SPECIES_DEER, 30.0f, 0);
    k[0].hunger = 1.0f;
    animal_hurt(k, 2, 1, &r, 1000.0f, WOUND_CUT, PART_THORAX, false, -1);
    for (int i = 0; i < 400 && k[0].mode != MODE_EAT; i++) fauna_update(k, 2, &c, &r, 0.05f, NULL);
    CHECK(k[0].mode == MODE_EAT && an_dist(&k[0], 30.0f, 0.0f) < 2.0f);
    Animal rv;
    animal_init(&rv, SPECIES_RAVEN, 0, 0);
    FaunaHuman hurt = { 20.0f, 0.0f, false, false, false, true, false };
    FaunaCtx ch = { &hurt, 1, 20.0f, 0.0f, false, 0, 0, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    for (int i = 0; i < 400; i++) fauna_update(&rv, 1, &ch, &r, 0.05f, NULL);
    CHECK(rv.mode == MODE_STALK && an_dist(&rv, 20.0f, 0.0f) < 13.0f && rv.alt > 3.0f);
}

static void test_animals_tame_saddle_ride(void) {
    Rng r;
    rng_seed(&r, 9);
    Animal deer, horse;
    animal_init(&deer, SPECIES_DEER, 0, 0);
    animal_init(&horse, SPECIES_HORSE, 0, 0);
    CHECK(!animal_saddle(&horse)); // salvaje: no se ensilla
    int tries = 0;
    while (!animal_try_tame(&horse, &r, 0.0f, 50.0f, 60.0f) && tries < 100) tries++;
    CHECK(horse.state == ANIMAL_TAMED && horse.home_x == 50.0f && tries < 100);
    CHECK(animal_lasso(&horse, &r, 1.0f, 0, 0) == TAME_ALREADY);
    CHECK(!animal_can_ride(&horse) && animal_saddle(&horse) && animal_can_ride(&horse));
    CHECK(animal_lasso(&deer, &r, 1.0f, 0, 0) == TAME_NEVER && deer.state == ANIMAL_WILD); // presa: no se doma
    Animal bear;
    animal_init(&bear, SPECIES_BEAR, 0, 0);
    bear.h.hp = 1.0f;
    CHECK(animal_lasso(&bear, &r, 1.0f, 0, 0) == TAME_NEVER); // hostil: nunca, ni debilitado
    // Todas las monturas se doman con el lazo y se ensillan.
    for (int s = SPECIES_HORSE; s <= SPECIES_ELEPHANT; s++) {
        Animal m;
        animal_init(&m, (Species)s, 0, 0);
        CHECK(animal_lasso(&m, &r, 1.0f, 0, 0) == TAME_OK && animal_saddle(&m) && animal_can_ride(&m));
    }
    // Domado: sigue al jugador cercano.
    for (int i = 0; i < 50; i++) animal_update(&horse, 0.1f, 10.0f, 0.0f, &r);
    CHECK(fabsf(horse.x - 10.0f) < 6.0f);
}

// Depredador domable: pelear hasta debilitarlo, lazo, darle de comer.
static void test_animals_tame_predator(void) {
    Rng r;
    rng_seed(&r, 21);
    Animal w;
    animal_init(&w, SPECIES_WOLF, 0, 0);
    CHECK(animal_lasso(&w, &r, 1.0f, 0, 0) == TAME_TOO_STRONG);
    animal_hurt(&w, 1, 0, &r, 30.0f, WOUND_CUT, PART_ABDOMEN, true, 0);
    CHECK(w.weakened && w.state == ANIMAL_WILD);
    CHECK(!animal_feed(&w, 0, 0)); // suelto no se le da de comer
    CHECK(animal_lasso(&w, &r, 1.0f, 0, 0) == TAME_OK && w.state == ANIMAL_BOUND);
    // Sin comer, se suelta.
    Animal w2 = w;
    FaunaEvents ev = { .n = 0 };
    FaunaHuman hu = { 50.0f, 50.0f, false, false, false, false, false };
    FaunaCtx c = { &hu, 1, 50.0f, 50.0f, false, 0, 0, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    for (int i = 0; i < 650 && w2.state == ANIMAL_BOUND; i++) fauna_update(&w2, 1, &c, &r, 0.1f, &ev);
    CHECK(w2.state == ANIMAL_WILD && ev.n > 0 && ev.ev[ev.n - 1].kind == FEV_BREAK_FREE);
    // Con carne: de la tribu.
    CHECK(animal_feed(&w, 0, 0) && w.state == ANIMAL_TAMED);
    // Domado, defiende al jugador: va a por un enemigo de la tribu y lo ataca.
    Animal pack[1] = { w };
    pack[0].x = 0, pack[0].z = 0;
    FaunaHuman people[2] = { { 0.0f, 0.0f, false, false, false, false, false }, { 6.0f, 0.0f, false, false, true, false, false } };
    FaunaCtx c2 = { people, 2, 0.0f, 0.0f, false, 0, 0, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    ev.n = 0;
    bool bit_enemy = false;
    for (int i = 0; i < 60; i++) {
        fauna_update(pack, 1, &c2, &r, 0.1f, &ev);
        for (int k = 0; k < ev.n; k++) bit_enemy |= ev.ev[k].kind == FEV_BITE_HUMAN && ev.ev[k].other == 1;
        ev.n = 0;
    }
    CHECK(bit_enemy);
}

// Sociales: la manada comparte la presa y la caza; la presa nota al cazador y su grupo huye.
static void test_animals_pack_hunt(void) {
    Rng r;
    rng_seed(&r, 5);
    Animal a[7];
    for (int i = 0; i < 3; i++) {
        animal_init(&a[i], SPECIES_WOLF, -25.0f + (float)i, 0.0f);
        a[i].group = 1, a[i].hunger = 1.0f;
    }
    for (int i = 3; i < 7; i++) animal_init(&a[i], SPECIES_DEER, (float)(i - 3) * 2.0f, 3.0f), a[i].group = 2;
    FaunaHuman hu = { 500.0f, 500.0f, false, false, false, false, false };
    FaunaCtx c = { &hu, 1, 500.0f, 500.0f, false, 0, 0, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    bool shared = false, alarmed = false, killed = false, ate = false;
    for (int step = 0; step < 1800 && !(killed && ate); step++) {
        FaunaEvents ev = { .n = 0 };
        fauna_update(a, 7, &c, &r, 0.1f, &ev);
        if (a[0].tkind == TGT_ANIMAL && a[1].tkind == TGT_ANIMAL && a[0].target == a[1].target && a[0].target >= 3)
            shared = true;
        for (int i = 3; i < 7; i++) alarmed |= a[i].fleeing;
        for (int k = 0; k < ev.n; k++) killed |= ev.ev[k].kind == FEV_KILL;
        for (int i = 0; i < 3; i++) ate |= a[i].mode == MODE_EAT;
    }
    CHECK(shared && alarmed && killed && ate);
    // Una presa no huye de un cazador que no la amenaza (demasiado chico para ella).
    Animal b[2];
    animal_init(&b[0], SPECIES_FALCON, 0, 0);
    animal_init(&b[1], SPECIES_ELEPHANT, 5, 0);
    b[0].hunger = 1.0f;
    for (int i = 0; i < 20; i++) fauna_update(b, 2, &c, &r, 0.1f, NULL);
    CHECK(!b[1].fleeing);
}

// Solitarios: acecho sin ser notado y rivalidad dentro de la especie.
static void test_animals_stalk_and_rivals(void) {
    Rng r;
    rng_seed(&r, 13);
    FaunaHuman hu = { 500.0f, 500.0f, false, false, false, false, false };
    FaunaCtx c = { &hu, 1, 500.0f, 500.0f, false, 0, 0, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    Animal a[2];
    animal_init(&a[0], SPECIES_TIGER, 0, 0);
    animal_init(&a[1], SPECIES_DEER, 25.0f, 0);
    a[0].hunger = 1.0f;
    for (int i = 0; i < 10; i++) fauna_update(a, 2, &c, &r, 0.1f, NULL);
    CHECK(a[0].mode == MODE_STALK && a[0].tkind == TGT_ANIMAL && a[0].target == 1);
    CHECK(a[1].alert <= 0.0f && !a[1].fleeing); // no lo nota mientras acecha
    CHECK(a[0].speed < species_def(SPECIES_TIGER)->speed * 0.5f);
    // Rivales: dos pumas sin hambre en el mismo territorio pelean; el perdedor se va.
    Animal p[2];
    animal_init(&p[0], SPECIES_PUMA, 0, 0);
    animal_init(&p[1], SPECIES_PUMA, 8.0f, 0);
    p[0].hunger = p[1].hunger = 0.0f;
    p[0].rival_timer = p[1].rival_timer = -100.0f;
    p[1].h.hp = 50.0f; // el segundo, ya tocado: pierde
    bool rival = false, won = false;
    for (int i = 0; i < 200 && !won; i++) {
        FaunaEvents ev = { .n = 0 };
        fauna_update(p, 2, &c, &r, 0.1f, &ev);
        rival |= p[0].mode == MODE_RIVAL && p[1].mode == MODE_RIVAL;
        for (int k = 0; k < ev.n; k++)
            if (ev.ev[k].kind == FEV_RIVAL_WON) {
                won = true;
                CHECK(ev.ev[k].animal == 0 && ev.ev[k].other == 1);
            }
    }
    CHECK(rival && won && an_dist(&p[1], p[1].home_x, p[1].home_z) > 20.0f && p[1].alert > 0.0f);
    CHECK(p[0].h.hp > 0.0f && p[1].h.hp > 0.0f); // los golpes de advertencia no matan
}

// Cazadores y hostiles: no huyen (contraatacan) salvo con la vida critica.
static void test_animals_flee_only_critical(void) {
    Rng r;
    rng_seed(&r, 17);
    FaunaHuman hu = { 3.0f, 0.0f, false, false, false, false, false };
    FaunaCtx c = { &hu, 1, 3.0f, 0.0f, false, 50, 50, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    Animal w;
    animal_init(&w, SPECIES_BEAR, 0, 0);
    animal_hurt(&w, 1, 0, &r, 60.0f, WOUND_CUT, PART_THORAX, true, 0);
    for (int i = 0; i < 5; i++) fauna_update(&w, 1, &c, &r, 0.1f, NULL);
    CHECK(!w.fleeing && w.tkind == TGT_HUMAN);
    w.h.hp = w.h.hp_max * 0.1f;
    for (int i = 0; i < 5; i++) fauna_update(&w, 1, &c, &r, 0.1f, NULL);
    CHECK(w.fleeing && w.mode == MODE_FLEE);
    // Los hostiles atacan a las personas que ven.
    Animal h;
    animal_init(&h, SPECIES_HYENA, 0, 0);
    FaunaEvents ev = { .n = 0 };
    bool bit = false;
    for (int i = 0; i < 40; i++) {
        fauna_update(&h, 1, &c, &r, 0.1f, &ev);
        for (int k = 0; k < ev.n; k++) bit |= ev.ev[k].kind == FEV_BITE_HUMAN && ev.ev[k].damage > 0.0f;
        ev.n = 0;
    }
    CHECK(bit);
    // Una presa que se defiende (buey) embiste a quien la hirio en vez de huir.
    Animal ox;
    animal_init(&ox, SPECIES_OX, 0, 0);
    animal_hurt(&ox, 1, 0, &r, 20.0f, WOUND_CUT, PART_THORAX, true, 0);
    for (int i = 0; i < 5; i++) fauna_update(&ox, 1, &c, &r, 0.1f, NULL);
    CHECK(!ox.fleeing && ox.tkind == TGT_HUMAN);
}

// Canidos: carga directa en zigzag, salto, agarre que sigue a la persona y muerde a cada rato; solo lo corta la muerte
// del uno o del otro. La guardia (K) baja el daño del agarre y el contragolpe (H) es cosa del juego.
static void test_animals_canid_grapple(void) {
    Rng r;
    rng_seed(&r, 41);
    CHECK(species_canid(SPECIES_WOLF) && species_canid(SPECIES_DOG) && species_canid(SPECIES_COYOTE) && species_canid(SPECIES_HYENA));
    CHECK(!species_canid(SPECIES_TIGER) && !species_canid(SPECIES_BEAR) && !species_canid(SPECIES_DEER));
    CHECK(fabsf(animal_grapple_damage(10.0f, false) - 10.0f) < 0.001f);
    CHECK(fabsf(animal_grapple_damage(10.0f, true) - 3.5f) < 0.001f);
    FaunaHuman hu = { 16.0f, 0.0f, false, false, false, false, false };
    FaunaCtx c = { &hu, 1, 16.0f, 0.0f, false, 0.0f, 0.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    Animal w;
    animal_init(&w, SPECIES_WOLF, 0, 0);
    w.hunger = 1.0f;
    FaunaEvents ev = { .n = 0 };
    bool charged = false;
    float max_side = 0.0f;
    for (int i = 0; i < 4; i++) {
        ev.n = 0;
        fauna_update(&w, 1, &c, &r, 0.05f, &ev);
        charged |= w.mode == MODE_CHARGE;
        max_side = fmaxf(max_side, fabsf(w.z));
    }
    CHECK(charged && max_side > 0.05f); // la carga se aparta de la linea recta
    CHECK(w.tkind == TGT_HUMAN && w.target == 0);
    bool latched = false, latch_bite = false;
    for (int i = 0; i < 120 && !latched; i++) {
        ev.n = 0;
        fauna_update(&w, 1, &c, &r, 0.05f, &ev);
        for (int k = 0; k < ev.n; k++) {
            latch_bite |= ev.ev[k].kind == FEV_BITE_HUMAN && ev.ev[k].other == 0 && ev.ev[k].damage > 0.0f;
            latched |= ev.ev[k].kind == FEV_GRAPPLE_START && ev.ev[k].other == 0;
        }
    }
    CHECK(latched && latch_bite && w.mode == MODE_GRAPPLE);
    CHECK(!strcmp(anim_quadruped(&w), "atacar") || !strcmp(anim_quadruped(&w), "comer_presa"));
    // El agarre muerde a cada rato y sigue a la persona si se mueve; un daño que no lo mata no lo suelta.
    int ticks = 0;
    for (int i = 0; i < 40; i++) {
        ev.n = 0;
        fauna_update(&w, 1, &c, &r, 0.05f, &ev);
        for (int k = 0; k < ev.n; k++) ticks += ev.ev[k].kind == FEV_GRAPPLE_BITE && ev.ev[k].other == 0 && ev.ev[k].damage > 0.0f;
    }
    CHECK(ticks >= 2 && w.mode == MODE_GRAPPLE && an_dist(&w, hu.x, hu.z) < 1.0f && an_dist(&w, hu.x, hu.z) > 0.5f);
    hu.x = 16.0f, hu.z = 5.0f, c.px = 16.0f, c.pz = 5.0f;
    fauna_update(&w, 1, &c, &r, 0.05f, NULL);
    CHECK(w.mode == MODE_GRAPPLE && an_dist(&w, 16.0f, 5.0f) < 1.0f);
    animal_hurt(&w, 1, 0, &r, 4.0f, WOUND_CUT, PART_THORAX, false, -1);
    fauna_update(&w, 1, &c, &r, 0.05f, NULL);
    CHECK(w.mode == MODE_GRAPPLE && w.tkind == TGT_HUMAN && w.target == 0);
    // Muere el animal: se acaba el agarre.
    animal_hurt(&w, 1, 0, &r, 1000.0f, WOUND_CUT, PART_THORAX, false, -1);
    CHECK(w.state == ANIMAL_DEAD);
    ev.n = 0;
    fauna_update(&w, 1, &c, &r, 0.1f, &ev);
    for (int k = 0; k < ev.n; k++) CHECK(ev.ev[k].kind != FEV_GRAPPLE_BITE);
    CHECK(w.mode != MODE_GRAPPLE && w.tkind == TGT_NONE);
    // Cae la persona: se acaba el agarre.
    Animal d;
    animal_init(&d, SPECIES_DOG, 0, 0);
    d.hunger = 1.0f;
    FaunaHuman hp = { 14.0f, 0.0f, false, false, false, false, false };
    FaunaCtx c2 = { &hp, 1, 14.0f, 0.0f, false, 0.0f, 0.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    bool latch2 = false;
    for (int i = 0; i < 160 && !latch2; i++) {
        ev.n = 0;
        fauna_update(&d, 1, &c2, &r, 0.05f, &ev);
        for (int k = 0; k < ev.n; k++) latch2 |= ev.ev[k].kind == FEV_GRAPPLE_START;
    }
    CHECK(latch2 && d.mode == MODE_GRAPPLE);
    hp.down = true;
    fauna_update(&d, 1, &c2, &r, 0.05f, NULL);
    CHECK(d.mode != MODE_GRAPPLE && d.tkind == TGT_NONE);
}

// Canidos y guardianes domesticados: solo ellos (canidos domesticados y fieras domadas de tierra; no las aves ni el
// ganado) duermen de dia junto a su cuenco; los canidos salvajes (ferales) no duermen, rondan y cazan en manada. Con
// un comandante enemigo cerca lo escoltan en su ronda; muerto dormido a manos de una persona, aulla una vez.
static void test_animals_canid_sleep_escort_howl(void) {
    Rng r;
    rng_seed(&r, 43);
    FaunaHuman far = { 500.0f, 500.0f, false, false, false, false, false };
    FaunaCtx c = { &far, 1, 500.0f, 500.0f, false, 0.0f, 0.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    // El lobo salvaje (feral) no duerme junto a un cuenco: con el dia y sin hambre, ronda y caza.
    Animal w;
    animal_init(&w, SPECIES_WOLF, 0, 0);
    w.hunger = 0.2f;
    for (int i = 0; i < 4; i++) fauna_update(&w, 1, &c, &r, 0.1f, NULL);
    CHECK(w.mode != MODE_SLEEP && !animal_sleeps_at_bowl(&w) && w.mode == MODE_GRAZE);
    // Un perro domesticado, lejos del jugador: duerme echado junto a su cuenco (clip echarse).
    Animal b;
    animal_init(&b, SPECIES_DOG, 0, 0);
    b.state = ANIMAL_TAMED, b.mode = MODE_GRAZE, b.hunger = 0.2f;
    for (int i = 0; i < 4; i++) fauna_update(&b, 1, &c, &r, 0.1f, NULL);
    CHECK(animal_sleeps_at_bowl(&b));
    CHECK(b.mode == MODE_SLEEP && b.speed == 0.0f && !strcmp(anim_quadruped(&b), "echarse"));
    // Una fiera domada de tierra (el tigre) tambien; un ave domada o el ganado, no.
    Animal tig, goat, fal;
    animal_init(&tig, SPECIES_TIGER, 0, 0);
    animal_init(&goat, SPECIES_GOAT, 0, 0);
    animal_init(&fal, SPECIES_FALCON, 0, 0);
    tig.state = ANIMAL_TAMED, fal.state = ANIMAL_TAMED;
    CHECK(animal_sleeps_at_bowl(&tig) && !animal_sleeps_at_bowl(&goat) && !animal_sleeps_at_bowl(&fal));
    // La noche lo despierta.
    Animal n = b;
    n.mode = MODE_SLEEP;
    FaunaCtx cn = c;
    cn.night = true;
    fauna_update(&n, 1, &cn, &r, 0.1f, NULL);
    CHECK(n.mode != MODE_SLEEP);
    // El tiempo duro lo despierta.
    Animal s = b;
    s.mode = MODE_SLEEP;
    FaunaCtx ch = c;
    ch.harsh = true;
    fauna_update(&s, 1, &ch, &r, 0.1f, NULL);
    CHECK(s.mode != MODE_SLEEP);
    // El hambre y una herida tambien lo despiertan.
    Animal h = b;
    h.hunger = 0.9f, h.mode = MODE_SLEEP;
    fauna_update(&h, 1, &c, &r, 0.1f, NULL);
    CHECK(h.mode != MODE_SLEEP);
    Animal u = b;
    u.mode = MODE_SLEEP, u.hit_anim = 0.3f;
    fauna_update(&u, 1, &c, &r, 0.1f, NULL);
    CHECK(u.mode != MODE_SLEEP);
    // El jugador que se acerca lo despierta: ya no duerme a su lado.
    FaunaHuman nearp = { 3.0f, 0.0f, false, false, false, false, false };
    FaunaCtx cnp = { &nearp, 1, 3.0f, 0.0f, false, 0.0f, 0.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    Animal dr = b;
    dr.x = 0.0f, dr.z = 0.0f, dr.mode = MODE_SLEEP;
    fauna_update(&dr, 1, &cnp, &r, 0.1f, NULL);
    CHECK(dr.mode != MODE_SLEEP);
    // Comandante: lo escolta en su ronda sin atacarlo; al jugador que ve, si.
    Animal e;
    animal_init(&e, SPECIES_DOG, 0, 0);
    e.hunger = 0.2f;
    FaunaHuman pair[2] = { { 500.0f, 500.0f, false, false, false, false, false }, { 10.0f, 0.0f, false, false, true, false, false } };
    FaunaCtx cp = { pair, 2, 500.0f, 500.0f, false, 0.0f, 0.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    bool escorted = false, attacked_handler = false;
    for (int i = 0; i < 80; i++) {
        pair[1].x += 0.1f; // el comandante camina (1 m/s)
        fauna_update(&e, 1, &cp, &r, 0.1f, NULL);
        escorted |= e.mode == MODE_ESCORT;
        attacked_handler |= e.tkind == TGT_HUMAN && e.target == 1;
    }
    CHECK(escorted && !attacked_handler && e.tkind == TGT_NONE && an_dist(&e, pair[1].x, pair[1].z) < 5.0f && e.x > 10.0f);
    pair[0] = (FaunaHuman){ 6.0f, 0.0f, false, false, false, false, false }; // el jugador se acerca
    pair[1] = (FaunaHuman){ 1.0f, 0.0f, false, false, true, false, false };
    e.x = 0.0f, e.z = 0.0f, e.mode = MODE_GRAZE, e.tkind = TGT_NONE, e.target = -1;
    cp.px = 6.0f, cp.pz = 0.0f;
    bool targets_player = false;
    for (int i = 0; i < 6; i++) {
        fauna_update(&e, 1, &cp, &r, 0.05f, NULL);
        targets_player |= e.tkind == TGT_HUMAN && e.target == 0;
    }
    CHECK(targets_player);
    // Muerte dormido a manos de una persona: aulla una vez, sin eventos que avisen a la gente; la animacion dura 0,8 s.
    Animal k;
    animal_init(&k, SPECIES_DOG, 0, 0);
    k.state = ANIMAL_TAMED, k.hunger = 0.2f, k.mode = MODE_SLEEP;
    animal_hurt(&k, 1, 0, &r, 1000.0f, WOUND_CUT, PART_THORAX, true, 0);
    CHECK(k.state == ANIMAL_DEAD && !strcmp(anim_quadruped(&k), "aullar"));
    FaunaEvents ev = { .n = 0 };
    fauna_update(&k, 1, &c, &r, 0.1f, &ev);
    int howls = 0, alerts = 0;
    for (int i = 0; i < ev.n; i++) {
        howls += ev.ev[i].kind == FEV_DEATH_HOWL;
        alerts += ev.ev[i].kind == FEV_BITE_HUMAN || ev.ev[i].kind == FEV_GRAPPLE_START || ev.ev[i].kind == FEV_GRAPPLE_BITE;
    }
    CHECK(howls == 1 && alerts == 0 && !strcmp(anim_quadruped(&k), "aullar"));
    ev.n = 0;
    for (int i = 0; i < 10; i++) fauna_update(&k, 1, &c, &r, 0.1f, &ev);
    for (int i = 0; i < ev.n; i++) CHECK(ev.ev[i].kind != FEV_DEATH_HOWL);
    CHECK(!strcmp(anim_quadruped(&k), "morir"));
    // Muerto despierto, no aulla.
    Animal q;
    animal_init(&q, SPECIES_WOLF, 0, 0);
    q.mode = MODE_GRAZE;
    animal_hurt(&q, 1, 0, &r, 1000.0f, WOUND_CUT, PART_THORAX, true, 0);
    ev.n = 0;
    fauna_update(&q, 1, &c, &r, 0.1f, &ev);
    for (int i = 0; i < ev.n; i++) CHECK(ev.ev[i].kind != FEV_DEATH_HOWL);
    CHECK(!strcmp(anim_quadruped(&q), "morir"));
}

// Un refugio de prueba: un arbol a 25 m del origen.
static bool test_shelter_at_tree(void *ud, float x, float z, float range, float *sx, float *sz) {
    (void)ud, (void)z;
    if (fabsf(25.0f - x) > range) return false;
    *sx = 25.0f, *sz = 0.0f;
    return true;
}

// Manadas y tiempo duro: los cazadores sociales de tierra (canidos y demas jaurias) rondan lejos y cazan desde menos
// hambre que los solitarios territoriales (tigre, puma, oso), que se quedan en su casa. Con ventisca o tormenta, los
// animales de tierra van a un refugio (cueva, roca o arbol) y esperan alli; al pasar el tiempo duro, vuelven a lo suyo.
static void test_animals_pack_roam_and_shelter(void) {
    Rng r;
    rng_seed(&r, 47);
    CHECK(species_pack_hunter(SPECIES_WOLF) && species_pack_hunter(SPECIES_DOG) && species_pack_hunter(SPECIES_COYOTE) && species_pack_hunter(SPECIES_HYENA));
    CHECK(!species_pack_hunter(SPECIES_TIGER) && !species_pack_hunter(SPECIES_PUMA) && !species_pack_hunter(SPECIES_BEAR) &&
          !species_pack_hunter(SPECIES_DEER) && !species_pack_hunter(SPECIES_FALCON));
    // El tiempo duro: la ventisca y la lluvia fuerte (tormenta); no la lluvia normal, la nevada ni el cielo despejado.
    Climate cl = { .weather = WEATHER_BLIZZARD };
    CHECK(climate_harsh(&cl));
    cl.weather = WEATHER_STORM;
    CHECK(climate_harsh(&cl));
    cl.weather = WEATHER_RAIN;
    CHECK(!climate_harsh(&cl));
    cl.weather = WEATHER_SNOW;
    CHECK(!climate_harsh(&cl));
    cl.weather = WEATHER_CLEAR;
    CHECK(!climate_harsh(&cl));
    FaunaHuman far = { 500.0f, 500.0f, false, false, false, false, false };
    FaunaCtx c = { &far, 1, 500.0f, 500.0f, false, 0.0f, 0.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    // La manada ronda lejos de su casa (radio 110 m) y no se pierde: sus miembros van juntos.
    Animal pack[3];
    for (int i = 0; i < 3; i++) {
        animal_init(&pack[i], SPECIES_WOLF, 0.0f, 0.0f);
        pack[i].group = 1, pack[i].hunger = 0.0f, pack[i].x = (float)i * 1.5f;
    }
    float max_d = 0.0f, spread = 0.0f;
    for (int step = 0; step < 2500; step++) {
        fauna_update(pack, 3, &c, &r, 0.1f, NULL);
        float cx = (pack[0].x + pack[1].x + pack[2].x) / 3.0f, cz = (pack[0].z + pack[1].z + pack[2].z) / 3.0f;
        max_d = fmaxf(max_d, sqrtf(cx * cx + cz * cz));
        for (int i = 0; i < 3; i++) spread = fmaxf(spread, hypotf(pack[i].x - cx, pack[i].z - cz));
    }
    CHECK(max_d > 25.0f);
    CHECK(spread < 20.0f);
    // Un solitario territorial (el tigre) se queda en su casa (radio 18 m).
    Animal tiger;
    animal_init(&tiger, SPECIES_TIGER, 0.0f, 0.0f);
    tiger.hunger = 0.0f;
    float lone_d = 0.0f;
    for (int step = 0; step < 2500; step++) {
        fauna_update(&tiger, 1, &c, &r, 0.1f, NULL);
        lone_d = fmaxf(lone_d, hypotf(tiger.x, tiger.z));
    }
    CHECK(lone_d > 1.0f && lone_d <= 19.0f);
    // La manada sale a cazar con menos hambre (0,35) que el solitario (0,5).
    Animal hp[2];
    animal_init(&hp[0], SPECIES_WOLF, 0.0f, 0.0f);
    animal_init(&hp[1], SPECIES_DEER, 10.0f, 0.0f);
    hp[0].hunger = 0.4f;
    fauna_update(hp, 2, &c, &r, 0.1f, NULL);
    CHECK(hp[0].tkind == TGT_ANIMAL && hp[0].target == 1);
    Animal tp[2];
    animal_init(&tp[0], SPECIES_TIGER, 0.0f, 0.0f);
    animal_init(&tp[1], SPECIES_DEER, 10.0f, 0.0f);
    tp[0].hunger = 0.4f;
    fauna_update(tp, 2, &c, &r, 0.1f, NULL);
    CHECK(tp[0].tkind == TGT_NONE);
    // Tiempo duro: el ciervo va al refugio que le da el juego y espera alli, echado; al pasar, vuelve a lo suyo.
    Animal deer;
    animal_init(&deer, SPECIES_DEER, 0.0f, 0.0f);
    deer.hunger = 0.0f;
    FaunaCtx cs = c;
    cs.harsh = true, cs.shelter = test_shelter_at_tree;
    for (int step = 0; step < 120; step++) fauna_update(&deer, 1, &cs, &r, 0.1f, NULL);
    CHECK(deer.mode == MODE_SHELTER && hypotf(deer.x - 25.0f, deer.z) < 0.7f && deer.speed < 0.01f);
    CHECK(!strcmp(anim_quadruped(&deer), "echarse"));
    float x_at = deer.x, z_at = deer.z;
    for (int step = 0; step < 20; step++) fauna_update(&deer, 1, &cs, &r, 0.1f, NULL);
    CHECK(deer.mode == MODE_SHELTER && hypotf(deer.x - x_at, deer.z - z_at) < 0.2f);
    cs.harsh = false;
    fauna_update(&deer, 1, &cs, &r, 0.1f, NULL);
    CHECK(deer.mode != MODE_SHELTER);
    // Sin refugios que dar (shelter NULL), el tiempo duro no los deja trabados: siguen con lo suyo.
    FaunaCtx csn = c;
    csn.harsh = true;
    Animal deer2;
    animal_init(&deer2, SPECIES_DEER, 0.0f, 0.0f);
    deer2.hunger = 0.0f;
    bool stuck = false;
    for (int step = 0; step < 40; step++) {
        fauna_update(&deer2, 1, &csn, &r, 0.1f, NULL);
        stuck |= deer2.mode == MODE_SHELTER;
    }
    CHECK(!stuck);
    // Los animales de la tribu lejos del jugador tambien se guarecen (el perro domado va al arbol); cerca de el, no.
    Animal dog;
    animal_init(&dog, SPECIES_DOG, 0.0f, 0.0f);
    dog.hunger = 0.2f;
    cs.harsh = true;
    for (int step = 0; step < 120; step++) fauna_update(&dog, 1, &cs, &r, 0.1f, NULL);
    CHECK(dog.mode == MODE_SHELTER && hypotf(dog.x - 25.0f, dog.z) < 0.7f);
    cs.harsh = false;
    fauna_update(&dog, 1, &cs, &r, 0.1f, NULL);
    CHECK(dog.mode != MODE_SHELTER);
}

// Lo que corrigio la revision de la fauna (v0.26.0): el canido que escolta a un comandante enemigo no se vuelve contra
// los demas enemigos, que van con el; al jinete no se le agarra (lo muerde al paso) y suelta a quien monta; y el peligro
// (una persona enemiga o una fiera a menos de su sentido dormido) despierta al que duerme junto a su cuenco.
static void test_animals_canid_escort_rider_wake(void) {
    Rng r;
    rng_seed(&r, 47);
    // La escolta: el comandante (1) y otro enemigo (2), a 3 y a 6 m; el jugador, lejos. No ataca a ninguno de los dos.
    Animal e;
    animal_init(&e, SPECIES_WOLF, 0, 0);
    e.hunger = 0.2f;
    FaunaHuman band[3] = { { 500.0f, 500.0f, false, false, false, false, false },
                           { 3.0f, 0.0f, false, false, true, false, false },
                           { 6.0f, 2.0f, false, false, true, false, false } };
    FaunaCtx cb = { band, 3, 500.0f, 500.0f, false, 0.0f, 0.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    bool escorted = false, turned = false;
    for (int i = 0; i < 60; i++) {
        fauna_update(&e, 1, &cb, &r, 0.1f, NULL);
        escorted |= e.mode == MODE_ESCORT;
        turned |= e.tkind == TGT_HUMAN;
    }
    CHECK(escorted && !turned && e.tkind == TGT_NONE);
    // Si ya iba contra uno de los del comandante, lo deja; al jugador que se acerca, si lo ataca.
    e.tkind = TGT_HUMAN, e.target = 2, e.mode = MODE_CHARGE;
    fauna_update(&e, 1, &cb, &r, 0.1f, NULL);
    CHECK(!(e.tkind == TGT_HUMAN && e.target == 2) && e.mode != MODE_CHARGE);
    band[0].x = e.x + 6.0f, band[0].z = e.z, cb.px = band[0].x, cb.pz = band[0].z;
    bool player = false;
    for (int i = 0; i < 6; i++) {
        fauna_update(&e, 1, &cb, &r, 0.05f, NULL);
        player |= e.tkind == TGT_HUMAN && e.target == 0;
    }
    CHECK(player);
    // El jinete: el lobo lo muerde al paso, pero no salta a agarrarse.
    Animal w;
    animal_init(&w, SPECIES_WOLF, 0, 0);
    w.hunger = 1.0f;
    FaunaHuman rider = { 8.0f, 0.0f, false, false, false, false, true };
    FaunaCtx cr = { &rider, 1, 8.0f, 0.0f, false, 0.0f, 0.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    FaunaEvents ev = { .n = 0 };
    bool bit = false, latched = false;
    for (int i = 0; i < 160; i++) {
        ev.n = 0;
        fauna_update(&w, 1, &cr, &r, 0.05f, &ev);
        latched |= w.mode == MODE_GRAPPLE || w.mode == MODE_LUNGE;
        for (int k = 0; k < ev.n; k++) {
            bit |= ev.ev[k].kind == FEV_BITE_HUMAN && ev.ev[k].other == 0 && ev.ev[k].damage > 0.0f;
            latched |= ev.ev[k].kind == FEV_GRAPPLE_START;
        }
    }
    CHECK(bit && !latched);
    // A pie se le agarra (desmonta a 20 m: el que llega con el mordisco aun en espera, o ya esta al lado, muerde y no
    // salta); si monta, el caballo se lo lleva y el lobo lo suelta, sin mas mordiscos del agarre.
    rider.mounted = false, rider.x = w.x + 20.0f, rider.z = w.z, cr.px = rider.x, cr.pz = rider.z;
    for (int i = 0; i < 160 && w.mode != MODE_GRAPPLE; i++) fauna_update(&w, 1, &cr, &r, 0.05f, NULL);
    CHECK(w.mode == MODE_GRAPPLE);
    rider.mounted = true;
    int holds = 0;
    bool kept = false;
    for (int i = 0; i < 40; i++) {
        ev.n = 0;
        fauna_update(&w, 1, &cr, &r, 0.05f, &ev);
        kept |= w.mode == MODE_GRAPPLE || w.mode == MODE_LUNGE;
        for (int k = 0; k < ev.n; k++) holds += ev.ev[k].kind == FEV_GRAPPLE_BITE || ev.ev[k].kind == FEV_GRAPPLE_START;
    }
    CHECK(!kept && holds == 0 && w.tkind == TGT_HUMAN && w.target == 0);
    // El peligro: el perro de la tribu duerme con un enemigo a 12 m; a 3 m (menos de 14 x 0,35 = 4,9 m), despierta.
    FaunaHuman watch[2] = { { 500.0f, 500.0f, false, false, false, false, false },
                            { 12.0f, 0.0f, false, false, true, false, false } };
    FaunaCtx cw = { watch, 2, 500.0f, 500.0f, false, 0.0f, 0.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    Animal base;
    animal_init(&base, SPECIES_DOG, 0, 0);
    base.state = ANIMAL_TAMED, base.mode = MODE_SLEEP, base.hunger = 0.2f;
    Animal s = base;
    fauna_update(&s, 1, &cw, &r, 0.1f, NULL);
    CHECK(s.mode == MODE_SLEEP);
    watch[1].x = 3.0f;
    fauna_update(&s, 1, &cw, &r, 0.1f, NULL);
    CHECK(s.mode != MODE_SLEEP);
    for (int i = 0; i < 3; i++) { // y no vuelve a dormirse mientras siga ahi
        fauna_update(&s, 1, &cw, &r, 0.1f, NULL);
        CHECK(s.mode != MODE_SLEEP);
    }
    // Al que acecha lo nota de mas cerca (4,9 x 0,45 = 2,2 m): a 3 m sigue dormido; a 1,5 m, despierta.
    watch[1].sneaking = true;
    Animal q = base;
    fauna_update(&q, 1, &cw, &r, 0.1f, NULL);
    CHECK(q.mode == MODE_SLEEP);
    watch[1].x = 1.5f;
    fauna_update(&q, 1, &cw, &r, 0.1f, NULL);
    CHECK(q.mode != MODE_SLEEP);
    // Una fiera salvaje a 3 m tambien lo despierta.
    FaunaHuman far = { 500.0f, 500.0f, false, false, false, false, false };
    FaunaCtx cf = { &far, 1, 500.0f, 500.0f, false, 0.0f, 0.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    Animal pair[2];
    pair[0] = base;
    animal_init(&pair[1], SPECIES_WOLF, 30.0f, 0.0f);
    pair[1].hunger = 0.0f;
    fauna_update(pair, 2, &cf, &r, 0.1f, NULL);
    CHECK(pair[0].mode == MODE_SLEEP);
    pair[0].mode = MODE_SLEEP, pair[1].x = 3.0f, pair[1].z = 0.0f;
    fauna_update(pair, 2, &cf, &r, 0.1f, NULL);
    CHECK(pair[0].mode != MODE_SLEEP);
}

// Ganado: pastoreo, leche, sacrificio y despiece.
static void test_animals_livestock(void) {
    Rng r;
    rng_seed(&r, 4);
    Animal g[2];
    animal_init(&g[0], SPECIES_GOAT, 0, 0);
    animal_init(&g[1], SPECIES_CALF, 2, 0);
    CHECK(g[0].state == ANIMAL_TAMED && g[1].state == ANIMAL_TAMED); // de la tribu desde el principio
    // El pastor camina cerca: lo siguen; se para: se quedan donde estan.
    FaunaHuman hu = { 4.0f, 0.0f, false, false, false, false, false };
    FaunaCtx c = { &hu, 1, 4.0f, 0.0f, true, 0, 0, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    for (int i = 0; i < 300; i++) {
        hu.x = c.px = 4.0f + (float)i * 0.1f; // 1 m/s
        fauna_update(g, 2, &c, &r, 0.1f, NULL);
    }
    CHECK(g[0].mode == MODE_FOLLOW && g[0].x > 20.0f && g[1].x > 20.0f);
    c.player_moving = false;
    fauna_update(g, 2, &c, &r, 0.1f, NULL);
    CHECK(g[0].mode == MODE_GRAZE && g[0].home_x > 20.0f);
    // Leche: una vez al dia; el becerro no da.
    CHECK(animal_milk(&g[0]) > 0 && animal_milk(&g[0]) == 0 && animal_milk(&g[1]) == 0);
    animal_new_day(&g[0]);
    CHECK(animal_milk(&g[0]) > 0);
    // Sacrificio: carne y piel; despiezar solo una vez.
    int meat = 0, hide = 0;
    CHECK(!animal_butcher(&g[1], &meat, &hide)); // vivo, no
    CHECK(animal_slaughter(&g[1]) && g[1].state == ANIMAL_DEAD);
    CHECK(animal_butcher(&g[1], &meat, &hide) && meat == species_def(SPECIES_CALF)->meat && hide > 0);
    CHECK(!animal_butcher(&g[1], &meat, &hide));
    Animal deer;
    animal_init(&deer, SPECIES_DEER, 0, 0);
    CHECK(!animal_slaughter(&deer)); // la caza se abate, no se sacrifica
    animal_hurt(&deer, 1, 0, &r, 500.0f, WOUND_CUT, PART_NECK, true, 0);
    CHECK(deer.state == ANIMAL_DEAD && deer.killed_by_human);
    deer.eaten = 0.75f; // se lo comieron los lobos: queda poco
    CHECK(animal_butcher(&deer, &meat, &hide) && meat < species_def(SPECIES_DEER)->meat && hide == 0);
}

// Cuerpo de los animales: los proyectiles impactan en zonas de fiera, a la altura de su talla.
static void test_animals_body(void) {
    Animal h, hare, f;
    animal_init(&h, SPECIES_HORSE, 0, 0);
    animal_init(&hare, SPECIES_HARE, 0, 0);
    animal_init(&f, SPECIES_FALCON, 0, 0);
    BodyPose b;
    float t;
    animal_body(&h, &b);
    CHECK(body_raycast(&b, (V3){ 5, 0.95f, 0.3f }, (V3){ -10, 0, 0 }, 1.0f, &t) == PART_THORAX);
    animal_body(&hare, &b);
    CHECK(body_raycast(&b, (V3){ 5, 0.95f, 0.0f }, (V3){ -10, 0, 0 }, 1.0f, &t) < 0); // por encima de una liebre
    f.alt = 6.0f;
    animal_body(&f, &b);
    CHECK(body_raycast(&b, (V3){ 5, 6.1f, 0.0f }, (V3){ -10, 0, 0 }, 1.0f, &t) >= 0); // un ave, en el aire
}


// Agua para las pruebas: un lago de 3 m de hondo donde x < 0; seco donde x >= 0.
static float test_lake(void *ud, float x, float z) {
    (void)ud, (void)z;
    return x < 0.0f ? 3.0f : -1.0f;
}

// Veneno: quita vida poco a poco, frena la recuperacion y las hierbas lo cortan.
static void test_health_venom(void) {
    Rng r;
    rng_seed(&r, 2);
    Health h;
    health_init(&h, 100.0f);
    health_poison(&h, 20.0f);
    CHECK(health_poisoned(&h) && !strcmp(health_state_name(&h), "envenenado") && health_untreated(&h) == 1);
    for (int i = 0; i < 100; i++) health_update(&h, &r, 0.1f, false, 0.0f); // 10 s
    CHECK(h.hp < 95.0f && h.hp > 80.0f && h.venom < 15.0f);
    float before = h.venom;
    CHECK(health_treat(&h) >= 1 && h.venom < before * 0.6f);
    for (int i = 0; i < 1200; i++) health_update(&h, &r, 0.1f, false, 0.0f);
    CHECK(!health_poisoned(&h) && h.hp > 80.0f); // se pasa y vuelve a sanar
}

// El ultimo aliento del jugador: la primera vez sin vida, de rodillas (aunque el golpe fuera de muerte) y en pie a los
// 10 s con fuerzas; si vuelve a quedarse sin vida antes de sanar, cae muerto; si sana, el ultimo aliento vuelve.
static void test_health_last_breath(void) {
    Rng r;
    rng_seed(&r, 3);
    Health h;
    health_init(&h, 100.0f);
    LastBreath lb = { BREATH_NONE, 0.0f };
    CHECK(last_breath_update(&lb, &h, 0.1f) == BREATH_EV_NONE && lb.phase == BREATH_NONE);
    CHECK(last_breath_damage_scale(&lb) == 1.0f && last_breath_speed_scale(&lb) == 1.0f && last_breath_vignette(&lb) == 0.0f);
    CHECK(health_hit(&h, &r, 30.0f, WOUND_CUT, PART_THORAX) >= 0 && health_bleeding(&h)); // una herida que sangra
    h.hp = -80.0f, h.dead = h.down = true; // un golpe de muerte
    CHECK(last_breath_update(&lb, &h, 0.1f) == BREATH_EV_KNEEL && lb.phase == BREATH_KNEEL && !h.dead && h.down);
    bool still = true;
    for (int i = 0; i < 98; i++) still &= last_breath_update(&lb, &h, 0.1f) == BREATH_EV_NONE; // unos 9,8 s de rodillas
    CHECK(still && h.down && !h.dead && last_breath_vignette(&lb) > 0.5f);
    CHECK(last_breath_update(&lb, &h, 0.3f) == BREATH_EV_RISE && lb.phase == BREATH_RISEN && !h.down && !h.dead);
    CHECK(h.hp >= LAST_BREATH_HP * h.hp_max - 1e-3f && h.blood >= LAST_BREATH_BLOOD && !health_bleeding(&h));
    CHECK(last_breath_damage_scale(&lb) > 1.2f && last_breath_speed_scale(&lb) < 1.0f && last_breath_endurance_scale(&lb) < 1.0f);
    CHECK(last_breath_vignette(&lb) > 0.3f && last_breath_update(&lb, &h, 0.1f) == BREATH_EV_NONE); // en pie, sin sanar
    // Sin sanar, otra vez sin vida: cae muerto, y a los LAST_BREATH_DEATH s el juego lo devuelve.
    LastBreath again = lb;
    Health h2 = h;
    h2.hp = 0.0f, h2.down = true;
    CHECK(last_breath_update(&again, &h2, 0.1f) == BREATH_EV_FALL && again.phase == BREATH_DYING && h2.dead);
    int steps = 0;
    BreathEvent ev = BREATH_EV_NONE;
    while ((ev = last_breath_update(&again, &h2, 0.1f)) == BREATH_EV_NONE && steps < 100) steps++;
    CHECK(ev == BREATH_EV_DEAD && again.phase == BREATH_NONE && steps >= 33 && steps <= 36);
    // Si sana (la vida y la sangre arriba), el ultimo aliento vuelve a estar ahi: sin vida, de rodillas otra vez.
    h.hp = 0.8f * h.hp_max, h.blood = 0.9f;
    CHECK(last_breath_update(&lb, &h, 0.1f) == BREATH_EV_HEALED && lb.phase == BREATH_NONE);
    CHECK(last_breath_damage_scale(&lb) == 1.0f && last_breath_vignette(&lb) == 0.0f);
    h.hp = 0.0f, h.down = true;
    CHECK(last_breath_update(&lb, &h, 0.1f) == BREATH_EV_KNEEL);
    LastBreath bad = { 99, 0.0f }; // una fase que no existe (una partida rota): vuelve a la normal
    CHECK(last_breath_update(&bad, &h, 0.1f) == BREATH_EV_NONE && bad.phase == BREATH_NONE);
}

// Acuaticos y venenosos: el cocodrilo no se aleja de su orilla; la tortuga se salva
// en el agua; la vibora muerde con veneno pero no persigue.
// Tribus (rivales, neutrales y amigables) y estructuras, cada una en su region y en seco.
static void test_world_tribes_and_sites(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 2024u };
    for (int si = 0; si < 4; si++) {
        const World *w = world_for_seed(SEEDS[si]);
        int att[TRIBE_ATTITUDES] = { 0 }, ruins = 0, used = 0;
        CHECK(w->tribe_count >= 12);
        for (int i = 0; i < w->tribe_count; i++) {
            const TribeCamp *tc = &w->tribes[i];
            att[tc->attitude]++;
            CHECK(world_region(w, tc->x, tc->z) == tc->region && tc->name[0]);
            CHECK(world_water(w, tc->x, tc->z, 0.0f, NULL) < world_height(w, tc->x, tc->z));
        }
        for (int k = 0; k < TRIBE_ATTITUDES; k++) CHECK(att[k] >= 3);
        CHECK(w->site_count >= 35);
        for (int i = 0; i < w->site_count; i++) {
            const WorldSite *st = &w->sites[i];
            CHECK(world_region(w, st->x, st->z) == st->region);
            CHECK(world_water(w, st->x, st->z, 0.0f, NULL) < world_height(w, st->x, st->z));
            if (site_is_ruin(st->kind)) ruins++;
            else used++;
        }
        CHECK(ruins >= 15 && used >= 15);
    }
}

// Voxeles: figuras, caras expuestas (lo de adentro no se malla), erosion, y nubes al modo de
// Nubis (densidad por perfil y ruido) con la luz que baja hacia la sombra del sol.
// Las orillas de los rios: lecho de cantos en el cauce, nada lejos; los trenzados no cuentan.
static void test_world_river_banks(void) {
    const World *w = world_for_seed(1206u);
    int checked = 0;
    for (int i = 0; i < w->river_count; i++) {
        const River *rv = &w->rivers[i];
        if (rv->kind == RIVER_BRAIDED) continue;
        int k = rv->n / 2;
        float width = 0.0f;
        CHECK(world_river_bank(w, rv->x[k], rv->z[k], &width) > 0.9f && width > 0.0f);
        checked++;
    }
    CHECK(checked > 0);
    CHECK(world_river_bank(w, 0.0f, 0.0f, NULL) < 0.01f); // el campamento, lejos de los rios
}

// Ningun lago ni rio flota: junto a un cañon (el lago 16 de la semilla 1206 tiene uno al oeste)
// el agua de arriba no sigue en el aire sobre el barranco.
static void test_world_water_never_floats(void) {
    const World *w = world_for_seed(1206u);
    int wet = 0;
    for (int i = 0; i < w->lake_count; i++) {
        const Lake *l = &w->lakes[i];
        for (float dx = -l->r * 1.6f; dx <= l->r * 1.6f; dx += 6.0f)
            for (float dz = -l->r * 1.6f; dz <= l->r * 1.6f; dz += 6.0f) {
                WaterKind k;
                float lv = world_water(w, l->x + dx, l->z + dz, 0.0f, &k);
                if (k != WATER_LAKE && k != WATER_RIVER) continue;
                wet++;
                CHECK(lv - world_height(w, l->x + dx, l->z + dz) < 9.0f);
            }
    }
    CHECK(wet > 100);
}

static void test_voxels(void) {
    VoxGrid g;
    CHECK(vox_init(&g, 8, 8, 8, 0.5f));
    vox_box(&g, 0, 0, 0, 2, 2, 2, 1); // un cubo de 3x3x3: 54 caras expuestas
    CHECK(vox_count(&g) == 27 && vox_exposed_faces(&g) == 54);
    VoxMesh m;
    static const uint8_t PAL[2][4] = { { 0, 0, 0, 0 }, { 200, 100, 50, 255 } };
    CHECK(vox_mesh(&g, PAL, &m) && m.tris == 108);
    float miny = 1e9f, maxy = -1e9f;
    for (int i = 0; i < m.tris * 3; i++) miny = fminf(miny, m.pos[i * 3 + 1]), maxy = fmaxf(maxy, m.pos[i * 3 + 1]);
    CHECK(fabsf(miny) < 1e-4f && fabsf(maxy - 1.5f) < 1e-4f); // 3 celdas de 0,5 m desde la base
    vox_mesh_free(&m);
    // Apoyado en el suelo: de la cara de abajo de la base queda el borde (8 de las 9); la del centro no se arma.
    g.on_ground = true;
    CHECK(vox_exposed_faces(&g) == 53);
    CHECK(vox_mesh(&g, PAL, &m) && m.tris == 106);
    int down = 0;
    for (int t = 0; t < m.tris; t++) down += m.nrm[t * 9 + 1] < -0.5f;
    CHECK(down == 16); // 8 caras de abajo, las del borde
    vox_mesh_free(&m);
    vox_box(&g, 0, 5, 0, 2, 5, 2, 1); // una losa en el aire, lejos del suelo: se arma entera por abajo
    CHECK(vox_exposed_faces(&g) == 53 + 9 + 9 + 12);
    vox_free(&g);
    // Erosion: las ruinas pierden celdas, mas arriba que abajo.
    CHECK(vox_init(&g, 12, 12, 12, 0.5f));
    vox_box(&g, 0, 0, 0, 11, 11, 11, 1);
    vox_erode(&g, 7u, 0.6f);
    int low = 0, high = 0;
    for (int z = 0; z < 12; z++)
        for (int x = 0; x < 12; x++) low += vox_get(&g, x, 1, z) != 0, high += vox_get(&g, x, 10, z) != 0;
    CHECK(vox_count(&g) < 12 * 12 * 12 && low > high);
    vox_free(&g);
    // Nubes: densidad dentro del perfil (nada en el borde), luz del lado del sol > del lado opuesto.
    for (int k = 0; k < VCLOUD_KINDS; k++) {
        CHECK(vox_init(&g, 20, 8, 20, 8.0f));
        vox_cloud_shape(&g, (VoxCloudKind)k, 11u + (uint32_t)k);
        int n = vox_count(&g);
        CHECK(n > 60 && n < 20 * 8 * 20);
        CHECK(!vox_get(&g, 0, 4, 0) && !vox_get(&g, 19, 4, 19)); // las esquinas, vacias
        vox_free(&g);
    }
    CHECK(vox_init(&g, 20, 8, 20, 8.0f));
    vox_cloud_shape(&g, VCLOUD_CUMULUS, 5u);
    vox_cloud_light(&g, 1.0f, 0.3f, 0.0f); // sol al este (+x)
    float east = 0.0f, west = 0.0f;
    int ne = 0, nw = 0;
    for (int y = 0; y < 8; y++)
        for (int z = 0; z < 20; z++)
            for (int x = 0; x < 20; x++) {
                if (!vox_get(&g, x, y, z)) continue;
                if (x >= 13) east += g.light[x + 20 * (z + 20 * y)], ne++;
                if (x <= 6) west += g.light[x + 20 * (z + 20 * y)], nw++;
            }
    CHECK(ne > 0 && nw > 0 && east / ne > west / nw);
    vox_free(&g);
}

// La figura de prueba de las caras juntas (la misma en tools/voxeles/test_voxeles.py): una losa, un bloque de otro
// material encima (rincones con sombra), una cornisa que vuela, un tunel que lo atraviesa y una muesca en la base.
#define MERGE_FIXTURE_TRIS 274 // con on_ground; lo mismo en tools/voxeles/test_voxeles.py
static bool merge_fixture(VoxGrid *g) {
    if (!vox_init(g, 8, 7, 7, 0.5f)) return false;
    vox_box(g, 0, 0, 0, 7, 1, 6, 1);
    vox_box(g, 2, 2, 2, 5, 4, 4, 2);
    vox_box(g, 1, 5, 1, 6, 5, 5, 1);
    vox_carve(g, 6, 0, 2, 7, 1, 4);
    vox_carve(g, 3, 3, 0, 4, 3, 6);
    return true;
}

// Las aristas de la malla en medias celdas: cerrada (sin rendijas ni juntas en T) si cada arista (a, b) tiene su
// vuelta (b, a) las mismas veces.
static bool mesh_closed(const VoxMesh *m, const VoxGrid *g) {
    const float s = g->size, ox = -g->nx * s * 0.5f, oz = -g->nz * s * 0.5f;
    int ne = m->tris * 3;
    int(*e)[6] = malloc((size_t)ne * sizeof(*e));
    if (!e) return false;
    for (int t = 0; t < m->tris; t++)
        for (int k = 0; k < 3; k++) {
            const float *a = &m->pos[(t * 3 + k) * 3], *b = &m->pos[(t * 3 + (k + 1) % 3) * 3];
            int *o = e[t * 3 + k];
            o[0] = (int)lroundf(2.0f * (a[0] - ox) / s), o[1] = (int)lroundf(2.0f * a[1] / s), o[2] = (int)lroundf(2.0f * (a[2] - oz) / s);
            o[3] = (int)lroundf(2.0f * (b[0] - ox) / s), o[4] = (int)lroundf(2.0f * b[1] / s), o[5] = (int)lroundf(2.0f * (b[2] - oz) / s);
        }
    bool closed = true;
    for (int i = 0; i < ne && closed; i++) {
        int same = 0, back = 0;
        for (int j = 0; j < ne; j++) {
            same += !memcmp(e[j], e[i], sizeof(int[6]));
            back += !memcmp(e[j], e[i] + 3, sizeof(int[3])) && !memcmp(e[j] + 3, e[i], sizeof(int[3]));
        }
        closed = same == back;
    }
    free(e);
    return closed;
}

// Area por direccion de la normal y color integrado (area x color medio de cada triangulo).
static void mesh_sums(const VoxMesh *m, double area[6], double color[3]) {
    for (int i = 0; i < 6; i++) area[i] = 0.0;
    for (int i = 0; i < 3; i++) color[i] = 0.0;
    for (int t = 0; t < m->tris; t++) {
        const float *p = &m->pos[t * 9], *n = &m->nrm[t * 9];
        double u[3] = { p[3] - p[0], p[4] - p[1], p[5] - p[2] }, v[3] = { p[6] - p[0], p[7] - p[1], p[8] - p[2] };
        double cx = u[1] * v[2] - u[2] * v[1], cy = u[2] * v[0] - u[0] * v[2], cz = u[0] * v[1] - u[1] * v[0];
        double a = 0.5 * sqrt(cx * cx + cy * cy + cz * cz);
        int d = n[0] > 0.5f ? 0 : n[0] < -0.5f ? 1 : n[1] > 0.5f ? 2 : n[1] < -0.5f ? 3 : n[2] > 0.5f ? 4 : 5;
        area[d] += a;
        for (int c = 0; c < 3; c++)
            color[c] += a * (m->col[t * 12 + c] + m->col[t * 12 + 4 + c] + m->col[t * 12 + 8 + c]) / 3.0;
    }
}

// Las caras juntas: la misma figura, el mismo color en cada punto, cerrada y con muchos menos triangulos.
// La rejilla con menos detalle (los arboles de lejos): la misma figura y el mismo tamaño en metros; lo suelto se va;
// cada celda gruesa, del material que mas se repite.
// El ladrillo trabado (VoxGrid.brick): un muro de 6 x 2 celdas y una de espesor, mirado de frente (+z). Cada
// ladrillo, dos celdas de un mismo tono; la hilada de arriba, corrida media pieza; la junta, oscura abajo y al
// principio de cada ladrillo.
static void test_vox_brick(void) {
    VoxGrid g;
    CHECK(vox_init(&g, 6, 2, 1, 1.0f));
    vox_box(&g, 0, 0, 0, 5, 1, 0, 1);
    g.brick = 1, g.jitter = 22; // el tono de celda a celda no corre en el ladrillo
    const uint8_t pal[2][4] = { { 0, 0, 0, 0 }, { 200, 200, 200, 255 } };
    VoxMesh m;
    CHECK(vox_mesh(&g, pal, &m) && m.tris > 0);
    int col[6][2][4]; // [celda][hilada][esquina: 0 abajo a la izquierda, 1 arriba a la izquierda, 2 arriba a la derecha, 3 abajo a la derecha]
    memset(col, 0xFF, sizeof(col));
    for (int t = 0; t < m.tris; t++) {
        if (m.nrm[t * 9 + 2] < 0.5f) continue; // solo las caras de +z
        float cx = (m.pos[t * 9 + 0] + m.pos[t * 9 + 3] + m.pos[t * 9 + 6]) / 3.0f + 3.0f, cy = (m.pos[t * 9 + 1] + m.pos[t * 9 + 4] + m.pos[t * 9 + 7]) / 3.0f;
        int x = (int)floorf(cx), y = (int)floorf(cy);
        for (int k = 0; k < 3; k++) {
            float px = m.pos[t * 9 + k * 3] + 3.0f - (float)x, py = m.pos[t * 9 + k * 3 + 1] - (float)y;
            col[x][y][px < 0.5f ? (py < 0.5f ? 0 : 1) : (py < 0.5f ? 3 : 2)] = m.col[(t * 3 + k) * 4];
        }
    }
    CHECK(col[0][0][2] >= 0 && col[5][1][0] >= 0);
    CHECK(col[0][0][2] == col[1][0][2] && col[2][0][2] == col[3][0][2] && col[1][1][2] == col[2][1][2]); // un ladrillo, un tono
    CHECK(col[1][0][2] != col[2][0][2] || col[3][0][2] != col[4][0][2]);                                  // de uno al otro, cambia
    CHECK(col[0][0][0] < col[0][0][3] && col[0][0][3] < col[0][0][2] && col[0][0][1] < col[0][0][2]);     // la junta del principio, abajo
    CHECK(col[1][0][1] == col[1][0][2]);                                                                  // en el medio, sin junta
    CHECK(col[1][1][1] < col[1][1][2] && col[0][1][1] == col[0][1][2]);                                   // arriba, corrida media pieza
    vox_mesh_free(&m);
    vox_free(&g);
}

static void test_vox_downsample(void) {
    VoxGrid g, d;
    CHECK(vox_init(&g, 10, 9, 8, 0.25f));
    vox_box(&g, 0, 0, 0, 7, 5, 7, 2);
    vox_box(&g, 0, 4, 0, 7, 5, 7, 3); // arriba, otro material
    vox_set(&g, 9, 8, 0, 5);          // una celda suelta
    vox_set(&g, 0, 0, 0, 7);
    g.on_ground = g.merge = true;
    CHECK(!vox_downsample(&g, 0, 1, &d) && d.m == NULL);
    CHECK(vox_downsample(&g, 2, 2, &d));
    CHECK(d.nx == 5 && d.ny == 5 && d.nz == 4 && fabsf(d.size - 0.5f) < 1e-6f && d.on_ground && d.merge);
    CHECK(vox_count(&d) == 4 * 3 * 4 && vox_get(&d, 4, 4, 0) == 0); // la caja de 8 x 6 x 8, en 4 x 3 x 4; la suelta, no
    CHECK(vox_get(&d, 0, 0, 0) == 2 && vox_get(&d, 2, 2, 2) == 3 && vox_get(&d, 1, 1, 1) == 2);
    vox_free(&d);
    CHECK(vox_downsample(&g, 2, 1, &d) && vox_get(&d, 4, 4, 0) == 5); // con una basta, la suelta queda
    vox_free(&d);
    vox_free(&g);
    // Lo de adentro (negro, el 1 de los .vox) toma el material de la piel mas cercana: la de arriba, arriba; la de abajo,
    // abajo. Lo de afuera no cambia.
    CHECK(vox_init(&g, 5, 7, 5, 0.1f));
    vox_box(&g, 0, 0, 0, 4, 6, 4, 1);
    vox_box(&g, 0, 0, 0, 4, 2, 4, 4);
    vox_box(&g, 0, 4, 0, 4, 6, 4, 6);
    vox_box(&g, 1, 1, 1, 3, 5, 3, 1); // el relleno
    CHECK(vox_paint_hidden(&g));
    CHECK(vox_get(&g, 2, 1, 2) == 4 && vox_get(&g, 2, 2, 2) == 4 && vox_get(&g, 2, 5, 2) == 6 && vox_get(&g, 2, 4, 2) == 6);
    CHECK(vox_get(&g, 0, 3, 0) == 1 && vox_get(&g, 2, 3, 0) == 1 && vox_count(&g) == 5 * 7 * 5); // la franja de afuera sigue negra
    vox_free(&g);
}

static void test_voxels_merge(void) {
    static const uint8_t PAL[3][4] = { { 0, 0, 0, 0 }, { 200, 100, 50, 255 }, { 90, 140, 200, 255 } };
    VoxGrid g;
    VoxMesh plain, merged;
    CHECK(vox_init(&g, 4, 4, 4, 0.5f));
    vox_box(&g, 0, 0, 0, 2, 2, 2, 1);
    g.merge = true;
    CHECK(vox_mesh(&g, PAL, &merged) && merged.tris == 12); // el cubo: un rectangulo por lado
    CHECK(mesh_closed(&merged, &g));
    vox_mesh_free(&merged);
    vox_free(&g);

    CHECK(merge_fixture(&g));
    CHECK(vox_mesh(&g, PAL, &plain));
    g.merge = true;
    CHECK(vox_mesh(&g, PAL, &merged));
    CHECK(merged.tris < plain.tris);
    CHECK(mesh_closed(&plain, &g) && mesh_closed(&merged, &g));
    double ap[6], am[6], cp[3], cm[3];
    mesh_sums(&plain, ap, cp);
    mesh_sums(&merged, am, cm);
    for (int d = 0; d < 6; d++) CHECK(fabs(ap[d] - am[d]) < 1e-4);         // la misma superficie, lado por lado
    for (int c = 0; c < 3; c++) CHECK(fabs(cp[c] - cm[c]) < 1e-3 * cp[c]); // y el mismo color
    vox_mesh_free(&plain);
    vox_mesh_free(&merged);
    // Como en el juego (apoyado en el suelo): el numero que cuenta tambien tools/modelos/modelos.py (tris_vox).
    g.on_ground = true;
    CHECK(vox_mesh(&g, PAL, &merged) && merged.tris == MERGE_FIXTURE_TRIS);
    vox_mesh_free(&merged);
    // Sin merge (o con variacion por celda) nada cambia: el kit, las cuevas y las nubes se arman como antes.
    g.merge = false;
    CHECK(vox_mesh(&g, PAL, &plain) && plain.tris == 2 * vox_exposed_faces(&g));
    vox_mesh_free(&plain);
    g.merge = true, g.jitter = 6;
    CHECK(vox_mesh(&g, PAL, &plain) && plain.tris == 2 * vox_exposed_faces(&g));
    vox_mesh_free(&plain);
    vox_free(&g);
}

// Un lago redondo de 20 m de radio y 2 m de hondo en el origen (orilla con pendiente).
static float test_round_lake(void *ud, float x, float z) {
    (void)ud;
    float d = sqrtf(x * x + z * z);
    return d < 20.0f ? fminf(2.0f, (20.0f - d) * 0.5f) : -1.0f;
}

// Los de tierra, pastando, rodean el agua honda (vadean hasta su talla) y, con sed, beben desde la orilla sin entrar.
static void test_animals_keep_out_of_lakes(void) {
    Rng r;
    rng_seed(&r, 77);
    FaunaHuman hu = { 500.0f, 500.0f, false, false, false, false, false };
    FaunaCtx c = { &hu, 1, 500.0f, 500.0f, false, 100, 100, false, test_round_lake, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    Animal herd[4];
    for (int i = 0; i < 4; i++) {
        animal_init(&herd[i], i < 2 ? SPECIES_DEER : SPECIES_GOAT, 24.0f + i, 0.0f);
        herd[i].home_x = herd[i].home_z = 0.0f; // su territorio esta centrado en el lago
    }
    float worst = -1.0f;
    for (int t = 0; t < 6000; t++) { // 10 minutos
        fauna_update(herd, 4, &c, &r, 0.1f, NULL);
        for (int i = 0; i < 4; i++)
            worst = fmaxf(worst, test_round_lake(NULL, herd[i].x, herd[i].z) - species_wade(species_def(herd[i].species)));
    }
    CHECK(worst <= 1e-3f);
    CHECK(species_wade(species_def(SPECIES_HARE)) == ANIMAL_WADE_MAX && species_wade(species_def(SPECIES_CAMEL)) > 1.0f);
    // Con sed: va a la orilla, bebe y no entra (con su propio azar: la primera parte cambia segun quien pasta).
    rng_seed(&r, 77);
    Animal deer;
    animal_init(&deer, SPECIES_DEER, 60.0f, 10.0f);
    deer.thirst = 1.0f;
    bool drank = false;
    worst = 0.0f;
    for (int t = 0; t < 1200 && !drank; t++) {
        fauna_update(&deer, 1, &c, &r, 0.1f, NULL);
        worst = fmaxf(worst, test_round_lake(NULL, deer.x, deer.z));
        drank = deer.thirst < 0.1f;
    }
    CHECK(drank && worst <= 0.0f);
    CHECK(sqrtf(deer.x * deer.x + deer.z * deer.z) < 26.0f); // en la orilla
}

// Un rio de 12 m (de x = 10 a x = 22, 2 m de hondo) y un lago grande (mas alla de x = 200).
static float test_river(void *ud, float x, float z) {
    (void)ud, (void)z;
    if (x > 200.0f) return 3.0f;
    return x > 10.0f && x < 22.0f ? 2.0f : -1.0f;
}

// Un estanque helado (x < 0): el hielo de ud (un float), sobre 3 m de agua.
static float test_frozen_depth(void *ud, float x, float z) {
    (void)z;
    return x < 0.0f && !hazard_ice_walkable(*(const float *)ud) ? 3.0f : -1.0f;
}
static float test_frozen_ice(void *ud, float x, float z) {
    (void)z;
    return x < 0.0f ? *(const float *)ud : 0.0f;
}

// El agua de los animales (docs/AGUA.md, fase 3): huyendo cruzan un rio a nado (mas lento que en tierra); pastando
// no; un lago grande no lo cruzan. En el hielo que aguanta caminan, y puede romperse: mas bajo los pesados; el
// que cae forcejea sin moverse, sale por donde vino o, si le falta vida, se ahoga.
static void test_animals_swim_and_ice(void) {
    Rng r;
    rng_seed(&r, 5);
    FaunaHuman hu = { -500.0f, 500.0f, false, false, false, false, false };
    FaunaCtx c = { &hu, 1, -500.0f, 500.0f, false, 0, 0, false, test_river, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    // Pastando, con su territorio del otro lado del rio: no lo cruza.
    Animal deer;
    animal_init(&deer, SPECIES_DEER, 5.0f, 0.0f);
    deer.home_x = 40.0f, deer.home_z = 0.0f;
    float deepest = -1.0f;
    for (int t = 0; t < 3000; t++) {
        fauna_update(&deer, 1, &c, &r, 0.1f, NULL);
        deepest = fmaxf(deepest, test_river(NULL, deer.x, deer.z) - species_wade(species_def(SPECIES_DEER)));
    }
    CHECK(deepest <= 1e-3f && deer.x < 10.0f);
    // Huyendo de alguien que viene detras (del oeste), lo cruza nadando; en el agua avanza menos.
    animal_init(&deer, SPECIES_DEER, 5.0f, 0.0f);
    deer.home_x = 5.0f, deer.home_z = 0.0f;
    deer.fear_humans = 1000.0f; // le teme a la gente
    hu.x = c.px = -6.0f, hu.z = c.pz = 0.0f;
    float swim_x = 0.0f, land_x = 0.0f;
    int swim_n = 0, land_n = 0;
    for (int t = 0; t < 400 && deer.x < 30.0f; t++) {
        hu.x = c.px = deer.x - 6.0f; // lo siguen de cerca
        float x0 = deer.x;
        bool wet = test_river(NULL, x0, deer.z) > 0.0f;
        fauna_update(&deer, 1, &c, &r, 0.1f, NULL);
        if (wet) swim_x += deer.x - x0, swim_n++;
        else land_x += deer.x - x0, land_n++;
    }
    CHECK(deer.x > 22.0f && swim_n > 0 && land_n > 0 && swim_x / (float)swim_n < 0.6f * land_x / (float)land_n);
    // Un lago grande no se cruza: se queda en la orilla.
    animal_init(&deer, SPECIES_DEER, 190.0f, 0.0f);
    deer.home_x = 190.0f, deer.home_z = 0.0f;
    deer.fear_humans = 1000.0f;
    for (int t = 0; t < 300; t++) {
        hu.x = c.px = deer.x - 6.0f, hu.z = c.pz = deer.z;
        fauna_update(&deer, 1, &c, &r, 0.1f, NULL);
    }
    CHECK(deer.x <= 200.0f + 1e-3f);

    // El hielo: delgado (0,55), lo cruzan una y otra vez un caballo (pesado) y una cabra (liviana).
    float ice = 0.55f;
    FaunaHuman nobody = { 500.0f, 500.0f, false, false, false, false, false };
    FaunaCtx ci = { &nobody, 1, 500.0f, 500.0f, false, 0, 0, false, test_frozen_depth, &ice, false, false, test_frozen_ice, NULL, NULL, NULL, 0, false, NULL };
    int falls[2] = { 0, 0 };
    for (int k = 0; k < 2; k++) {
        Rng rr;
        rng_seed(&rr, 9u);
        Animal a;
        animal_init(&a, k == 0 ? SPECIES_HORSE : SPECIES_GOAT, -30.0f, 0.0f);
        a.home_x = -30.0f, a.home_z = 0.0f;
        FaunaEvents ev = { .n = 0 };
        for (int t = 0; t < 20000; t++) {
            if (a.sunk <= 0.0f && (a.tx > -2.0f || a.timer <= 0.0f)) a.tx = -60.0f + 50.0f * rng_float(&rr), a.tz = 0.0f, a.timer = 30.0f;
            a.mode = MODE_GRAZE;
            float sx = a.x, sz = a.z, before = a.sunk;
            fauna_update(&a, 1, &ci, &rr, 0.1f, &ev);
            if (before > 0.0f && a.sunk > 0.0f) CHECK(a.x == sx && a.z == sz); // forcejea sin moverse
            for (int e = 0; e < ev.n; e++) falls[k] += ev.ev[e].kind == FEV_ICE;
            ev.n = 0;
            a.h.hp = a.h.hp_max; // que no se ahogue en esta prueba
        }
    }
    CHECK(falls[0] > 2 * falls[1] && falls[0] > 0);
    // Debil, se ahoga; con vida, sale del agua por donde vino.
    Animal weak, strong;
    animal_init(&weak, SPECIES_DEER, -10.0f, 0.0f);
    animal_init(&strong, SPECIES_DEER, -10.0f, 0.0f);
    weak.sunk = strong.sunk = 6.0f;
    weak.h.hp = 5.0f;
    strong.yaw = 0.0f;
    FaunaEvents ev = { .n = 0 };
    bool drowned = false;
    for (int t = 0; t < 80; t++) {
        fauna_update(&weak, 1, &ci, &r, 0.1f, &ev);
        for (int e = 0; e < ev.n; e++) drowned |= ev.ev[e].kind == FEV_DROWNED;
        ev.n = 0;
    }
    CHECK(drowned && weak.state == ANIMAL_DEAD);
    float sz0 = strong.z;
    for (int t = 0; t < 61; t++) fauna_update(&strong, 1, &ci, &r, 0.1f, NULL);
    CHECK(strong.sunk == 0.0f && strong.state != ANIMAL_DEAD && strong.z < sz0 - 2.0f);
    // La carga sobre el hielo crece con el peso: una persona, 1.
    CHECK(fabsf(hazard_ice_load(75.0f) - 1.0f) < 1e-4f && hazard_ice_load(species_mass(species_def(SPECIES_HORSE))) > 1.5f &&
          hazard_ice_load(species_mass(species_def(SPECIES_GOAT))) < 1.0f);
}

static void test_animals_water_and_venom(void) {
    Rng r;
    rng_seed(&r, 31);
    FaunaHuman hu = { 6.0f, 0.0f, false, false, false, false, false };
    FaunaCtx c = { &hu, 1, 6.0f, 0.0f, false, 100, 100, false, test_lake, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    Animal croc;
    animal_init(&croc, SPECIES_CROCODILE, -2.0f, 0.0f); // en el agua, junto a la orilla
    FaunaEvents ev = { .n = 0 };
    bool bit = false;
    for (int i = 0; i < 60; i++) {
        fauna_update(&croc, 1, &c, &r, 0.1f, &ev);
        for (int k = 0; k < ev.n; k++) bit |= ev.ev[k].kind == FEV_BITE_HUMAN;
        ev.n = 0;
    }
    CHECK(bit); // embosca a quien se acerca a la orilla
    hu.x = c.px = 30.0f; // lejos de su guarida: no lo persigue
    for (int i = 0; i < 100; i++) fauna_update(&croc, 1, &c, &r, 0.1f, NULL);
    CHECK(croc.tkind == TGT_NONE && an_dist(&croc, croc.home_x, croc.home_z) < 12.0f);
    // Tortuga en el agua: el lobo no la caza; en tierra, si.
    Animal a[2];
    animal_init(&a[0], SPECIES_WOLF, 4.0f, 0.0f);
    animal_init(&a[1], SPECIES_TURTLE, -3.0f, 0.0f);
    a[0].hunger = 1.0f;
    hu.x = c.px = 500.0f;
    for (int i = 0; i < 5; i++) fauna_update(a, 2, &c, &r, 0.1f, NULL);
    CHECK(a[0].tkind == TGT_NONE);
    animal_init(&a[1], SPECIES_TURTLE, 10.0f, 0.0f);
    a[1].alert = 3.0f, a[1].flee_x = 4.0f, a[1].flee_z = 0.0f; // asustada en tierra: huye hacia el agua
    for (int i = 0; i < 5; i++) fauna_update(a, 2, &c, &r, 0.1f, NULL);
    CHECK(a[0].tkind == TGT_ANIMAL && a[0].target == 1);
    // Vibora: muerde con veneno si te acercas, y no te sigue lejos.
    Animal v;
    animal_init(&v, SPECIES_SNAKE, 20.0f, 0.0f);
    hu.x = c.px = 21.5f;
    float venom = 0.0f;
    for (int i = 0; i < 30; i++) {
        fauna_update(&v, 1, &c, &r, 0.1f, &ev);
        for (int k = 0; k < ev.n; k++) venom += ev.ev[k].kind == FEV_BITE_HUMAN ? ev.ev[k].venom : 0.0f;
        ev.n = 0;
    }
    CHECK(venom >= species_def(SPECIES_SNAKE)->venom);
    hu.x = c.px = 40.0f;
    for (int i = 0; i < 100; i++) fauna_update(&v, 1, &c, &r, 0.1f, NULL);
    CHECK(an_dist(&v, 20.0f, 0.0f) < 6.0f);
}

// Enjambres: abejas que defienden la colmena, humo, agua; mosquitos con calor al
// anochecer; peces que huyen, no salen del agua y se pescan.
static void test_swarms(void) {
    Rng r;
    rng_seed(&r, 8);
    SwarmCtx c = { 30.0f, 0.0f, 0.0f, false, false, false, 22.0f, false, false, test_lake, NULL };
    Swarm bees;
    swarm_init(&bees, SWARM_BEES, 20.0f, 0.0f, 0.0f, &r);
    for (int i = 0; i < 50; i++) swarm_update(&bees, &c, &r, 0.1f);
    CHECK(bees.anger == 0.0f); // de lejos, tranquilas
    swarm_provoke(&bees);      // golpeaste la colmena
    int stings = 0;
    for (int i = 0; i < 100; i++) {
        c.px = 22.0f + (float)i * 0.02f;
        stings += swarm_update(&bees, &c, &r, 0.1f).stings;
    }
    CHECK(stings >= 3);
    c.torch = true; // humo: se calman
    swarm_update(&bees, &c, &r, 0.1f);
    CHECK(bees.anger == 0.0f && bees.calm > 0.0f);
    c.torch = false;
    for (int i = 0; i < 200; i++) swarm_update(&bees, &c, &r, 0.1f); // pasa el humo
    swarm_provoke(&bees);
    c.submerged = true; // bajo el agua te pierden
    swarm_update(&bees, &c, &r, 0.1f);
    CHECK(bees.anger == 0.0f);
    c.submerged = false;
    c.night = true; // de noche, en la colmena
    swarm_update(&bees, &c, &r, 0.1f);
    CHECK(!bees.active);
    // Avispas: acercarse al nido basta.
    Swarm w;
    swarm_init(&w, SWARM_WASPS, 0.0f, 0.0f, 50.0f, &r);
    c.night = false, c.px = 1.0f, c.pz = 52.0f;
    swarm_update(&w, &c, &r, 0.1f);
    CHECK(w.anger > 0.0f);
    // Mosquitos: con calor al atardecer, no a mediodia ni con frio.
    Swarm m;
    swarm_init(&m, SWARM_MOSQUITOES, -2.0f, 0.2f, 0.0f, &r);
    c.px = 1.0f, c.pz = 0.0f;
    swarm_update(&m, &c, &r, 0.1f);
    CHECK(!m.active);
    c.dusk = true;
    swarm_update(&m, &c, &r, 0.1f);
    CHECK(m.active && m.anger > 0.0f);
    c.temp = 5.0f;
    swarm_update(&m, &c, &r, 0.1f);
    CHECK(!m.active);
    // Peces: bajo la superficie, dentro del lago; huyen; se pescan.
    Swarm f;
    swarm_init(&f, SWARM_FISH, -6.0f, 0.0f, 0.0f, &r);
    c.px = 50.0f, c.pz = 50.0f;
    for (int i = 0; i < 300; i++) swarm_update(&f, &c, &r, 0.1f);
    bool under = true;
    for (int i = 0; i < f.n; i++) under &= f.b[i].y < 0.0f && f.b[i].y > -3.0f;
    CHECK(under && f.cx < 0.0f);
    float cx = f.cx;
    c.px = f.cx + 2.0f, c.pz = f.cz;
    for (int i = 0; i < 10; i++) swarm_update(&f, &c, &r, 0.1f);
    CHECK(f.cx < cx); // se alejan de quien se mete
    int alive = swarm_alive(&f);
    CHECK(swarm_catch(&f, f.b[0].x, f.b[0].y, f.b[0].z, 0.5f, 1) == 1 && swarm_alive(&f) == alive - 1);
}


// Fuego de prueba: pasto en todas partes salvo donde x > 50 (un rio); un arbol en (0, 10).
static FuelKind test_fuel(void *ud, float x, float z, int *ref) {
    (void)ud;
    *ref = -1;
    if (x > 50.0f) return FUEL_NONE;
    if (fabsf(x) < 1.5f && fabsf(z - 10.0f) < 1.5f) return *ref = 0, FUEL_TREE;
    return FUEL_GRASS;
}

static void test_fire_spread_and_rain(void) {
    FireField f;
    fire_init(&f, 4);
    FireEnv dry = { test_fuel, NULL, 1.0f, 0.0f, 6.0f, 0.0f }; // seco, viento hacia +x
    CHECK(fire_ignite(&f, 0.0f, 0.0f, FUEL_GRASS, -1));
    CHECK(!fire_ignite(&f, 0.5f, 0.0f, FUEL_GRASS, -1)); // ya arde ahi
    FireEvent ev[64];
    bool burned_out = false;
    for (int i = 0; i < 300; i++) { // 30 s
        int n = fire_update(&f, &dry, 0.1f, ev, 64);
        for (int k = 0; k < n; k++) burned_out |= ev[k].kind == FIRE_EV_BURNED_OUT;
    }
    CHECK(fire_count(&f) > 5 && burned_out); // se propago y lo primero ya se consumio
    // A favor del viento llega mas lejos.
    float max_x = -1e9f, min_x = 1e9f;
    for (int i = 0; i < FIRE_MAX; i++)
        if (f.cells[i].used) max_x = fmaxf(max_x, f.cells[i].x), min_x = fminf(min_x, f.cells[i].x);
    CHECK(max_x > -min_x);
    CHECK(fire_scorched(&f, 0.0f, 0.0f) && !fire_ignite(&f, 0.0f, 0.0f, FUEL_GRASS, -1)); // lo calcinado no vuelve a arder
    CHECK(fire_heat_at(&f, max_x, 0.0f, 3.0f) > 0.0f);
    // La lluvia lo apaga todo.
    FireEnv rain = dry;
    rain.rain = 0.5f;
    bool out = false;
    for (int i = 0; i < 200; i++) {
        int n = fire_update(&f, &rain, 0.1f, ev, 64);
        for (int k = 0; k < n; k++) out |= ev[k].kind == FIRE_EV_EXTINGUISHED;
    }
    CHECK(fire_count(&f) == 0 && out);
    // Mojado o verde no se propaga.
    FireField g;
    fire_init(&g, 5);
    FireEnv wet = { test_fuel, NULL, fire_dryness(0.9f, 0.8f, 0.0f, 15.0f), 0.0f, 0.0f, 0.0f };
    fire_ignite(&g, -20.0f, -20.0f, FUEL_GRASS, -1);
    for (int i = 0; i < 300; i++) fire_update(&g, &wet, 0.1f, NULL, 0);
    CHECK(fire_count(&g) <= 1);
    CHECK(fire_dryness(0.1f, 0.0f, 0.0f, 30.0f) > 0.8f && fire_dryness(0.1f, 0.0f, 1.0f, 30.0f) == 0.0f);
    // Un arbol tarda mas en consumirse que el pasto; un rayo lo prende ya caliente.
    FireField h;
    fire_init(&h, 6);
    CHECK(fire_ignite_hot(&h, 0.0f, 10.0f, FUEL_TREE, 0, 1.0f) && fire_burning(&h, FUEL_TREE, 0));
    CHECK(!fire_ignite(&h, 0.0f, 10.0f, FUEL_TREE, 0));
}

static void test_weather_hazards_random(void) {
    Rng r;
    rng_seed(&r, 12);
    // Incendios solo en verano, con pasto seco y sin lluvia.
    int summer = 0, winter = 0, wet = 0;
    for (int i = 0; i < 20000; i++) {
        summer += fire_wildfire_roll(true, 1.0f, 0.0f, 1.0f, &r);
        winter += fire_wildfire_roll(false, 1.0f, 0.0f, 1.0f, &r);
        wet += fire_wildfire_roll(true, 1.0f, 0.5f, 1.0f, &r);
    }
    CHECK(summer > 5 && winter == 0 && wet == 0);
    // Rayos solo en tormenta.
    int storm = 0, calm = 0;
    for (int i = 0; i < 1000; i++) storm += fire_lightning_roll(1.0f, 1.0f, &r), calm += fire_lightning_roll(0.0f, 1.0f, &r);
    CHECK(storm > 20 && calm == 0);
    CHECK(fire_lightning_ignite_chance(1.0f, 0.0f) > fire_lightning_ignite_chance(0.0f, 1.0f));
    // Derrumbes: solo con lluvia torrencial y estructuras descuidadas.
    CHECK(structure_collapse_chance(0.1f, 1.0f, 1.0f) > 0.0f);
    CHECK(structure_collapse_chance(0.9f, 1.0f, 1.0f) == 0.0f && structure_collapse_chance(0.1f, 0.5f, 1.0f) == 0.0f);
    CHECK(structure_collapse_chance(0.0f, 1.0f, 1.0f) > structure_collapse_chance(0.3f, 1.0f, 1.0f));
    CHECK(structure_daily_wear(true) > structure_daily_wear(false));
    // Quemaduras: no sangran y la armadura de metal casi no las para.
    Health hh;
    health_init(&hh, 100.0f);
    int w = health_hit(&hh, &r, 30.0f, WOUND_BURN, PART_THORAX);
    CHECK(w >= 0 && hh.wounds[w].kind == WOUND_BURN && !hh.wounds[w].bleeding && !strcmp(wound_name(WOUND_BURN), "Quemadura"));
    Armor a;
    memset(&a, 0, sizeof(a));
    CHECK(armor_equip(&a, "armadura.torso.escamas_hierro"));
    WoundKind k = WOUND_BURN;
    bool broke;
    CHECK(armor_absorb(&a, PART_THORAX, &k, false, 20.0f, &r, &broke) > 15.0f);
}


// Cuerpo a cuerpo: escudos, patadas, agarres, ganchos, combos y manos.
static void test_melee_moves(void) {
    Rng r;
    rng_seed(&r, 77);
    Fighter att = { .strength = 1.0f, .health = 1.0f, .armed = true, .facing = 1.0f };
    Fighter guard = { .shield = true, .blocking = true, .strength = 1.0f, .health = 1.0f, .armed = true, .facing = 1.0f };
    Fighter open = { .strength = 1.0f, .health = 1.0f, .armed = true, .facing = 1.0f };
    int blocked = 0, knocked_kick = 0, knocked_run = 0, heavy_stagger = 0;
    float heavy_dmg = 0.0f;
    for (int i = 0; i < 400; i++) {
        blocked += melee_resolve(MOVE_LIGHT, &att, &guard, "arma.corta.sable", 1, &r).blocked;
        MeleeResult h = melee_resolve(MOVE_HEAVY, &att, &guard, "arma.corta.sable", 1, &r);
        heavy_stagger += h.staggered && h.blocked;
        heavy_dmg += h.damage;
        knocked_kick += melee_resolve(MOVE_KICK, &att, &guard, "", 1, &r).knocked_down;
        knocked_run += melee_resolve(MOVE_RUN_KICK, &att, &guard, "", 1, &r).knocked_down;
    }
    CHECK(blocked > 300);                     // el escudo para casi todos los golpes ligeros
    CHECK(heavy_stagger == 400 && heavy_dmg > 0.0f); // el pesado rompe la guardia y algo pasa
    CHECK(knocked_kick == 0);                 // una patada contra el escudo no tumba...
    CHECK(knocked_run > 250);                 // ...con inercia, si
    // De espaldas, el escudo no sirve.
    Fighter back = guard;
    back.facing = -1.0f;
    CHECK(!melee_resolve(MOVE_LIGHT, &att, &back, "arma.corta.sable", 1, &r).blocked);
    // En el suelo, mas daño.
    Fighter down = open;
    down.down = true;
    CHECK(melee_resolve(MOVE_KICK, &att, &down, "", 1, &r).damage > melee_resolve(MOVE_KICK, &att, &open, "", 1, &r).damage);
    // Escudo: golpe y carga solo con escudo; escudo contra escudo, los dos se tambalean.
    CHECK(!melee_resolve(MOVE_SHIELD_BASH, &att, &open, "", 1, &r).landed);
    MeleeResult bash = melee_resolve(MOVE_SHIELD_BASH, &guard, &guard, "", 1, &r);
    CHECK(bash.landed && bash.blocked && bash.attacker_staggered && bash.staggered);
    int charge_down = 0;
    for (int i = 0; i < 200; i++) charge_down += melee_resolve(MOVE_SHIELD_CHARGE, &guard, &open, "", 1, &r).knocked_down;
    CHECK(charge_down > 80);
    // Agarre: del escudo (lo arranca), del brazo armado (desarma y tumba), de una extremidad (llave).
    Fighter strong = att;
    strong.strength = 3.0f;
    MeleeResult g = melee_resolve(MOVE_GRAPPLE, &strong, &guard, "", 1, &r);
    CHECK(g.grab == GRAB_SHIELD && g.shield_dropped);
    Fighter swinging = open;
    swinging.attacking = true;
    g = melee_resolve(MOVE_GRAPPLE, &strong, &swinging, "", 1, &r);
    CHECK(g.grab == GRAB_WEAPON_ARM && g.disarmed && g.knocked_down);
    g = melee_resolve(MOVE_GRAPPLE, &strong, &open, "", 1, &r);
    CHECK(g.grab == GRAB_LIMB && g.knocked_down);
    Fighter weak = att;
    weak.strength = 0.2f;
    g = melee_resolve(MOVE_GRAPPLE, &weak, &strong, "", 1, &r);
    CHECK(!g.landed && g.attacker_staggered); // se zafa: el que agarra queda expuesto
    // Gancho: solo armas con gancho; hace soltar el escudo.
    CHECK(weapon_can_hook("arma.corta.hacha") && weapon_can_hook("arma.larga.guja") && !weapon_can_hook("arma.corta.sable"));
    CHECK(!melee_resolve(MOVE_HOOK, &att, &guard, "arma.corta.sable", 1, &r).landed);
    int dropped = 0;
    for (int i = 0; i < 100; i++) dropped += melee_resolve(MOVE_HOOK, &att, &guard, "arma.larga.guja", 1, &r).shield_dropped;
    CHECK(dropped > 50);
    // Combos: el remate pega mas; las armas cortas encadenan mas rapido; el remate largo puede tumbar.
    CHECK(melee_combo_scale(3) > melee_combo_scale(2) && melee_combo_scale(2) > melee_combo_scale(1));
    CHECK(melee_combo_cooldown("arma.corta.daga", 1.0f, 1) < melee_combo_cooldown("arma.larga.lanza", 1.0f, 1));
    int finisher = 0;
    for (int i = 0; i < 300; i++) finisher += melee_resolve(MOVE_LIGHT, &att, &open, "arma.larga.lanza", 3, &r).knocked_down;
    CHECK(finisher > 30 && weapon_is_short("arma.corta.daga") && weapon_is_long("arma.larga.lanza"));
    // La armadura pesada cuesta mas tumbarla.
    Fighter heavy_armor = open;
    heavy_armor.weight = 60.0f;
    int k_light = 0, k_heavy = 0;
    for (int i = 0; i < 400; i++) {
        k_light += melee_resolve(MOVE_KICK, &att, &open, "", 1, &r).knocked_down;
        k_heavy += melee_resolve(MOVE_KICK, &att, &heavy_armor, "", 1, &r).knocked_down;
    }
    CHECK(k_heavy < k_light);
}

static char *read_file(const char *path);

static void test_hands_swap_and_dual(void) {
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    Hands h;
    hands_init(&h);
    hands_equip(&h, inventory_find(&inv, "arma.corta.sable"), HAND_RIGHT);
    CHECK(hands_swap(&h) && !strcmp(h.left.id, "arma.corta.sable") && !h.right.id[0]); // a la izquierda
    bool off = false;
    CHECK(!strcmp(hands_attack_weapon(&h, 1, &off), "arma.corta.sable") && off); // con la mano torpe
    CHECK(hands_swap(&h) && !strcmp(h.right.id, "arma.corta.sable"));
    // Dos armas: el combo alterna derecha, izquierda, derecha.
    hands_equip(&h, inventory_find(&inv, "arma.corta.daga"), HAND_LEFT);
    CHECK(!strcmp(hands_attack_weapon(&h, 1, &off), "arma.corta.sable") && !off);
    CHECK(!strcmp(hands_attack_weapon(&h, 2, &off), "arma.corta.daga") && off);
    CHECK(hands_swap(&h) && !strcmp(h.right.id, "arma.corta.daga"));
    // Con escudo o a dos manos no se cambia.
    hands_clear(&h, HAND_LEFT);
    hands_equip(&h, inventory_find(&inv, "escudo.mano.mimbre"), HAND_LEFT);
    CHECK(!hands_swap(&h));
    hands_clear(&h, HAND_LEFT), hands_clear(&h, HAND_RIGHT);
    hands_equip(&h, inventory_find(&inv, "arma.larga.guja"), HAND_RIGHT);
    CHECK(!hands_swap(&h));
    // Enfundadas: a puño limpio.
    h.sheathed = true;
    CHECK(!hands_attack_weapon(&h, 1, NULL)[0]);
    free(text);
}


// Contenedores: bolsillos, mochila, alforjas; peso, talla y estado de las piezas.
static char *read_file(const char *path);

static void test_storage_bags(void) {
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    Bag pockets, pack, mule, camp;
    bag_init(&pockets, BAG_POCKETS, 0.0f);
    bag_init(&pack, BAG_BACKPACK, 0.0f);
    bag_init(&mule, BAG_MOUNT, mount_capacity_kg(SPECIES_MULE));
    bag_init(&camp, BAG_CAMP, 0.0f);
    CHECK(mule.cap_kg > pack.cap_kg && pack.cap_kg > pockets.cap_kg);
    CHECK(mount_capacity_kg(SPECIES_ELEPHANT) > mount_capacity_kg(SPECIES_HORSE));
    // En los bolsillos solo lo pequeño.
    CHECK(bag_add(&pockets, &inv, "utileria.consumible.hierbas", 2, 1.0f) == 2);
    CHECK(bag_add(&pockets, &inv, "arma.corta.sable", 1, 1.0f) == 0);
    CHECK(bag_add(&pack, &inv, "arma.corta.sable", 1, 1.0f) == 1);
    // Lo que no es transportable no entra en ninguno.
    CHECK(!item_storable(inventory_find(&inv, "estructura.vivienda.yurta_comun")));
    CHECK(bag_add(&camp, &inv, "estructura.vivienda.yurta_comun", 1, 1.0f) == 0);
    // Peso: la mochila se llena de troncos (15 kg c/u): cabe uno.
    CHECK(item_kg(inventory_find(&inv, "utileria.material.troncos")) > item_kg(inventory_find(&inv, "proyectil.flecha.comun")));
    CHECK(bag_add(&pack, &inv, "utileria.material.troncos", 1, 1.0f) == 0); // un tronco no entra en la mochila
    int stones = bag_add(&pack, &inv, "utileria.material.piedra", 5, 1.0f);  // 10 kg cada piedra
    CHECK(stones > 0 && stones < 5 && bag_kg(&pack, &inv) <= pack.cap_kg);
    bag_take(&pack, "utileria.material.piedra", stones, NULL);
    CHECK(bag_add(&mule, &inv, "utileria.material.troncos", 9, 1.0f) == 5); // la mula, cinco (80 kg)
    bag_take(&mule, "utileria.material.troncos", 5, NULL);
    // Lo apilable se junta; el equipo gastado va aparte y sale primero.
    int slots = pack.n;
    CHECK(bag_add(&pack, &inv, "proyectil.flecha.comun", 10, 1.0f) == 10 && bag_add(&pack, &inv, "proyectil.flecha.comun", 5, 1.0f) == 5);
    CHECK(pack.n == slots + 1 && bag_count(&pack, "proyectil.flecha.comun") == 15);
    CHECK(bag_add(&mule, &inv, "armadura.casco.fieltro", 1, 1.0f) == 1 && bag_add(&mule, &inv, "armadura.casco.fieltro", 1, 0.4f) == 1);
    CHECK(mule.n == 2);
    float cond = 1.0f;
    CHECK(bag_take(&mule, "armadura.casco.fieltro", 1, &cond) == 1 && cond < 0.5f);
    // Mover de un contenedor a otro conserva el estado.
    bag_add(&pack, &inv, "armadura.casco.fieltro", 1, 0.3f);
    int k = -1;
    for (int i = 0; i < pack.n; i++)
        if (!strcmp(pack.s[i].id, "armadura.casco.fieltro")) k = i;
    CHECK(k >= 0 && bag_move_slot(&pack, k, &mule, &inv, 1) == 1);
    CHECK(bag_count(&pack, "armadura.casco.fieltro") == 0 && bag_count(&mule, "armadura.casco.fieltro") == 2);
    bool worn = false;
    for (int i = 0; i < mule.n; i++) worn |= mule.s[i].condition < 0.35f;
    CHECK(worn);
    // Cargado de mas, se anda mas lento.
    CHECK(bag_speed_scale(10.0f, 20.0f) == 1.0f && bag_speed_scale(40.0f, 20.0f) < 1.0f && bag_speed_scale(400.0f, 20.0f) >= 0.5f);
    CHECK(armor_slot_for("armadura.grebas.malla") == SLOT_GREAVES && armor_slot_for("arma.corta.sable") < 0);
    inventory_free(&inv);
    free(text);
}

// Amuletos: cada uno con sus efectos; colgados, suman.
static void test_amulets(void) {
    Charm c;
    CHECK(amulet_charm("accesorio.amuleto.lobo", &c) && c.buff_count == 2);
    CHECK(!amulet_charm("accesorio.amuleto.inexistente", &c) && !amulet_charm("arma.corta.sable", &c));
    Loadout l;
    loadout_init(&l);
    CHECK(loadout_stat(&l, STAT_STEALTH) == 0.0f);
    amulet_charm("accesorio.amuleto.lobo", &c);
    CHECK(loadout_equip_amulet(&l, 0, &c));
    CHECK(loadout_stat(&l, STAT_STEALTH) > 0.25f);
    amulet_charm("accesorio.amuleto.aguila_ibice", &c);
    loadout_equip_amulet(&l, 1, &c);
    CHECK(loadout_stat(&l, STAT_STEALTH) > 0.3f && loadout_stat(&l, STAT_ARCHERY) > 0.3f);
    char d[96];
    CHECK(charm_describe(&c, d, sizeof(d)) > 0 && strstr(d, "puntería"));
    CHECK(loadout_unequip_amulet(&l, 0) && loadout_stat(&l, STAT_STEALTH) < 0.1f);
    const char *ids[] = { "lobo", "ciervo", "aguila_ibice", "tigre_dragon", "oso", "caballo" };
    for (int i = 0; i < 6; i++) {
        char id[64];
        snprintf(id, sizeof(id), "accesorio.amuleto.%s", ids[i]);
        CHECK(amulet_charm(id, &c));
    }
}

// ---------------------------------------------------------------- inventario de assets
static void test_inventory_parses_and_maps_paths(void) {
    const char *tsv =
        "# comentario\n"
        "id\tnombre\tetiquetas\tmedidas_m\ttris_max\testado\tnotas\n"
        "estructura.vivienda.yurta_comun\tYurta\tfaccion:nomada\t4.5x2.6x4.5\t300\tkiln\tnota\r\n"
        "accesorio.tatuaje.lobo\tTatuaje\tuso:equipable,formato:textura\t0.25x0.25x0\t0\tpendiente\t\n"
        "mapa.suelo.estepa\tSuelo\tformato:textura\t4x0x4\t0\tpendiente\t\n"
        "Mal.Id.Con.Mayusculas\tx\tx\t1x1x1\t1\tpendiente\t\n"
        "arma.corta.sable\tSable\t\tsin-medidas\t120\trefinado\t\n";
    Inventory inv;
    CHECK(inventory_parse(&inv, tsv) == 4); // cabecera, comentario e id invalido fuera
    const InvItem *suelo = inventory_find(&inv, "mapa.suelo.estepa");
    CHECK(suelo && suelo->w == 4.0f && suelo->h == 0.0f && suelo->l == 4.0f); // "0x4" no es hexadecimal
    const InvItem *y = inventory_find(&inv, "estructura.vivienda.yurta_comun");
    CHECK(y && !strcmp(y->category, "estructura") && y->state == INV_KILN && !y->texture);
    CHECK(y && !strcmp(y->name, "Yurta"));
    CHECK(y && y->w == 4.5f && y->h == 2.6f && y->tris_max == 300);
    char path[128];
    inventory_path(y, path, sizeof(path));
    CHECK(!strcmp(path, "assets/models/estructura/vivienda/yurta_comun.glb"));
    const InvItem *t = inventory_find(&inv, "accesorio.tatuaje.lobo");
    CHECK(t && t->texture);
    inventory_path(t, path, sizeof(path));
    CHECK(!strcmp(path, "assets/textures/accesorio/tatuaje/lobo.png"));
    const InvItem *s = inventory_find(&inv, "arma.corta.sable");
    CHECK(s && s->state == INV_REFINADO && s->w == 1.0f); // medidas invalidas: 1 m
    CHECK(inventory_find(&inv, "no.existe.nada") == NULL);
    inventory_free(&inv);
}

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n) n = 0;
    if (buf) buf[n] = '\0';
    fclose(f);
    return buf;
}

// El inventario real del repo: ids unicos, categorias conocidas y medidas positivas.
static void test_inventory_repo_file_is_valid(void) {
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    static const char *CATS[] = { "mapa", "estructura", "vehiculo", "animal", "arma", "proyectil", "escudo", "totem",
                                  "armadura", "vestimenta", "accesorio", "asedio", "utileria", "personaje" };
    Inventory inv;
    CHECK(inventory_parse(&inv, text) >= 250);
    for (int i = 0; i < inv.count; i++) {
        const InvItem *it = &inv.items[i];
        int known = 0;
        for (size_t c = 0; c < sizeof(CATS) / sizeof(CATS[0]); c++) known |= !strcmp(it->category, CATS[c]);
        CHECK(known);
        CHECK(it->h >= 0.0f && it->w > 0.0f);
        for (int j = i + 1; j < inv.count; j++) CHECK(strcmp(it->id, inv.items[j].id) != 0);
    }
    CHECK(inventory_find(&inv, "estructura.vivienda.yurta_comun") != NULL);
    // uso:recolectable: el odre y la leña van a la mochila al tomarlos; el cofre y el caldero, en brazos.
    const InvItem *odre = inventory_find(&inv, "utileria.objeto.odre"), *cofre = inventory_find(&inv, "utileria.objeto.cofre");
    const InvItem *lena = inventory_find(&inv, "utileria.objeto.lena"), *caldero = inventory_find(&inv, "utileria.objeto.caldero");
    CHECK(odre && odre->collect && lena && lena->collect);
    CHECK(cofre && !cofre->collect && caldero && !caldero->collect);
    // Todo lo que nombran las acciones existe en el inventario.
    for (int a = 0; a < ACTION_COUNT; a++) {
        const ActionDef *d = action_def((ActionId)a);
        if (d->requires) CHECK(inventory_find(&inv, d->requires) != NULL);
        if (d->produces) CHECK(inventory_find(&inv, d->produces) != NULL);
    }
    for (int b = 0; b < BUILD_COUNT; b++) {
        const BuildDef *d = build_def((BuildId)b);
        CHECK(inventory_find(&inv, d->produces) != NULL);
        for (const Ingredient *m = d->mats; m->id; m++) CHECK(inventory_find(&inv, m->id) != NULL);
    }
    for (int a = 0; a < ACTION_COUNT; a++)
        for (const Ingredient *m = action_def((ActionId)a)->mats; m->id; m++) CHECK(inventory_find(&inv, m->id) != NULL);
    for (int c = 0; c < CRAFT_COUNT; c++) {
        const CraftDef *d = craft_def((CraftId)c);
        CHECK(inventory_find(&inv, d->produces) != NULL && (craft_by_hand(d) || inventory_find(&inv, d->building) != NULL));
        for (const Ingredient *m = d->mats; m->id; m++) CHECK(inventory_find(&inv, m->id) != NULL);
    }
    for (int mat = 0; mat < MAT_COUNT; mat++) { // reparaciones: materiales y horno existen
        const RepairDef *r = repair_def(mat);
        CHECK(!r->building || inventory_find(&inv, r->building) != NULL);
        for (const Ingredient *m = r->mats; m->id; m++) CHECK(inventory_find(&inv, m->id) != NULL);
    }
    { // el botin de los enemigos: todo existe en el inventario
        Rng lr;
        rng_seed(&lr, 3u);
        for (int i = 0; i < 300; i++) {
            LootItem it[16];
            int n = enemy_loot((EnemyKind)(i % ENEMY_COUNT), true, true, &lr, it, 16);
            for (int j = 0; j < n; j++) CHECK(inventory_find(&inv, it[j].id) != NULL);
        }
    }
    for (int sp = 0; sp < SPECIES_COUNT; sp++) CHECK(inventory_find(&inv, species_def((Species)sp)->model) != NULL);
    Stockpile seed;
    stock_init(&seed);
    stock_seed_camp(&seed);
    for (int i = 0; i < seed.n; i++) CHECK(inventory_find(&inv, seed.e[i].id) != NULL);
    CHECK(inventory_find(&inv, "arma.larga.guja")->hands == INV_HANDS_TWO);
    CHECK(inventory_find(&inv, "arma.corta.sable")->hands == INV_HANDS_ONE);
    CHECK(inventory_find(&inv, "escudo.grande.paves")->hands == INV_HANDS_SHIELD);
    CHECK(inventory_find(&inv, "mapa.roca.pequena")->hands == INV_HANDS_NONE);
    inventory_free(&inv);
    free(text);
}

// ---------------------------------------------------------------- indice de animaciones
// true si el clip (rig, nombre) esta en assets/animaciones.tsv.
static bool clip_indexed(const char *text, const char *rig, const char *clip) {
    char needle[96];
    snprintf(needle, sizeof(needle), "\n%s\t%s\t", rig, clip);
    return strstr(text, needle) != NULL;
}

static void test_anim_index_states(void) {
    {   // Los clips que se repiten y los de una vez (anim_loops): la columna bucle de assets/animaciones.tsv.
        char *text = read_file(ESTEPA_SOURCE_DIR "/assets/animaciones.tsv");
        CHECK(text != NULL);
        int rows = 0;
        for (char *line = text ? strtok(text, "\n") : NULL; line; line = strtok(NULL, "\n")) {
            char rig[32], clip[48], desc[512], loop[8];
            if (line[0] == '#' || sscanf(line, "%31[^\t]\t%47[^\t]\t%511[^\t]\t%7[^\t]", rig, clip, desc, loop) != 4 || !strcmp(rig, "rig")) continue;
            CHECK(anim_loops(clip) == !strcmp(loop, "si"));
            rows++;
        }
        CHECK(rows > 100);
        free(text);
    }
    // Los golpes (se juegan enteros en la ventana del juego): todos los movimientos y los ataques; ninguno se repite.
    CHECK(anim_is_stroke("patada") && anim_is_stroke("carga_escudo") && anim_is_stroke("ataque_una_3"));
    CHECK(anim_is_stroke("estocada_lanza") && anim_is_stroke("ataque_pesado") && anim_is_stroke("golpe_escudo"));
    CHECK(!anim_is_stroke("caminar") && !anim_is_stroke("morir") && !anim_is_stroke("recibir_golpe") && !anim_is_stroke(NULL));
    for (int m = 0; m < MOVE_COUNT; m++) CHECK(anim_is_stroke(move_def((MeleeMove)m)->clip) && !anim_loops(move_def((MeleeMove)m)->clip));
    HumanoidState s;
    memset(&s, 0, sizeof(s));
    s.doing = s.building = -1;
    s.grounded = true;
    CHECK(!strcmp(anim_humanoid(&s), "idle"));
    s.grip = GRIP_WEAPON_SHIELD;
    CHECK(!strcmp(anim_humanoid(&s), "empunar_escudo"));
    s.sheathed = true;
    CHECK(!strcmp(anim_humanoid(&s), "idle"));
    s.moving = true;
    CHECK(!strcmp(anim_humanoid(&s), "caminar"));
    s.running = true;
    CHECK(!strcmp(anim_humanoid(&s), "correr"));
    s.carrying = true;
    CHECK(!strcmp(anim_humanoid(&s), "llevar"));
    s.doing = ACTION_DIG_TRENCH;
    CHECK(!strcmp(anim_humanoid(&s), "cavar")); // la accion manda sobre el movimiento
    s.mounted = true;
    s.mount_speed = 10.0f;
    CHECK(!strcmp(anim_humanoid(&s), "jinete_galope"));
    s.climbing = true;
    CHECK(!strcmp(anim_humanoid(&s), "trepar_cuerda"));
    memset(&s, 0, sizeof(s));
    s.doing = -1;
    s.grounded = true;
    s.building = BUILD_BONFIRE;
    CHECK(!strcmp(anim_humanoid(&s), "construir"));
    s.hidden = true;
    CHECK(!strcmp(anim_humanoid(&s), "acechar_idle"));
    // La lanza golpea de punta tambien en el golpe pesado; J la pone en alto y la arroja; la guardia en alto se sostiene
    // (bucle) y cae sin aguante; de rodillas (el ultimo aliento) y muerto.
    memset(&s, 0, sizeof(s));
    s.doing = s.building = -1;
    s.grounded = true;
    s.spear = true, s.move = MOVE_HEAVY + 1;
    CHECK(!strcmp(anim_humanoid(&s), "estocada_lanza"));
    s.spear = false;
    CHECK(!strcmp(anim_humanoid(&s), "ataque_pesado"));
    s.move = 0, s.javelin = 1;
    CHECK(!strcmp(anim_humanoid(&s), "apuntar_lanza") && anim_loops("apuntar_lanza"));
    s.javelin = 2;
    CHECK(!strcmp(anim_humanoid(&s), "lanzar_lanza") && !anim_loops("lanzar_lanza"));
    s.javelin = 0, s.blocking = true;
    CHECK(!strcmp(anim_humanoid(&s), "bloquear") && anim_loops("bloquear"));
    s.guard_broken = true;
    CHECK(!strcmp(anim_humanoid(&s), "guardia_rota") && !anim_loops("guardia_rota"));
    s.down = true;
    CHECK(!strcmp(anim_humanoid(&s), "abatido") && anim_loops("abatido"));
    s.dead = true;
    CHECK(!strcmp(anim_humanoid(&s), "morir") && !anim_loops("morir"));

    // A caballo: las piernas, las del jinete, golpee o reciba; del torso para arriba, segun el arma.
    float hold;
    memset(&s, 0, sizeof(s));
    s.doing = s.building = -1;
    s.grounded = true;
    CHECK(anim_rider_layer(&s, &hold) == NULL && hold < 0.0f); // a pie: nada
    s.mounted = true, s.mount_speed = 8.0f, s.attacking = 1, s.grip = GRIP_ONE_HANDED;
    CHECK(!strcmp(anim_humanoid(&s), "jinete_galope") && !strcmp(anim_rider_layer(&s, &hold), "ataque_una_1") && hold < 0.0f);
    s.attacking = 2, s.grip = GRIP_TWO_HANDED;
    CHECK(!strcmp(anim_rider_layer(&s, &hold), "ataque_dos_2"));
    s.attacking = 0, s.move = MOVE_HEAVY + 1;
    CHECK(!strcmp(anim_rider_layer(&s, &hold), move_def(MOVE_HEAVY)->clip)); // el pesado
    s.spear = true; // la lanza, de punta: el pesado y la carga son estocadas
    CHECK(!strcmp(anim_rider_layer(&s, &hold), "estocada_lanza") && hold < 0.0f);
    s.move = 0, s.couched = true; // en ristre: la estocada quieta antes de empujar
    CHECK(!strcmp(anim_rider_layer(&s, &hold), "estocada_lanza") && hold == RIDER_COUCH_HOLD);
    s.couched = false, s.spear = false, s.javelin = 1;
    CHECK(!strcmp(anim_rider_layer(&s, &hold), "apuntar_lanza") && hold < 0.0f);
    s.javelin = 2;
    CHECK(!strcmp(anim_rider_layer(&s, &hold), "lanzar_lanza"));
    s.javelin = 0, s.ranged = 1;
    CHECK(!strcmp(anim_rider_layer(&s, &hold), "jinete_arco") && !strcmp(anim_humanoid(&s), "jinete_galope"));
    s.ranged = 0, s.charging = true, s.grip = GRIP_ONE_HANDED; // al galope hacia el enemigo: el arma en alto, quieta
    CHECK(!strcmp(anim_rider_layer(&s, &hold), "ataque_una_1") && hold == RIDER_RAISE_HOLD);
    s.grip = GRIP_TWO_HANDED;
    CHECK(!strcmp(anim_rider_layer(&s, &hold), "ataque_dos_1") && hold == RIDER_RAISE2_HOLD);
    s.spear = true; // la lanza, en ristre
    CHECK(!strcmp(anim_rider_layer(&s, &hold), "estocada_lanza") && hold == RIDER_COUCH_HOLD);
    s.spear = false, s.grip = GRIP_ONE_HANDED;
    s.hit = true; // el golpe que recibe, arriba; abajo, sigue en la silla
    CHECK(!strcmp(anim_rider_layer(&s, &hold), "recibir_golpe") && !strcmp(anim_humanoid(&s), "jinete_galope"));
    s.dead = true;
    CHECK(anim_rider_layer(&s, &hold) == NULL && !strcmp(anim_humanoid(&s), "morir"));
    // Cayendo de la silla: en el aire, cae (aunque ya este abatido o derribado); muerto, muere.
    s.mounted = false, s.thrown = true;
    CHECK(!strcmp(anim_humanoid(&s), "morir"));
    s.dead = false, s.down = true, s.knocked = true;
    CHECK(!strcmp(anim_humanoid(&s), "caer"));
    s.thrown = false;
    CHECK(!strcmp(anim_humanoid(&s), "abatido"));

    Animal a;
    animal_init(&a, SPECIES_HORSE, 0, 0);
    CHECK(!strcmp(anim_quadruped(&a), "pastar"));
    a.speed = 1.0f;
    CHECK(!strcmp(anim_quadruped(&a), "caminar"));
    a.fleeing = true;
    CHECK(!strcmp(anim_quadruped(&a), "galopar"));
    a.ridden = true;
    a.speed = 0.0f;
    CHECK(!strcmp(anim_quadruped(&a), "montado_idle"));
}

// Todo clip que el juego puede pedir existe en el indice, con el rig correcto.
static void test_anim_index_names_exist(void) {
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/animaciones.tsv");
    CHECK(text != NULL);
    if (!text) return;
    for (int a = 0; a < ACTION_COUNT; a++) CHECK(clip_indexed(text, "humanoide", anim_for_action((ActionId)a)));
    for (int g = 0; g <= GRIP_SHIELD; g++) CHECK(clip_indexed(text, "humanoide", anim_grip((Grip)g, false)));
    // Recorre todas las combinaciones de banderas del estado humano.
    for (int bits = 0; bits < (1 << 10); bits++) {
        HumanoidState s;
        memset(&s, 0, sizeof(s));
        s.moving = bits & 1, s.running = bits & 2, s.sneaking = bits & 4, s.grounded = bits & 8;
        s.hidden = bits & 16, s.climbing = bits & 32, s.climb_top = bits & 64, s.mounted = bits & 128;
        s.carrying = bits & 256, s.forging = bits & 512;
        s.mount_speed = (float)(bits % 3) * 4.0f;
        s.doing = (bits % 5 == 0) ? ACTION_SADDLE : -1;
        s.building = (bits % 7 == 0) ? BUILD_OVEN : -1;
        s.grip = (Grip)(bits % 6);
        CHECK(clip_indexed(text, "humanoide", anim_humanoid(&s)));
        // Combate y salud.
        s.limping = bits & 1, s.blocking = bits & 2, s.attacking = bits % 4, s.spear = bits & 4;
        s.hit = bits % 11 == 0, s.down = bits % 13 == 0, s.dead = bits % 17 == 0, s.ranged = bits % 4;
        CHECK(clip_indexed(text, "humanoide", anim_humanoid(&s)));
        // Cuerpo a cuerpo: cada movimiento, derribado, cambiar de mano.
        s.move = bits % (MOVE_COUNT + 1), s.knocked = bits % 19 == 0, s.swapping = bits % 23 == 0;
        CHECK(clip_indexed(text, "humanoide", anim_humanoid(&s)));
        // La espalda y los rehenes: quien sujeta y quien es sujetado.
        s.holding = bits % 29 == 0, s.held = bits % 31 == 0;
        CHECK(clip_indexed(text, "humanoide", anim_humanoid(&s)));
        // La guardia que cae y la lanza en alto o arrojada.
        s.guard_broken = bits % 37 == 0, s.javelin = bits % 3;
        CHECK(clip_indexed(text, "humanoide", anim_humanoid(&s)));
        // A caballo, lo de arriba: la lanza en ristre y el arma en alto.
        s.couched = bits % 41 == 0, s.charging = bits % 43 == 0;
        float hold;
        const char *up = anim_rider_layer(&s, &hold);
        CHECK(!up || clip_indexed(text, "humanoide", up));
        CHECK(clip_indexed(text, "humanoide", anim_humanoid(&s)));
    }
    for (int sp = 0; sp < SPECIES_COUNT; sp++) {
        Animal a;
        animal_init(&a, (Species)sp, 0, 0);
        const char *rig = species_def((Species)sp)->flier ? "ave" : "cuadrupedo";
        for (int k = 0; k < 24; k++) {
            a.speed = (float)(k % 12);
            a.fleeing = k == 11;
            a.ridden = k >= 9 && k < 11;
            a.mode = (AnimalMode)(k % 7);
            a.alt = (float)(k % 5) * 1.5f;
            a.attack_anim = k == 13 ? 0.2f : 0.0f;
            a.hit_anim = k == 14 ? 0.2f : 0.0f;
            a.state = k == 15 ? ANIMAL_BOUND : k == 16 ? ANIMAL_DEAD : ANIMAL_WILD;
            a.clock = (float)k;
            CHECK(clip_indexed(text, rig, anim_animal(&a)));
            CHECK(clip_indexed(text, "cuadrupedo", anim_quadruped_fight((float)k, k == 3, k == 5, k == 7)));
        }
    }
    free(text);
}

// ---------------------------------------------------------------- las poses (src/sim/pose.h)
static float pose_gap(const PoseXf *a, const PoseXf *b) {
    float dx = a->t[0] - b->t[0], dy = a->t[1] - b->t[1], dz = a->t[2] - b->t[2];
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

static bool pose_same(const PoseXf *a, const PoseXf *b, float eps) {
    for (int c = 0; c < 3; c++)
        if (fabsf(a->t[c] - b->t[c]) > eps || fabsf(a->s[c] - b->s[c]) > eps) return false;
    float d = 0.0f; // el mismo giro (q y -q tambien)
    for (int c = 0; c < 4; c++) d += a->q[c] * b->q[c];
    return fabsf(fabsf(d) - 1.0f) < eps;
}

static void test_pose_blend_keeps_bones(void) {
    // Un brazo: el hombro en el origen, el codo a 30 cm y la mano a 25 cm del codo. En a, recto; en b, el codo doblado
    // un cuarto de vuelta (alrededor de z). En el espacio del modelo, como raylib.
    const float h = sqrtf(0.5f);
    const int parent[3] = { -1, 0, 1 };
    PoseXf a[3] = { { { 0, 0, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } }, { { 0.3f, 0, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } },
                    { { 0.55f, 0, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } } };
    PoseXf b[3] = { { { 0, 0, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } }, { { 0.3f, 0, 0 }, { 0, 0, h, h }, { 1, 1, 1 } },
                    { { 0.3f, 0.25f, 0 }, { 0, 0, h, h }, { 1, 1, 1 } } };
    PoseXf m[3];
    pose_blend(parent, 3, a, b, 0.0f, m); // los extremos, tal cual
    for (int i = 0; i < 3; i++) CHECK(pose_same(&m[i], &a[i], 1e-4f));
    pose_blend(parent, 3, a, b, 1.0f, m);
    for (int i = 0; i < 3; i++) CHECK(pose_same(&m[i], &b[i], 1e-4f));
    // A la mitad, la mano a 25 cm del codo, girada 45 grados (en linea, en el espacio del modelo, quedaria a 18 cm).
    pose_blend(parent, 3, a, b, 0.5f, m);
    CHECK(fabsf(pose_gap(&m[2], &m[1]) - 0.25f) < 1e-4f);
    CHECK(fabsf(m[2].t[0] - (0.3f + 0.25f * h)) < 1e-4f && fabsf(m[2].t[1] - 0.25f * h) < 1e-4f);
    CHECK(fabsf(pose_gap(&m[1], &m[0]) - 0.3f) < 1e-4f);
    // Una raiz que se mueve: en linea, y los hijos la siguen con sus largos.
    b[0].t[1] = b[1].t[1] = 1.0f, b[2].t[1] = 1.25f;
    pose_blend(parent, 3, a, b, 0.5f, m);
    CHECK(fabsf(m[0].t[1] - 0.5f) < 1e-4f);
    CHECK(fabsf(pose_gap(&m[2], &m[1]) - 0.25f) < 1e-4f && fabsf(pose_gap(&m[1], &m[0]) - 0.3f) < 1e-4f);
}

static void test_pose_layer(void) {
    // Un jinete de cinco huesos: la raiz, la pelvis, la columna, el brazo (hijo de la columna) y la pierna (hija de la
    // pelvis). La base (el jinete), derecha y quieta. over (el golpe a pie): la pelvis girada un cuarto de vuelta sobre y
    // y 20 cm mas abajo, la columna con ella, el brazo doblado un cuarto de vuelta sobre z y la pierna con la pelvis.
    const float h = sqrtf(0.5f);
    const int parent[5] = { -1, 0, 1, 2, 1 };
    const PoseXf base[5] = { { { 0, 0, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } },      { { 0, 1.0f, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } },
                             { { 0, 1.2f, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } },   { { 0.3f, 1.5f, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } },
                             { { 0.1f, 0.6f, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } } };
    const PoseXf over[5] = { { { 0, 0, 0 }, { 0, 0, 0, 1 }, { 1, 1, 1 } },         { { 0, 0.8f, 0 }, { 0, h, 0, h }, { 1, 1, 1 } },
                             { { 0, 1.0f, 0 }, { 0, h, 0, h }, { 1, 1, 1 } },      { { 0, 1.3f, -0.3f }, { 0.5f, 0.5f, 0.5f, 0.5f }, { 1, 1, 1 } },
                             { { 0, 0.4f, -0.1f }, { 0, h, 0, h }, { 1, 1, 1 } } };
    PoseXf m[5];
    pose_layer(parent, 5, base, over, NULL, m); // sin pesos, la base
    for (int i = 0; i < 5; i++) CHECK(pose_same(&m[i], &base[i], 1e-4f));
    const float all[5] = { 1, 1, 1, 1, 1 }; // todo, over
    pose_layer(parent, 5, base, over, all, m);
    for (int i = 0; i < 5; i++) CHECK(pose_same(&m[i], &over[i], 1e-4f));
    // Del torso para arriba: las caderas y la pierna del jinete; la columna, girada como en el golpe (en el modelo) y
    // pegada a la pelvis del jinete; el brazo, doblado como en el golpe sobre esa columna, con su largo.
    const float up[5] = { 0, 0, 1, 1, 0 };
    pose_layer(parent, 5, base, over, up, m);
    CHECK(pose_same(&m[0], &base[0], 1e-4f) && pose_same(&m[1], &base[1], 1e-4f) && pose_same(&m[4], &base[4], 1e-4f));
    const PoseXf spine = { { 0, 1.2f, 0 }, { 0, h, 0, h }, { 1, 1, 1 } }, arm = { { 0, 1.5f, -0.3f }, { 0.5f, 0.5f, 0.5f, 0.5f }, { 1, 1, 1 } };
    CHECK(pose_same(&m[2], &spine, 1e-4f) && pose_same(&m[3], &arm, 1e-4f));
    CHECK(fabsf(pose_gap(&m[3], &m[2]) - pose_gap(&base[3], &base[2])) < 1e-4f);
    // A medio peso, la columna gira la mitad (un octavo de vuelta) y el brazo sin peso la sigue con el giro de la base.
    const float half[5] = { 0, 0, 0.5f, 0, 0 };
    pose_layer(parent, 5, base, over, half, m);
    const float s8 = sinf(0.3926991f), c8 = cosf(0.3926991f);
    const PoseXf spine8 = { { 0, 1.2f, 0 }, { 0, s8, 0, c8 }, { 1, 1, 1 } }, arm8 = { { 0.3f * h, 1.5f, -0.3f * h }, { 0, s8, 0, c8 }, { 1, 1, 1 } };
    CHECK(pose_same(&m[2], &spine8, 1e-4f) && pose_same(&m[3], &arm8, 1e-4f));
    CHECK(pose_same(&m[4], &base[4], 1e-4f));
}

static void test_pose_frames_and_fade(void) {
    int f0, f1;
    float fr;
    pose_frames(10, 10.0f, 0.25f, true, &f0, &f1, &fr); // entre el 2 y el 3, a la mitad
    CHECK(f0 == 2 && f1 == 3 && fabsf(fr - 0.5f) < 1e-3f);
    pose_frames(10, 10.0f, 0.95f, true, &f0, &f1, &fr); // del ultimo vuelve al primero
    CHECK(f0 == 9 && f1 == 0 && fabsf(fr - 0.5f) < 1e-3f);
    pose_frames(10, 10.0f, 2.5f, true, &f0, &f1, &fr); // la tercera vuelta
    CHECK(f0 == 5 && f1 == 6 && fr < 1e-3f);
    pose_frames(10, 10.0f, 0.85f, false, &f0, &f1, &fr); // uno que no se repite: entre el 8 y el 9...
    CHECK(f0 == 8 && f1 == 9 && fabsf(fr - 0.5f) < 1e-3f);
    pose_frames(10, 10.0f, 3.0f, false, &f0, &f1, &fr); // ...y despues, quieto en el ultimo
    CHECK(f0 == 9 && f1 == 9 && fr == 0.0f);
    pose_frames(10, 10.0f, -1.0f, true, &f0, &f1, &fr); // antes de empezar, el primero
    CHECK(f0 == 0 && f1 == 1 && fr == 0.0f);
    pose_frames(0, 10.0f, 1.0f, true, &f0, &f1, &fr); // un clip vacio no se sale del arreglo
    CHECK(f0 == 0 && f1 == 0);
    // El fundido: de 0 a 1 en POSE_FADE, suave en los extremos y a la mitad en la mitad.
    CHECK(pose_fade(0.0f, POSE_FADE) == 0.0f && pose_fade(POSE_FADE, POSE_FADE) == 1.0f);
    CHECK(fabsf(pose_fade(POSE_FADE * 0.5f, POSE_FADE) - 0.5f) < 1e-5f);
    CHECK(pose_fade(POSE_FADE * 0.25f, POSE_FADE) < 0.25f && pose_fade(POSE_FADE * 0.75f, POSE_FADE) > 0.75f);
    CHECK(pose_fade(1.0f, 0.0f) == 1.0f && pose_fade(-0.1f, POSE_FADE) == 0.0f);
    float last = -1.0f;
    for (int k = 0; k <= 20; k++) {
        float f = pose_fade(POSE_FADE * (float)k / 20.0f, POSE_FADE);
        CHECK(f >= last);
        last = f;
    }
}

// ---------------------------------------------------------------- la piel (src/sim/skin.h)
// Un hueso como el Matrix de raylib (src/sim/skin.h): girado deg grados alrededor de y, y corrido (tx, ty, tz).
static void skin_test_bone(float *m, float deg, float tx, float ty, float tz) {
    float c = cosf(deg * 3.14159265f / 180.0f), s = sinf(deg * 3.14159265f / 180.0f);
    const float r[16] = { c, 0, s, tx, 0, 1, 0, ty, -s, 0, c, tz, 0, 0, 0, 1 };
    memcpy(m, r, sizeof r);
}

static void test_skin_map_matches_direct(void) {
    // Un cubo de 1 m cara por cara, como las mallas sin indices: 12 triangulos, 36 vertices, 8 posiciones y, con la
    // normal de cada cara, 24 pares posicion-normal. Arriba, el hueso 1; abajo, mitad del 0 y mitad del 2.
    static const int FACE[6][4] = { { 1, 3, 7, 5 }, { 0, 4, 6, 2 }, { 2, 6, 7, 3 }, { 0, 1, 5, 4 }, { 4, 5, 7, 6 }, { 0, 2, 3, 1 } };
    static const float NORMAL[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    float pos[36 * 3], nor[36 * 3], w[36 * 4];
    unsigned char ids[36 * 4];
    int v = 0;
    for (int f = 0; f < 6; f++) {
        const int tri[6] = { 0, 1, 2, 0, 2, 3 };
        for (int k = 0; k < 6; k++, v++) {
            int c = FACE[f][tri[k]];
            pos[v * 3] = (c & 1) ? 0.5f : -0.5f, pos[v * 3 + 1] = (c & 2) ? 0.5f : -0.5f, pos[v * 3 + 2] = (c & 4) ? 0.5f : -0.5f;
            memcpy(&nor[v * 3], NORMAL[f], sizeof NORMAL[f]);
            bool top = pos[v * 3 + 1] > 0.0f;
            const unsigned char id[4] = { top ? 1 : 0, top ? 0 : 2, 0, 0 };
            const float wt[4] = { top ? 1.0f : 0.5f, top ? 0.0f : 0.5f, 0.0f, 0.0f };
            memcpy(&ids[v * 4], id, 4), memcpy(&w[v * 4], wt, sizeof wt);
        }
    }
    float bones[3 * 16];
    skin_test_bone(&bones[0], 0.0f, 0.0f, 0.0f, 0.0f);
    skin_test_bone(&bones[16], 90.0f, 1.0f, 2.0f, 3.0f);
    skin_test_bone(&bones[32], 30.0f, 0.0f, -1.0f, 0.0f);
    SkinMap s;
    CHECK(skin_map_build(&s, 36, pos, nor, ids, w));
    CHECK(s.vertices == 36 && s.npos == 8 && s.nnor == 24);
    // Con el mapa y vertice por vertice, lo mismo, cuenta por cuenta; el mapa mueve 32 cosas en vez de 72.
    float mp[36 * 3], mn[36 * 3], dp[36 * 3], dn[36 * 3];
    CHECK(skin_map_apply(&s, bones, mp, mn) == 32);
    CHECK(skin_apply(36, bones, pos, nor, ids, w, dp, dn) == 72);
    CHECK(memcmp(mp, dp, sizeof mp) == 0 && memcmp(mn, dn, sizeof mn) == 0);
    for (int i = 0; i < 36; i++) { // arriba: girado un cuarto de vuelta y corrido; la normal, girada sin correrse
        float l = sqrtf(mn[i * 3] * mn[i * 3] + mn[i * 3 + 1] * mn[i * 3 + 1] + mn[i * 3 + 2] * mn[i * 3 + 2]);
        CHECK(fabsf(l - 1.0f) < 1e-5f);
        if (pos[i * 3 + 1] < 0.0f) continue;
        CHECK(fabsf(mp[i * 3] - (pos[i * 3 + 2] + 1.0f)) < 1e-5f && fabsf(mp[i * 3 + 1] - 2.5f) < 1e-5f &&
              fabsf(mp[i * 3 + 2] - (-pos[i * 3] + 3.0f)) < 1e-5f);
        if (nor[i * 3 + 1] > 0.5f) CHECK(fabsf(mn[i * 3 + 1] - 1.0f) < 1e-5f);
    }
    skin_map_free(&s);
    CHECK(s.npos == 0 && s.pos_of == NULL);
    // Sin normales: solo las posiciones, y las normales de afuera quedan como estaban.
    CHECK(skin_map_build(&s, 36, pos, NULL, ids, w) && s.npos == 8 && s.nnor == 0);
    mn[0] = 7.0f;
    CHECK(skin_map_apply(&s, bones, mp, mn) == 8 && mn[0] == 7.0f && memcmp(mp, dp, sizeof mp) == 0);
    skin_map_free(&s);
    // Lo que no se puede mapear: vacia, o mas de 65535 vertices (va vertice por vertice).
    CHECK(!skin_map_build(&s, 0, pos, nor, ids, w) && !skin_map_build(&s, 70000, pos, nor, ids, w) && s.npos == 0);
}

// ---------------------------------------------------------------- barrer y deslizar (src/sim/sweep.h)
static void test_sweep_shapes(void) {
    const float r = 0.35f; // el jugador a pie
    // Un tronco de 0,45 m a 10 m: al galope, 20 m de un saque, no lo atraviesa. De frente la tangente no deja nada: lo
    // rodea por un costado, sin trabarse, a 0,8 m del eje o mas.
    const SweepShape tree = { SWEEP_CIRCLE, 10.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.45f };
    float x = 0.0f, z = 0.0f;
    CHECK(sweep_move(&tree, 1, r, &x, &z, 20.0f, 0.0f) == 1);
    CHECK(fabsf(x - 9.2f) < 0.01f && z > 1.0f);
    // Caminando contra el, de frente, cuadro a cuadro: lo rodea y sigue, sin meterse nunca.
    x = 0.0f, z = 0.0f;
    bool inside = false;
    for (int f = 0; f < 60; f++) {
        sweep_move(&tree, 1, r, &x, &z, 0.4f, 0.0f);
        inside = inside || (x - 10.0f) * (x - 10.0f) + z * z < 0.8f * 0.8f - 1e-4f;
    }
    CHECK(x > 11.0f && !inside);
    // Un poco de costado lo rodea: sigue por la tangente, sin meterse.
    x = 0.0f, z = 0.3f;
    sweep_move(&tree, 1, r, &x, &z, 20.0f, 0.0f);
    CHECK(x > 10.0f && z > 0.3f);
    // Metido en el (aparecio ahi), sale por el lado mas corto.
    x = 10.2f, z = 0.0f;
    sweep_move(&tree, 1, r, &x, &z, 0.0f, 0.0f);
    CHECK(fabsf(x - 10.8f) < 0.01f && fabsf(z) < 1e-4f);
    // Una pared larga (una caja de 20 x 1 m a lo largo de x, de z = 5 a 6): en diagonal, se desliza por ella con todo
    // lo que tenia a lo largo.
    const SweepShape wall = { SWEEP_BOX, 0.0f, 5.5f, 1.0f, 0.0f, 10.0f, 0.5f, 0.0f };
    x = 0.0f, z = 0.0f;
    CHECK(sweep_move(&wall, 1, r, &x, &z, 6.0f, 6.0f) >= 1);
    CHECK(fabsf(z - (5.0f - r)) < 0.01f && fabsf(x - 6.0f) < 0.01f);
    // De frente contra la pared, se queda: no la rodea como a un tronco.
    x = 0.0f, z = 0.0f;
    sweep_move(&wall, 1, r, &x, &z, 0.0f, 6.0f);
    CHECK(fabsf(z - (5.0f - r)) < 0.01f && fabsf(x) < 1e-4f);
    // Una esquina en L (las dos paredes a la vez): se para en ella, sin meterse en ninguna. Igual a 4,5 km del centro,
    // donde un float va de a medio milimetro.
    for (int far = 0; far < 2; far++) {
        float o = far ? 4500.0f : 0.0f;
        const SweepShape corner[2] = { { SWEEP_BOX, o, o + 5.5f, 1.0f, 0.0f, 10.0f, 0.5f, 0.0f },
                                       { SWEEP_BOX, o + 5.5f, o, 1.0f, 0.0f, 0.5f, 10.0f, 0.0f } };
        x = o, z = o;
        for (int f = 0; f < 30; f++) sweep_move(corner, 2, r, &x, &z, 0.5f, 0.5f); // 30 cuadros empujando
        CHECK(fabsf(x - (o + 5.0f - r)) < 0.01f && fabsf(z - (o + 5.0f - r)) < 0.01f);
        for (int k = 0; k < 2; k++) {
            float depth, nx, nz;
            CHECK(!sweep_overlap(&corner[k], x, z, r, &depth, &nx, &nz));
        }
    }
    // Una caja de 2 x 1 m girada 30 grados: yendo derecho hacia ella, toca su cara larga, con la normal de esa cara
    // (-sin 30, -cos 30), a 3,02 m.
    float t, nx, nz, c30 = cosf(0.5235988f), s30 = sinf(0.5235988f);
    const SweepShape crate = { SWEEP_BOX, 0.0f, 4.0f, c30, -s30, 1.0f, 0.5f, 0.0f };
    CHECK(sweep_cast(&crate, 0.0f, 0.0f, 0.0f, 5.0f, r, &t, &nx, &nz));
    CHECK(fabsf(nx + s30) < 1e-3f && fabsf(nz + c30) < 1e-3f && fabsf(t * 5.0f - 3.019f) < 0.01f);
    // Una cerca a 45 grados (una capsula de 4 m y 10 cm de radio): la toca de costado, con la normal de costado...
    const SweepShape fence = { SWEEP_CAPSULE, 0.0f, 3.0f, 0.70710678f, -0.70710678f, 2.0f, 0.0f, 0.1f };
    CHECK(sweep_cast(&fence, 0.0f, 0.0f, 0.0f, 6.0f, r, &t, &nx, &nz));
    CHECK(fabsf(nx + 0.70710678f) < 1e-3f && fabsf(nz + 0.70710678f) < 1e-3f && fabsf(t - 0.394f) < 0.01f);
    // ...y pasando lejos de su punta, no.
    CHECK(!sweep_cast(&fence, 5.0f, 0.0f, 0.0f, 6.0f, r, &t, &nx, &nz));
    // Alejandose de lo que toca (o a lo largo), no lo toca.
    x = 9.2f - SWEEP_SKIN, z = 0.0f;
    CHECK(!sweep_cast(&tree, x, z, -1.0f, 0.0f, r, &t, &nx, &nz) && !sweep_cast(&tree, x, z, 0.0f, 1.0f, r, &t, &nx, &nz));
}

// Las obras de voxeles, punto por punto: una pared (todo z > 5), y una pared de 40 cm en z = 5 con una puerta de 2 m.
static bool sweep_test_wall(void *ctx, float x, float z) {
    (void)ctx, (void)x;
    return z > 5.0f;
}
static bool sweep_test_door(void *ctx, float x, float z) {
    (void)ctx;
    return z > 5.0f && z < 5.4f && (x < -1.0f || x > 1.0f);
}

static void test_sweep_field(void) {
    const float r = 0.35f;
    // De frente a la pared, se queda pegado a ella (a menos de un paso), sin pasarla.
    float x = 0.0f, z = 0.0f;
    CHECK(sweep_move_field(sweep_test_wall, NULL, r, &x, &z, 0.0f, 10.0f) >= 1);
    CHECK(z > 4.4f && z <= 5.0f - r && fabsf(x) < 1e-4f);
    // En diagonal, se desliza a lo largo de ella, sin meterse (el costado del frente la mira).
    x = 0.0f, z = 0.0f;
    sweep_move_field(sweep_test_wall, NULL, r, &x, &z, 6.0f, 6.0f);
    CHECK(z > 4.4f && z <= 5.0f - r + 0.005f && x > 5.5f);
    // Derecho por la puerta, pasa; contra la pared de al lado, no.
    x = 0.0f, z = 0.0f;
    sweep_move_field(sweep_test_door, NULL, r, &x, &z, 0.0f, 10.0f);
    CHECK(fabsf(z - 10.0f) < 1e-3f);
    x = 3.0f, z = 0.0f;
    sweep_move_field(sweep_test_door, NULL, r, &x, &z, 0.0f, 10.0f);
    CHECK(z < 5.0f && fabsf(x - 3.0f) < 1e-4f);
    // Sin nada que lo pare, todo el paso.
    x = 0.0f, z = 0.0f;
    CHECK(sweep_move_field(sweep_test_door, NULL, r, &x, &z, 2.0f, -3.0f) == 0 && fabsf(x - 2.0f) < 1e-4f && fabsf(z + 3.0f) < 1e-4f);
}

// ---------------------------------------------------------------- las particulas (src/sim/particles.h)
static void test_particles(void) {
    FxSystem fx;
    fx_init(&fx, 7u);
    const char *table = "# comentario\n"
                        "chispa\t5\t0.5\t0.1\t3\t1\t30\t0\t9.8\t0.5\t0.05\t0.01\tffcc66ff\tff440000\t0.02\t0\t0.03\t0\t1\n"
                        "\n"
                        "gota\t10\t1.0\t0.2\t2\t0.5\t60\t1\t9.8\t0.3\t0.06\t0.04\t8a1010ff\t4a080880\t0.05\t1\t0\t0\t1\r\n";
    CHECK(fx_parse(&fx, table) == 2);
    CHECK(fx_find(&fx, "gota") == 1 && fx_find(&fx, "nada") == -1);
    CHECK(fx.def[0].count == 5 && fabsf(fx.def[0].spread - 30.0f * 3.14159265f / 180.0f) < 1e-5f && fx.def[1].sticks && !fx.def[0].sticks);
    CHECK(fx.def[1].color0[0] == 0x8a && fx.def[1].color1[3] == 0x80);
    CHECK(fabsf(fx.def[0].trail - 0.03f) < 1e-6f && fx.def[1].trail == 0.0f); // la estela: las chispas se estiran
    CHECK(fx.def[0].sway == 0.0f && fx.def[0].fade == 1.0f);
    // Lo mal escrito dice su linea: faltan columnas, un color que no es hexadecimal, una vida negativa, una estela
    // negativa, una fila sin la estela (las 16 columnas de antes) y una sin el vaiven ni el apagar (las 17 de antes), un
    // vaiven negativo y un apagar de 0 (no se apagaria nunca) o de mas de 1.
    FxSystem bad;
    fx_init(&bad, 1u);
    CHECK(fx_parse(&bad, "x\t5\t0.5\n") == -1);
    CHECK(fx_parse(&bad, "# c\nx\t5\t0.5\t0.1\t3\t1\t30\t0\t9.8\t0.5\t0.05\t0.01\tzzcc66ff\tff440000\t0.02\t0\t0\t0\t1\n") == -2);
    CHECK(fx_parse(&bad, "x\t5\t-1\t0.1\t3\t1\t30\t0\t9.8\t0.5\t0.05\t0.01\tffcc66ff\tff440000\t0.02\t0\t0\t0\t1\n") == -1);
    CHECK(fx_parse(&bad, "x\t5\t0.5\t0.1\t3\t1\t30\t0\t9.8\t0.5\t0.05\t0.01\tffcc66ff\tff440000\t0.02\t0\t-0.1\t0\t1\n") == -1);
    CHECK(fx_parse(&bad, "x\t5\t0.5\t0.1\t3\t1\t30\t0\t9.8\t0.5\t0.05\t0.01\tffcc66ff\tff440000\t0.02\t0\n") == -1);
    CHECK(fx_parse(&bad, "x\t5\t0.5\t0.1\t3\t1\t30\t0\t9.8\t0.5\t0.05\t0.01\tffcc66ff\tff440000\t0.02\t0\t0\n") == -1);
    CHECK(fx_parse(&bad, "x\t5\t0.5\t0.1\t3\t1\t30\t0\t9.8\t0.5\t0.05\t0.01\tffcc66ff\tff440000\t0.02\t0\t0\t-0.5\t1\n") == -1);
    CHECK(fx_parse(&bad, "x\t5\t0.5\t0.1\t3\t1\t30\t0\t9.8\t0.5\t0.05\t0.01\tffcc66ff\tff440000\t0.02\t0\t0\t0\t0\n") == -1);
    CHECK(fx_parse(&bad, "x\t5\t0.5\t0.1\t3\t1\t30\t0\t9.8\t0.5\t0.05\t0.01\tffcc66ff\tff440000\t0.02\t0\t0\t0\t1.5\n") == -1);
    // Un disparo de chispas hacia +x: nacen las 5, cerca del punto, dentro del cono de 30 grados.
    int k = fx_find(&fx, "chispa");
    CHECK(fx_emit(&fx, k, 0.0f, 1.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.0f) == 5 && fx.count == 5);
    for (int i = 0; i < fx.count; i++) {
        const FxParticle *p = &fx.p[i];
        float v = sqrtf(p->vx * p->vx + p->vy * p->vy + p->vz * p->vz);
        CHECK(v > 1.9f && v < 4.1f && p->vx / v > cosf(30.0f * 3.14159265f / 180.0f) - 1e-4f);
        CHECK(fabsf(p->x) <= 0.02f && fabsf(p->y - 1.0f) <= 0.02f && fabsf(p->z) <= 0.02f);
    }
    // Al moverlas, avanzan y la gravedad las baja; cumplida su vida (0,5 s, mas o menos 0,1), se van.
    float x0 = fx.p[0].x;
    fx_update(&fx, 0.1f);
    CHECK(fx.count == 5 && fx.p[0].x > x0 && fx.p[0].vy < 0.0f);
    for (int i = 0; i < 12; i++) fx_update(&fx, 0.05f);
    CHECK(fx.count == 0);
    // Las gotas caen y se quedan en el suelo, quietas; ninguna lo atraviesa.
    int g = fx_find(&fx, "gota");
    fx_emit(&fx, g, 0.0f, 1.2f, 0.0f, 0.0f, 1.0f, 0.0f, 0.25f);
    for (int i = 0; i < 15; i++) fx_update(&fx, 0.05f);
    int landed = 0;
    for (int i = 0; i < fx.count; i++) {
        CHECK(fx.p[i].y >= 0.25f);
        if (!fx.p[i].landed) continue;
        landed++;
        CHECK(fx.p[i].vx == 0.0f && fx.p[i].vy == 0.0f && fx.p[i].y == 0.25f);
    }
    CHECK(fx.count == 10 && landed >= 1);
    // Como se ve: a mitad de su vida, el tamaño y el color de en medio.
    FxParticle q = { .kind = (unsigned char)g, .age = 0.5f, .life = 1.0f };
    float size;
    unsigned char c[4];
    fx_look(&fx, &q, &size, c);
    CHECK(fabsf(size - 0.05f) < 1e-5f && c[0] == (0x8a + 0x4a) / 2 && c[3] == 192);
    // Lo que no cabe no nace: nunca mas de FX_MAX.
    for (int i = 0; i < 200; i++) fx_emit(&fx, g, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    CHECK(fx.count == FX_MAX && fx_emit(&fx, g, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f) == 0);
    // La misma semilla, las mismas particulas.
    FxSystem a, b;
    fx_init(&a, 99u), fx_init(&b, 99u);
    fx_parse(&a, table), fx_parse(&b, table);
    fx_emit(&a, 0, 1.0f, 2.0f, 3.0f, 0.0f, 0.0f, 1.0f, 0.0f), fx_emit(&b, 0, 1.0f, 2.0f, 3.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    fx_update(&a, 0.2f), fx_update(&b, 0.2f);
    CHECK(a.count == b.count && memcmp(a.p, b.p, sizeof(FxParticle) * (size_t)a.count) == 0);
    // El viento: el freno del aire lleva a la hoja hacia su velocidad, en la planta y sin pasarse; sin gravedad no cae.
    FxSystem w;
    fx_init(&w, 5u);
    CHECK(fx_parse(&w, "hoja\t1\t9\t0\t0\t0\t0\t0\t0\t2\t0.08\t0.08\tc4462aff\tc4462a00\t0\t1\t0\t0.5\t0.25\n"
                       "quieta\t1\t9\t0\t0\t0\t0\t0\t0\t2\t0.08\t0.08\tc4462aff\tc4462a00\t0\t1\t0\t0\t0.25\n") == 2);
    CHECK(fabsf(w.def[0].sway - 0.5f) < 1e-6f && fabsf(w.def[0].fade - 0.25f) < 1e-6f);
    fx_set_wind(&w, 3.0f, 0.0f);
    fx_emit(&w, 0, 0.0f, 5.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    for (int i = 0; i < 40; i++) fx_update(&w, 0.05f);
    CHECK(w.count == 1 && w.p[0].vx > 2.9f && w.p[0].vx <= 3.0f && fabsf(w.p[0].vz) < 1e-4f && fabsf(w.p[0].y - 5.0f) < 1e-4f);
    CHECK(w.p[0].x > 3.5f && w.p[0].x < 5.6f); // unos 4,5 m a favor del viento, mas o menos el vaiven
    // El vaiven: sin viento ni velocidad, la hoja va de lado a lado y la otra, quieta, no se mueve; las dos, sin velocidad.
    fx_init(&w, 5u);
    fx_parse(&w, "hoja\t1\t9\t0\t0\t0\t0\t0\t0\t2\t0.08\t0.08\tc4462aff\tc4462a00\t0\t1\t0\t0.5\t0.25\n"
                 "quieta\t1\t9\t0\t0\t0\t0\t0\t0\t2\t0.08\t0.08\tc4462aff\tc4462a00\t0\t1\t0\t0\t0.25\n");
    fx_emit(&w, 0, 0.0f, 5.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f), fx_emit(&w, 1, 0.0f, 5.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    float swayed = 0.0f; // lo mas lejos que llego del punto en ese segundo
    for (int i = 0; i < 20; i++) {
        fx_update(&w, 0.05f);
        swayed = fmaxf(swayed, sqrtf(w.p[0].x * w.p[0].x + w.p[0].z * w.p[0].z));
    }
    CHECK(swayed > 0.05f && swayed < 0.5f * 1.0f * 1.5f && w.p[0].vx == 0.0f && w.p[0].vz == 0.0f);
    CHECK(w.p[1].x == 0.0f && w.p[1].z == 0.0f);
    // El apagar: entera hasta el ultimo cuarto de su vida, y de ahi se apaga; el color cambia toda la vida.
    FxParticle leaf = { .kind = 0, .age = 4.5f, .life = 9.0f };
    fx_look(&w, &leaf, &size, c);
    CHECK(c[3] == 255 && c[0] == 0xc4);
    leaf.age = 9.0f * 0.875f;
    fx_look(&w, &leaf, &size, c);
    CHECK(c[3] == 128);
    // La tabla del juego se lee entera, con los efectos que usa src/game/fx_game.c.
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/efectos.tsv");
    CHECK(text != NULL);
    if (!text) return;
    FxSystem game;
    fx_init(&game, 1u);
    CHECK(fx_parse(&game, text) >= 10);
    static const char *USED[] = { "sangre", "chispas", "polvo", "nieve", "arena", "yunque", "esquirlas", "hojas_arce", "choque", "destello" };
    for (size_t i = 0; i < sizeof USED / sizeof USED[0]; i++) CHECK(fx_find(&game, USED[i]) >= 0);
    free(text);
}

// ---------------------------------------------------------------- los caminos (src/sim/nav.h)
// Que cada tramo, desde la partida y de punto a punto, vaya por casillas libres.
static bool nav_path_clear(const NavGrid *g, float sx, float sz, const float *pts, int n) {
    float x = sx, z = sz;
    for (int i = 0; i < n; i++) {
        if (!nav_line(g, x, z, pts[2 * i], pts[2 * i + 1])) return false;
        x = pts[2 * i], z = pts[2 * i + 1];
    }
    return true;
}

static float nav_path_length(float sx, float sz, const float *pts, int n) {
    float len = 0.0f, x = sx, z = sz;
    for (int i = 0; i < n; i++) {
        len += hypotf(pts[2 * i] - x, pts[2 * i + 1] - z);
        x = pts[2 * i], z = pts[2 * i + 1];
    }
    return len;
}

static void test_nav_paths(void) {
    static NavGrid g;
    float pts[2 * NAV_PATH];
    // Sin nada en el medio: derecho a la meta, un solo punto (la meta misma, no el centro de su casilla).
    nav_clear(&g, 100.0f, 200.0f);
    CHECK(fabsf(g.x0 - 76.0f) < 1e-4f && fabsf(g.z0 - 176.0f) < 1e-4f);
    int n = nav_find(&g, 95.0f, 195.0f, 108.5f, 207.25f, pts, NAV_PATH);
    CHECK(n == 1 && fabsf(pts[0] - 108.5f) < 1e-4f && fabsf(pts[1] - 207.25f) < 1e-4f);
    // Un tronco tapa las casillas donde quien camina lo tocaria parado en su centro, y nada mas.
    SweepShape trunk = { SWEEP_CIRCLE, 100.0f, 200.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.5f };
    nav_block_shapes(&g, &trunk, 1, 0.35f);
    CHECK(nav_blocked(&g, 100.2f, 200.2f) && nav_blocked(&g, 100.6f, 199.4f));
    CHECK(!nav_blocked(&g, 101.6f, 200.5f) && !nav_blocked(&g, 103.0f, 200.0f));
    // Un muro de 16 m entre la partida y la meta: el camino lo rodea por la punta mas cercana, sin cruzarlo.
    nav_clear(&g, 0.0f, 0.0f);
    SweepShape wall = { SWEEP_CAPSULE, -2.0f, 0.0f, 1.0f, 0.0f, 8.0f, 0.0f, 0.3f }; // de x = -10 a x = 6, en z = 0
    nav_block_shapes(&g, &wall, 1, 0.35f);
    CHECK(!nav_line(&g, 0.0f, -6.0f, 0.0f, 6.0f));
    n = nav_find(&g, 0.0f, -6.0f, 0.0f, 6.0f, pts, NAV_PATH);
    CHECK(n >= 2 && fabsf(pts[2 * (n - 1)]) < 1e-4f && fabsf(pts[2 * (n - 1) + 1] - 6.0f) < 1e-4f);
    CHECK(nav_path_clear(&g, 0.0f, -6.0f, pts, n));
    float right = -1e9f;
    for (int i = 0; i < n; i++) right = fmaxf(right, pts[2 * i]);
    float len = nav_path_length(0.0f, -6.0f, pts, n);
    CHECK(right > 6.0f && len > 12.5f && len < 20.0f); // por la punta de la derecha, y la cuerda tirada (no en zigzag)
    // La meta encerrada entre cuatro paredes: llega a la casilla libre mas cercana, de este lado, sin cruzar ninguna.
    nav_clear(&g, 0.0f, 0.0f);
    SweepShape box[4] = {
        { SWEEP_BOX, 10.0f, 7.0f, 1.0f, 0.0f, 3.5f, 0.3f, 0.0f },  { SWEEP_BOX, 10.0f, 13.0f, 1.0f, 0.0f, 3.5f, 0.3f, 0.0f },
        { SWEEP_BOX, 7.0f, 10.0f, 1.0f, 0.0f, 0.3f, 3.5f, 0.0f },  { SWEEP_BOX, 13.0f, 10.0f, 1.0f, 0.0f, 0.3f, 3.5f, 0.0f },
    };
    nav_block_shapes(&g, box, 4, 0.35f);
    n = nav_find(&g, 0.0f, 0.0f, 10.0f, 10.0f, pts, NAV_PATH);
    CHECK(n >= 1 && nav_path_clear(&g, 0.0f, 0.0f, pts, n));
    float ex = pts[2 * (n - 1)], ez = pts[2 * (n - 1) + 1];
    CHECK((ex < 7.0f || ex > 13.0f || ez < 7.0f || ez > 13.0f) && hypotf(ex - 10.0f, ez - 10.0f) < 5.5f);
    // Pegado a un tronco (en una casilla tapada): sale primero por la libre de al lado.
    nav_clear(&g, 0.0f, 0.0f);
    SweepShape post = { SWEEP_CIRCLE, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.5f };
    nav_block_shapes(&g, &post, 1, 0.35f);
    CHECK(nav_blocked(&g, 0.3f, 0.3f));
    n = nav_find(&g, 0.3f, 0.3f, 10.0f, 0.0f, pts, NAV_PATH);
    CHECK(n >= 2 && !nav_blocked(&g, pts[0], pts[1]) && hypotf(pts[0] - 0.3f, pts[1] - 0.3f) < 3.0f);
    CHECK(fabsf(pts[2 * (n - 1)] - 10.0f) < 1e-4f && fabsf(pts[2 * (n - 1) + 1]) < 1e-4f);
    // La meta fuera de la grilla: hasta el borde, por la recta; y desde afuera, nada.
    nav_clear(&g, 0.0f, 0.0f);
    n = nav_find(&g, 0.0f, 0.0f, 100.0f, 0.0f, pts, NAV_PATH);
    CHECK(n == 1 && fabsf(pts[0] - 23.5f) < 1e-3f && fabsf(pts[1]) < 1e-3f);
    CHECK(nav_find(&g, 50.0f, 0.0f, 0.0f, 0.0f, pts, NAV_PATH) == 0);
    // Lo que se pregunta punto por punto tapa su casilla.
    nav_block_point(&g, 3.2f, -4.7f);
    CHECK(nav_blocked(&g, 3.9f, -4.1f) && !nav_blocked(&g, 4.1f, -4.1f) && !nav_blocked(&g, 3.9f, -3.9f));
}

static void test_nav_avoid(void) {
    // Solo: la que quiere, sin pasar de vmax.
    NavAgent a = { 0.0f, 0.0f, 1.5f, 0.0f, 0.4f };
    float vx, vz;
    nav_avoid(&a, 1.5f, 0.0f, 2.0f, NULL, 0, 2.0f, &vx, &vz);
    CHECK(vx == 1.5f && vz == 0.0f);
    nav_avoid(&a, 3.0f, 4.0f, 2.0f, NULL, 0, 2.0f, &vx, &vz);
    CHECK(fabsf(vx - 1.2f) < 1e-5f && fabsf(vz - 1.6f) < 1e-5f);
    // Uno lejos (mas de lo que se alcanza en el horizonte) no lo aparta.
    NavAgent far_one = { 30.0f, 0.0f, 0.0f, 0.0f, 0.4f };
    nav_avoid(&a, 1.5f, 0.0f, 2.0f, &far_one, 1, 2.0f, &vx, &vz);
    CHECK(vx == 1.5f && vz == 0.0f);
    // Ya se tocan: alejarse vale, acercarse no.
    NavAgent touching = { 0.5f, 0.0f, 0.0f, 0.0f, 0.4f };
    a.vx = 0.0f;
    nav_avoid(&a, -1.0f, 0.0f, 2.0f, &touching, 1, 2.0f, &vx, &vz);
    CHECK(vx == -1.0f && vz == 0.0f);
    nav_avoid(&a, 1.0f, 0.0f, 2.0f, &touching, 1, 2.0f, &vx, &vz);
    CHECK(vx < 0.5f);
    // Dos de frente: cada uno se corre a su derecha (el que va hacia +x, hacia +z), se cruzan sin tocarse y siguen.
    NavAgent p[2] = { { -5.0f, 0.0f, 1.5f, 0.0f, 0.4f }, { 5.0f, 0.0f, -1.5f, 0.0f, 0.4f } };
    float closest = 1e9f, side = 0.0f;
    for (int step = 0; step < 160; step++) { // 8 s
        float v[2][2];
        for (int i = 0; i < 2; i++) nav_avoid(&p[i], i == 0 ? 1.5f : -1.5f, 0.0f, 1.5f, &p[1 - i], 1, 2.0f, &v[i][0], &v[i][1]);
        for (int i = 0; i < 2; i++) p[i].vx = v[i][0], p[i].vz = v[i][1], p[i].x += v[i][0] * 0.05f, p[i].z += v[i][1] * 0.05f;
        float d = hypotf(p[0].x - p[1].x, p[0].z - p[1].z);
        if (d < closest) closest = d, side = p[0].z - p[1].z;
    }
    CHECK(closest >= 0.78f && side > 0.0f);
    CHECK(p[0].x > 2.0f && p[1].x < -2.0f);
}

// ---------------------------------------------------------------- la IK de los pies y las colas (src/sim/ik.h)
static float dist3(const float a[3], const float b[3]) { return sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2])); }

// Una pierna de pie: el muslo en la cadera (0, 1, 0), la rodilla un poco adelante (+z) o derecha, el pie en el suelo y
// los dedos adelante. Los giros, sin girar (el del pie, uno cualquiera: debe quedar).
static void leg_pose(PoseXf *p, float knee_z) {
    memset(p, 0, sizeof(PoseXf) * 4);
    const float at[4][3] = { { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.52f, knee_z }, { 0.0f, 0.08f, 0.0f }, { 0.0f, 0.0f, 0.14f } };
    for (int i = 0; i < 4; i++) {
        memcpy(p[i].t, at[i], sizeof at[i]);
        p[i].q[3] = 1.0f, p[i].s[0] = p[i].s[1] = p[i].s[2] = 1.0f;
    }
    p[2].q[0] = 0.0998f, p[2].q[3] = 0.995f; // el pie, un poco girado
    p[3].q[0] = 0.0998f, p[3].q[3] = 0.995f;
}

static void test_ik_legs(void) {
    const int parent[4] = { -1, 0, 1, 2 };
    const float pole[3] = { 0.0f, 0.0f, 1.0f };
    PoseXf p[4];
    // El pie sube 25 cm (la pendiente, del lado de arriba): llega, los huesos no cambian de largo, la rodilla se dobla
    // hacia adelante y el pie (con los dedos) queda con el giro del clip.
    leg_pose(p, 0.04f);
    float a0 = dist3(p[0].t, p[1].t), b0 = dist3(p[1].t, p[2].t), toe0 = dist3(p[2].t, p[3].t);
    float q0[4];
    memcpy(q0, p[2].q, sizeof q0);
    float lift[3] = { 0.0f, 0.25f, 0.0f }, goal[3] = { p[2].t[0], p[2].t[1] + 0.25f, p[2].t[2] };
    CHECK(ik_leg(parent, 4, p, 0, 1, 2, lift, pole));
    CHECK(dist3(p[2].t, goal) < 1e-3f);
    CHECK(fabsf(dist3(p[0].t, p[1].t) - a0) < 1e-4f && fabsf(dist3(p[1].t, p[2].t) - b0) < 1e-4f);
    CHECK(p[1].t[2] > 0.1f); // la rodilla, adelante
    CHECK(fabsf(fabsf(p[2].q[0] * q0[0] + p[2].q[1] * q0[1] + p[2].q[2] * q0[2] + p[2].q[3] * q0[3]) - 1.0f) < 1e-4f);
    CHECK(fabsf(dist3(p[2].t, p[3].t) - toe0) < 1e-4f && fabsf(p[3].t[2] - p[2].t[2] - 0.14f) < 0.03f);
    CHECK(p[0].t[1] == 1.0f && p[0].t[0] == 0.0f); // la cadera no se mueve
    // La pierna derecha (sin plano): se dobla hacia pole.
    leg_pose(p, 0.0f);
    CHECK(ik_leg(parent, 4, p, 0, 1, 2, lift, pole));
    CHECK(dist3(p[2].t, goal) < 1e-3f && p[1].t[2] > 0.1f);
    // La meta, lejos (un metro mas abajo): la pierna se estira hacia ella, sin romperse.
    leg_pose(p, 0.04f);
    float down[3] = { 0.0f, -1.0f, 0.0f };
    CHECK(ik_leg(parent, 4, p, 0, 1, 2, down, pole));
    CHECK(fabsf(dist3(p[0].t, p[2].t) - (a0 + b0)) < 0.01f && p[2].t[1] < 0.08f && isfinite(p[1].t[2]));
    // Un hueso de largo cero: no se toca.
    leg_pose(p, 0.04f);
    memcpy(p[1].t, p[0].t, sizeof p[1].t);
    CHECK(!ik_leg(parent, 4, p, 0, 1, 2, lift, pole));
    // Girar una rama: el padre queda, los hijos giran alrededor del punto.
    leg_pose(p, 0.04f);
    const float half[4] = { 0.0f, 0.70710678f, 0.0f, 0.70710678f }; // un cuarto de vuelta alrededor de y
    float o[3] = { 0.0f, 0.08f, 0.0f };
    pose_turn_branch(parent, 4, p, 2, o, half);
    CHECK(p[1].t[1] == 0.52f && fabsf(p[3].t[0] - 0.14f) < 1e-4f && fabsf(p[3].t[2]) < 1e-4f);
    // Correr una rama (bajar la pelvis): la rodilla y lo de abajo bajan, el muslo no.
    leg_pose(p, 0.04f);
    const float down10[3] = { 0.0f, -0.1f, 0.0f };
    pose_move_branch(parent, 4, p, 1, down10);
    CHECK(p[0].t[1] == 1.0f && fabsf(p[1].t[1] - 0.42f) < 1e-6f && fabsf(p[3].t[1] + 0.1f) < 1e-6f);
}

static void test_spring_tails(void) {
    // Una cola de tres huesos que cuelga de la grupa, hacia atras y abajo.
    float anim[4][3] = { { 0.0f, 1.2f, -0.5f }, { 0.0f, 1.0f, -0.62f }, { 0.0f, 0.8f, -0.7f }, { 0.0f, 0.6f, -0.74f } };
    SpringChain s;
    memset(&s, 0, sizeof s);
    spring_chain_step(&s, (const float(*)[3])anim, 4, 1.0f / 60.0f, 120.0f, 9.0f, 0.0f);
    CHECK(s.ok && s.n == 4 && dist3(s.p[3], anim[3]) < 1e-6f); // la primera vez, donde dice el clip
    // Quieta: se queda con el clip.
    for (int i = 0; i < 120; i++) spring_chain_step(&s, (const float(*)[3])anim, 4, 1.0f / 60.0f, 120.0f, 9.0f, 0.0f);
    CHECK(dist3(s.p[3], anim[3]) < 0.01f);
    // El animal arranca hacia +z: la punta se queda atras un momento, sin que los huesos cambien de largo, y despues lo
    // alcanza.
    float lag = 0.0f;
    for (int i = 0; i < 60; i++) {
        for (int j = 0; j < 4; j++) anim[j][2] += 0.1f; // 6 m/s
        spring_chain_step(&s, (const float(*)[3])anim, 4, 1.0f / 60.0f, 120.0f, 9.0f, 0.0f);
        lag = fmaxf(lag, anim[3][2] - s.p[3][2]);
        for (int j = 1; j < 4; j++) CHECK(fabsf(dist3(s.p[j], s.p[j - 1]) - dist3(anim[j], anim[j - 1])) < 1e-4f);
    }
    CHECK(lag > 0.05f && dist3(s.p[0], anim[0]) < 1e-6f);
    for (int i = 0; i < 180; i++) spring_chain_step(&s, (const float(*)[3])anim, 4, 1.0f / 60.0f, 120.0f, 9.0f, 0.0f);
    CHECK(dist3(s.p[3], anim[3]) < 0.01f);
    // Con gravedad, cuelga un poco mas que en el clip.
    for (int i = 0; i < 180; i++) spring_chain_step(&s, (const float(*)[3])anim, 4, 1.0f / 60.0f, 120.0f, 9.0f, 9.8f);
    CHECK(s.p[3][1] < anim[3][1] - 0.01f);
    // Un salto (cargar una partida, un animal que aparece lejos): arranca de nuevo, donde dice el clip.
    for (int j = 0; j < 4; j++) anim[j][0] += 30.0f;
    spring_chain_step(&s, (const float(*)[3])anim, 4, 1.0f / 60.0f, 120.0f, 9.0f, 9.8f);
    CHECK(dist3(s.p[3], anim[3]) < 1e-6f);
    // Un cuadro largo (mas de un cuarto de segundo), lo mismo; uno de 0,2 s, en pasos, sin dispararse.
    spring_chain_step(&s, (const float(*)[3])anim, 4, 0.2f, 120.0f, 9.0f, 9.8f);
    CHECK(isfinite(s.p[3][1]) && dist3(s.p[3], anim[3]) < 0.3f);
}

static void test_hand_crafting_and_repairs(void) {
    // A mano, sin taller: flechas por tandas, cuerda, ungüento, coraza de cuero.
    const CraftDef *ar = craft_def(CRAFT_ARROWS);
    CHECK(craft_by_hand(ar) && ar->amount == 5);
    CHECK(craft_by_hand(craft_def(CRAFT_ROPE)) && craft_by_hand(craft_def(CRAFT_OINTMENT)));
    CHECK(!craft_by_hand(craft_def(CRAFT_SABLE_BRONZE)));
    Troop t;
    troop_init(&t, NULL);
    CHECK(craft_seconds(ar, &t) == ar->work); // lo hace el jugador: no hace falta oficio
    // Reparar: el cuero con pieles; el bronce y el hierro piden herrero y su horno.
    for (int m = 0; m < MAT_COUNT; m++) CHECK(repair_def(m) && repair_def(m)->mats[0].id && repair_def(m)->restore > 0.0f);
    CHECK(repair_def(MAT_LEATHER)->role == ROLE_NONE && repair_def(MAT_IRON)->role == ROLE_SMITH);
    CHECK(repair_def(MAT_IRON)->building != NULL && repair_def(-1) == repair_def(MAT_FELT)); // fuera de rango: fieltro
    // Untar con grasa: solo el fieltro y el cuero, y devuelve menos que repararlos.
    CHECK(repair_grease(MAT_FELT) && repair_grease(MAT_LEATHER) && !repair_grease(MAT_IRON) && !repair_grease(MAT_GOLD));
    CHECK(!strcmp(repair_grease(MAT_LEATHER)->mats[0].id, "utileria.material.grasa") && !repair_grease(MAT_LEATHER)->mats[1].id);
    CHECK(repair_grease(MAT_LEATHER)->restore > 0.0f && repair_grease(MAT_LEATHER)->restore < repair_def(MAT_LEATHER)->restore);
}

static void test_enemy_loot_and_mounted_momentum(void) {
    Rng rng;
    rng_seed(&rng, 41u);
    int weapons = 0, total = 0;
    for (int i = 0; i < 400; i++) {
        EnemyKind k = (EnemyKind)(i % ENEMY_COUNT);
        LootItem it[16];
        bool armed = i % 3 != 0;
        int n = enemy_loot(k, armed, true, &rng, it, 16);
        CHECK(n >= 0 && n <= 16);
        total += n;
        for (int j = 0; j < n; j++) {
            CHECK(it[j].id && it[j].id[0] && it[j].count > 0 && it[j].condition > 0.0f && it[j].condition <= 1.0f);
            bool weapon = enemy_def(k)->weapon && !strcmp(it[j].id, enemy_def(k)->weapon);
            CHECK(armed || !weapon); // desarmado no deja el arma que ya solto
            weapons += weapon;
        }
    }
    CHECK(weapons > 50 && total > 400);
    LootItem one[1];
    CHECK(enemy_loot(ENEMY_ARCHER, true, false, &rng, one, 1) <= 1); // respeta el maximo
    // Jinete: a caballo, rapido; la inercia crece con la velocidad y tiene techo.
    CHECK(enemy_def(ENEMY_RIDER)->mounted && !enemy_def(ENEMY_BANDIT)->mounted);
    CHECK(enemy_def(ENEMY_RIDER)->speed > enemy_def(ENEMY_BANDIT)->speed);
    CHECK(mounted_momentum(0.0f) == 1.0f && mounted_momentum(6.0f) > 1.3f && mounted_momentum(100.0f) <= 1.81f);
    CHECK(mounted_momentum(-3.0f) == 1.0f);
}

static char *read_file(const char *path);

static void test_progress_levels(void) {
    Progress p;
    progress_init(&p);
    CHECK(p.level == 1 && p.xp == 0.0f);
    CHECK(progress_add(&p, xp_to_next(1) - 1.0f) == 0 && p.level == 1);
    CHECK(progress_add(&p, 2.0f) == 1 && p.level == 2);
    CHECK(xp_to_next(5) > xp_to_next(2)); // cada nivel cuesta mas
    CHECK(progress_add(&p, 1e9f) > 0 && p.level == LEVEL_MAX && p.xp == 0.0f);
    CHECK(progress_add(&p, 100.0f) == 0); // tope
    for (int s = 0; s < XP_SOURCE_COUNT; s++) CHECK(xp_reward((XpSource)s) > 0.0f);
}

static void test_tattoo_tree_is_permanent_and_branches(void) {
    TattooBody b;
    tattoo_body_init(&b);
    CHECK(tattoo_count(&b) == 0);
    // Cada motivo: grados 1, 2 y dos ramas del 3.
    for (int m = 0; m < MOTIF_COUNT; m++) {
        int tiers[4] = { 0 };
        for (int i = 0; i < TATTOO_NODES; i++)
            if ((int)tattoo_node(i)->motif == m) tiers[tattoo_node(i)->tier]++;
        CHECK(tiers[1] == 1 && tiers[2] == 1 && tiers[3] == 2);
    }
    int w1 = 0, w2 = 1, w3a = 2, w3b = 3; // lobo
    CHECK(tattoo_node(w1)->motif == MOTIF_WOLF && tattoo_node(w3b)->branch == 2);
    CHECK(tattoo_can(&b, w2, TZ_LEGS, 10) == TAT_NEEDS_PREV); // primero el grado 1
    CHECK(tattoo_apply(&b, w1, TZ_LEGS, 1) == TAT_OK);
    CHECK(tattoo_apply(&b, w1, TZ_ARM_R, 1) == TAT_HAVE_IT);
    CHECK(tattoo_can(&b, w2, TZ_LEGS, 10) == TAT_ZONE_TAKEN); // la zona ya esta tatuada
    CHECK(tattoo_can(&b, w2, TZ_BACK, 2) == TAT_LEVEL);
    CHECK(tattoo_apply(&b, w2, TZ_BACK, 3) == TAT_OK);
    CHECK(tattoo_apply(&b, w3a, TZ_ARM_R, 6) == TAT_OK);
    CHECK(tattoo_can(&b, w3b, TZ_HEAD, 20) == TAT_OTHER_BRANCH); // la otra rama queda cerrada
    CHECK(tattoo_count(&b) == 3);
    // La zona cambia el bonus: el sigilo pesa mas en las piernas que en la espalda.
    float legs[STAT_COUNT] = { 0 }, chest[STAT_COUNT] = { 0 };
    tattoo_effect(w1, TZ_LEGS, legs, NULL);
    tattoo_effect(w1, TZ_CHEST, chest, NULL);
    CHECK(legs[STAT_STEALTH] > chest[STAT_STEALTH]);
    CHECK(legs[STAT_SPEED] > 0.0f && chest[STAT_HEALTH] > 0.0f); // y cada zona suma lo suyo
    CHECK(tattoo_stat(&b, STAT_STEALTH) > 0.3f);
    float pot = 0.0f, mods[STAT_COUNT] = { 0 };
    CHECK(tattoo_effect(w3a, TZ_ARM_R, mods, &pot) == ABIL_HOWL && pot >= 1.0f);
    char d[160];
    CHECK(tattoo_describe(w1, TZ_LEGS, d, sizeof(d)) > 0 && strstr(d, "sigilo"));
    for (int t = 1; t <= 3; t++) CHECK(tattoo_ink(t)[0].id != NULL);
    for (int a = 1; a < ABIL_COUNT; a++) CHECK(ability_def((AbilityId)a)->cooldown > 0.0f);
}

static void test_jewelry_crafted_and_enchanted(void) {
    JewelType t;
    JewelMetal m;
    CHECK(jewel_parse("accesorio.anillo.oro", &t, &m) && t == JT_RING && m == METAL_GOLD);
    CHECK(!jewel_parse("accesorio.amuleto.lobo", &t, &m) && !jewel_parse("arma.corta.sable", NULL, NULL));
    CHECK(!strcmp(jewel_id(JT_BUCKLE, METAL_SILVER), "accesorio.hebilla.plata"));
    for (int g = 1; g < GEM_COUNT; g++) CHECK((int)gem_from_id(gem_id((Gem)g)) == g && gem_active((Gem)g) != ABIL_NONE);
    unsigned short v = jewel_var(GEM_JADE, ENCH_ACTIVE);
    CHECK(jewel_gem(v) == GEM_JADE && jewel_enchant(v) == ENCH_ACTIVE);
    // Sin encantar no hace nada; encantada, el oro rinde mas que el bronce.
    float mods[STAT_COUNT] = { 0 };
    CHECK(jewel_effect("accesorio.collar.oro", jewel_var(GEM_LAPIS, ENCH_NONE), mods, NULL) == ABIL_NONE && mods[STAT_PERCEPTION] == 0.0f);
    float gold[STAT_COUNT] = { 0 }, bronze[STAT_COUNT] = { 0 };
    jewel_effect("accesorio.collar.oro", jewel_var(GEM_LAPIS, ENCH_PASSIVE), gold, NULL);
    jewel_effect("accesorio.collar.bronce", jewel_var(GEM_LAPIS, ENCH_PASSIVE), bronze, NULL);
    CHECK(gold[STAT_PERCEPTION] > bronze[STAT_PERCEPTION] && bronze[STAT_PERCEPTION] > 0.0f);
    float pot = 0.0f;
    CHECK(jewel_effect("accesorio.anillo.plata", v, mods, &pot) == ABIL_SHADOW && pot > 0.0f);
    // Huecos: cuatro anillos, dos brazaletes; los colgantes de animales van al collar.
    CHECK(jewel_fits("accesorio.anillo.oro", JS_RING_R2) && !jewel_fits("accesorio.anillo.oro", JS_NECKLACE));
    CHECK(jewel_fits("accesorio.amuleto.lobo", JS_NECKLACE) && !jewel_fits("accesorio.amuleto.lobo", JS_BUCKLE));
    Jewelry j;
    memset(&j, 0, sizeof(j));
    snprintf(j.slot[JS_RING_L1].id, INV_ID_LEN, "accesorio.anillo.bronce");
    j.slot[JS_RING_L1].var = jewel_var(GEM_CARNELIAN, ENCH_PASSIVE);
    snprintf(j.slot[JS_NECKLACE].id, INV_ID_LEN, "accesorio.amuleto.lobo");
    CHECK(jewelry_stat(&j, STAT_MELEE) > 0.0f && jewelry_stat(&j, STAT_STEALTH) > 0.25f);
    // Las joyas con piedras distintas no se apilan en la mochila.
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    Bag bag;
    bag_init(&bag, BAG_BACKPACK, 25.0f);
    CHECK(bag_add_var(&bag, &inv, "accesorio.anillo.oro", 1, 1.0f, jewel_var(GEM_JADE, ENCH_NONE)) == 1);
    CHECK(bag_add_var(&bag, &inv, "accesorio.anillo.oro", 1, 1.0f, jewel_var(GEM_PEARL, ENCH_NONE)) == 1);
    CHECK(bag.n == 2);
    CHECK(bag_add_var(&bag, &inv, "accesorio.anillo.oro", 1, 1.0f, jewel_var(GEM_JADE, ENCH_NONE)) == 1 && bag.n == 2);
    for (int g = 1; g < GEM_COUNT; g++) CHECK(inventory_find(&inv, gem_id((Gem)g)) != NULL);
    for (int a = 0; a < JT_COUNT; a++)
        for (int b = 0; b < METAL_COUNT; b++) CHECK(inventory_find(&inv, jewel_id((JewelType)a, (JewelMetal)b)) != NULL);
    for (int b = 0; b < METAL_COUNT; b++) CHECK(inventory_find(&inv, metal_id((JewelMetal)b)) != NULL);
    inventory_free(&inv);
    free(text);
    // Las piedras: los corales dan mas que el rio.
    Rng rng;
    rng_seed(&rng, 9u);
    int coral = 0, river = 0;
    for (int i = 0; i < 2000; i++) {
        coral += gem_roll(GEMSRC_CORAL, &rng) != GEM_NONE;
        river += gem_roll(GEMSRC_RIVER, &rng) != GEM_NONE;
    }
    CHECK(coral > river && river > 0);
}

static void test_lang_table(void) {
    CHECK(lang_get() == LANG_ES && !strcmp(T("Vacío"), "Vacío"));
    CHECK(lang_load(LANG_EN, "# comentario\nVacío\tEmpty\nDía %d\tDay %d\nDos\\nlineas\tTwo\\nlines\n") == 3);
    lang_set(LANG_EN);
    CHECK(!strcmp(T("Vacío"), "Empty") && !strcmp(T("Día %d"), "Day %d") && !strcmp(T("Dos\nlineas"), "Two\nlines"));
    CHECK(!strcmp(T("Sin traducir"), "Sin traducir")); // si falta, el español
    lang_set(LANG_ES);
    CHECK(!strcmp(T("Vacío"), "Vacío"));
    lang_free();
}

static void test_camps_found_tasks_and_rates(void) {
    CampSite c[CAMPS_MAX];
    camps_init(c, CAMPS_MAX);
    CHECK(camps_count(c, CAMPS_MAX) == 0 && camp_at(c, CAMPS_MAX, 0, 0) < 0);
    int a = camp_found(c, CAMPS_MAX, 0.0f, 0.0f, 1);
    CHECK(a == 0 && c[0].guardian == -1 && camp_at(c, CAMPS_MAX, 10.0f, 5.0f) == 0);
    CHECK(camp_found(c, CAMPS_MAX, 30.0f, 0.0f, 1) < 0); // demasiado cerca de otro
    int b = camp_found(c, CAMPS_MAX, 200.0f, 0.0f, 2);
    CHECK(b == 1 && camps_count(c, CAMPS_MAX) == 2);
    float d;
    CHECK(camp_nearest(c, CAMPS_MAX, 150.0f, 0.0f, &d) == 1 && d < 60.0f);
    CHECK(camp_at(c, CAMPS_MAX, 100.0f, 0.0f) < 0); // entre los dos: fuera de ambos
    // Oficios que se enseñan: cuestan algo y tardan; los del fuego, mas.
    int trainable = 0;
    for (int r = 0; r < ROLE_COUNT; r++) {
        if (!role_trainable((Role)r)) continue;
        trainable++;
        CHECK(train_work((Role)r) > 0.0f && train_cost((Role)r)[0].id != NULL);
    }
    CHECK(trainable == 7 && train_work(ROLE_SMITH) > train_work(ROLE_HERDER) && !role_trainable(ROLE_LIEUTENANT));
    CHECK(recruit_cost()[0].id && recruit_work() > 0.0f);
    // Mas manos, mas rapido (con tope); un maestro, mucho mas.
    CHECK(task_rate(0, 0) == 1.0f && task_rate(2, 0) > task_rate(1, 0) && task_rate(20, 0) <= 2.0f && task_rate(0, 1) > task_rate(2, 0));
    CHECK(camp_add_task(&c[0], TASK_TRAIN, 7, ROLE_DRUID) && !camp_add_task(&c[0], TASK_RECRUIT, 7, ROLE_NONE)); // ya ocupado
    CHECK(camp_member_busy(&c[0], 7) && !camp_member_busy(&c[0], 8));
    CHECK(camp_add_task(&c[0], TASK_RECRUIT, 8, ROLE_NONE));
    CampTask done[CAMP_TASKS];
    float rates[CAMP_TASKS] = { 1.0f, 100.0f };
    CHECK(camp_tick(&c[0], 3.0f, rates, done, CAMP_TASKS) == 1 && done[0].kind == TASK_RECRUIT && c[0].ntask == 1);
    CHECK(camp_tick(&c[0], train_work(ROLE_DRUID), NULL, done, CAMP_TASKS) == 1 && done[0].role == ROLE_DRUID && c[0].ntask == 0);
}

static void test_backpacks_and_feeding(void) {
    // Mochilas: mas grandes, mas caben, pero frenan.
    Bag b;
    memset(&b, 0, sizeof(b));
    bag_init_pack(&b, PACK_SMALL);
    float small = b.cap_kg;
    int small_slots = b.slots;
    bag_init_pack(&b, PACK_LARGE);
    CHECK(b.cap_kg > small && b.slots > small_slots && b.kind == BAG_BACKPACK);
    CHECK(pack_speed(PACK_LARGE) < pack_speed(PACK_MEDIUM) && pack_speed(PACK_MEDIUM) <= pack_speed(PACK_SMALL) && pack_speed(PACK_NONE) == 1.0f);
    CHECK(pack_size_of("utileria.mochila.grande") == PACK_LARGE && pack_size_of("utileria.mochila.pequena") == PACK_SMALL);
    CHECK(pack_size_of("arma.corta.sable") == PACK_NONE && !strcmp(pack_id(PACK_MEDIUM), "utileria.mochila.mediana"));
    bag_init_pack(&b, PACK_NONE);
    CHECK(b.cap_kg == 0.0f && b.slots == 0);
    // Animales de la tribu: el hambre sube; los herbivoros pastan si hay pasto; se les da forraje o carne.
    Rng rng;
    rng_seed(&rng, 12u);
    Animal herd[2];
    memset(herd, 0, sizeof(herd));
    animal_init(&herd[0], SPECIES_HORSE, 0.0f, 0.0f);
    herd[0].state = ANIMAL_TAMED;
    animal_init(&herd[1], SPECIES_DOG, 3.0f, 0.0f);
    herd[1].state = ANIMAL_TAMED;
    FaunaHuman hu = { 200.0f, 200.0f, false, false, false, false, false };
    FaunaCtx bare = { &hu, 1, 200.0f, 200.0f, false, 0.0f, 0.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    herd[0].hunger = herd[1].hunger = 0.5f;
    for (int i = 0; i < 600; i++) fauna_update(herd, 2, &bare, &rng, 0.5f, NULL); // 5 minutos sin pasto
    CHECK(herd[0].hunger > 0.6f);
    float h0 = herd[0].hunger;
    FaunaCtx green = bare;
    green.grass = true;
    for (int i = 0; i < 600; i++) fauna_update(herd, 1, &green, &rng, 0.5f, NULL);
    CHECK(herd[0].hunger < h0); // con pasto, pasta y se le pasa
    CHECK(!species_eats_meat(SPECIES_HORSE) && species_eats_meat(SPECIES_DOG) && animal_domestic(&herd[1]));
    herd[1].hunger = 0.9f;
    CHECK(!animal_feed_tamed(&herd[1], false) && animal_feed_tamed(&herd[1], true) && herd[1].hunger == 0.0f);
    // Mucha hambre: se va (vuelve a ser salvaje).
    herd[0].hunger = 1.99f;
    FaunaEvents ev = { 0 };
    for (int i = 0; i < 400 && herd[0].state != ANIMAL_WILD; i++) fauna_update(herd, 1, &bare, &rng, 0.5f, &ev);
    CHECK(herd[0].state == ANIMAL_WILD);
    bool starved = false;
    for (int i = 0; i < ev.n; i++) starved |= ev.ev[i].kind == FEV_STARVED;
    CHECK(starved);
}

static void test_apparel_and_climate(void) {
    // Prendas por capa: poner una devuelve la que habia.
    Outfit o;
    outfit_clear(&o);
    int deel = garment_find("vestimenta.torso.deel"), silk = garment_find("vestimenta.torso.tunica_seda");
    int bear = garment_find("vestimenta.espalda.abrigo_oso"), hat = garment_find("vestimenta.cabeza.sombrero");
    int fur_hat = garment_find("vestimenta.cabeza.gorro_piel"), scarf = garment_find("vestimenta.cuello.panuelo_desierto");
    CHECK(deel >= 0 && silk >= 0 && bear >= 0 && hat >= 0 && fur_hat >= 0 && scarf >= 0 && garment_find("arma.corta.sable") < 0);
    CHECK(outfit_wear(&o, deel) == -1 && outfit_wear(&o, silk) == deel && o.g[WEAR_BODY] == silk);
    CHECK(outfit_warmth(&o) == garment(silk)->warmth);
    // La sombra se combina sin pasar de 1; el escarmiento tiene tope.
    outfit_wear(&o, hat);
    outfit_wear(&o, scarf);
    float shade = outfit_shade(&o);
    CHECK(shade > garment(hat)->shade && shade < 1.0f);
    Outfit fierce;
    outfit_clear(&fierce);
    outfit_wear(&fierce, garment_find("vestimenta.espalda.abrigo_tigre"));
    outfit_wear(&fierce, garment_find("vestimenta.cabeza.gorro_lobo"));
    outfit_wear(&fierce, garment_find("vestimenta.cuello.bufanda_piel"));
    CHECK(outfit_dread(&fierce) > 0.4f && outfit_dread(&fierce) <= 0.5f && outfit_dread(&o) == 0.0f);
    CHECK(outfit_speed_scale(&fierce) < 1.0f && outfit_speed_scale(&o) == 1.0f);
    // Las pieles de los depredadores (y del reno y la cabra) tienen nombre; las demas, curtidas.
    CHECK(!strcmp(species_pelt(SPECIES_WOLF), "utileria.piel.lobo") && !strcmp(species_pelt(SPECIES_BEAR), "utileria.piel.oso"));
    CHECK(species_pelt(SPECIES_HARE) == NULL && species_pelt(SPECIES_GOAT) != NULL);
    CHECK(species_pelt(SPECIES_SHEEP) && !strcmp(species_pelt(SPECIES_SHEEP), species_pelt(SPECIES_GOAT))); // la lana
    // El desierto quema de dia y hiela de noche.
    CHECK(local_temperature(25.0f, 1.0f, 1.0f) > local_temperature(25.0f, 1.0f, 0.0f) + 8.0f);
    CHECK(local_temperature(5.0f, -1.0f, 1.0f) < local_temperature(5.0f, -1.0f, 0.0f) - 5.0f);
    CHECK(sun_strength(1.0f, 0.0f, 1.0f) > sun_strength(1.0f, 1.0f, 1.0f) && sun_strength(-0.5f, 0.0f, 1.0f) == 0.0f);
    // Al sol del desierto, la seda blanca y el sombrero refrescan; el deel y el abrigo de oso sofocan.
    Outfit heavy;
    outfit_clear(&heavy);
    outfit_wear(&heavy, deel);
    outfit_wear(&heavy, bear);
    float sun = sun_strength(1.0f, 0.0f, 1.0f), hot_temp = local_temperature(28.0f, 1.0f, 1.0f);
    float cool = apparel_feels_like(hot_temp, 0.1f, 0.0f, sun, &o, 0.0f, 0.0f);
    float stifling = apparel_feels_like(hot_temp, 0.1f, 0.0f, sun, &heavy, 0.0f, 0.0f);
    CHECK(cool < stifling - 15.0f);
    // En el frio, al reves; la ropa de lluvia moja menos.
    CHECK(apparel_feels_like(-15.0f, 0.6f, 0.0f, 0.0f, &heavy, 0.0f, 0.0f) > apparel_feels_like(-15.0f, 0.6f, 0.0f, 0.0f, &o, 0.0f, 0.0f) + 15.0f);
    CHECK(apparel_wet_scale(&heavy) < apparel_wet_scale(&o) && apparel_wet_scale(NULL) == 1.0f);
    // Calor: sube al sol y baja a la sombra; con golpe de calor se va mas lento y da mas sed.
    HeatStress h = { 0.0f };
    for (int i = 0; i < 1200; i++) heat_update(&h, stifling, 0.0f, false, 0.5f);
    CHECK(heat_level(&h) == HEAT_STROKE && heat_speed_scale(&h) < 0.7f && heat_thirst_scale(&h) > 2.0f);
    for (int i = 0; i < 240; i++) heat_update(&h, 20.0f, 0.0f, true, 0.5f);
    CHECK(heat_level(&h) == HEAT_FINE && heat_speed_scale(&h) == 1.0f);
    HeatStress dry = { 60.0f }, wet = { 60.0f };
    heat_update(&dry, 38.0f, 0.0f, false, 10.0f);
    heat_update(&wet, 38.0f, 1.0f, false, 10.0f);
    CHECK(wet.load < dry.load);
    // Los NPCs eligen: con frio, el abrigo de oso; con sol fuerte, el sombrero y nada de abrigo.
    int cloaks[3] = { garment_find("vestimenta.espalda.capa"), bear, garment_find("vestimenta.espalda.manto_blanco") };
    float cold_need = comfort_need(-20.0f, 0.5f, 0.0f), hot_need = comfort_need(36.0f, 0.1f, 1.0f);
    CHECK(cold_need > 20.0f && hot_need < 0.0f);
    CHECK(garment_pick(WEAR_CLOAK, cold_need, 0.0f, cloaks, 3) == 1);
    CHECK(garment_pick(WEAR_CLOAK, hot_need, 1.0f, cloaks, 3) == 2); // el manto blanco da sombra
    int hats[2] = { fur_hat, hat };
    CHECK(garment_pick(WEAR_HEAD, hot_need, 1.0f, hats, 2) == 1 && garment_pick(WEAR_HEAD, cold_need, 0.0f, hats, 2) == 0);
    int only_bear[1] = { bear };
    CHECK(garment_pick(WEAR_CLOAK, hot_need, 1.0f, only_bear, 1) == -1); // mejor nada que el abrigo
    CHECK(garment_pick(WEAR_HEAD, cold_need, 0.0f, only_bear, 1) == -1); // no es de esa capa
    // Toda la ropa existe en el inventario y se fabrica (o ya existia) con materiales que existen.
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    for (int i = 0; i < garment_count(); i++) CHECK(inventory_find(&inv, garment(i)->id) != NULL);
    int clothing = 0;
    for (int c = 0; c < CRAFT_COUNT; c++) {
        const CraftDef *d = craft_def((CraftId)c);
        if (garment_find(d->produces) < 0) continue;
        clothing++;
        CHECK(craft_by_hand(d));
        for (const Ingredient *m = d->mats; m->id; m++) CHECK(inventory_find(&inv, m->id) != NULL);
    }
    CHECK(clothing >= 18);
    inventory_free(&inv);
}

static float test_water_everywhere(void *ud, float x, float z) {
    (void)ud, (void)x, (void)z;
    return 1.0f;
}

static void test_water_spirits_and_drink(void) {
    Rng rng;
    rng_seed(&rng, 7u);
    Hydration h;
    hydration_init(&h);
    CHECK(h.water == THIRST_MAX && thirst_level(&h) == THIRST_FINE && drunk_level(&h) == DRUNK_SOBER);
    // La sed baja, mas rapido con calor.
    Hydration cool = h, hot = h;
    for (int i = 0; i < 600; i++) hydration_update(&cool, 1.0f, false, 1.0f), hydration_update(&hot, 2.5f, false, 1.0f);
    CHECK(hot.water < cool.water && cool.water < THIRST_MAX && thirst_level(&hot) >= THIRST_THIRSTY);
    CHECK(hydration_speed_scale(&hot) < 1.0f && hydration_stamina_scale(&hot) < 1.0f);
    for (int i = 0; i < 3000; i++) hydration_update(&hot, 2.5f, false, 1.0f);
    CHECK(hot.water == 0.0f && thirst_level(&hot) == THIRST_DRY);
    // Lo hervido y el alcohol no traen espiritus; lo crudo, a veces (cuanto mas calor, mas).
    int sick = 0;
    for (int i = 0; i < 200; i++) {
        Hydration b;
        hydration_init(&b);
        b.water = 10.0f;
        CHECK(!hydration_drink(&b, DRINK_BOILED, 1.0f, &rng) && !hydration_drink(&b, DRINK_BEER, 1.0f, &rng));
        CHECK(!hydration_drink(&b, DRINK_WATERED_WINE, 1.0f, &rng) && b.curse == 0.0f);
        Hydration r;
        hydration_init(&r);
        sick += hydration_drink(&r, DRINK_RAW, water_spirit_chance(20.0f, true), &rng);
    }
    CHECK(sick > 40 && sick < 160);
    CHECK(water_spirit_chance(25.0f, true) > water_spirit_chance(0.0f, false));
    CHECK(water_spirit_chance(0.0f, false) > 0.0f);
    // Los espiritus se incuban, dan fiebre y se van (antes con hierbas).
    Hydration c;
    hydration_init(&c);
    CHECK(hydration_drink(&c, DRINK_RAW, 1.0f, &rng) && !hydration_sick(&c) && c.incubate >= 60.0f);
    for (int i = 0; i < 130; i++) hydration_update(&c, 1.0f, false, 1.0f);
    CHECK(hydration_sick(&c) && hydration_speed_scale(&c) < 1.0f);
    Hydration d = c;
    hydration_herbs(&d);
    CHECK(d.curse < c.curse);
    for (int i = 0; i < 1300; i++) hydration_update(&c, 1.0f, true, 1.0f);
    CHECK(!hydration_sick(&c));
    // Las hierbas durante la incubacion casi la cortan.
    Hydration e;
    hydration_init(&e);
    hydration_drink(&e, DRINK_RAW, 1.0f, &rng);
    hydration_herbs(&e);
    hydration_herbs(&e);
    CHECK(e.curse == 0.0f);
    // Beber mucho vino emborracha: torpe, fatigado; se pasa con el tiempo.
    Hydration w;
    hydration_init(&w);
    for (int i = 0; i < 4; i++) hydration_drink(&w, DRINK_WINE, 0.0f, &rng);
    CHECK(drunk_level(&w) >= DRUNK_WASTED && hydration_clumsy(&w) > 0.9f && hydration_stamina_scale(&w) < 0.6f);
    Hydration one;
    hydration_init(&one);
    hydration_drink(&one, DRINK_BEER, 0.0f, &rng);
    CHECK(drunk_level(&one) == DRUNK_SOBER && hydration_clumsy(&one) == 0.0f); // una cerveza: nada
    for (int i = 0; i < 800; i++) hydration_update(&w, 1.0f, true, 1.0f);
    CHECK(drunk_level(&w) == DRUNK_SOBER);
    CHECK(drink_find("utileria.consumible.agua") == DRINK_RAW && drink_find("utileria.consumible.vino") == DRINK_WINE && drink_find("arma.corta.sable") < 0);
    // La tribu: del acopio lo seguro; si falta, del rio hervida con leña; sin leña, cruda; sin agua, sed.
    Troop t;
    troop_init(&t, NULL);
    for (int i = 0; i < 8; i++) troop_recruit(&t, "Bebedor", 0);
    Stockpile s;
    stock_init(&s);
    stock_add(&s, "utileria.consumible.agua_hervida", 2);
    stock_add(&s, "utileria.consumible.cerveza", 1);
    stock_add(&s, "utileria.objeto.lena", 1);
    WaterReport r = water_daily(&s, &t, true, 1.0f, &rng);
    CHECK(r.safe == 3 && r.boiled == WATER_WOOD_PER && r.raw == 8 - 3 - WATER_WOOD_PER && r.sick == r.raw && r.dry == 0);
    CHECK(stock_count(&s, "utileria.objeto.lena") == 0 && stock_count(&s, "utileria.consumible.cerveza") == 0);
    float morale = t.members[7].morale;
    WaterReport none = water_daily(&s, &t, false, 1.0f, &rng);
    CHECK(none.dry == 8 && t.members[7].morale < morale);
    for (int i = 0; i < 20; i++) water_daily(&s, &t, false, 1.0f, &rng);
    CHECK(t.members[0].health.hp >= t.members[0].health.hp_max * 0.3f - 0.01f); // nadie muere de esto
    // Los animales de la tribu tienen sed; junto al agua beben solos.
    Animal a;
    memset(&a, 0, sizeof(a));
    animal_init(&a, SPECIES_HORSE, 0.0f, 0.0f);
    a.state = ANIMAL_TAMED;
    CHECK(!animal_give_water(&a));
    a.thirst = 1.2f;
    CHECK(animal_give_water(&a) && a.thirst == 0.0f);
    // En seco la sed sube (y avisa); junto al agua bebe solo.
    FaunaHuman hu = { 300.0f, 300.0f, false, false, false, false, false };
    FaunaCtx dry;
    memset(&dry, 0, sizeof(dry));
    dry.humans = &hu, dry.human_count = 1, dry.px = dry.pz = 300.0f, dry.grass = true;
    FaunaEvents ev = { 0 };
    a.thirst = 0.95f;
    for (int i = 0; i < 40; i++) fauna_update(&a, 1, &dry, &rng, 0.5f, &ev);
    bool told = false;
    for (int i = 0; i < ev.n; i++) told |= ev.ev[i].kind == FEV_THIRSTY;
    CHECK(a.thirst > 1.0f && told);
    FaunaCtx wet = dry;
    wet.water_depth = test_water_everywhere;
    for (int i = 0; i < 40; i++) fauna_update(&a, 1, &wet, &rng, 0.5f, NULL);
    CHECK(a.thirst < 0.5f);
}

static void test_world_regions_borders_and_sites(void) {
    static World a, b, c;
    world_generate(&a, 1206u);
    world_generate(&b, 1206u);
    world_generate(&c, 77u);
    // Determinista por semilla; otra semilla mueve rios, lagos, montañas y el borde.
    CHECK(a.lake_count == b.lake_count && a.river_count == b.river_count && world_height(&a, 333.0f, -777.0f) == world_height(&b, 333.0f, -777.0f));
    CHECK(a.lakes[1].x != c.lakes[1].x || a.rivers[0].x[0] != c.rivers[0].x[0]);
    CHECK(world_edge_radius(&a, 1.0f) != world_edge_radius(&c, 1.0f));
    const World *ws[2] = { &a, &c };
    for (int k = 0; k < 2; k++) {
        const World *w = ws[k];
        // El borde es fractal: varia alrededor del radio medio, sin saltos.
        float rmin = 1e9f, rmax = 0.0f;
        for (int i = 0; i < 720; i++) {
            float r = world_edge_radius(w, (float)i * 0.5f * 0.0174533f);
            rmin = fminf(rmin, r), rmax = fmaxf(rmax, r);
        }
        CHECK(rmax - rmin > 0.05f * WORLD_RADIUS && rmin > 0.8f * WORLD_RADIUS && rmax < 1.2f * WORLD_RADIUS);
        // La estepa al centro; el bosque al noroeste, el desierto al noreste, el altiplano al
        // sureste y la costa al suroeste (el norte es -Z).
        CHECK(world_region(w, 0.0f, 0.0f) == REGION_STEPPE && world_region(w, 500.0f, -400.0f) == REGION_STEPPE);
        CHECK(world_region(w, -2600.0f, -2600.0f) == REGION_FOREST && world_region(w, 2600.0f, -2600.0f) == REGION_DESERT);
        CHECK(world_region(w, 2600.0f, 2600.0f) == REGION_HIGHLAND && world_region(w, -2600.0f, 2600.0f) == REGION_FJORD);
        // Altitud media estandarizada: la costa abajo, el altiplano arriba.
        double sum[REGION_COUNT] = { 0 };
        int n[REGION_COUNT] = { 0 };
        for (float x = -4400.0f; x < 4400.0f; x += 120.0f)
            for (float z = -4400.0f; z < 4400.0f; z += 120.0f) {
                if (world_edge_distance(w, x, z) < 600.0f) continue;
                float wt[REGION_COUNT];
                Region r = world_region_weights(w, x, z, wt);
                if (wt[r] < 0.9f) continue;
                sum[r] += world_height(w, x, z), n[r]++;
            }
        float mean[REGION_COUNT];
        for (int r = 0; r < REGION_COUNT; r++) {
            CHECK(n[r] > 20);
            mean[r] = n[r] ? (float)(sum[r] / n[r]) : 0.0f;
        }
        // De mayor a menor (docs/AGUA.md, v0.11.0): el altiplano, el desierto, la estepa, el bosque y la costa.
        CHECK(mean[REGION_FJORD] < mean[REGION_FOREST] && mean[REGION_FOREST] < mean[REGION_STEPPE]);
        CHECK(mean[REGION_STEPPE] < mean[REGION_DESERT] && mean[REGION_DESERT] < mean[REGION_HIGHLAND]);
        // Los bordes: el mar en la costa, el cañon y el muro de estratos en el desierto, el muro
        // de hielo en el altiplano y el canal en el bosque.
        float x, z;
        WaterKind wk;
        world_edge_point(w, REGION_FJORD, 40.0f, &x, &z);
        CHECK(world_height(w, x, z) < SEA_LEVEL && world_water(w, x, z, 0.0f, &wk) == SEA_LEVEL && wk == WATER_SEA);
        world_edge_point(w, REGION_DESERT, 20.0f, &x, &z);
        float wall = world_height(w, x, z);
        CHECK(wall > mean[REGION_DESERT] + 100.0f);
        world_edge_point(w, REGION_DESERT, 150.0f, &x, &z);
        CHECK(world_height(w, x, z) < wall - 120.0f);
        world_edge_point(w, REGION_HIGHLAND, 20.0f, &x, &z);
        CHECK(world_height(w, x, z) > mean[REGION_HIGHLAND] + 80.0f);
        // Los muros (las fotos del frente de un glaciar y de los badlands): el frente del glaciar, una pared casi a
        // pique de 46 a 78 m; el muro del cañon, acantilados sobre taludes. En los dos, algun metro sube mas de 3 m.
        for (int k = 0; k < 2; k++) {
            Region rg = k ? REGION_DESERT : REGION_HIGHLAND;
            float steep = 0.0f, ax, az, bx, bz;
            for (float in = 130.0f; in > 30.0f; in -= 1.0f) {
                world_edge_point(w, rg, in, &ax, &az);
                world_edge_point(w, rg, in - 1.0f, &bx, &bz);
                steep = fmaxf(steep, world_height(w, bx, bz) - world_height(w, ax, az));
            }
            CHECK(steep > 3.0f);
        }
        float fx, fz;
        world_edge_point(w, REGION_HIGHLAND, 140.0f, &x, &z), world_edge_point(w, REGION_HIGHLAND, 85.0f, &fx, &fz);
        CHECK(world_height(w, fx, fz) - world_height(w, x, z) > 40.0f); // el frente, de un salto
        float fa = 225.0f * 0.0174533f - w->warp_phase;
        float cr = world_edge_radius(w, fa) - world_canal_offset(w, fa);
        float lv = world_water(w, cosf(fa) * cr, sinf(fa) * cr, 0.0f, &wk);
        CHECK(wk == WATER_CANAL && lv > world_height(w, cosf(fa) * cr, sinf(fa) * cr) + 1.0f);
        // Los rios (v0.11.0, docs/AGUA.md): el agua siempre baja, de la cabecera (el punto 0) a la boca;
        // tributarios en el bosque, que terminan en el canal; trenzados en el altiplano y la costa; de
        // meandros fuera del bosque; un tramo sigue en el proximo sin saltos.
        int kinds[RIVER_KINDS] = { 0 }, canal = 0;
        for (int i = 0; i < w->river_count; i++) {
            const River *rv = &w->rivers[i];
            kinds[rv->kind]++;
            CHECK(rv->n >= 2);
            if (rv->end == RIVER_TO_CANAL) { // la boca, en el canal del bosque
                float th = atan2f(rv->z[rv->n - 1], rv->x[rv->n - 1]);
                CHECK(fabsf(world_edge_distance(w, rv->x[rv->n - 1], rv->z[rv->n - 1]) - world_canal_offset(w, th)) < 31.0f);
                canal++;
            }
            for (int j = 1; j < rv->n; j++) CHECK(rv->level[j] <= rv->level[j - 1]);
            if (rv->end == RIVER_TO_NEXT) { // el tramo siguiente empieza donde termina este, sin subir
                const River *nx = &w->rivers[rv->into];
                CHECK(nx->x[0] == rv->x[rv->n - 1] && nx->z[0] == rv->z[rv->n - 1] && nx->level[0] <= rv->level[rv->n - 1]);
            }
            int forest = 0, cold = 0;
            for (int j = 0; j < rv->n; j++) {
                Region rg = world_region(w, rv->x[j], rv->z[j]);
                forest += rg == REGION_FOREST, cold += rg == REGION_HIGHLAND || rg == REGION_FJORD;
            }
            if (rv->kind == RIVER_MEANDER) CHECK(forest * 2 <= rv->n);  // casi todo fuera del bosque
            if (rv->kind == RIVER_BRAIDED) CHECK(cold * 2 >= rv->n);    // casi todo en el altiplano o la costa
        }
        CHECK(kinds[RIVER_MEANDER] >= 4 && kinds[RIVER_TRIBUTARY] >= 2 && kinds[RIVER_BRAIDED] >= 3 && kinds[RIVER_CREEK] >= 8 && canal >= 2);
        // Agua cerca del campamento; el campamento, en seco.
        CHECK(sqrtf(w->lakes[0].x * w->lakes[0].x + w->lakes[0].z * w->lakes[0].z) < 260.0f);
        CHECK(world_water(w, 0.0f, 0.0f, 3.0f, NULL) < world_height(w, 0.0f, 0.0f));
        // Asentamientos y guaridas: de su region; una capital por reino; las fieras, de alli.
        int capitals = 0;
        for (int i = 0; i < w->settlement_count; i++) {
            const Settlement *st = &w->settlements[i];
            CHECK(world_region(w, st->x, st->z) == st->region && st->name[0]);
            capitals += st->kind == SETTLE_CAPITAL;
            for (int o = 0; o < i; o++) CHECK(strcmp(st->name, w->settlements[o].name) != 0);
        }
        CHECK(capitals == REGION_COUNT && w->settlement_count >= 15);
        CHECK(w->den_count >= 30);
        for (int i = 0; i < w->den_count; i++) {
            const Den *d = &w->dens[i];
            CHECK(world_region(w, d->x, d->z) == d->region);
            CHECK(species_def((Species)d->species)->habitat & region_habitat(d->region));
        }
        // La frontera invisible: no se pasa el mar abierto, el muro, el hielo ni el canal.
        for (int r = REGION_FOREST; r < REGION_COUNT; r++) {
            world_edge_point(w, (Region)r, -300.0f, &x, &z); // afuera
            CHECK(world_clamp(w, &x, &z) && !world_clamp(w, &x, &z));
            CHECK(world_edge_distance(w, x, z) > 30.0f);
        }
        float px = 100.0f, pz = 100.0f;
        CHECK(!world_clamp(w, &px, &pz));
    }
    CHECK(world_for_seed(1206u) == world_for_seed(1206u) && world_for_seed(1206u)->seed == 1206u);
}

static void test_travel_dispatch_and_messengers(void) {
    // Riesgo: sin nadie que conozca el destino, casi seguro se pierden.
    CHECK(journey_risk(300.0f, 0.0f, 3, false) >= 0.89f);
    float some = journey_risk(300.0f, 0.34f, 3, false), all = journey_risk(300.0f, 1.0f, 3, false);
    CHECK(all < some && some < 0.9f);
    CHECK(journey_risk(300.0f, 1.0f, 6, false) < all);  // en grupo se cuidan
    CHECK(journey_risk(300.0f, 1.0f, 3, true) > all);   // de noche, peor
    CHECK(journey_risk(900.0f, 1.0f, 3, false) > all);  // mas lejos, peor
    CHECK(travel_speed(TRAVEL_MOUNTED) > travel_speed(TRAVEL_FOOT));
    CHECK(journey_eta(400.0f, TRAVEL_MOUNTED) < journey_eta(400.0f, TRAVEL_FOOT));
    // Viajes: hay lugar para JOURNEYS_MAX a la vez.
    Journey list[JOURNEYS_MAX];
    memset(list, 0, sizeof(list));
    int ppl[3] = { 4, 7, 9 };
    int k = journey_start(list, JOURNEYS_MAX, JOURNEY_DISPATCH, ppl, 3, SITE_CAMP(1), 0, 0, 300, 0, TRAVEL_FOOT, 1.0f);
    CHECK(k == 0 && list[0].used && list[0].n == 3 && list[0].people[2] == 9 && list[0].eta > 80.0f);
    CHECK(journey_start(list, JOURNEYS_MAX, JOURNEY_MESSENGER, ppl, 0, 0, 0, 0, 1, 1, TRAVEL_FOOT, 1.0f) == -1);
    for (int i = 1; i < JOURNEYS_MAX; i++) journey_start(list, JOURNEYS_MAX, JOURNEY_MESSENGER, ppl, 1, 0, 0, 0, 10, 0, TRAVEL_FOOT, 1.0f);
    CHECK(journey_start(list, JOURNEYS_MAX, JOURNEY_MESSENGER, ppl, 1, 0, 0, 0, 10, 0, TRAVEL_FOOT, 1.0f) == -1);
    // Suerte: con quien conozca el camino la mayoria llega; sin nadie, muchos no llegan.
    Rng rng;
    rng_seed(&rng, 99u);
    int safe = 0, lost = 0;
    for (int t = 0; t < 400; t++) {
        Journey j = list[0];
        j.knowledge = 1.0f;
        safe += journey_resolve(&j, &rng, false);
        j.knowledge = 0.0f;
        lost += journey_resolve(&j, &rng, false);
        for (int i = 0; i < j.n; i++) CHECK(j.fate[i] >= FATE_OK && j.fate[i] <= FATE_DEAD);
    }
    CHECK(safe > lost && safe > 400 * 3 * 9 / 10);
    // Sitios conocidos.
    uint64_t known = 0;
    CHECK(!site_known(known, SITE_MARK(3)));
    known = site_learn(known, SITE_MARK(3));
    known = site_learn(known, SITE_CAMP(0));
    CHECK(site_known(known, SITE_MARK(3)) && site_known(known, 0) && !site_known(known, 1));
    CHECK(site_learn(known, KNOWN_SITES_MAX) == known && !site_known(known, -1));
}

// ---------------------------------------------------------------- partidas por bloques
// Un struct en dos versiones, como cambiaria de una version del juego a la siguiente.
typedef struct {
    float x, y, z;
} TPos;
typedef struct {
    int a;
    float b;
} TInner1;
typedef struct {
    float b;
    short c; // nuevo
    int a;   // movido
} TInner2;

typedef struct {
    int id;
    char name[8];
    TInner1 in[3];
    bool flag;
    float gone;          // ya no esta en la version 2
    unsigned char small; // pasa a int
    double wide;         // pasa a float
    int ratio;           // pasa a float
    TPos pos;            // opaco
    int *ptr;            // puntero: no se guarda
} TRootV1;

typedef struct {
    double extra; // nuevo, al principio
    TPos pos;
    int id;
    char name[4];  // mas corto: el texto se recorta
    TInner2 in[5]; // mas elementos, y cada uno con otro esquema
    bool flag;
    int small;
    float wide;
    float ratio;
} TRootV2;

static const SfField F_TInner1[] = { SF_ONE(TInner1, a, "int", SF_INT, NULL), SF_ONE(TInner1, b, "float", SF_FLOAT, NULL) };
static const SfType T_TInner1 = SF_TYPE(TInner1, F_TInner1);
static const SfField F_TInner2[] = { SF_ONE(TInner2, b, "float", SF_FLOAT, NULL), SF_ONE(TInner2, c, "short", SF_INT, NULL),
                                     SF_ONE(TInner2, a, "int", SF_INT, NULL) };
static const SfType T_TInner2 = SF_TYPE(TInner2, F_TInner2);
static const SfField F_TRootV1[] = {
    SF_ONE(TRootV1, id, "int", SF_INT, NULL),
    SF_ARR(TRootV1, name, "char", SF_TEXT, NULL),
    SF_ARR(TRootV1, in, "TInner1", SF_STRUCT, &T_TInner1),
    SF_ONE(TRootV1, flag, "bool", SF_BOOL, NULL),
    SF_ONE(TRootV1, gone, "float", SF_FLOAT, NULL),
    SF_ONE(TRootV1, small, "unsigned char", SF_UINT, NULL),
    SF_ONE(TRootV1, wide, "double", SF_FLOAT, NULL),
    SF_ONE(TRootV1, ratio, "int", SF_INT, NULL),
    SF_ONE(TRootV1, pos, "TPos", SF_BYTES, NULL),
};
static const SfType T_TRootV1 = SF_TYPE(TRootV1, F_TRootV1);
static const SfField F_TRootV2[] = {
    SF_ONE(TRootV2, extra, "double", SF_FLOAT, NULL),
    SF_ONE(TRootV2, pos, "TPos", SF_BYTES, NULL),
    SF_ONE(TRootV2, id, "int", SF_INT, NULL),
    SF_ARR(TRootV2, name, "char", SF_TEXT, NULL),
    SF_ARR(TRootV2, in, "TInner2", SF_STRUCT, &T_TInner2),
    SF_ONE(TRootV2, flag, "bool", SF_BOOL, NULL),
    SF_ONE(TRootV2, small, "int", SF_INT, NULL),
    SF_ONE(TRootV2, wide, "float", SF_FLOAT, NULL),
    SF_ONE(TRootV2, ratio, "float", SF_FLOAT, NULL),
};
static const SfType T_TRootV2 = SF_TYPE(TRootV2, F_TRootV2);

#define SF_TEST_PATH "prueba_bloques.tmp"

static unsigned char *sf_test_read(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    *len = 0;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *buf = malloc(n > 0 ? (size_t)n : 1);
    if (buf) *len = fread(buf, 1, (size_t)n, f);
    fclose(f);
    return buf;
}

// Escribe un bloque con n elementos y devuelve el archivo entero (malloc).
static unsigned char *sf_test_file(const char *tag, uint32_t version, const SfType *t, const void *elems, int n, size_t *len) {
    FILE *f = fopen(SF_TEST_PATH, "wb");
    SfWriter w;
    sf_write_begin(&w, f);
    sf_block(&w, tag, version, t, elems, n);
    bool ok = sf_write_end(&w);
    if (f) fclose(f);
    CHECK(ok);
    unsigned char *buf = sf_test_read(SF_TEST_PATH, len);
    remove(SF_TEST_PATH);
    return buf;
}

static void sf_test_fill_v1(TRootV1 *v, int i) {
    v->id = 10 + i;
    snprintf(v->name, sizeof(v->name), "%s", i ? "abcdefg" : "ab");
    for (int k = 0; k < 3; k++) v->in[k] = (TInner1){ 100 * i + k, 0.5f * (float)k };
    v->flag = i == 1;
    v->gone = 3.0f;
    v->small = 200;
    v->wide = 2.75;
    v->ratio = -7;
    v->pos = (TPos){ 1.0f, 2.0f, 3.0f + (float)i };
    v->ptr = &v->id;
}

static void test_save_blocks_newer_structs(void) {
    TRootV1 v1[2];
    memset(v1, 0xAB, sizeof(v1)); // basura en el relleno: no tiene que llegar al archivo
    for (int i = 0; i < 2; i++) sf_test_fill_v1(&v1[i], i);
    size_t len;
    unsigned char *buf = sf_test_file("PRUE", 3, &T_TRootV1, v1, 2, &len);
    SfFile file;
    CHECK(buf && sf_parse(&file, buf, len));
    const SfBlock *b = sf_find(&file, "PRUE");
    CHECK(b && b->version == 3 && sf_count(b) == 2 && !sf_find(&file, "NADA"));
    if (!b) return;
    // Con la version siguiente del struct: los valores por defecto, y encima lo guardado.
    TRootV2 v2[2];
    memset(v2, 0, sizeof(v2));
    for (int i = 0; i < 2; i++) {
        v2[i].extra = 7.5;
        for (int k = 0; k < 5; k++) v2[i].in[k].c = 9;
    }
    CHECK(sf_read(b, &T_TRootV2, v2, 2) == 2);
    CHECK(v2[0].id == 10 && v2[1].id == 11);
    CHECK(!strcmp(v2[0].name, "ab") && !strcmp(v2[1].name, "abc")); // recortado, y termina en cero
    CHECK(v2[1].in[2].a == 102 && v2[1].in[2].b == 1.0f && v2[1].in[2].c == 9); // por nombre; lo nuevo, por defecto
    CHECK(v2[1].in[3].a == 0 && v2[1].in[3].c == 9 && v2[1].in[4].c == 9);   // elementos nuevos: por defecto
    CHECK(!v2[0].flag && v2[1].flag);
    CHECK(v2[0].small == 200 && v2[0].wide == 2.75f && v2[0].ratio == -7.0f); // los numeros cambian de tipo
    CHECK(v2[0].pos.x == 1.0f && v2[1].pos.z == 4.0f);
    CHECK(v2[0].extra == 7.5 && v2[1].extra == 7.5);
    TRootV2 one;
    memset(&one, 0, sizeof(one));
    CHECK(sf_read(b, &T_TRootV2, &one, 1) == 2 && one.id == 10); // mas guardados que lugar: lee lo que cabe
    free(buf);

    // Y al reves: una partida mas nueva en un juego mas viejo.
    TRootV2 n2;
    memset(&n2, 0, sizeof(n2));
    n2.id = 5;
    snprintf(n2.name, sizeof(n2.name), "xyz");
    for (int k = 0; k < 5; k++) n2.in[k] = (TInner2){ 0.25f * (float)k, 3, 40 + k };
    n2.flag = true;
    n2.small = 300;   // no entra en un unsigned char: el maximo
    n2.wide = 1.5f;
    n2.ratio = -2.9f; // a int: se trunca
    n2.pos = (TPos){ 4.0f, 5.0f, 6.0f };
    buf = sf_test_file("PRUE", 1, &T_TRootV2, &n2, 1, &len);
    CHECK(buf && sf_parse(&file, buf, len));
    TRootV1 o1;
    memset(&o1, 0, sizeof(o1));
    o1.gone = 4.0f;
    CHECK(sf_read(sf_find(&file, "PRUE"), &T_TRootV1, &o1, 1) == 1);
    CHECK(o1.id == 5 && !strcmp(o1.name, "xyz") && o1.flag);
    CHECK(o1.in[0].a == 40 && o1.in[2].a == 42 && o1.in[2].b == 0.5f); // los primeros tres de cinco
    CHECK(o1.small == 255 && o1.wide == 1.5 && o1.ratio == -2 && o1.gone == 4.0f && o1.pos.y == 5.0f);
    free(buf);
}

static void test_save_blocks_same_struct(void) {
    // El mismo struct con distinta basura en el relleno: los mismos bytes en el archivo.
    TRootV1 a, b;
    memset(&a, 0x11, sizeof(a));
    memset(&b, 0x77, sizeof(b));
    sf_test_fill_v1(&a, 1);
    sf_test_fill_v1(&b, 1);
    b.ptr = NULL;
    size_t la, lb;
    unsigned char *fa = sf_test_file("PRUE", 1, &T_TRootV1, &a, 1, &la);
    unsigned char *fb = sf_test_file("PRUE", 1, &T_TRootV1, &b, 1, &lb);
    CHECK(fa && fb && la == lb && !memcmp(fa, fb, la));
    // Se lee igual de una vez (mismo esquema) que campo por campo.
    SfFile file;
    CHECK(fa && sf_parse(&file, fa, la));
    TRootV1 fast, slow;
    memset(&fast, 0, sizeof(fast));
    memset(&slow, 0, sizeof(slow));
    CHECK(sf_read(sf_find(&file, "PRUE"), &T_TRootV1, &fast, 1) == 1);
    sf_set_slow(true);
    CHECK(sf_read(sf_find(&file, "PRUE"), &T_TRootV1, &slow, 1) == 1);
    sf_set_slow(false);
    CHECK(!memcmp(&fast, &slow, sizeof(fast)) && fast.id == 11 && !strcmp(fast.name, "abcdefg") && fast.in[1].a == 101);
    CHECK(fast.ptr == NULL); // los punteros no se guardan
    free(fa), free(fb);
}

// Tipos compartidos: la hoja esta en dos lugares del arbol (el esquema la lleva una vez).
typedef struct {
    int v;
} TLeaf;
typedef struct {
    TLeaf l;
    float f;
} TMid;
typedef struct {
    TLeaf a;
    TMid m;
    TLeaf b[2];
} TTop;
static const SfField F_TLeaf[] = { SF_ONE(TLeaf, v, "int", SF_INT, NULL) };
static const SfType T_TLeaf = SF_TYPE(TLeaf, F_TLeaf);
static const SfField F_TMid[] = { SF_ONE(TMid, l, "TLeaf", SF_STRUCT, &T_TLeaf), SF_ONE(TMid, f, "float", SF_FLOAT, NULL) };
static const SfType T_TMid = SF_TYPE(TMid, F_TMid);
static const SfField F_TTop[] = { SF_ONE(TTop, a, "TLeaf", SF_STRUCT, &T_TLeaf), SF_ONE(TTop, m, "TMid", SF_STRUCT, &T_TMid),
                                  SF_ARR(TTop, b, "TLeaf", SF_STRUCT, &T_TLeaf) };
static const SfType T_TTop = SF_TYPE(TTop, F_TTop);

static void test_save_blocks_nested_and_frozen(void) {
    TTop t = { { 1 }, { { 2 }, 2.5f }, { { 3 }, { 4 } } }, r;
    size_t len;
    unsigned char *buf = sf_test_file("ARBO", 1, &T_TTop, &t, 1, &len);
    SfFile file;
    CHECK(buf && sf_parse(&file, buf, len));
    sf_set_slow(true);
    memset(&r, 0, sizeof(r));
    CHECK(sf_read(sf_find(&file, "ARBO"), &T_TTop, &r, 1) == 1);
    sf_set_slow(false);
    CHECK(r.a.v == 1 && r.m.l.v == 2 && r.m.f == 2.5f && r.b[0].v == 3 && r.b[1].v == 4);
    free(buf);
    // Un esquema congelado: C con los numeros fijos, cada tipo una vez y antes de usarse.
    FILE *f = fopen(SF_TEST_PATH, "wb");
    const SfType *roots[] = { &T_TTop, &T_TMid };
    if (f) sf_dump_c(f, roots, 2, "V9"), fclose(f);
    char *text = (char *)sf_test_read(SF_TEST_PATH, &len);
    remove(SF_TEST_PATH);
    if (text) text[len ? len - 1 : 0] = '\0';
    const char *leaf = text ? strstr(text, "static const SfType V9_T_TLeaf = { \"TLeaf\", 4, 1, V9_F_TLeaf };") : NULL;
    const char *top = text ? strstr(text, "static const SfType V9_T_TTop") : NULL;
    CHECK(leaf && top && leaf < top && !strstr(leaf + 21, "V9_T_TLeaf = {")); // definida una vez, antes de usarla
    CHECK(text && strstr(text, "{ \"b\", \"TLeaf\", SF_STRUCT, 12, 4, 2, &V9_T_TLeaf },"));
    free(text);
}

static void test_save_blocks_reject_damage(void) {
    TRootV1 v[2];
    memset(v, 0, sizeof(v));
    sf_test_fill_v1(&v[0], 0);
    sf_test_fill_v1(&v[1], 1);
    size_t len;
    unsigned char *buf = sf_test_file("PRUE", 1, &T_TRootV1, v, 2, &len);
    SfFile file;
    CHECK(buf && sf_parse(&file, buf, len));
    CHECK(!sf_parse(&file, buf, len - 1));  // cortado
    CHECK(!sf_parse(&file, buf, len - 12)); // sin la marca de fin
    CHECK(!sf_parse(&file, buf, 0) && !sf_parse(&file, NULL, 0));
    // La cantidad no coincide con los datos: dañado, y el destino queda sin tocar.
    sf_parse(&file, buf, len);
    const SfBlock *b = sf_find(&file, "PRUE");
    unsigned char *count = buf + (b->data - buf) + b->size - 2 * sizeof(TRootV1) - 4;
    count[0] = 3;
    TRootV2 dst[3];
    memset(dst, 0x5A, sizeof(dst));
    CHECK(sf_count(b) == -1 && sf_read(b, &T_TRootV2, dst, 3) == -1 && dst[0].id == 0x5A5A5A5A);
    count[0] = 2;
    // Cada byte cambiado, uno por uno: nunca se lee fuera de lo guardado (o se rechaza o se lee algo).
    int rejected = 0, read = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char *bad = malloc(len);
        memcpy(bad, buf, len);
        bad[i] ^= (unsigned char)(0x5A + i);
        SfFile f2;
        if (sf_parse(&f2, bad, len) && f2.count > 0) {
            int n = sf_read(&f2.blocks[0], &T_TRootV2, dst, 3);
            if (n < 0) rejected++;
            else read++;
        } else {
            rejected++;
        }
        free(bad);
    }
    CHECK(rejected > 0 && read > 0 && rejected + read == (int)len);
    free(buf);
}

// Los numeros pasan de un tipo a otro por su valor (recortado al rango del destino).
typedef struct {
    int a;
    float b;
    double c;
    bool d;
    int64_t e;
    uint64_t f;
} TNum1;
typedef struct {
    signed char a;
    int b;
    float c;
    float d;
    unsigned e;
    int f;
} TNum2;
static const SfField F_TNum1[] = { SF_ONE(TNum1, a, "int", SF_INT, NULL),       SF_ONE(TNum1, b, "float", SF_FLOAT, NULL),
                                   SF_ONE(TNum1, c, "double", SF_FLOAT, NULL),  SF_ONE(TNum1, d, "bool", SF_BOOL, NULL),
                                   SF_ONE(TNum1, e, "int64_t", SF_INT, NULL),   SF_ONE(TNum1, f, "uint64_t", SF_UINT, NULL) };
static const SfType T_TNum1 = SF_TYPE(TNum1, F_TNum1);
static const SfField F_TNum2[] = { SF_ONE(TNum2, a, "signed char", SF_INT, NULL), SF_ONE(TNum2, b, "int", SF_INT, NULL),
                                   SF_ONE(TNum2, c, "float", SF_FLOAT, NULL),     SF_ONE(TNum2, d, "float", SF_FLOAT, NULL),
                                   SF_ONE(TNum2, e, "unsigned", SF_UINT, NULL),   SF_ONE(TNum2, f, "int", SF_INT, NULL) };
static const SfType T_TNum2 = SF_TYPE(TNum2, F_TNum2);

static void test_save_blocks_numbers_change_type(void) {
    TNum1 in[2] = { { 300, -3.9f, 0.1, true, -1, 5000000000ull }, { -300, 7.2f, -2.5, false, 42, 7 } };
    TNum2 out[2];
    memset(out, 0, sizeof(out));
    sf_convert(&T_TNum1, in, 2, &T_TNum2, out);
    CHECK(out[0].a == 127 && out[1].a == -128); // recortado al rango
    CHECK(out[0].b == -3 && out[1].b == 7);     // truncado
    CHECK(out[0].c == 0.1f && out[1].c == -2.5f);
    CHECK(out[0].d == 1.0f && out[1].d == 0.0f);
    CHECK(out[0].e == 0 && out[1].e == 42);           // negativo a sin signo: cero
    CHECK(out[0].f == 2147483647 && out[1].f == 7);   // no entra en un int: el maximo
    CHECK(sf_same(&T_TNum1, &T_TNum1) && !sf_same(&T_TNum1, &T_TNum2) && !sf_same(&T_TRootV1, &T_TRootV2));
}

// Ctrl+Q / Ctrl+E cambian de objetivo en combate (v0.10.5). Q y E solas giran la camara (src/main.c): ninguna
// accion las usa sin Ctrl (en la v0.10.5 cambiaban de objetivo y giraban la camara a la vez).
static void test_keymap_target_keys(void) {
    CHECK(keymap_matches(KA_TARGET_LEFT, 'Q', KM_CTRL) && keymap_matches(KA_TARGET_RIGHT, 'E', KM_CTRL));
    CHECK(!keymap_matches(KA_TARGET_LEFT, 'Q', 0) && !keymap_matches(KA_TARGET_RIGHT, 'E', 0));
    for (int a = 0; a < KA_COUNT; a++)
        CHECK(!keymap_matches((KeyAction)a, 'Q', 0) && !keymap_matches((KeyAction)a, 'E', 0) &&
              !keymap_matches((KeyAction)a, 'Q', KM_SHIFT) && !keymap_matches((KeyAction)a, 'E', KM_SHIFT));
    CHECK(strcmp(keymap_text(KA_TARGET_LEFT), "Ctrl+Q") == 0 && strcmp(keymap_text(KA_TARGET_RIGHT), "Ctrl+E") == 0);
}

// ---------------------------------------------------------------- fase 1: teclas, parry, bloqueo, objetivo
static void test_keymap_four_buttons(void) {
        // Los cuatro botones de combate: H golpe, J parry, K bloqueo, L carga
        // o patada (con Mayus, corriendo, tambien).
    CHECK(keymap_matches(KA_ATTACK, 'H', 0) && keymap_matches(KA_ATTACK, 'H', KM_SHIFT));
    CHECK(!keymap_matches(KA_ATTACK, 'V', 0) && !keymap_matches(KA_ATTACK, 'H', KM_CTRL)); // Ctrl+H: los controles
    CHECK(keymap_matches(KA_BLOCK, 'K', 0) && !keymap_matches(KA_BLOCK, 'Z', 0));
    CHECK(keymap_matches(KA_PARRY, 'J', 0) && !keymap_matches(KA_PARRY, 'K', 0) && !keymap_matches(KA_PARRY, 'U', 0));
    CHECK(keymap_matches(KA_CHARGE, 'L', 0) && keymap_matches(KA_CHARGE, 'L', KM_SHIFT) && !keymap_matches(KA_CHARGE, 'K', 0));
    // I abre el inventario; Tab, el menu de acciones; O elige el objetivo.
    CHECK(keymap_matches(KA_INVENTORY, 'I', 0) && !keymap_matches(KA_INVENTORY, KM_KEY_TAB, 0));
    CHECK(keymap_matches(KA_MENU, KM_KEY_TAB, 0) && !keymap_matches(KA_MENU, 'L', 0));
    CHECK(keymap_matches(KA_TARGET, 'O', 0) && keymap_matches(KA_TARGET, 'O', KM_SHIFT) && !keymap_matches(KA_TARGET, KM_KEY_TAB, 0));
    // El resto del mapa: X agacharse, C sigilo, F las cosas, Enter hablar, N la camara, Mayus+G mochila,
    // Mayus+V flecha, U ficha.
    CHECK(keymap_matches(KA_CROUCH, 'X', 0) && keymap_matches(KA_SNEAK, 'C', 0));
    CHECK(keymap_matches(KA_INTERACT, 'F', 0) && keymap_matches(KA_INTERACT, 'F', KM_SHIFT) && !keymap_matches(KA_INTERACT, 'K', 0));
    CHECK(!keymap_matches(KA_INTERACT, KM_KEY_ENTER, 0) && !keymap_matches(KA_TALK, 'F', 0)); // hablar ya no es F
    CHECK(keymap_matches(KA_TALK, KM_KEY_ENTER, 0) && keymap_matches(KA_TALK, KM_KEY_ENTER, KM_SHIFT));
    CHECK(!keymap_matches(KA_TALK, KM_KEY_ENTER, KM_CTRL) && !keymap_matches(KA_TALK, KM_KEY_ENTER, KM_ALT));
    CHECK(keymap_matches(KA_CAMERA, 'N', 0) && keymap_matches(KA_CAMERA, 'N', KM_SHIFT) && !keymap_matches(KA_CAMERA, 'N', KM_CTRL));
    CHECK(keymap_matches(KA_BACKPACK, 'G', KM_SHIFT) && !keymap_matches(KA_BACKPACK, 'G', 0));
    CHECK(keymap_matches(KA_GRAB, 'G', 0) && !keymap_matches(KA_GRAB, 'G', KM_SHIFT));
    CHECK(keymap_matches(KA_LIGHT_ARROW, 'V', KM_SHIFT) && !keymap_matches(KA_LIGHT_ARROW, 'V', 0));
    CHECK(keymap_matches(KA_CARD, 'U', 0));
    CHECK(!keymap_matches(KA_EQUIPMENT, 'P', KM_CTRL) && !keymap_matches(KA_MARK, 'M', KM_CTRL)); // Ctrl+P pausa, Ctrl+M orbital
    CHECK(keymap_matches(KA_ESCORT, 'Y', 0) && !keymap_matches(KA_ESCORT, 'Y', KM_SHIFT) && keymap_matches(KA_DISPATCH, 'Y', KM_SHIFT));
    // Las teclas viejas quedan libres: V y Z no hacen nada.
    for (int a = 0; a < KA_COUNT; a++) CHECK(!keymap_matches((KeyAction)a, 'V', 0) && !keymap_matches((KeyAction)a, 'Z', 0));
    // Ninguna tecla hace dos cosas (ya no hace falta que el contexto decida: Tab no es objetivo y
    // menu a la vez, ni Mayus+L carga y flecha).
    const int keys[] = { 'A', 'B', 'C', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P', 'R', 'T', 'U', 'V', 'X', 'Y', 'Z',
                         KM_KEY_TAB, KM_KEY_SPACE, KM_KEY_ENTER };
    const unsigned mods[] = { 0, KM_SHIFT, KM_CTRL, KM_ALT, KM_SHIFT | KM_ALT };
    int clashes = 0;
    for (size_t k = 0; k < sizeof(keys) / sizeof(keys[0]); k++)
        for (size_t m = 0; m < sizeof(mods) / sizeof(mods[0]); m++)
            for (int a = 0; a < KA_COUNT; a++)
                for (int b = a + 1; b < KA_COUNT; b++)
                    clashes += keymap_matches((KeyAction)a, keys[k], mods[m]) && keymap_matches((KeyAction)b, keys[k], mods[m]);
    CHECK(clashes == 0);
    CHECK(!strcmp(keymap_text(KA_ATTACK), "H") && !strcmp(keymap_text(KA_PARRY), "J") && !strcmp(keymap_text(KA_CHARGE), "L"));
    CHECK(!strcmp(keymap_text(KA_BACKPACK), "Mayús+G") && !strcmp(keymap_text(KA_INVENTORY), "I") && !strcmp(keymap_text(KA_MENU), "Tab") &&
          !strcmp(keymap_text(KA_TARGET), "O"));
    CHECK(!strcmp(keymap_text(KA_TALK), "Enter") && !strcmp(keymap_text(KA_CAMERA), "N") && !strcmp(keymap_text(KA_INTERACT), "F"));
    // Beber ya no tiene tecla (va en la casilla del odre): ni N ni otra la disparan.
    CHECK(!keymap_matches(KA_DRINK, 'N', 0) && !keymap_matches(KA_DRINK, 0, 0) && keymap_text(KA_DRINK)[0] == '\0');
}

// Las vistas de la camara (N): cerca, como la imagen de referencia del usuario (la cabeza a media
// pantalla, el cuadro corta por las rodillas y los pies quedan fuera), y dos mas lejos con el cuerpo
// entero. Lejos es la camara de siempre: la de las capturas viejas y la de la mira.
static void test_camera_views(void) {
    const float eye = 1.6f; // de pie (src/game/player.c: player_eye_height)
    const CamPreset *n = camview_preset(CAMVIEW_NEAR), *m = camview_preset(CAMVIEW_MID), *f = camview_preset(CAMVIEW_FAR);
    float head = camview_screen_y(n, eye, 1.8f), knee = camview_screen_y(n, eye, 0.5f), feet = camview_screen_y(n, eye, 0.0f);
    CHECK(head > 0.40f && head < 0.52f);  // la coronilla, a la mitad
    CHECK(knee > 0.88f && knee < 1.02f);  // el borde de abajo, por las rodillas
    CHECK(feet > 1.0f);                   // los pies, fuera de cuadro
    CHECK(fabsf(camview_screen_y(n, eye, eye + n->lift) - 0.5f) < 1e-4f); // mira al punto sobre los ojos
    // Media y lejos: el cuerpo entero adentro, cada vez mas chico.
    for (int v = CAMVIEW_MID; v < CAMVIEW_COUNT; v++) {
        const CamPreset *c = camview_preset((CamView)v);
        CHECK(camview_screen_y(c, eye, 0.0f) < 0.85f && camview_screen_y(c, eye, 1.8f) > 0.40f);
    }
    float tall[CAMVIEW_COUNT];
    for (int v = 0; v < CAMVIEW_COUNT; v++)
        tall[v] = camview_screen_y(camview_preset((CamView)v), eye, 0.0f) - camview_screen_y(camview_preset((CamView)v), eye, 1.8f);
    CHECK(tall[CAMVIEW_NEAR] > 2.0f * tall[CAMVIEW_MID] && tall[CAMVIEW_MID] > 1.5f * tall[CAMVIEW_FAR]);
    CHECK(n->dist < m->dist && m->dist < f->dist && n->pitch < m->pitch && m->pitch < f->pitch);
    CHECK(fabsf(f->dist - 11.0f) < 1e-4f && fabsf(f->pitch - 0.38f) < 1e-4f); // la de siempre
    CHECK(n->dist >= CAMVIEW_DIST_MIN && f->dist <= CAMVIEW_DIST_MAX);
    // N recorre las tres y vuelve; Mayus+N, al reves.
    CHECK(camview_next(CAMVIEW_NEAR) == CAMVIEW_MID && camview_next(CAMVIEW_MID) == CAMVIEW_FAR && camview_next(CAMVIEW_FAR) == CAMVIEW_NEAR);
    for (int v = 0; v < CAMVIEW_COUNT; v++) {
        CHECK(camview_prev(camview_next((CamView)v)) == (CamView)v);
        CHECK(camview_name((CamView)v)[0] != '\0');
        // La mira: con la inclinacion de su vista, tira como la vista lejana; inclinar la camara la mueve igual.
        const CamPreset *c = camview_preset((CamView)v);
        CHECK(fabsf(camview_aim_pitch((CamView)v, c->pitch) - f->pitch) < 1e-5f);
        CHECK(fabsf(camview_aim_pitch((CamView)v, c->pitch + 0.2f) - (f->pitch + 0.2f)) < 1e-5f);
    }
    CHECK(camview_parse("cerca") == CAMVIEW_NEAR && camview_parse("media") == CAMVIEW_MID && camview_parse("lejos") == CAMVIEW_FAR);
    CHECK(camview_parse("orbital") == -1 && camview_parse(NULL) == -1);
    CHECK(camview_preset((CamView)99) == n); // fuera de rango: cerca
}

// A3 (las hojas, docs/PLAN_TACTICO_Y_CUEVAS.md): hacia que lado cicla el objetivo, cuanto dura sin verlo,
// el clic con arma a distancia y lo que tarda en reconocerte un enemigo.
static void test_target_rules_a3(void) {
    // Mirando al norte (+z): uno delante, otro a la izquierda (+x) y otro a la derecha (-x).
    TargetCand c[3] = { { 0.0f, 10.0f, true }, { 6.0f, 10.0f, true }, { -6.0f, 10.0f, true } };
    int front = target_cycle(c, 3, 0.0f, 0.0f, 0.0f, -1, TARGET_LEFT);
    CHECK(front == 0);
    CHECK(target_cycle(c, 3, 0.0f, 0.0f, 0.0f, front, TARGET_LEFT) == 1);
    CHECK(target_cycle(c, 3, 0.0f, 0.0f, 0.0f, front, TARGET_RIGHT) == 2);
    // Sin verlo: dura 6 s; cubierto, no se pierde; muerto o lejos, en el acto.
    float unseen = 0.0f;
    CHECK(target_hold(&unseen, true, 10.0f, false, false, 5.0f) && unseen > 4.9f);
    CHECK(!target_hold(&unseen, true, 10.0f, false, false, 1.5f) && unseen == 0.0f);
    for (int i = 0; i < 100; i++) CHECK(target_hold(&unseen, true, 10.0f, false, true, 1.0f)); // cubierto, cien segundos
    CHECK(target_hold(&unseen, true, 10.0f, false, false, 3.0f) && target_hold(&unseen, true, 10.0f, true, false, 0.1f) &&
          unseen == 0.0f); // al verlo otra vez, la cuenta vuelve a cero
    CHECK(!target_hold(&unseen, false, 10.0f, true, false, 0.1f));
    CHECK(!target_hold(&unseen, true, TARGET_RANGE + 1.0f, true, true, 0.1f));
    // El clic: corto elige; mantenido 1 s suelta (una vez); arrastrado (la camara), nada.
    CHECK(target_click(0.2f, false, true, false) == TCLICK_SELECT);
    CHECK(target_click(0.5f, false, false, false) == TCLICK_NONE);
    CHECK(target_click(1.0f, false, false, false) == TCLICK_RELEASE);
    CHECK(target_click(1.3f, false, false, true) == TCLICK_NONE);
    CHECK(target_click(1.3f, false, true, true) == TCLICK_NONE);
    CHECK(target_click(0.2f, true, true, false) == TCLICK_NONE);
    // Ctrl sola (v0.14.0): apretar y soltar enseguida vale; con otra tecla en el medio (Ctrl+Q, Ctrl+P)
    // o en el mismo cuadro, o mantenida, no.
    {
        CtrlTap t = { false, false, 0.0f };
        CHECK(!ctrl_tap(&t, true, false, 0.016f) && !ctrl_tap(&t, true, false, 0.016f) && ctrl_tap(&t, false, false, 0.016f));
        CHECK(!ctrl_tap(&t, false, false, 0.016f)); // una sola vez
        CHECK(!ctrl_tap(&t, true, false, 0.016f) && !ctrl_tap(&t, true, true, 0.016f) && !ctrl_tap(&t, false, false, 0.016f));
        CHECK(!ctrl_tap(&t, true, true, 0.016f) && !ctrl_tap(&t, false, false, 0.016f)); // Ctrl y Q en el mismo cuadro
        CHECK(!ctrl_tap(&t, true, false, 0.016f) && !ctrl_tap(&t, false, true, 0.016f)); // se suelta con otra tecla
        bool any = !ctrl_tap(&t, true, false, 0.016f);
        for (int i = 0; i < 40; i++) any = any && !ctrl_tap(&t, true, false, 0.016f); // 0,64 s apretada
        CHECK(any && !ctrl_tap(&t, false, false, 0.016f));
        CHECK(!ctrl_tap(&t, true, false, 0.016f) && ctrl_tap(&t, false, false, 0.016f)); // despues, vale de nuevo
    }
    // Reconocerte: 5 s de dia, 7 de noche, 3 con la antorcha; de cerca, mucho menos.
    CHECK(fabsf(stealth_recognition_seconds(false, false, 30.0f, 30.0f) - 5.0f) < 0.01f);
    CHECK(fabsf(stealth_recognition_seconds(true, false, 30.0f, 30.0f) - 7.0f) < 0.01f);
    CHECK(fabsf(stealth_recognition_seconds(true, true, 30.0f, 30.0f) - 3.0f) < 0.01f);
    CHECK(stealth_recognition_seconds(false, false, 1.0f, 30.0f) <= 0.5f + 1e-4f);
    float prev = 0.0f;
    for (float d = 2.0f; d <= 30.0f; d += 1.0f) { // crece con la distancia
        float sec = stealth_recognition_seconds(false, false, d, 30.0f);
        CHECK(sec >= prev);
        prev = sec;
    }
}

// A4 (las hojas): la cobertura tapa al jugador de quien mira desde el otro lado del obstaculo, y no de
// costado ni de frente; un tronco tapa menos que una peña.
static void test_cover_rules_a4(void) {
    // Pegado a una roca (centro 0,0; radio 0,6) por el sur, como la deja ga_toggle_cover (radio + 0,45 m).
    float pz = -1.05f, cr = 0.6f;
    CHECK(stealth_cover_blocks(0.0f, pz, 0.0f, 0.0f, cr, 0.0f, 12.0f));   // desde el norte, detras de la roca
    CHECK(stealth_cover_blocks(0.0f, pz, 0.0f, 0.0f, cr, 2.0f, 12.0f));   // algo de lado, aun tapado
    CHECK(!stealth_cover_blocks(0.0f, pz, 0.0f, 0.0f, cr, 12.0f, 0.0f));  // de costado: lo ve
    CHECK(!stealth_cover_blocks(0.0f, pz, 0.0f, 0.0f, cr, 0.0f, -12.0f)); // de frente (de su lado): lo ve
    CHECK(!stealth_cover_blocks(0.0f, pz, 0.0f, 0.0f, 0.0f, 0.0f, 12.0f)); // sin obstaculo, nada
    int trunk = 0, rock = 0;
    for (int a = 0; a < 360; a += 5) {
        float ox = 15.0f * sinf((float)a * 0.0174533f), oz = 15.0f * cosf((float)a * 0.0174533f);
        trunk += stealth_cover_blocks(0.0f, -(0.35f + 0.45f), 0.0f, 0.0f, 0.35f, ox, oz);
        rock += stealth_cover_blocks(0.0f, -(3.0f + 0.45f), 0.0f, 0.0f, 3.0f, ox, oz);
    }
    CHECK(trunk > 0 && rock > trunk && rock < 36); // ni un tronco tapa nada, ni una peña tapa la mitad del mundo
}

static void test_melee_parry_window(void) {
    Rng rng;
    rng_seed(&rng, 7);
    // El rival anuncia el golpe (0,4 s) y el parry gana en los ultimos 0,25 s.
    CHECK(!melee_parry_in_window(MELEE_WINDUP) && melee_parry_in_window(0.2f) && melee_parry_in_window(PARRY_WINDOW));
    CHECK(!melee_parry_in_window(0.0f) && !melee_parry_in_window(0.3f));
    // Segun el arma: hacha o guja enganchan; manos o daga, llave; las demas, desvio.
    CHECK(melee_parry_kind("arma.corta.hacha") == PARRY_HOOK && melee_parry_kind("arma.larga.guja") == PARRY_HOOK);
    CHECK(melee_parry_kind("") == PARRY_GRAPPLE && melee_parry_kind("arma.corta.daga") == PARRY_GRAPPLE);
    CHECK(melee_parry_kind("arma.corta.sable") == PARRY_DEFLECT && melee_parry_kind("arma.larga.lanza") == PARRY_DEFLECT);
    Fighter me = { .armed = true, .facing = 1.0f, .strength = 1.0f, .health = 1.0f };
    Fighter foe = { .shield = true, .attacking = true, .armed = true, .facing = 1.0f, .strength = 1.0f, .weight = 10.0f, .health = 1.0f };
    // En la ventana con hacha: le arranca el escudo.
    MeleeResult r = melee_parry(PARRY_HOOK, &me, &foe, &rng);
    CHECK(r.landed && r.shield_dropped && r.staggered && r.damage == 0.0f);
    // Con las manos o una daga: la llave lo tumba y lo desarma (casi siempre, contra un rival parejo).
    int down = 0;
    for (int i = 0; i < 200; i++) {
        MeleeResult g = melee_parry(PARRY_GRAPPLE, &me, &foe, &rng);
        down += g.knocked_down && g.disarmed;
    }
    CHECK(down > 180);
    // Con sable: desvio, el rival queda abierto.
    r = melee_parry(PARRY_DEFLECT, &me, &foe, &rng);
    CHECK(r.staggered && !r.knocked_down && !r.shield_dropped);
    // A destiempo el que para queda expuesto (desequilibrado, sin guardia): el golpe entra entero.
    Fighter exposed = { .blocking = true, .staggered = true, .armed = true, .facing = 1.0f, .strength = 1.0f, .health = 1.0f };
    MeleeResult hit = melee_resolve(MOVE_LIGHT, &foe, &exposed, "arma.corta.sable", 1, &rng);
    CHECK(hit.landed && !hit.blocked && hit.damage > 0.0f);
    CHECK(!strcmp(move_def(MOVE_PARRY)->clip, "parry") && !strcmp(move_def(MOVE_DEFLECT)->clip, "desvio"));
}

static void test_melee_clash(void) {
    // Los dos golpean a la vez: el golpe del rival esta por caer (en la ventana del parry) y el mio sale: chocan.
    CHECK(melee_clash(MOVE_LIGHT, true, MOVE_LIGHT, true, 0.2f) && melee_clash(MOVE_HEAVY, true, MOVE_LIGHT, true, CLASH_WINDOW));
    CHECK(melee_clash(MOVE_LIGHT, true, MOVE_HEAVY, true, 0.05f));
    // Antes de la ventana, el mio llega primero; sin golpe en camino, nada.
    CHECK(!melee_clash(MOVE_LIGHT, true, MOVE_LIGHT, true, MELEE_WINDUP) && !melee_clash(MOVE_LIGHT, true, MOVE_LIGHT, true, 0.0f));
    // Sin arma de un lado o del otro, o con otro movimiento (patada, agarre, escudo, gancho), no hay aceros que choquen.
    CHECK(!melee_clash(MOVE_LIGHT, false, MOVE_LIGHT, true, 0.2f) && !melee_clash(MOVE_LIGHT, true, MOVE_LIGHT, false, 0.2f));
    CHECK(!melee_clash(MOVE_KICK, true, MOVE_LIGHT, true, 0.2f) && !melee_clash(MOVE_LIGHT, true, MOVE_GRAPPLE, true, 0.2f));
    CHECK(!melee_clash(MOVE_SHIELD_BASH, true, MOVE_HEAVY, true, 0.2f) && !melee_clash(MOVE_HOOK, true, MOVE_LIGHT, true, 0.2f));
    // La misma ventana que el parry: en ella, J gana y H empata.
    for (float w = 0.0f; w <= MELEE_WINDUP * 1.4f; w += 0.01f)
        CHECK(melee_clash(MOVE_LIGHT, true, MOVE_LIGHT, true, w) == melee_parry_in_window(w));
    // El pesado se impone al ligero; parejos, ninguno.
    CHECK(melee_clash_winner(MOVE_HEAVY, MOVE_LIGHT) == 1 && melee_clash_winner(MOVE_LIGHT, MOVE_HEAVY) == -1);
    CHECK(melee_clash_winner(MOVE_LIGHT, MOVE_LIGHT) == 0 && melee_clash_winner(MOVE_HEAVY, MOVE_HEAVY) == 0);
    CHECK(CLASH_STAGGER < STAGGER_SECONDS && CLASH_RECOIL > 0.0f);
}

static void test_melee_weapon_block_costs_stamina(void) {
    Rng rng;
    rng_seed(&rng, 9);
    Fighter att = { .armed = true, .facing = 1.0f, .strength = 1.0f, .health = 1.0f };
    Fighter open = { .armed = true, .facing = 1.0f, .strength = 1.0f, .health = 1.0f };
    Fighter def = open;
    def.blocking = true;
    MeleeResult clean = melee_resolve(MOVE_LIGHT, &att, &open, "arma.corta.sable", 1, &rng);
    MeleeResult guard = melee_resolve(MOVE_LIGHT, &att, &def, "arma.corta.sable", 1, &rng);
    // Parar con el arma: siempre aguanta la mitad, y cansa.
    CHECK(guard.blocked && fabsf(guard.damage - clean.damage * 0.5f) < 1e-4f && guard.guard_cost > 0.05f);
    CHECK(clean.guard_cost == 0.0f);
    MeleeResult heavy = melee_resolve(MOVE_HEAVY, &att, &def, "arma.corta.sable", 1, &rng);
    CHECK(heavy.blocked && heavy.staggered && heavy.guard_cost > guard.guard_cost); // el pesado desequilibra y cansa mas
    // Con escudo para del todo y cansa menos.
    def.shield = true;
    MeleeResult sh = melee_resolve(MOVE_LIGHT, &att, &def, "arma.corta.sable", 1, &rng);
    for (int i = 0; i < 50 && !sh.blocked; i++) sh = melee_resolve(MOVE_LIGHT, &att, &def, "arma.corta.sable", 1, &rng);
    CHECK(sh.blocked && sh.damage == 0.0f && sh.guard_cost < guard.guard_cost);
    // De espaldas no hay guardia que valga.
    def.shield = false, def.facing = -1.0f;
    MeleeResult back = melee_resolve(MOVE_LIGHT, &att, &def, "arma.corta.sable", 1, &rng);
    CHECK(!back.blocked && back.guard_cost == 0.0f);
}

// La guardia se cansa: cada golpe parado cuesta aguante segun su fuerza, y sostenerla tambien; sin aguante, cae.
static void test_melee_guard_fatigue(void) {
    CHECK(melee_guard_cost(0.0f, false, true) == 0.0f);
    CHECK(melee_guard_cost(30.0f, false, true) > melee_guard_cost(15.0f, false, true));  // mas fuerza, mas cansa
    CHECK(melee_guard_cost(20.0f, true, true) > melee_guard_cost(20.0f, false, true));   // el pesado, mas
    CHECK(melee_guard_cost(20.0f, false, false) > melee_guard_cost(20.0f, false, true)); // con el arma, mas que con el escudo
    // Un aguante lleno: entre diez y veinticinco golpes de sable parados con el escudo, y medio minuto de guardia en alto.
    float c = melee_guard_cost(weapon_stats("arma.corta.sable").damage, false, true);
    CHECK(c > 1.0f / 25.0f && c < 1.0f / 10.0f);
    CHECK(GUARD_HOLD_COST * 20.0f < 1.0f && GUARD_HOLD_COST * 40.0f > 1.0f);
    // En las reglas: el golpe pesado parado cobra segun la fuerza de quien lo da; la patada, el golpe y la carga con
    // escudo contra un escudo en guardia, tambien.
    Rng rng;
    rng_seed(&rng, 21);
    Fighter att = { .armed = true, .shield = true, .facing = 1.0f, .strength = 1.0f, .health = 1.0f };
    Fighter def = { .armed = true, .shield = true, .blocking = true, .facing = 1.0f, .strength = 1.0f, .health = 1.0f };
    MeleeResult kick = melee_resolve(MOVE_KICK, &att, &def, "", 1, &rng);
    MeleeResult bash = melee_resolve(MOVE_SHIELD_BASH, &att, &def, "", 1, &rng);
    MeleeResult charge = melee_resolve(MOVE_SHIELD_CHARGE, &att, &def, "", 1, &rng);
    CHECK(kick.guard_cost > 0.0f && bash.guard_cost > 0.0f && charge.guard_cost > kick.guard_cost);
    Fighter strong = att;
    strong.strength = 2.0f;
    MeleeResult a = melee_resolve(MOVE_HEAVY, &att, &def, "arma.corta.sable", 1, &rng);
    MeleeResult b = melee_resolve(MOVE_HEAVY, &strong, &def, "arma.corta.sable", 1, &rng);
    CHECK(a.blocked && b.blocked && b.guard_cost > a.guard_cost * 1.9f); // el doble de fuerza, el doble de cansancio
}

static void test_target_cycle(void) {
    // El jugador en el origen mirando a +Z: uno delante, uno a cada lado, uno muerto y uno lejos.
    TargetCand c[5] = { { 0.0f, 6.0f, true }, { 5.0f, 3.0f, true }, { -5.0f, 3.0f, true }, { 1.0f, 4.0f, false }, { 0.0f, 40.0f, true } };
    int t = target_cycle(c, 5, 0.0f, 0.0f, 0.0f, -1, 1);
    CHECK(t == 0); // sin objetivo: el de delante
    int seen[5] = { 0 };
    for (int i = 0; i < 6; i++) {
        seen[t]++;
        t = target_cycle(c, 5, 0.0f, 0.0f, 0.0f, t, 1);
    }
    CHECK(seen[0] == 2 && seen[1] == 2 && seen[2] == 2 && seen[3] == 0 && seen[4] == 0); // cicla entre los vivos a tiro
    int a = target_cycle(c, 5, 0.0f, 0.0f, 0.0f, 0, 1);
    CHECK(target_cycle(c, 5, 0.0f, 0.0f, 0.0f, a, -1) == 0); // y vuelve hacia atras
    // Se pierde si muere o se aleja.
    CHECK(target_keep(c, 5, 1, 0.0f, 0.0f) && !target_keep(c, 5, 3, 0.0f, 0.0f) && !target_keep(c, 5, 4, 0.0f, 0.0f));
    c[1].alive = false;
    CHECK(!target_keep(c, 5, 1, 0.0f, 0.0f) && target_cycle(c, 5, 0.0f, 0.0f, 0.0f, 1, 1) == 0);
    TargetCand far[1] = { { 0.0f, 50.0f, true } };
    CHECK(target_cycle(far, 1, 0.0f, 0.0f, 0.0f, -1, 1) == -1); // nadie a tiro
}

static void test_stealth_back_cone(void) {
    // El enemigo en el origen mira al +Z (yaw 0): su espalda es -Z.
    CHECK(stealth_behind(0.0f, 0.0f, 0.0f, 0.0f, -1.5f));  // justo detras, a 1,5 m
    CHECK(stealth_behind(0.0f, 0.0f, 0.0f, 0.5f, -1.5f));  // 18 grados del eje: dentro del cono de 70
    CHECK(!stealth_behind(0.0f, 0.0f, 0.0f, 1.2f, -1.2f)); // 45 grados: fuera del cono
    CHECK(!stealth_behind(0.0f, 0.0f, 0.0f, 0.0f, -2.5f)); // demasiado lejos
    CHECK(!stealth_behind(0.0f, 0.0f, 0.0f, 0.0f, 1.5f));  // de frente
    CHECK(stealth_behind(0.0f, 0.0f, 1.5708f, -1.5f, 0.0f) && !stealth_behind(0.0f, 0.0f, 1.5708f, 1.5f, 0.0f)); // girado al +X
    // Si te noto, no hay espalda que ganar, salvo que este aturdido (y aun asi, por detras).
    CHECK(stealth_backstab(0.0f, 0.0f, 0.0f, 0.0f, -1.5f, false, false));
    CHECK(!stealth_backstab(0.0f, 0.0f, 0.0f, 0.0f, -1.5f, true, false));
    CHECK(stealth_backstab(0.0f, 0.0f, 0.0f, 0.0f, -1.5f, true, true));
    CHECK(!stealth_backstab(0.0f, 0.0f, 0.0f, 1.5f, 0.0f, false, true));
    // Lo que ve: de frente todo; por detras solo oye (correr se oye, el sigilo casi nada).
    float front = stealth_sight_scale(1.0f, 0.5f), side = stealth_sight_scale(0.0f, 0.5f);
    float back_sneak = stealth_sight_scale(-1.0f, 0.15f), back_run = stealth_sight_scale(-1.0f, 1.0f);
    CHECK(front == 1.0f && side < front && back_sneak < 0.15f && back_run > 0.4f && back_sneak < back_run);
    // Un bandido (22 m de vista) no nota al que llega en sigilo (vista x0,45) por detras hasta que
    // ya esta a tiro de la espalda; caminando, lo nota antes.
    CHECK(22.0f * 0.45f * back_sneak < BACKSTAB_RANGE);
    CHECK(22.0f * stealth_sight_scale(-1.0f, 0.5f) > BACKSTAB_RANGE);
}

static void test_stealth_silent_kill_alerts_near_only(void) {
    CHECK(stealth_hears_kill(3.0f) && stealth_hears_kill(SILENT_ALERT_RANGE));
    CHECK(!stealth_hears_kill(SILENT_ALERT_RANGE + 0.5f) && !stealth_hears_kill(20.0f));
    // De tres enemigos a 3, 5,9 y 8 m, la oyen los dos primeros.
    const float d[3] = { 3.0f, 5.9f, 8.0f };
    int heard = 0;
    for (int i = 0; i < 3; i++) heard += stealth_hears_kill(d[i]);
    CHECK(heard == 2);
}

static void test_hostage_blocks_shot(void) {
    // El jugador en el origen mira al +Z con el rehen 0,55 m delante.
    CHECK(hostage_blocks_shot(0.0f, 20.0f, 0.0f, 0.0f, 0.0f, 0.55f));  // el arquero delante: tapa
    CHECK(hostage_blocks_shot(0.3f, 20.0f, 0.0f, 0.0f, 0.0f, 0.55f));  // casi en linea: tapa
    CHECK(!hostage_blocks_shot(15.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.55f)); // desde un lado: no tapa
    CHECK(!hostage_blocks_shot(0.0f, -20.0f, 0.0f, 0.0f, 0.0f, 0.55f)); // por la espalda del jugador: no
}

static void test_downed_wakes_and_lethal(void) {
    Rng rng;
    rng_seed(&rng, 3);
    for (int i = 0; i < 200; i++) {
        float w = down_wake_seconds(&rng);
        CHECK(w >= DOWN_WAKE_MIN && w <= DOWN_WAKE_MAX);
    }
    // Un mazazo en el pecho tumba sin matar; un tajo grave en el cuello mata.
    Health h;
    health_init(&h, 70.0f);
    health_hit(&h, &rng, 80.0f, WOUND_BRUISE, PART_THORAX);
    CHECK(h.down && !h.dead && !down_is_lethal(&h));
    Health k;
    health_init(&k, 70.0f);
    health_hit(&k, &rng, 40.0f, WOUND_CUT, PART_NECK);
    CHECK(k.down && !k.dead && down_is_lethal(&k));
    // El abatido despierta una sola vez al cumplirse su tiempo, y queda en pie para huir.
    float wake = 45.0f;
    int woke = 0, steps = 0;
    for (; steps < 200; steps++) woke += down_tick(&wake, 0.5f);
    CHECK(woke == 1);
    health_revive(&h);
    CHECK(!h.down && health_speed_scale(&h) > 0.0f);
}

static void test_finish_downed_costs_morale_by_trait(void) {
    Kingdom iron, jade;
    kingdom_init_iron_khanate(&iron);
    kingdom_init_jade_dynasty(&jade);
    Troop t;
    troop_init(&t, &jade);
    int merciful = troop_recruit(&t, "Compasiva", TRAIT_MERCIFUL);
    int brute = troop_recruit(&t, "Sanguinario", TRAIT_BLOODTHIRSTY);
    float m0 = troop_find(&t, merciful)->morale, b0 = troop_find(&t, brute)->morale, j0 = jade.relation;
    troop_finish_downed(&t);
    CHECK(troop_find(&t, merciful)->morale < m0 - 3.0f); // a la compasiva le pesa
    CHECK(troop_find(&t, brute)->morale > b0);           // al sanguinario le gusta
    CHECK(jade.relation < j0);                           // la dinastia piadosa lo reprueba
    // Rematar pesa menos que ejecutar a un prisionero.
    Troop u;
    troop_init(&u, &iron);
    int a = troop_recruit(&u, "Compasiva", TRAIT_MERCIFUL);
    int prisoner = troop_take_prisoner(&u, "Cautivo", 0);
    float a0 = troop_find(&u, a)->morale;
    troop_execute(&u, prisoner);
    float exec_cost = a0 - troop_find(&u, a)->morale;
    CHECK(exec_cost > m0 - troop_find(&t, merciful)->morale);
}

static void test_squad_escort_orders(void) {
    // El jugador en el origen; un integrante de la escolta a su lado; tres enemigos.
    TargetCand f[3] = { { 9.0f, 0.0f, true }, { 0.0f, 3.0f, true }, { 0.0f, 25.0f, true } };
    // Atacar: va al que eligio el jugador (aunque haya otros mas cerca), si no esta lejos.
    CHECK(squad_escort_choose(ORDER_ATTACK, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, f, 3, 2).foe == 2);
    // Sin objetivo: al mas cercano (a el o al jugador).
    CHECK(squad_escort_choose(ORDER_ATTACK, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, f, 3, -1).foe == 1);
    f[1].alive = false;
    CHECK(squad_escort_choose(ORDER_ATTACK, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, f, 3, -1).foe == 0); // el muerto no cuenta
    // Defender: solo el que se le acerca al jugador; el de 9 m no lo saca de su lado.
    CHECK(squad_escort_choose(ORDER_DEFEND, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, f, 3, 2).foe == -1);
    f[1].alive = true;
    CHECK(squad_escort_choose(ORDER_DEFEND, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, f, 3, -1).foe == 1);
    // Seguir: no ataca a nadie. Herido: se retira, con cualquier orden.
    CHECK(squad_escort_choose(ORDER_FOLLOW, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, f, 3, 1).foe == -1);
    SquadChoice hurt = squad_escort_choose(ORDER_ATTACK, 1.0f, 0.0f, 0.0f, 0.0f, 0.2f, f, 3, 1);
    CHECK(hurt.retreat && hurt.foe == -1);
    // Defendiendo no se aleja: con enemigos por todas partes, nunca elige a uno lejos del jugador.
    Rng rng;
    rng_seed(&rng, 11);
    bool far = false;
    for (int t = 0; t < 300; t++) {
        TargetCand r[4];
        for (int i = 0; i < 4; i++) r[i] = (TargetCand){ (rng_float(&rng) - 0.5f) * 40.0f, (rng_float(&rng) - 0.5f) * 40.0f, true };
        int c = squad_escort_choose(ORDER_DEFEND, 1.5f, -1.0f, 0.0f, 0.0f, 1.0f, r, 4, 0).foe;
        if (c >= 0 && sqrtf(r[c].x * r[c].x + r[c].z * r[c].z) > SQUAD_DEFEND_RADIUS) far = true;
    }
    CHECK(!far);
}

static void test_squad_guard_patrol_and_intercept(void) {
    // La ronda alterna entre los dos bordes del anillo y avanza 30 grados por punto.
    float x0, z0, x1, z1;
    squad_patrol_point(0.0f, 0.0f, 0.0f, 0, &x0, &z0);
    squad_patrol_point(0.0f, 0.0f, 0.0f, 1, &x1, &z1);
    CHECK(fabsf(sqrtf(x0 * x0 + z0 * z0) - SQUAD_RING_MIN) < 0.01f && fabsf(sqrtf(x1 * x1 + z1 * z1) - SQUAD_RING_MAX) < 0.01f);
    CHECK(fabsf(atan2f(z1, x1) - 0.5236f) < 0.01f);
    // El guardia en su ronda (50 m al este del campamento): el enemigo de afuera no lo saca; el que
    // cruza el anillo, si; el que cruza del otro lado, lo atiende otro guardia.
    TargetCand f[1] = { { 100.0f, 0.0f, true } };
    CHECK(squad_guard_intercept(50.0f, 0.0f, 0.0f, 0.0f, f, 1) == -1);
    f[0] = (TargetCand){ 55.0f, 18.0f, true };
    CHECK(squad_guard_intercept(50.0f, 0.0f, 0.0f, 0.0f, f, 1) == 0);
    f[0] = (TargetCand){ -50.0f, 0.0f, true };
    CHECK(squad_guard_intercept(50.0f, 0.0f, 0.0f, 0.0f, f, 1) == -1);
    // Pero si ya entro al campamento, todos los guardias vuelven a defenderlo.
    f[0] = (TargetCand){ -10.0f, 5.0f, true };
    CHECK(squad_guard_intercept(50.0f, 0.0f, 0.0f, 0.0f, f, 1) == 0);
}

static void test_squad_villagers_hide(void) {
    TargetCand f[1] = { { 80.0f, 0.0f, true } };
    CHECK(!squad_villager_alarm(5.0f, 0.0f, 0.0f, 0.0f, f, 1)); // lejos: siguen con lo suyo
    f[0].x = 25.0f;
    CHECK(squad_villager_alarm(5.0f, 0.0f, 0.0f, 0.0f, f, 1)); // cerca del campamento: a las yurtas
    f[0].alive = false;
    CHECK(!squad_villager_alarm(5.0f, 0.0f, 0.0f, 0.0f, f, 1));
}

// ---------------------------------------------------------------- la tribu (fase 4)
static void test_tribe_tasks_with_companion(void) {
    CampSite c[CAMPS_MAX];
    camps_init(c, CAMPS_MAX);
    camp_found(c, CAMPS_MAX, 0.0f, 0.0f, 1);
    // Dos a cazar: los dos quedan ocupados; el acompañante no puede salir a otra cosa.
    CHECK(camp_add_task2(&c[0], TASK_HUNT, 3, 4, ROLE_NONE));
    CHECK(camp_member_busy(&c[0], 3) && camp_member_busy(&c[0], 4) && !camp_member_busy(&c[0], 5));
    CHECK(camp_task_of(&c[0], 4) && camp_task_of(&c[0], 4)->kind == TASK_HUNT && camp_task_of(&c[0], 4)->member == 3);
    CHECK(!camp_add_task(&c[0], TASK_GUARD, 4, ROLE_NONE) && !camp_add_task2(&c[0], TASK_HERD, 5, 3, ROLE_NONE));
    CHECK(!camp_add_task2(&c[0], TASK_HERD, 5, 5, ROLE_NONE)); // no se acompaña a si mismo
    CHECK(camp_task_of(&c[0], 0) == NULL);                     // 0: nadie (un solo, sin acompañante)
    // Capacitar es de a uno.
    CHECK(camp_add_task2(&c[0], TASK_TRAIN, 6, 7, ROLE_SMITH) && !camp_member_busy(&c[0], 7));
    // Salidas (no se les ve) y tareas del campamento; cada una dura lo suyo.
    CHECK(task_away(TASK_RECRUIT) && task_away(TASK_SCOUT_RESOURCES) && task_away(TASK_HUNT));
    CHECK(!task_away(TASK_HERD) && !task_away(TASK_GUARD) && !task_away(TASK_TRAIN));
    for (int k = 0; k < TASK_KINDS; k++) CHECK(task_work((CampTaskKind)k, ROLE_SMITH) > 0.0f);
    CHECK(task_work(TASK_GUARD, ROLE_NONE) > task_work(TASK_HERD, ROLE_NONE) && task_work(TASK_TRAIN, ROLE_SMITH) == train_work(ROLE_SMITH));
    CHECK(role_suits(TASK_HUNT, ROLE_HUNTER) && role_suits(TASK_GUARD, ROLE_SOLDIER) && role_suits(TASK_SCOUT_RESOURCES, ROLE_SCOUT) &&
          !role_suits(TASK_HUNT, ROLE_SCOUT) && !role_suits(TASK_TRAIN, ROLE_NONE));
    // Al terminar, la tarea sale con su acompañante.
    CampTask done[CAMP_TASKS];
    float rates[CAMP_TASKS] = { 1.0f, 1.0f };
    CHECK(camp_tick(&c[0], TASK_HUNT_WORK, rates, done, CAMP_TASKS) == 1 && done[0].kind == TASK_HUNT && done[0].member2 == 4);
    CHECK(!camp_member_busy(&c[0], 4) && camp_member_busy(&c[0], 6));
    // Caben mas tareas que antes.
    int added = 0;
    for (int id = 20; id < 40; id++) added += camp_add_task(&c[0], TASK_GUARD, id, ROLE_NONE);
    CHECK(added == CAMP_TASKS - 1 && c[0].ntask == CAMP_TASKS);
    // Las provisiones son por persona; si no alcanza, no se toca el acopio.
    Stockpile st;
    stock_init(&st);
    stock_add(&st, "utileria.consumible.carne_seca", 3);
    CHECK(!task_pay(&st, TASK_SCOUT_RESOURCES, ROLE_NONE, 2) && stock_count(&st, "utileria.consumible.carne_seca") == 3);
    CHECK(task_pay(&st, TASK_SCOUT_RESOURCES, ROLE_NONE, 1) && stock_count(&st, "utileria.consumible.carne_seca") == 1);
    CHECK(task_pay(&st, TASK_GUARD, ROLE_NONE, 2) && task_pay(&st, TASK_HERD, ROLE_NONE, 2)); // no cuestan nada
}

static void test_tribe_companion_lowers_risk(void) {
    // Acompañado, con el oficio y de dia: menos riesgo. En el campamento no hay riesgo abstracto.
    CHECK(task_risk(TASK_HUNT, 0, 2, false) < task_risk(TASK_HUNT, 0, 1, false));
    CHECK(task_risk(TASK_HUNT, 1, 1, false) < task_risk(TASK_HUNT, 0, 1, false));
    CHECK(task_risk(TASK_SCOUT_RESOURCES, 0, 1, true) > task_risk(TASK_SCOUT_RESOURCES, 0, 1, false));
    CHECK(task_risk(TASK_RECRUIT, 0, 1, false) > 0.0f && task_risk(TASK_HUNT, 2, 2, true) < 0.9f);
    CHECK(task_risk(TASK_GUARD, 0, 1, true) == 0.0f && task_risk(TASK_HERD, 0, 1, true) == 0.0f && task_risk(TASK_TRAIN, 0, 1, true) == 0.0f);
    // Tiradas: solo mueren mas (por persona) que acompañados.
    Rng rng;
    rng_seed(&rng, 41);
    int dead_alone = 0, dead_pair = 0, hurt_alone = 0, trips = 4000;
    for (int i = 0; i < trips; i++) {
        Fate f[2];
        task_fates(TASK_HUNT, 0, 1, true, &rng, f);
        dead_alone += f[0] == FATE_DEAD, hurt_alone += f[0] == FATE_WOUNDED;
        task_fates(TASK_HUNT, 0, 2, true, &rng, f);
        dead_pair += (f[0] == FATE_DEAD) + (f[1] == FATE_DEAD);
    }
    CHECK(dead_alone > 0 && hurt_alone > dead_alone && (float)dead_alone / (float)trips > 2.0f * (float)dead_pair / (2.0f * (float)trips));
    Fate f[2] = { FATE_DEAD, FATE_DEAD };
    task_fates(TASK_GUARD, 0, 2, true, &rng, f);
    CHECK(f[0] == FATE_OK && f[1] == FATE_OK);
    // Buscar reclutas: acompañados y con un explorador vuelven con mas gente (0 a 2).
    int alone = 0, pair = 0, scout = 0;
    for (int i = 0; i < 2000; i++) {
        int a = recruit_found(0, 1, &rng), b = recruit_found(0, 2, &rng);
        CHECK(a >= 0 && a <= 2 && b >= 0 && b <= 2);
        alone += a, pair += b, scout += recruit_found(1, 1, &rng);
    }
    CHECK(pair > alone && scout > alone);
}

static void test_tribe_scouting_reveals_sites(void) {
    CHECK(scout_radius(1, 1) > scout_radius(0, 1) && scout_radius(0, 2) > scout_radius(0, 1));
    Rng rng;
    rng_seed(&rng, 7);
    int few = 0, many = 0;
    for (int i = 0; i < 1000; i++) {
        int a = scout_finds(0, 1, &rng), b = scout_finds(1, 2, &rng);
        CHECK(a >= 1 && a <= 4 && b >= 1 && b <= 4);
        few += a, many += b;
    }
    CHECK(many > few);
    // Primero el mas cercano de cada clase; lo ya marcado y lo que queda lejos, no.
    ScoutCand c[6] = {
        { 300.0f, 0.0f, FIND_WATER },   { 0.0f, -200.0f, FIND_WATER }, { -500.0f, 0.0f, FIND_PASTURE },
        { 0.0f, 800.0f, FIND_RIVAL },   { 100.0f, 0.0f, FIND_RIVAL },  { 2000.0f, 0.0f, FIND_CITADEL },
    };
    bool known[6] = { false, false, false, false, true, false };
    int out[6];
    CHECK(scout_pick(c, 6, known, 0.0f, 0.0f, 900.0f, 3, out) == 3 && out[0] == 1 && out[1] == 2 && out[2] == 3);
    CHECK(scout_pick(c, 6, known, 0.0f, 0.0f, 900.0f, 6, out) == 4 && out[3] == 0);
    CHECK(scout_pick(c, 6, known, 0.0f, 0.0f, 2500.0f, 6, out) == 5);
    CHECK(find_danger(FIND_RIVAL) && find_danger(FIND_CITADEL) && !find_danger(FIND_WATER) && !find_danger(FIND_PASTURE));
    // Las marcas de los exploradores no quitan las que hay (no alternan).
    MemoryMap m;
    memmap_init(&m);
    int a = memmap_add_marker(&m, 10.0f, 10.0f, MARKER_DANGER, 40.0f);
    CHECK(a == 0 && memmap_add_marker(&m, 20.0f, 10.0f, MARKER_INTEREST, 40.0f) == 0 && m.marker_count == 1);
    for (int i = 1; i < MEMMAP_MAX_MARKERS; i++) memmap_add_marker(&m, 100.0f * (float)i, 0.0f, MARKER_INTEREST, 5.0f);
    CHECK(m.marker_count == MEMMAP_MAX_MARKERS && memmap_add_marker(&m, -500.0f, 0.0f, MARKER_INTEREST, 5.0f) == -1);
    memmap_free(&m);
    // Rumbos para el informe (-Z es el norte).
    CHECK(!strcmp(world_compass(0.0f, -10.0f), "norte") && !strcmp(world_compass(10.0f, 0.0f), "este") &&
          !strcmp(world_compass(0.0f, 10.0f), "sur") && !strcmp(world_compass(-10.0f, -10.0f), "noroeste") &&
          !strcmp(world_compass(10.0f, 9.0f), "sureste"));
}

static void test_tribe_hunting_by_region_and_season(void) {
    Rng rng;
    rng_seed(&rng, 99);
    // La presa vive en la region.
    for (int r = 0; r < REGION_COUNT; r++) {
        int hab = region_habitat((Region)r);
        for (int i = 0; i < 50; i++) {
            int s = hunt_prey(hab, &rng);
            CHECK(s >= 0 && (species_def((Species)s)->habitat & hab) && species_def((Species)s)->cls == CLASS_PREY);
        }
    }
    CHECK(hunt_prey(0, &rng) == -1);
    // Lo que traen: con cazador y acompañante, mas; en invierno, menos; la grasa, en otoño.
    int hab = region_habitat(REGION_STEPPE);
    long autumn = 0, winter = 0, alone = 0, skilled = 0, fat_autumn = 0, fat_spring = 0;
    for (int i = 0; i < 1500; i++) {
        HuntBag b = hunt_bag(hab, SEASON_AUTUMN, 1, 2, &rng);
        const SpeciesDef *d = species_def((Species)b.prey);
        CHECK(b.meat == b.kills * d->meat && b.hides == b.kills * d->hide && b.sinew == b.kills && b.bones >= b.kills);
        autumn += b.kills, fat_autumn += b.fat;
        winter += hunt_bag(hab, SEASON_WINTER, 1, 2, &rng).kills;
        alone += hunt_bag(hab, SEASON_SUMMER, 0, 1, &rng).kills;
        skilled += hunt_bag(hab, SEASON_SUMMER, 1, 1, &rng).kills;
        fat_spring += hunt_bag(hab, SEASON_SPRING, 1, 2, &rng).fat;
    }
    CHECK(autumn > winter && skilled > alone && fat_autumn > 0 && fat_spring == 0);
    HuntBag b = hunt_bag(hab, SEASON_AUTUMN, 2, 2, &rng);
    CHECK(b.kills >= 1 && b.meat > 0 && b.hides > 0 && b.bones > 0 && b.sinew > 0 && b.fat > 0);
}

static void test_tribe_herding_lowers_thirst(void) {
    Animal goat, goat2, wild, wolf;
    animal_init(&goat, SPECIES_GOAT, 0.0f, 0.0f);
    goat.state = ANIMAL_TAMED;
    goat.thirst = 1.5f, goat.hunger = 1.2f;
    goat2 = goat;
    wild = goat, wild.state = ANIMAL_WILD;
    animal_init(&wolf, SPECIES_WOLF, 0.0f, 0.0f);
    wolf.state = ANIMAL_TAMED, wolf.hunger = 1.0f;
    // El pastoreo baja la sed y el hambre del ganado de la tribu; con dos pastores, mas.
    CHECK(herd_graze(&goat, 60.0f, 1, true) && goat.thirst < 1.0f && goat.hunger < 1.0f);
    CHECK(herd_graze(&goat2, 60.0f, 2, true) && goat2.thirst < goat.thirst && goat2.hunger < goat.hunger);
    CHECK(!herd_graze(&wild, 60.0f, 1, true) && wild.thirst == 1.5f);   // no es de la tribu
    CHECK(!herd_graze(&wolf, 60.0f, 1, true) && wolf.hunger == 1.0f);   // come carne
    Animal snow = goat2;
    snow.hunger = goat2.hunger = 1.0f;
    herd_graze(&snow, 30.0f, 1, false), herd_graze(&goat2, 30.0f, 1, true);
    CHECK(snow.hunger > goat2.hunger); // sin pasto, come menos
    // Un turno largo deja al rebaño sin sed.
    goat.thirst = 2.0f;
    for (int i = 0; i < 30; i++) herd_graze(&goat, TASK_HERD_WORK / 30.0f, 1, true);
    CHECK(goat.thirst == 0.0f);
    // Leche: una vez al dia; con dos pastores, un poco mas.
    int milk = herd_milk(&goat, 2);
    CHECK(milk == species_def(SPECIES_GOAT)->milk + 1 && goat.milked && herd_milk(&goat, 2) == 0 && herd_milk(&wild, 2) == 0);
    // Dos pastores (o uno de oficio) pierden menos animales ante las fieras; de noche, mas.
    CHECK(herd_loss_chance(2, 0, false) < herd_loss_chance(1, 0, false) && herd_loss_chance(1, 1, false) < herd_loss_chance(1, 0, false));
    CHECK(herd_loss_chance(1, 0, true) > herd_loss_chance(1, 0, false));
}

// ---------------------------------------------------------------- ubicar obras (fase 4b)
static float flat_ground(void *ud, float x, float z) { (void)ud, (void)x, (void)z; return 10.0f; }
static float ramp_ground(void *ud, float x, float z) { (void)ud, (void)z; return 0.5f * x; }  // 50 % de pendiente
static float bumpy_ground(void *ud, float x, float z) { (void)ud, (void)z; return x > 0.0f ? 0.3f : 0.0f; }
static float lake_east(void *ud, float x, float z) { (void)ud, (void)z; return x > 10.0f ? 1.0f : -1.0f; } // agua al este de x = 10

static void test_place_footprint_and_rotation(void) {
    // La huella: largo en X local, ancho en Z local; girada 90 grados, cambian de eje.
    Footprint f = footprint_make(0.0f, 0.0f, 0.0f, 4.0f, 2.0f, 0.0f);
    float c[4][2];
    footprint_corners(&f, c);
    float maxx = 0.0f, maxz = 0.0f;
    for (int i = 0; i < 4; i++) maxx = fmaxf(maxx, fabsf(c[i][0])), maxz = fmaxf(maxz, fabsf(c[i][1]));
    CHECK(fabsf(maxx - 2.0f) < 1e-4f && fabsf(maxz - 1.0f) < 1e-4f);
    f.yaw = 1.5707963f;
    footprint_corners(&f, c);
    maxx = maxz = 0.0f;
    for (int i = 0; i < 4; i++) maxx = fmaxf(maxx, fabsf(c[i][0])), maxz = fmaxf(maxz, fabsf(c[i][1]));
    CHECK(fabsf(maxx - 1.0f) < 1e-4f && fabsf(maxz - 2.0f) < 1e-4f);
    // Q/E: de a 15 grados; una vuelta entera vuelve al principio; hacia atras da la vuelta.
    float y = 0.0f;
    for (int i = 0; i < 24; i++) y = place_rotate(y, 1);
    CHECK(fabsf(y) < 1e-4f);
    CHECK(fabsf(place_rotate(0.0f, -1) - (6.2831853f - PLACE_ROT_STEP)) < 1e-4f);
    CHECK(fabsf(place_rotate(0.2f, 0) - PLACE_ROT_STEP) < 1e-4f && fabsf(place_rotate(0.1f, 0)) < 1e-4f); // al paso mas cercano
    CHECK(fabsf(place_rotate(1.5707963f, 2) - 2.0943951f) < 1e-4f);
    // La rejilla: el centro cae cada 2 m desde el campamento.
    CHECK(fabsf(place_snap(3.1f, 0.0f, PLACE_GRID) - 4.0f) < 1e-4f && fabsf(place_snap(-0.9f, 0.0f, PLACE_GRID)) < 1e-4f &&
          fabsf(place_snap(5.2f, 1.0f, PLACE_GRID) - 5.0f) < 1e-4f && place_snap(5.2f, 0.0f, 0.0f) == 5.2f);
    // Se pisan o no (rectangulos girados): separados, tocandose y encimados.
    Footprint a = footprint_make(0.0f, 0.0f, 0.0f, 2.0f, 2.0f, 0.0f), b = footprint_make(3.0f, 0.0f, 0.0f, 2.0f, 2.0f, 0.0f);
    CHECK(!footprints_overlap(&a, &b));
    b.x = 2.0f;
    CHECK(!footprints_overlap(&a, &b)); // se tocan: no se pisan
    b.x = 1.5f;
    CHECK(footprints_overlap(&a, &b) && footprints_overlap(&b, &a));
    // Un rombo junto a la esquina: las cajas alineadas se pisarian, las giradas no.
    Footprint d = footprint_make(1.9f, 1.9f, 0.7853982f, 2.0f, 2.0f, 0.0f);
    CHECK(!footprints_overlap(&a, &d));
    d.x = d.z = 1.6f;
    CHECK(footprints_overlap(&a, &d));
}

static void test_place_site_rules(void) {
    PlaceGround flat = { flat_ground, NULL, NULL }, wet = { flat_ground, lake_east, NULL }, ramp = { ramp_ground, NULL, NULL },
                bumpy = { bumpy_ground, NULL, NULL };
    Footprint f = footprint_make(5.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f);
    // En seco, llano y dentro del campamento: vale (y queda donde se señalo).
    PlaceCheck r = place_check(&f, 0.0f, 0.0f, 45.0f, &flat, NULL, 0);
    CHECK(r.res == PLACE_OK && r.hit == -1 && f.x == 5.0f && f.z == 0.0f);
    // Fuera del radio (una esquina basta); sin radio (fundando un campamento) no hay limite.
    f.x = 42.0f; // la esquina mas lejana, a 44,05 m: todavia adentro
    CHECK(place_check(&f, 0.0f, 0.0f, 45.0f, &flat, NULL, 0).res == PLACE_OK);
    f.x = 43.5f;
    CHECK(place_check(&f, 0.0f, 0.0f, 45.0f, &flat, NULL, 0).res == PLACE_OUTSIDE);
    CHECK(place_check(&f, 0.0f, 0.0f, 0.0f, &flat, NULL, 0).res == PLACE_OK);
    // En el agua: cualquier parte de la huella.
    f.x = 9.0f; // la esquina este llega a x = 11
    CHECK(place_check(&f, 0.0f, 0.0f, 45.0f, &wet, NULL, 0).res == PLACE_WATER);
    f.x = 7.0f;
    CHECK(place_check(&f, 0.0f, 0.0f, 45.0f, &wet, NULL, 0).res == PLACE_OK);
    // La pendiente: un 50 % no vale; un escalon chico, si.
    CHECK(place_check(&f, 0.0f, 0.0f, 45.0f, &ramp, NULL, 0).res == PLACE_STEEP);
    CHECK(place_check(&f, 0.0f, 0.0f, 45.0f, &bumpy, NULL, 0).res == PLACE_OK);
    // Encima de algo: dice que (el indice del obstaculo); tocarlo de costado vale.
    Footprint obs[2] = { footprint_make(-11.0f, 0.0f, 0.0f, 4.8f, 4.8f, 0.0f), footprint_make(11.0f, 0.0f, 0.0f, 4.8f, 4.8f, 0.0f) };
    f.x = 9.0f;
    r = place_check(&f, 0.0f, 0.0f, 45.0f, &flat, obs, 2);
    CHECK(r.res == PLACE_OVERLAP && r.hit == 1);
    f.x = 6.6f; // la huella llega a 8.6 y la yurta empieza en 8.6
    CHECK(place_check(&f, 0.0f, 0.0f, 45.0f, &flat, obs, 2).res == PLACE_OK);
    // El orden: fuera del campamento antes que en el agua o encima de algo.
    f.x = 44.0f;
    CHECK(place_check(&f, 0.0f, 0.0f, 45.0f, &wet, obs, 2).res == PLACE_OUTSIDE);
    // Girada, la misma obra puede entrar donde derecha no entra.
    Footprint wall = footprint_make(0.0f, 6.0f, 0.0f, 0.4f, 8.0f, 0.0f); // 8 m a lo largo de Z
    Footprint post = footprint_make(0.0f, 9.0f, 0.0f, 1.0f, 1.0f, 0.0f);
    CHECK(place_check(&wall, 0.0f, 0.0f, 45.0f, &flat, &post, 1).res == PLACE_OVERLAP);
    wall.yaw = place_rotate(wall.yaw, 6); // 90 grados: ahora va a lo largo de X
    CHECK(place_check(&wall, 0.0f, 0.0f, 45.0f, &flat, &post, 1).res == PLACE_OK);
}

static void test_place_wall_two_points(void) {
    // Un muro de 10 m con tramos de 4 m: tres tramos, sin huecos, de un extremo al otro.
    Footprint seg[16];
    int n = place_wall(0.0f, 0.0f, 0.0f, 10.0f, 4.0f, 0.4f, seg, 16);
    CHECK(n == 3);
    for (int i = 0; i < n; i++) CHECK(fabsf(seg[i].x) < 1e-4f && fabsf(seg[i].yaw) < 1e-4f && fabsf(seg[i].hw - 2.0f) < 1e-4f);
    for (int i = 1; i < n; i++) CHECK(seg[i].z - seg[i - 1].z <= 4.0f + 1e-4f); // sin huecos
    CHECK(seg[0].z - seg[0].hw <= 0.0f + 1e-4f && seg[n - 1].z + seg[n - 1].hw >= 10.0f - 1e-4f); // cubre de A a B
    // Justo 8 m: dos tramos que no se enciman.
    n = place_wall(0.0f, 0.0f, 8.0f, 0.0f, 4.0f, 0.4f, seg, 16);
    CHECK(n == 2 && fabsf(seg[0].x - 2.0f) < 1e-4f && fabsf(seg[1].x - 6.0f) < 1e-4f && fabsf(seg[0].yaw - 1.5707963f) < 1e-4f);
    CHECK(!footprints_overlap(&seg[0], &seg[1]));
    // En diagonal, girados a lo largo de la linea; un solo punto: un tramo.
    n = place_wall(0.0f, 0.0f, 6.0f, 6.0f, 4.0f, 0.4f, seg, 16);
    CHECK(n == 3 && fabsf(seg[1].yaw - 0.7853982f) < 1e-4f && fabsf(seg[1].x - 3.0f) < 1e-4f && fabsf(seg[1].z - 3.0f) < 1e-4f);
    CHECK(place_wall(5.0f, 5.0f, 5.0f, 5.0f, 4.0f, 0.4f, seg, 16) == 1 && seg[0].x == 5.0f && seg[0].z == 5.0f);
    // Demasiado largo para los lugares que quedan: dice cuantos harian falta, llena los que caben.
    CHECK(place_wall(0.0f, 0.0f, 0.0f, 100.0f, 4.0f, 0.4f, seg, 4) == 25);
}

// ---------------------------------------------------------------- comercio (fase 5)
static void test_trade_values_and_regional_prices(void) {
    // La plata vale 1 en todas partes; lo trabajado vale mas que su materia prima.
    CHECK(item_value(SILVER_ID) == 1.0f && item_value("utileria.material.oro") == 10.0f);
    CHECK(item_value("utileria.material.cuero") > 2.0f * item_value("utileria.material.pieles"));
    CHECK(item_value("estructura.vivienda.yurta_comun") == 0.0f && item_value("animal.montura.caballo_estepario") == 0.0f &&
          item_value("utileria.consumible.agua_hervida") == 0.0f && item_value("accesorio.tatuaje.lobo") == 0.0f);
    CHECK(item_value("accesorio.anillo.oro") > item_value("accesorio.anillo.plata") && item_value("accesorio.anillo.plata") > item_value("accesorio.anillo.bronce"));
    CHECK(item_value("utileria.piel.oso") > 0.0f && item_value("arma.corta.sable_bronce") > 0.0f && item_value("proyectil.flecha.comun") > 0.0f);
    // El valor del acopio (lo que no se comercia no suma).
    Stockpile s;
    stock_init(&s);
    stock_add(&s, "utileria.material.pieles", 3);
    stock_add(&s, SILVER_ID, 10);
    stock_add(&s, "estructura.campamento.refugio", 1);
    CHECK(fabsf(stock_value(&s) - 22.0f) < 1e-4f);
    // Por region: las pieles, baratas en el bosque y caras en el desierto; la seda, al reves.
    CHECK(price_factor("utileria.material.pieles", REGION_FOREST) == PRICE_CHEAP && price_factor("utileria.material.pieles", REGION_DESERT) == PRICE_DEAR);
    CHECK(trade_sell_price("utileria.material.pieles", REGION_DESERT) > trade_sell_price("utileria.material.pieles", REGION_FOREST));
    CHECK(trade_buy_price("utileria.material.seda", REGION_DESERT) < trade_buy_price("utileria.material.seda", REGION_FJORD));
    CHECK(price_factor(SILVER_ID, REGION_DESERT) == 1.0f && trade_sell_price(SILVER_ID, REGION_FOREST) == 1 && trade_buy_price(SILVER_ID, REGION_FOREST) == 1);
    // El mercader gana: vende mas caro de lo que compra, en todas las regiones; lo barato vale al menos 1.
    for (int r = 0; r < REGION_COUNT; r++) {
        CHECK(trade_buy_price("utileria.material.cuero", (Region)r) > trade_sell_price("utileria.material.cuero", (Region)r));
        CHECK(trade_sell_price("utileria.material.puntas_hueso", (Region)r) >= 1);
        CHECK(trade_sell_price("estructura.vivienda.yurta_comun", (Region)r) == 0 && trade_buy_price("animal.ganado.cabra", (Region)r) == 0);
    }
    // Comprar donde abunda y vender donde escasea deja ganancia: el negocio de las caravanas.
    CHECK(trade_sell_price("utileria.material.seda", REGION_FOREST) > trade_buy_price("utileria.material.seda", REGION_DESERT));
    // La plata es moneda: treinta caben en los bolsillos (no pesa como un lingote).
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    Bag pockets;
    bag_init(&pockets, BAG_POCKETS, 0.0f);
    CHECK(item_kg(inventory_find(&inv, SILVER_ID)) <= 0.05f && item_kg(inventory_find(&inv, "utileria.material.oro")) <= 0.05f);
    CHECK(bag_add(&pockets, &inv, SILVER_ID, 30, 1.0f) == 30 && bag_count(&pockets, SILVER_ID) == 30);
    free(text);
}

// ¿Esta id entre los n primeros de la lista?
static bool en_lista(const char *const *lista, int n, const char *id) {
    for (int i = 0; i < n; i++)
        if (!strcmp(lista[i], id)) return true;
    return false;
}

// Los mercados del agua (v0.18.11, docs/AGUA.md «Las naves mercantes»): el puerto o el muelle venden lo del mar (el
// ambar, las perlas, el coral y las pieles); con la nave mercante amarrada, tambien lo de tierras lejanas (la seda, las
// especias, el vino y el oro en un puerto; en un muelle, menos: sin el oro).
static void test_mercados_del_agua(void) {
    static const char *const MAR[4] = { "utileria.gema.ambar", "utileria.gema.perla", "utileria.gema.coral", "utileria.material.pieles" };
    static const char *const LEJOS[4] = { "utileria.material.seda", "utileria.consumible.especias", "utileria.consumible.vino", "utileria.material.oro" };
    for (int r = 0; r < REGION_COUNT; r++) {
        const char *puerto[16], *nave[16], *chica[16];
        int np = market_goods(MARKET_PUERTO, (Region)r, puerto, 16), nn = market_goods(MARKET_NAVE, (Region)r, nave, 16);
        int nc = market_goods(MARKET_NAVE_CHICA, (Region)r, chica, 16);
        for (int k = 0; k < 4; k++) {
            CHECK(en_lista(puerto, np, MAR[k]) && en_lista(nave, nn, MAR[k]) && en_lista(chica, nc, MAR[k]));
            CHECK(en_lista(nave, nn, LEJOS[k]) && en_lista(chica, nc, LEJOS[k]) == (k < 3));
        }
        CHECK(nn > nc && nc > np);
    }
    const char *puerto[16];
    int np = market_goods(MARKET_PUERTO, REGION_STEPPE, puerto, 16);
    for (int k = 0; k < 4; k++) CHECK(!en_lista(puerto, np, LEJOS[k])); // sin nave, nada de lejos (en la estepa no se da)
}

static void test_trade_markets_and_caravans(void) {
    const char *g[16];
    int n = market_goods(MARKET_TRIBE, REGION_STEPPE, g, 16);
    bool leather = false, cheese = false;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < i; j++) CHECK(strcmp(g[i], g[j]) != 0); // sin repetir
        leather |= !strcmp(g[i], "utileria.material.cuero"), cheese |= !strcmp(g[i], "utileria.consumible.queso_seco");
    }
    CHECK(n > 5 && leather && cheese);
    for (int k = 0; k < MARKET_KINDS; k++)
        for (int r = 0; r < REGION_COUNT; r++) {
            n = market_goods((MarketKind)k, (Region)r, g, 16);
            CHECK(n >= 6);
            for (int i = 0; i < n; i++) CHECK(item_value(g[i]) > 0.0f && trade_buy_price(g[i], (Region)r) > 0);
        }
    CHECK(market_goods(MARKET_CARAVAN, REGION_DESERT, g, 3) == 3); // respeta el maximo
    // Las caravanas: de un caravasar a una capital.
    const World *w = world_for_seed(20261011u);
    CaravanRoute rt[CARAVANS_MAX];
    int nr = caravan_routes(w, rt, CARAVANS_MAX);
    CHECK(nr >= 1);
    for (int i = 0; i < nr; i++) {
        bool site = false, capital = false;
        for (int k = 0; k < w->site_count; k++) site |= w->sites[k].kind == SITE_CARAVANSERAI && w->sites[k].x == rt[i].ax && w->sites[k].z == rt[i].az;
        for (int k = 0; k < w->settlement_count; k++)
            capital |= w->settlements[k].kind == SETTLE_CAPITAL && w->settlements[k].x == rt[i].bx && w->settlements[k].z == rt[i].bz;
        CHECK(site && capital);
    }
    // Van y vuelven, al paso, mirando hacia donde van.
    CaravanRoute r0 = { 0.0f, 0.0f, 0.0f, 1100.0f, 0.0f };
    float x, z, yaw;
    caravan_at(&r0, 0.0f, &x, &z, &yaw);
    CHECK(fabsf(x) < 1e-3f && fabsf(z) < 1e-3f && fabsf(yaw) < 1e-3f);
    caravan_at(&r0, 500.0f, &x, &z, &yaw);
    CHECK(fabsf(z - 500.0f * CARAVAN_SPEED) < 0.01f);
    caravan_at(&r0, 1100.0f / CARAVAN_SPEED + 500.0f, &x, &z, &yaw); // de vuelta
    CHECK(fabsf(z - (1100.0f - 500.0f * CARAVAN_SPEED)) < 0.05f && fabsf(fabsf(yaw) - 3.1415927f) < 1e-3f);
    caravan_at(&r0, 2.0f * 1100.0f / CARAVAN_SPEED, &x, &z, &yaw); // otra vez en el caravasar
    CHECK(fabsf(z) < 0.05f);
}

static void test_crafts_chains_add_value(void) {
    // Las cadenas de produccion: lo que sale vale mas que lo que entra.
    for (int c = CRAFT_LEATHER; c < CRAFT_COUNT; c++) {
        const CraftDef *d = craft_def((CraftId)c);
        float in = 0.0f;
        for (const Ingredient *m = d->mats; m->id; m++) in += item_value(m->id) * (float)m->count;
        float out = item_value(d->produces) * (float)(d->amount > 0 ? d->amount : 1);
        CHECK(in > 0.0f && out > in);
        if (!(out > in)) fprintf(stderr, "    receta %d: %s vale %.1f y lleva %.1f\n", c, d->produces, out, in);
    }
    // Las botas y el gorro de fieltro, de fieltro (y el fieltro, de lana).
    CHECK(!strcmp(craft_def(CRAFT_FELT_BOOTS)->mats[0].id, "utileria.material.fieltro") && !strcmp(craft_def(CRAFT_FELT)->mats[0].id, "utileria.piel.cabra"));
}

// La montura bajo el jinete: va donde el, mira hacia donde avanza y mide su velocidad, que elige y acompasa el clip de
// su marcha (antes quedaba en 0 y se deslizaba con el clip de quieta).
static void test_riding_mount_follow(void) {
    float x = 0.0f, z = 0.0f, yaw = 0.0f, speed = 0.0f, dt = 1.0f / 60.0f;
    // Al trote (4 m/s hacia +X: el jinete con sigilo): en medio segundo mide su velocidad y mira hacia +X.
    for (int i = 1; i <= 30; i++) mount_follow(&x, &z, &yaw, &speed, 4.0f * dt * (float)i, 0.0f, true, 0.0f, dt);
    CHECK(fabsf(speed - 4.0f) < 0.1f && fabsf(x - 2.0f) < 1e-4f && fabsf(yaw - 1.5707963f) < 0.05f);
    // Suavizada: un paso suelto mas largo no la dispara.
    mount_follow(&x, &z, &yaw, &speed, x + 0.2f, z, true, 0.0f, dt);
    CHECK(speed > 4.0f && speed < 6.5f);
    // Quieta, en menos de un segundo llega a 0, y gira con el jinete.
    for (int i = 0; i < 45; i++) mount_follow(&x, &z, &yaw, &speed, x, z, false, -1.5707963f, dt);
    CHECK(speed == 0.0f && fabsf(yaw + 1.5707963f) < 0.05f);
    // Un salto de mas de 5 m (montar, cargar una partida) no cuenta como paso; sin tiempo, tampoco.
    speed = 3.0f;
    float x0 = x;
    mount_follow(&x, &z, &yaw, &speed, x0 + 40.0f, z, true, 0.0f, dt);
    CHECK(speed == 3.0f && fabsf(x - (x0 + 40.0f)) < 1e-3f);
    mount_follow(&x, &z, &yaw, &speed, x + 1.0f, z, true, 0.0f, 0.0f);
    CHECK(speed == 3.0f);
    // La marcha que elige: quieta, al paso, al trote (con sigilo) y al galope (con W, el caballo ya va a 8-10 m/s).
    Animal a;
    animal_init(&a, SPECIES_HORSE, 0.0f, 0.0f);
    a.ridden = true;
    const float vel[] = { 0.0f, 1.5f, 4.0f, 8.5f };
    const char *clip[] = { "montado_idle", "caminar", "trotar", "galopar" };
    for (int i = 0; i < 4; i++) {
        a.speed = vel[i];
        CHECK(!strcmp(anim_quadruped(&a), clip[i]));
    }
    // El ritmo del clip: la velocidad sobre la natural de la marcha, que crece con el alto; acotado; otro clip, 1.
    CHECK(fabsf(mount_gait_rate("galopar", 4.56f, 1.9f) - 1.0f) < 1e-3f);
    CHECK(mount_gait_rate("trotar", 4.0f, 1.9f) == MOUNT_RATE_MAX && mount_gait_rate("caminar", 0.4f, 1.9f) == MOUNT_RATE_MIN);
    CHECK(mount_gait_rate("galopar", 8.5f, 3.5f) < mount_gait_rate("galopar", 8.5f, 1.9f)); // el elefante da trancos mas largos
    CHECK(mount_gait_rate("montado_idle", 3.0f, 1.9f) == 1.0f && mount_gait_rate(NULL, 3.0f, 1.9f) == 1.0f &&
          mount_gait_rate("galopar", 3.0f, 0.0f) == 1.0f);
    // El torso del jinete: hacia donde mira, desde el rumbo del caballo, por el camino corto y con tope.
    CHECK(fabsf(rider_twist(1.0f, 0.5f) - 0.5f) < 1e-5f && fabsf(rider_twist(0.2f, 0.2f)) < 1e-6f);
    CHECK(fabsf(rider_twist(-3.0f, 3.0f) - (6.2831853f - 6.0f)) < 1e-4f); // de 3 a -3 rad: 0,28 rad, no -6
    CHECK(rider_twist(3.0f, 0.0f) == RIDER_TWIST_MAX && rider_twist(-3.0f, 0.0f) == -RIDER_TWIST_MAX);
    // La caida del caballo: de la silla (1,1 m) al suelo en algo mas de medio segundo, primero un poco hacia arriba y
    // despues cada vez mas rapido; de costado y, al galope, llevado hacia adelante; en el suelo se arrastra y queda quieto.
    RiderFall f0 = rider_fall(0.0f, 1.1f, 9.0f);
    CHECK(fabsf(f0.h - 1.1f) < 1e-5f && f0.side == 0.0f && f0.ahead == 0.0f && !f0.landed && !f0.rest);
    CHECK(rider_fall(0.05f, 1.1f, 9.0f).h > 1.1f); // el empujon de salida
    float last_h = 2.0f, last_side = -1.0f, last_ahead = -1.0f, landed_at = -1.0f;
    for (int k = 0; k <= 200; k++) {
        float t = (float)k * 0.01f;
        RiderFall f = rider_fall(t, 1.1f, 9.0f);
        CHECK(f.h >= 0.0f && f.side >= last_side && f.ahead >= last_ahead); // nunca bajo el suelo, ni vuelve
        if (t > 0.1f) CHECK(f.h <= last_h + 1e-6f);                         // pasado el empujon, solo baja
        if (f.landed && landed_at < 0.0f) landed_at = t;
        CHECK(!f.landed || f.h == 0.0f);
        last_h = f.h, last_side = f.side, last_ahead = f.ahead;
    }
    CHECK(landed_at > 0.45f && landed_at < 0.7f);
    RiderFall end = rider_fall(5.0f, 1.1f, 9.0f), slow = rider_fall(5.0f, 1.1f, 0.0f);
    CHECK(end.rest && end.side > 0.8f && end.side < 1.6f && end.ahead > 2.0f && end.ahead < 6.0f);
    CHECK(slow.ahead == 0.0f && slow.side == end.side); // quieto, cae al costado y nada mas
    CHECK(fabsf(rider_fall(5.0f, 1.1f, 9.0f).ahead - rider_fall(50.0f, 1.1f, 9.0f).ahead) < 1e-3f); // y queda
    CHECK(rider_fall(0.2f, 0.0f, 0.0f).landed && rider_fall(0.08f, 0.0f, 0.0f).h < 0.04f); // desde el suelo, un saltito
}

// Los pelajes: la oveja con cinco colores (más cremas que negras), siempre el mismo para el mismo hueco; la liebre,
// parda o blanca según la nieve; las demás especies, sin pelajes.
static void test_coats(void) {
    const Coat *base = coat_base(SPECIES_SHEEP);
    CHECK(base && !strcmp(base->name, "crema") && base->species == SPECIES_SHEEP);
    CHECK(coat_base(SPECIES_WOLF) == NULL && coat_pick(SPECIES_WOLF, 3, false) == NULL);
    int crema = 0, negra = 0, otras = 0;
    for (int i = 0; i < 1300; i++) {
        const Coat *c = coat_pick(SPECIES_SHEEP, i, i % 2 == 0); // la nieve no cambia a la oveja
        CHECK(c && c->species == SPECIES_SHEEP && c == coat_pick(SPECIES_SHEEP, i, false));
        if (!c) continue;
        if (!strcmp(c->name, "crema")) crema++;
        else if (!strcmp(c->name, "negra")) negra++;
        else otras++;
    }
    CHECK(crema > negra * 3 / 2 && negra > 0 && otras > crema);
    // En un rebaño de 64 salen los cinco.
    const char *vistos[5] = { NULL };
    int n = 0;
    for (int i = 0; i < 64; i++) {
        const char *name = coat_pick(SPECIES_SHEEP, i, false)->name;
        bool ya = false;
        for (int k = 0; k < n; k++) ya |= !strcmp(vistos[k], name);
        if (!ya && n < 5) vistos[n++] = name;
    }
    CHECK(n == 5);
    // La liebre: parda sin nieve y blanca con nieve, siempre; la base es la de verano.
    CHECK(!strcmp(coat_base(SPECIES_HARE)->name, "verano"));
    for (int i = 0; i < 50; i++) CHECK(!coat_pick(SPECIES_HARE, i, false)->winter && coat_pick(SPECIES_HARE, i, true)->winter);
    // La nieve: la del llano (desde 0,4) o la de las cumbres (a 30 m de la línea de nieve).
    CHECK(coat_snowy(0.5f, 10.0f, 300.0f) && !coat_snowy(0.1f, 10.0f, 300.0f) && coat_snowy(0.0f, 290.0f, 300.0f));
    // Cada capa, un RGB.
    for (int s = 0; s < SPECIES_COUNT; s++) {
        const Coat *c = coat_base(s);
        for (int k = 0; c && k < COAT_LAYERS; k++) CHECK(c->rgb[k] <= 0xffffffu);
    }
}

// El dibujo de la liebre en una vuelta de su salto: lo que avanzo la simulacion (HOP_STRIDE * vuelta) mas lo corrido.
static float hop_drawn(float cycle, float speed, float secs) { return HOP_STRIDE * cycle + anim_hop_frame(cycle, speed, secs).ahead; }

static void test_hare_hops(void) {
    // Solo la liebre al paso salta; las demas marchas y los demas animales van parejos.
    CHECK(anim_hops(SPECIES_HARE, "caminar") && !anim_hops(SPECIES_HARE, "galopar") && !anim_hops(SPECIES_HARE, NULL));
    CHECK(!anim_hops(SPECIES_WOLF, "caminar") && !anim_hops(SPECIES_SHEEP, "caminar"));
    HopFrame none = anim_hop_frame(0.3f, 0.0f, 0.75f);
    CHECK(none.clip == 0.0f && none.ahead == 0.0f);
    none = anim_hop_frame(0.3f, 1.0f, 0.0f);
    CHECK(none.clip == 0.0f && none.ahead == 0.0f);
    const float secs = 0.75f; // lo que dura su caminar (tools/modelos/rigs.py, LIEBRE_CLIPS)
    for (int k = 0; k < 3; k++) {
        float speed = (float[]){ 0.3f, 0.8f, 1.4f }[k];
        // Sentada, el primer cuadro y el cuerpo quieto aunque la simulacion avance.
        CHECK(anim_hop_frame(0.05f, speed, secs).clip == 0.0f);
        CHECK(fabsf(hop_drawn(0.05f, speed, secs) - hop_drawn(0.15f, speed, secs)) < 1e-4f);
        // En la vuelta, el cuerpo avanza un salto entero, y sin saltos al pasar de una vuelta a la otra.
        CHECK(fabsf(hop_drawn(0.99999f, speed, secs) - hop_drawn(0.0f, speed, secs) - HOP_STRIDE) < 1e-3f);
        CHECK(fabsf(anim_hop_frame(0.99999f, speed, secs).ahead - anim_hop_frame(0.0f, speed, secs).ahead) < 1e-3f);
        // El salto, del empuje (HOP_FROM) a la caida (HOP_TO), dura lo mismo a cualquier velocidad: despacio, se queda
        // mas tiempo sentada. Y el dibujo nunca retrocede.
        float start = -1.0f, last = hop_drawn(0.0f, speed, secs), mean = 0.0f;
        bool forward = true;
        for (int i = 0; i < 1000; i++) {
            float c = (float)i / 1000.0f;
            HopFrame f = anim_hop_frame(c, speed, secs);
            if (start < 0.0f && f.clip > 0.0f) start = c;
            CHECK(f.clip == 0.0f || (f.clip >= HOP_FROM - 1e-5f && f.clip <= HOP_TO + 1e-5f));
            float d = hop_drawn(c, speed, secs);
            forward &= d >= last - 1e-5f;
            last = d, mean += f.ahead / 1000.0f;
        }
        CHECK(forward);
        CHECK(start > 0.0f && fabsf((1.0f - start) * HOP_STRIDE / speed - (HOP_TO - HOP_FROM) * secs) < 0.01f);
        // En promedio, el dibujo va donde la simulacion (los golpes la alcanzan donde se la ve).
        CHECK(fabsf(mean) < 0.01f);
    }
    // Deprisa no le alcanza el tiempo para sentarse: salta sin parar.
    CHECK(anim_hop_frame(0.0f, 3.0f, secs).clip == HOP_FROM);
}

// La gente (src/sim/gente.c): el reparto de las 67 mallas que decidio el usuario el 29/11.
static void test_gente(void) {
    // Las marcas de la ficha.
    CHECK(gente_malla(0).solo == 0 && gente_malla(68).leyenda == LEYENDA_NO && !gente_malla(68).mujer);
    CHECK(gente_malla(18).solo == ((1u << GENTE_BANDIDO) | (1u << GENTE_ASESINO)));
    CHECK(gente_malla(21).regiones && !(gente_malla(21).regiones & (1u << REGION_DESERT)));
    CHECK(gente_malla(23).solo == (1u << GENTE_COMERCIANTE) && gente_malla(30).regiones == (1u << REGION_DESERT));
    CHECK(gente_malla(42).regiones == (1u << REGION_HIGHLAND));
    CHECK(gente_malla(61).leyenda == LEYENDA_LOBO && gente_malla(66).leyenda == LEYENDA_OSO);
    CHECK(gente_malla(38).mujer && !gente_malla(1).mujer && gente_malla(49).guerrero && gente_malla(64).guerrero);
    CHECK(!gente_malla(10).guerrero && !gente_malla(10).solo && !gente_malla(10).regiones);
    int usadas[GENTE_MALLAS + 1] = { 0 };
    int propias = 0, bandidos = 0;
    for (uint32_t id = 1; id <= 600; id++) {
        for (int r = 0; r < GENTE_ROL_COUNT; r++) {
            for (int g = 0; g < REGION_COUNT; g++) {
                for (int s = 0; s < 4; s++) {
                    bool mujer = s & 1, nino = (s & 2) != 0;
                    GenteCuerpo c = gente_cuerpo(id, (GenteRol)r, (Region)g, mujer, nino);
                    GenteCuerpo otra = gente_cuerpo(id, (GenteRol)r, (Region)g, mujer, nino);
                    CHECK(c.numero >= 1 && c.numero <= GENTE_MALLAS && c.numero == otra.numero);
                    if (c.numero < 1 || c.numero > GENTE_MALLAS) continue;
                    GenteMalla m = gente_malla(c.numero);
                    usadas[c.numero]++;
                    // Las legendarias, nunca; las de un papel, solo en el suyo; las de una region, solo en ella.
                    CHECK(m.leyenda == LEYENDA_NO);
                    CHECK(!m.solo || (m.solo & (1u << r)));
                    CHECK(!m.regiones || (m.regiones & (1u << g)));
                    // Donde hay ropa de la region, los hombres llevan esa (o la propia de su papel).
                    if ((g == REGION_DESERT || g == REGION_HIGHLAND) && !mujer) CHECK(m.solo || m.regiones == (1u << g));
                    // Los bandidos del desierto, solo la del desierto, sean hombres o mujeres.
                    if (r == GENTE_BANDIDO && g == REGION_DESERT) CHECK(c.numero >= 26 && c.numero <= 36);
                    // En la estepa, cada uno con las de su sexo.
                    if (g == REGION_STEPPE) CHECK(m.mujer == mujer);
                    // Los niños, mas chicos y sin las de guerreros ni las de bandidos; los demas, a su medida.
                    CHECK(nino ? (c.escala == GENTE_NINO_ESCALA && !m.guerrero && !(c.numero >= 18 && c.numero <= 21))
                               : c.escala == 1.0f);
                    if (r == GENTE_BANDIDO && g == REGION_STEPPE && !mujer && !nino) {
                        bandidos++;
                        propias += c.numero >= 18 && c.numero <= 21;
                    }
                }
            }
        }
    }
    // Todas las mallas comunes salen alguna vez; las legendarias, nunca en el reparto.
    for (int n = 1; n <= GENTE_MALLAS; n++) CHECK(n >= 60 ? usadas[n] == 0 : usadas[n] > 0);
    // Los bandidos fuera del desierto llevan sus mallas propias la mitad de las veces, y las generales la otra mitad.
    CHECK(bandidos == 600 && abs(propias - bandidos / 2) < bandidos / 10);
    // Un papel o una region que no existen: ninguna malla.
    CHECK(gente_cuerpo(5, GENTE_ROL_COUNT, REGION_STEPPE, false, false).numero == 0);
    CHECK(gente_cuerpo(5, GENTE_TRIBU, REGION_COUNT, false, false).numero == 0);

    // Los colores: siempre los mismos, un RGB por capa, dos ropas distintas; algunos con los de su imagen.
    int originales = 0;
    for (uint32_t id = 1; id <= 2000; id++) {
        unsigned a[GENTE_CAPAS], b[GENTE_CAPAS];
        bool pa = gente_colores(id, GENTE_CIUDADANO, REGION_STEPPE, a), pb = gente_colores(id, GENTE_CIUDADANO, REGION_STEPPE, b);
        CHECK(pa == pb && !memcmp(a, b, sizeof a));
        for (int k = 0; k < GENTE_CAPAS; k++) CHECK(a[k] <= 0xffffffu);
        CHECK(a[CAPA_ROPA1] != a[CAPA_ROPA2]);
        originales += !pa;
        // El turbante de los bandidos del desierto: negro o rojo, y siempre pintado.
        unsigned t[GENTE_CAPAS];
        CHECK(gente_colores(id, GENTE_BANDIDO, REGION_DESERT, t));
        CHECK(t[CAPA_TOCADO] == 0x1f1c1au || t[CAPA_TOCADO] == 0x8e1f16u);
        // La ropa de los bandidos, apagada: lana cruda, ocre o negro.
        gente_colores(id, GENTE_BANDIDO, REGION_STEPPE, t);
        CHECK(t[CAPA_ROPA1] == 0xd8cbadu || t[CAPA_ROPA1] == 0xb27b2bu || t[CAPA_ROPA1] == 0x2b2723u);
    }
    CHECK(fabsf((float)originales / 2000.0f - GENTE_ORIGINAL) < 0.04f);

    // Los legendarios: raros, por celda, siempre los mismos; ninguno en el desierto y los de oso, no en la estepa.
    int hay = 0, lobos = 0, osos = 0, actitudes[3] = { 0 };
    for (int cx = -100; cx < 100; cx++) {
        for (int cz = -100; cz < 100; cz++) {
            GenteLegendario l = gente_legendario(1234u, cx, cz, REGION_FOREST);
            GenteLegendario l2 = gente_legendario(1234u, cx, cz, REGION_FOREST);
            CHECK(l.hay == l2.hay && l.numero == l2.numero && l.id == l2.id && l.x == l2.x);
            CHECK(!gente_legendario(1234u, cx, cz, REGION_DESERT).hay);
            GenteLegendario e = gente_legendario(1234u, cx, cz, REGION_STEPPE);
            CHECK(!e.hay || (e.numero >= 60 && e.numero <= 63));
            if (!l.hay) continue;
            hay++;
            lobos += l.numero >= 60 && l.numero <= 63;
            osos += l.numero >= 64 && l.numero <= 67;
            actitudes[l.actitud]++;
            float lado = GENTE_LEYENDA_CELDA;
            CHECK(l.x >= ((float)cx + 0.25f) * lado - 0.01f && l.x <= ((float)cx + 0.75f) * lado + 0.01f);
            CHECK(l.z >= ((float)cz + 0.25f) * lado - 0.01f && l.z <= ((float)cz + 0.75f) * lado + 0.01f);
            CHECK(gente_malla(l.numero).leyenda != LEYENDA_NO);
        }
    }
    CHECK(fabsf((float)hay / 40000.0f - GENTE_LEYENDA_CHANCE) < 0.01f);
    CHECK(lobos > hay / 3 && osos > hay / 3 && lobos + osos == hay);
    CHECK(actitudes[ACTITUD_HOSTIL] > 0 && actitudes[ACTITUD_NEUTRAL] > 0 && actitudes[ACTITUD_AMIGO] > 0);
    // Otra semilla, otros legendarios.
    int iguales = 0;
    for (int cx = 0; cx < 200; cx++) iguales += gente_legendario(1234u, cx, 7, REGION_FOREST).hay == gente_legendario(99u, cx, 7, REGION_FOREST).hay;
    CHECK(iguales < 200);
    // Vencidos: algunos prefieren morir; siempre lo mismo para la misma persona.
    int mueren = 0;
    for (uint32_t id = 1; id <= 10000; id++) {
        CHECK(gente_prefiere_morir(id) == gente_prefiere_morir(id));
        mueren += gente_prefiere_morir(id);
    }
    CHECK(fabsf((float)mueren / 10000.0f - GENTE_PREFIERE_MORIR) < 0.03f);
    // Las capas de la textura (src/sim/gente_capas.inc): una fila por malla, cada color 0xRRGGBB o GENTE_SIN_CAPA.
    CHECK(gente_base(0) == NULL && gente_base(GENTE_MALLAS + 1) == NULL && gente_base(1) != NULL);
    int armadas = 0;
    for (int n = 1; n <= GENTE_MALLAS; n++) {
        const unsigned *b = gente_base(n);
        int capas = 0;
        for (int c = 0; c < GENTE_CAPAS; c++) {
            CHECK(b[c] == GENTE_SIN_CAPA || b[c] <= 0xffffffu);
            capas += b[c] != GENTE_SIN_CAPA;
        }
        armadas += capas > 0;
        if (capas) CHECK(capas >= 3); // una persona armada lleva al menos piel o pelo, y ropa
    }
    CHECK(armadas == GENTE_MALLAS); // las 67, armadas (tools/modelos/personajes.py armar)
    // Los papeles de la tropa y de los enemigos.
    CHECK(gente_rol_oficio(ROLE_GUARD) == GENTE_GUERRERO && gente_rol_oficio(ROLE_LIEUTENANT) == GENTE_GUERRERO);
    CHECK(gente_rol_oficio(ROLE_SOLDIER) == GENTE_GUERRERO && gente_rol_oficio(ROLE_COOK) == GENTE_TRIBU);
    CHECK(gente_rol_oficio(ROLE_NONE) == GENTE_TRIBU && gente_rol_oficio(ROLE_HERDER) == GENTE_TRIBU);
    CHECK(gente_rol_enemigo(ENEMY_BANDIT) == GENTE_BANDIDO && gente_rol_enemigo(ENEMY_HORSE_ARCHER) == GENTE_BANDIDO);
    CHECK(gente_rol_enemigo(ENEMY_FANATIC) == GENTE_CULTO && gente_rol_enemigo(ENEMY_CAPTOR) == GENTE_CULTO);
    CHECK(gente_rol_enemigo(ENEMY_SOLDIER) == GENTE_SOLDADO && gente_rol_enemigo(ENEMY_CROSSBOWMAN) == GENTE_SOLDADO);
}

static void test_gente_remero(void) {
    // El remero de las naves (#68, del PR #207): un hombre del cuerpo comun, fuera del reparto y de los legendarios.
    CHECK(GENTE_REMERO == GENTE_MALLAS);
    GenteMalla r = gente_malla(GENTE_REMERO);
    CHECK(r.remero && !r.mujer && !r.guerrero && !r.solo && !r.regiones && r.leyenda == LEYENDA_NO);
    for (int n = 1; n < GENTE_REMERO; n++) CHECK(!gente_malla(n).remero);
    CHECK(gente_malla(64).leyenda == LEYENDA_OSO && gente_malla(67).leyenda == LEYENDA_OSO);
    // Nunca sale en el reparto: ningun papel, region, sexo ni edad lo lleva.
    int remeros = 0;
    for (uint32_t id = 1; id <= 300; id++)
        for (int rol = 0; rol < GENTE_ROL_COUNT; rol++)
            for (int g = 0; g < REGION_COUNT; g++)
                for (int s = 0; s < 4; s++)
                    remeros += gente_cuerpo(id, (GenteRol)rol, (Region)g, s & 1, (s & 2) != 0).numero == GENTE_REMERO;
    CHECK(remeros == 0);
    // Armado (tools/modelos/personajes.py armar 68): su piel, su ropa y su cuero, para teñirlos.
    const unsigned *b = gente_base(GENTE_REMERO);
    CHECK(b && b[CAPA_PIEL] != GENTE_SIN_CAPA && b[CAPA_ROPA1] != GENTE_SIN_CAPA && b[CAPA_CUERO] != GENTE_SIN_CAPA);
    unsigned capas[GENTE_CAPAS];
    gente_colores(68u, GENTE_CIUDADANO, REGION_FJORD, capas);
    CHECK(capas[CAPA_ROPA1] != capas[CAPA_ROPA2]);
}

// Los guerreros legendarios del mundo (src/sim/gente.h, gente_leyendas): siempre los mismos, en seco, fuera del desierto,
// lejos del campamento, de los pueblos, de las tribus y entre si; y el gran guerrero que es cada uno al sumarse.
static void test_gente_leyendas_mundo(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 2024u };
    int total = 0, actitudes[3] = { 0 }, lobos = 0, osos = 0;
    for (int si = 0; si < 4; si++) {
        const World *w = world_for_seed(SEEDS[si]);
        GenteLegendario a[GENTE_LEYENDAS_MAX], b[GENTE_LEYENDAS_MAX];
        int n = gente_leyendas(w, a), m = gente_leyendas(w, b);
        CHECK(n == m && n >= 4 && n <= GENTE_LEYENDAS_MAX);
        total += n;
        for (int i = 0; i < n; i++) {
            const GenteLegendario *l = &a[i];
            CHECK(l->hay && l->x == b[i].x && l->z == b[i].z && l->id == b[i].id && l->numero == b[i].numero);
            CHECK(gente_malla(l->numero).leyenda != LEYENDA_NO && (unsigned)l->actitud <= ACTITUD_AMIGO);
            CHECK(world_region(w, l->x, l->z) != REGION_DESERT);
            CHECK(world_footprint_dry(w, l->x, l->z, 4.0f, false) && world_edge_distance(w, l->x, l->z) >= 150.0f);
            CHECK(world_height(w, l->x, l->z) <= w->camp_height + WORLD_SNOW_FREE);
            CHECK(hypotf(l->x, l->z) >= GENTE_LEYENDA_CAMPAMENTO);
            for (int j = 0; j < i; j++) CHECK(hypotf(l->x - a[j].x, l->z - a[j].z) >= GENTE_LEYENDA_LEJOS);
            for (int k = 0; k < w->settlement_count; k++) CHECK(hypotf(l->x - w->settlements[k].x, l->z - w->settlements[k].z) >= 300.0f);
            for (int k = 0; k < w->tribe_count; k++) CHECK(hypotf(l->x - w->tribes[k].x, l->z - w->tribes[k].z) >= 150.0f);
            // Cada uno con su nombre y su piel (de cada piel hay menos que nombres de hombre).
            Champion c, o;
            gente_leyenda_campeon(l, &c);
            for (int j = 0; j < i; j++) {
                gente_leyenda_campeon(&a[j], &o);
                CHECK(strcmp(c.name, o.name) || strcmp(c.epithet, o.epithet));
            }
            actitudes[l->actitud]++;
            lobos += gente_malla(l->numero).leyenda == LEYENDA_LOBO;
            osos += gente_malla(l->numero).leyenda == LEYENDA_OSO;
        }
    }
    CHECK(total >= 24 && lobos > 0 && osos > 0);
    CHECK(actitudes[ACTITUD_HOSTIL] > 0 && actitudes[ACTITUD_NEUTRAL] > 0 && actitudes[ACTITUD_AMIGO] > 0);
    // El enemigo que es el hostil o el neutral: mas vida y golpe que un infante pesado, no huye, y es de los guerreros.
    const EnemyDef *d = enemy_def(ENEMY_LEGEND);
    CHECK(d->hp > enemy_def(ENEMY_HEAVY_INFANTRY)->hp && d->damage > enemy_def(ENEMY_HEAVY_INFANTRY)->damage && d->flee_at == 0.0f);
    CHECK(d->weapon && !d->ranged && !d->mounted && gente_rol_enemigo(ENEMY_LEGEND) == GENTE_GUERRERO);
    // Al sumarse: siempre el mismo gran guerrero para el mismo legendario, de talla comun, fuerte o de aguante, con el
    // sobrenombre de su piel y su malla.
    for (uint32_t id = 1; id <= 400; id++) {
        GenteLegendario l = { .hay = true, .numero = 60 + (int)(id % 8u), .id = id * 2654435761u };
        Champion c1, c2;
        gente_leyenda_campeon(&l, &c1);
        gente_leyenda_campeon(&l, &c2);
        CHECK(!strcmp(c1.name, c2.name) && c1.gifts == c2.gifts && c1.origin == c2.origin && c1.stats.strength == c2.stats.strength);
        CHECK(c1.name[0] && !(c1.gifts & GIFT_TALL) && c1.stats.size == 1.0f && (c1.gifts & (GIFT_STRONG | GIFT_ENDURING)));
        CHECK(c1.persona == l.numero && !troop_name_is_woman(c1.name) && !gente_malla(l.numero).mujer);
        CHECK(!strcmp(c1.epithet, l.numero >= 64 ? "Piel de Oso" : "Piel de Lobo"));
    }
}

static void test_mounted_archery_and_lance(void) {
    // Quieto y hacia delante, a caballo se tira como a pie (la punteria aparte).
    CHECK(fabsf(mounted_shot_spread(0.0f, 0.0f, 0.0f, 0.0f) - 1.0f) < 1e-5f);
    CHECK(fabsf(mounted_shot_spread(0.0f, 0.0f, 0.0f, 1.0f) - 0.4f) < 1e-5f);
    // La carrera abre el tiro; al galope tendido, mucho mas.
    CHECK(mounted_shot_spread(3.0f, 0.0f, 0.0f, 0.0f) > 1.2f);
    CHECK(mounted_shot_spread(9.0f, 0.0f, 0.0f, 0.0f) > mounted_shot_spread(3.0f, 0.0f, 0.0f, 0.0f) + 0.5f);
    // Hacia atras (el disparo parto) se abre mas que hacia delante o de costado, a la misma velocidad.
    float fwd = mounted_shot_spread(8.0f, 0.2f, 0.0f, 0.0f), side = mounted_shot_spread(8.0f, 1.5f, 0.0f, 0.0f);
    float back = mounted_shot_spread(8.0f, 3.1f, 0.0f, 0.0f), back2 = mounted_shot_spread(8.0f, -3.0f, 0.0f, 0.0f);
    CHECK(fabsf(fwd - side) < 1e-5f && back > fwd * 1.3f && fabsf(back - back2) < 1e-5f);
    // La monta lo corrige (mas al galope que quieto), y la punteria tambien.
    CHECK(mounted_shot_spread(8.0f, 3.1f, 1.0f, 0.0f) < back * 0.6f);
    CHECK(mounted_shot_spread(8.0f, 3.1f, 0.0f, 1.0f) < back);
    CHECK(shot_is_parthian(8.0f, 3.0f) && shot_is_parthian(7.0f, -2.2f) && !shot_is_parthian(8.0f, 0.5f) && !shot_is_parthian(3.0f, 3.0f));
    // La lanza en ristre: sin velocidad no hay carga; al galope pesa mas cuanto mas rapido.
    CHECK(lance_charge_damage(20.0f, 4.0f) == 0.0f && lance_charge_knock(4.0f, false) == 0.0f);
    CHECK(lance_charge_damage(20.0f, 6.0f) > 20.0f && lance_charge_damage(20.0f, 9.0f) > lance_charge_damage(20.0f, 6.0f));
    CHECK(lance_charge_damage(20.0f, 30.0f) <= 50.0f + 1e-4f); // hasta x2,5
    CHECK(lance_charge_knock(9.0f, false) > lance_charge_knock(6.0f, false) && lance_charge_knock(9.0f, false) <= 0.95f);
    CHECK(lance_charge_knock(9.0f, true) < 0.4f * lance_charge_knock(9.0f, false)); // un escudo que la para
}

static void test_mount_stamina(void) {
    // El galope gasta el aguante (unos 45 s); el paso y el descanso lo devuelven.
    float s = 1.0f;
    for (int i = 0; i < 300; i++) s = mount_stamina_step(s, true, true, 0.0f, 0.0f, 0.0f, 0.1f);
    CHECK(s > 0.2f && s < 0.4f); // 30 s al galope
    float g = s;
    for (int i = 0; i < 300; i++) g = mount_stamina_step(g, true, true, 0.0f, 0.0f, 0.0f, 0.1f);
    CHECK(g == 0.0f && mount_winded(g, false));
    float rest = mount_stamina_step(0.0f, false, false, 0.0f, 0.0f, 0.0f, 10.0f), walk = mount_stamina_step(0.0f, false, true, 0.0f, 0.0f, 0.0f, 10.0f);
    CHECK(rest > walk && walk > 0.0f);
    // Agotado, no galopa hasta recobrarse; despues si.
    CHECK(mount_winded(0.2f, true) && !mount_winded(0.2f, false) && !mount_winded(MOUNT_RECOVER + 0.01f, true));
    // Con hambre o sed se cansa antes y se repone peor; el aguante heredado lo ayuda.
    float fed = mount_stamina_step(1.0f, true, true, 0.2f, 0.2f, 0.0f, 10.0f), starved = mount_stamina_step(1.0f, true, true, 1.5f, 1.5f, 0.0f, 10.0f);
    CHECK(starved < fed);
    CHECK(mount_stamina_step(0.0f, false, false, 1.5f, 0.0f, 0.0f, 5.0f) < mount_stamina_step(0.0f, false, false, 0.0f, 0.0f, 0.0f, 5.0f));
    CHECK(mount_stamina_step(1.0f, true, true, 0.0f, 0.0f, 0.2f, 10.0f) > fed && mount_stamina_step(1.0f, true, true, 0.0f, 0.0f, -0.2f, 10.0f) < fed);
    // Lo heredado lo hace mas rapido; con hambre o sed corre menos.
    CHECK(mount_speed_scale(0.0f, 0.0f, 0.0f) == 1.0f && mount_speed_scale(0.2f, 0.0f, 0.0f) > 1.19f);
    CHECK(mount_speed_scale(0.0f, 1.5f, 0.0f) < 1.0f && mount_speed_scale(0.0f, 1.5f, 1.5f) < mount_speed_scale(0.0f, 1.5f, 0.0f));
}

static void test_horse_archer_harass(void) {
    float gx, gz, d0, d1;
    bool retreat = false;
    // En la orbita: va de costado, sin acercarse ni alejarse mucho.
    horse_archer_goal(HA_ORBIT, 0.0f, 0.0f, 0.0f, 1.0f, &retreat, &gx, &gz);
    d1 = sqrtf(gx * gx + gz * gz);
    CHECK(!retreat && fabsf(d1 - HA_ORBIT) < 3.0f && fabsf(gz) > 5.0f);
    // El sentido del giro cambia de lado.
    float gx2, gz2;
    horse_archer_goal(HA_ORBIT, 0.0f, 0.0f, 0.0f, -1.0f, &retreat, &gx2, &gz2);
    CHECK(gz * gz2 < 0.0f);
    // Lejos, se acerca (en espiral).
    horse_archer_goal(70.0f, 0.0f, 0.0f, 0.0f, 1.0f, &retreat, &gx, &gz);
    CHECK(!retreat && sqrtf(gx * gx + gz * gz) < 70.0f - 3.0f);
    // Si el blanco se le acerca, se aleja al galope; sigue alejandose hasta HA_FAR y vuelve.
    retreat = false;
    horse_archer_goal(8.0f, 0.0f, 0.0f, 0.0f, 1.0f, &retreat, &gx, &gz);
    CHECK(retreat && gx > 8.0f + 5.0f);
    d0 = 30.0f;
    horse_archer_goal(d0, 0.0f, 0.0f, 0.0f, 1.0f, &retreat, &gx, &gz);
    CHECK(retreat && gx > d0);
    horse_archer_goal(HA_FAR + 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, &retreat, &gx, &gz);
    CHECK(!retreat && sqrtf(gx * gx + gz * gz) < HA_FAR + 1.0f);
}

static void test_breeding_and_foals(void) {
    // Quien se cria: monturas y ganado, no la mula ni el elefante, ni las fieras.
    CHECK(species_breeds(SPECIES_HORSE) && species_breeds(SPECIES_GOAT) && species_breeds(SPECIES_CAMEL));
    CHECK(!species_breeds(SPECIES_MULE) && !species_breeds(SPECIES_ELEPHANT) && !species_breeds(SPECIES_WOLF) && !species_breeds(SPECIES_DEER));
    // Al nacer en el mundo, cada animal tiene sexo y rasgos (+-10 %), siempre los mismos en el mismo sitio.
    Animal a, b;
    int males = 0;
    for (int i = 0; i < 40; i++) {
        animal_init(&a, SPECIES_HORSE, (float)i * 3.1f, 5.0f);
        animal_init(&b, SPECIES_HORSE, (float)i * 3.1f, 5.0f);
        CHECK(a.sex == b.sex && a.pace == b.pace && a.grit == b.grit && (a.sex == SEX_MALE || a.sex == SEX_FEMALE));
        CHECK(fabsf(a.pace) <= 0.1f + 1e-5f && fabsf(a.grit) <= 0.1f + 1e-5f && animal_adult(&a));
        males += a.sex == SEX_MALE;
    }
    CHECK(males > 8 && males < 32);
    // Una yegua y un semental de la tribu, bien comidos: puede quedar preñada.
    Animal herd[4];
    animal_init(&herd[0], SPECIES_HORSE, 0.0f, 0.0f);
    animal_init(&herd[1], SPECIES_HORSE, 2.0f, 0.0f);
    herd[0].state = herd[1].state = ANIMAL_TAMED;
    herd[0].sex = SEX_FEMALE, herd[1].sex = SEX_MALE;
    herd[0].pace = 0.20f, herd[0].grit = 0.10f;
    herd[1].pace = 0.24f, herd[1].grit = 0.20f;
    herd[0].hunger = herd[1].hunger = 0.1f;
    CHECK(animal_can_conceive(&herd[0], &herd[1]) && !animal_can_conceive(&herd[1], &herd[0]));
    herd[0].hunger = 1.2f;
    CHECK(!animal_can_conceive(&herd[0], &herd[1])); // con hambre, no
    herd[0].hunger = 0.1f;
    // Con una mula (otra especie), un potro o un salvaje, no.
    animal_init(&herd[2], SPECIES_MULE, 1.0f, 1.0f);
    herd[2].state = ANIMAL_TAMED, herd[2].sex = SEX_MALE;
    CHECK(!animal_can_conceive(&herd[0], &herd[2]));
    herd[1].foal = 2.0f;
    CHECK(!animal_can_conceive(&herd[0], &herd[1]));
    herd[1].foal = 0.0f;
    herd[1].state = ANIMAL_WILD;
    CHECK(!animal_can_conceive(&herd[0], &herd[1]));
    herd[1].state = ANIMAL_SADDLED; // ensillado sigue siendo de la tribu
    CHECK(animal_can_conceive(&herd[0], &herd[1]));
    // Un dia tras otro: queda preñada, a los GESTATION_DAYS pare un potro que hereda de los dos.
    Rng rng;
    rng_seed(&rng, 7u);
    int idx[3] = { 0, 1, 2 }, born = 0, days = 0;
    Animal births[2];
    while (!herd[0].pregnant && days < 60) herd_breed_day(herd, idx, 3, &rng, 1.0f, births, 2), days++;
    CHECK(herd[0].pregnant == GESTATION_DAYS && days == 1); // con chance 1: el primer dia
    for (int d = 0; d < (int)GESTATION_DAYS && !born; d++) born = herd_breed_day(herd, idx, 3, &rng, 1.0f, births, 2);
    CHECK(born == 1 && herd[0].pregnant == 0.0f);
    const Animal *f = &births[0];
    CHECK(f->used && f->species == SPECIES_HORSE && f->state == ANIMAL_TAMED && f->foal == FOAL_DAYS && !animal_adult(f));
    CHECK(f->pace > 0.22f - TRAIT_NOISE - 1e-4f && f->pace < 0.22f + TRAIT_NOISE + 1e-4f); // el promedio, con algo de azar
    CHECK(f->grit > 0.15f - TRAIT_NOISE - 1e-4f && f->grit < 0.15f + TRAIT_NOISE + 1e-4f);
    CHECK(f->sex == SEX_MALE || f->sex == SEX_FEMALE);
    // El potro no se ensilla, no se monta y no da leche hasta crecer; el cuerpo es mas chico.
    Animal colt = *f;
    CHECK(!animal_saddle(&colt) && !animal_can_ride(&colt));
    BodyPose small, big;
    animal_body(&colt, &small);
    animal_body(&herd[0], &big);
    CHECK(small.seg[PART_THORAX].radius < big.seg[PART_THORAX].radius * 0.7f);
    herd[3] = colt;
    int idx4[4] = { 0, 1, 2, 3 };
    for (int d = 0; d < (int)FOAL_DAYS; d++) herd_breed_day(herd, idx4, 4, &rng, 0.0f, births, 2);
    CHECK(animal_adult(&herd[3]) && animal_saddle(&herd[3]) && animal_can_ride(&herd[3]));
    // Lo heredado nunca pasa de TRAIT_MAX, aunque los padres esten en el tope.
    herd[0].pace = herd[1].pace = TRAIT_MAX, herd[0].grit = herd[1].grit = -TRAIT_MAX;
    for (int i = 0; i < 50; i++) {
        float p, g;
        animal_foal_traits(&herd[0], &herd[1], &rng, &p, &g);
        CHECK(p <= TRAIT_MAX && p >= TRAIT_MAX - 2.0f * TRAIT_NOISE && g >= -TRAIT_MAX);
    }
    // Sin lugar para el potro, la madre espera (no se pierde).
    herd[0].pregnant = 1.0f;
    CHECK(herd_breed_day(herd, idx, 2, &rng, 0.0f, births, 0) == 0 && herd[0].pregnant > 0.0f);
    CHECK(herd_breed_day(herd, idx, 2, &rng, 0.0f, births, 1) == 1);
    // Una cabra (ganado) tambien; la cabrita no da leche.
    Animal goat;
    animal_init(&goat, SPECIES_GOAT, 0.0f, 0.0f);
    goat.foal = 1.0f;
    CHECK(animal_milk(&goat) == 0);
    goat.foal = 0.0f;
    CHECK(animal_milk(&goat) > 0);
}

static void test_camp_migration_and_pastures(void) {
    // Que se desarma: yurtas, tiendas y chozas de fieltro; las obras fijas quedan.
    CHECK(camp_load_kind("estructura.vivienda.yurta_comun") == LOAD_YURT && camp_load_kind("estructura.vivienda.yurta_jefe") == LOAD_CHIEF_YURT);
    CHECK(camp_load_kind("estructura.vivienda.tienda_ligera") == LOAD_TENT && camp_load_kind("estructura.vivienda.choza_fieltro") == LOAD_FELT_HUT);
    CHECK(camp_load_kind("estructura.vivienda.casa_adobe") < 0 && camp_load_kind("estructura.campamento.fogata") < 0 && camp_load_kind(NULL) < 0);
    for (int k = 0; k < LOAD_KINDS; k++) CHECK(camp_load_kind(camp_load_id(k)) == k);
    // Dos campamentos; el 0, con su gente y su acopio, migra.
    CampSite c[CAMPS_MAX];
    camps_init(c, CAMPS_MAX);
    int a = camp_found(c, CAMPS_MAX, 0.0f, 0.0f, 1), b = camp_found(c, CAMPS_MAX, 200.0f, 0.0f, 2);
    CHECK(a == 0 && b == 1);
    snprintf(c[a].name, CAMP_NAME_LEN, "Estelas");
    c[a].guardian = 7;
    stock_add(&c[a].stock, "utileria.material.troncos", 12);
    stock_add(&c[a].stock, "utileria.consumible.carne_seca", 9);
    Troop troop;
    troop_init(&troop, NULL);
    troop_recruit(&troop, "Batu", 0);
    troop_recruit(&troop, "Sorgan", 0);
    troop_recruit(&troop, "Altan", 0);
    for (int i = 0; i < troop.count; i++) troop.members[i].camp = a;
    int people = troop.count;
    CHECK(camp_migrate(&c[a]) && !camp_migrate(&c[a]) && c[a].migrating && c[a].moved);
    // En marcha no esta en ningun sitio: no abarca nada, no es el mas cercano y no estorba para fundar.
    CHECK(camp_at(c, CAMPS_MAX, 0.0f, 0.0f) == -1 && camp_nearest(c, CAMPS_MAX, 1.0f, 1.0f, NULL) == b);
    CHECK(camp_far_enough(c, CAMPS_MAX, 10.0f, 10.0f));
    // No se planta pegado a otro campamento.
    CHECK(!camp_settle(c, CAMPS_MAX, a, 230.0f, 10.0f) && c[a].migrating);
    // Lejos, si: el acopio, el nombre, el guardian y la gente siguen siendo los suyos.
    CHECK(camp_settle(c, CAMPS_MAX, a, -400.0f, 300.0f) && !c[a].migrating && c[a].moved);
    CHECK(c[a].x == -400.0f && c[a].z == 300.0f && camp_at(c, CAMPS_MAX, -395.0f, 305.0f) == a);
    CHECK(stock_count(&c[a].stock, "utileria.material.troncos") == 12 && stock_count(&c[a].stock, "utileria.consumible.carne_seca") == 9);
    CHECK(!strcmp(c[a].name, "Estelas") && c[a].guardian == 7);
    int still = 0;
    for (int i = 0; i < troop.count; i++) still += troop.members[i].camp == a;
    CHECK(still == people && people > 0);
    CHECK(!camp_settle(c, CAMPS_MAX, a, 900.0f, 900.0f)); // ya plantado: no se vuelve a plantar
    // Los pastos: el altiplano, lo mejor en verano y casi nada en invierno; el llano aguanta.
    CHECK(pasture_quality(REGION_HIGHLAND, SEASON_SUMMER) > pasture_quality(REGION_STEPPE, SEASON_SUMMER));
    CHECK(pasture_quality(REGION_HIGHLAND, SEASON_WINTER) < pasture_quality(REGION_STEPPE, SEASON_WINTER));
    CHECK(pasture_quality(REGION_DESERT, SEASON_SUMMER) < pasture_quality(REGION_DESERT, SEASON_WINTER));
    for (int r = 0; r < REGION_COUNT; r++)
        for (int s = 0; s < SEASON_COUNT; s++) CHECK(pasture_quality((Region)r, (Season)s) >= 0.0f && pasture_quality((Region)r, (Season)s) <= 1.2f);
    // Con pasto pobre el ganado pasa hambre; con buen pasto los pastores juntan mas forraje.
    CHECK(pasture_hunger(1.0f) == 0.0f && pasture_hunger(0.6f) == 0.0f && pasture_hunger(0.1f) > pasture_hunger(0.45f) && pasture_hunger(0.45f) > 0.0f);
    CHECK(pasture_forage(1.2f) == 2 && pasture_forage(0.9f) == 1 && pasture_forage(0.5f) == 0);
    // Lo que dice la ayuda: la estepa rinde en primavera y otoño, las montañas en verano y el
    // desierto en invierno; la estepa en invierno y el desierto en verano no alcanzan.
    CHECK(pasture_forage(pasture_quality(REGION_STEPPE, SEASON_SPRING)) > 0 && pasture_forage(pasture_quality(REGION_STEPPE, SEASON_AUTUMN)) > 0);
    CHECK(pasture_forage(pasture_quality(REGION_HIGHLAND, SEASON_SUMMER)) == 2);
    CHECK(pasture_hunger(pasture_quality(REGION_DESERT, SEASON_WINTER)) == 0.0f);
    CHECK(pasture_hunger(pasture_quality(REGION_STEPPE, SEASON_WINTER)) > 0.0f && pasture_hunger(pasture_quality(REGION_DESERT, SEASON_SUMMER)) > 0.0f);
    CHECK(pasture_hunger(pasture_quality(REGION_HIGHLAND, SEASON_WINTER)) > pasture_hunger(pasture_quality(REGION_STEPPE, SEASON_WINTER)));
    // En marcha, el ganado de la tribu sigue al jugador aunque pare, y desde mas lejos; sin marcha, se queda.
    FaunaHuman hu = { 0.0f, 0.0f, false, false, false, false, false };
    float dist_end[2];
    for (int caravan = 0; caravan < 2; caravan++) {
        Animal goat;
        animal_init(&goat, SPECIES_GOAT, 30.0f, 0.0f);
        goat.hunger = goat.thirst = 0.0f;
        Rng r;
        rng_seed(&r, 11u);
        FaunaCtx fc = { &hu, 1, 0.0f, 0.0f, false, 0.0f, 0.0f, false, NULL, NULL, true, caravan == 1, NULL, NULL, NULL, NULL, 0, false, NULL };
        for (int i = 0; i < 200; i++) fauna_update(&goat, 1, &fc, &r, 0.1f, NULL);
        dist_end[caravan] = sqrtf(goat.x * goat.x + goat.z * goat.z);
    }
    CHECK(dist_end[1] < 10.0f && dist_end[0] > 18.0f);
}

static void test_daily_work_by_trade(void) {
    Troop t;
    troop_init(&t, NULL);
    int hunter = troop_recruit(&t, "Jebe", 0), herder = troop_recruit(&t, "Temulun", 0), builder = troop_recruit(&t, "Boroqul", 0),
        cook = troop_recruit(&t, "Sorkan", 0), idle = troop_recruit(&t, "Muqali", 0);
    troop_assign_role(&t, hunter, ROLE_HUNTER);
    troop_assign_role(&t, herder, ROLE_HERDER);
    troop_assign_role(&t, builder, ROLE_BUILDER);
    troop_assign_role(&t, cook, ROLE_COOK);
    (void)idle;
    Stockpile s;
    stock_init(&s);
    stock_add(&s, "utileria.material.pieles", 4);
    stock_add(&s, "utileria.piel.cabra", 2);
    stock_add(&s, "utileria.material.troncos", 8);
    stock_add(&s, "utileria.material.grasa", 1);
    WorkReport r = economy_daily_work(&s, &t);
    // Cada uno, una tanda, exacta: el cazador curte, el pastor abatana, el constructor labra, el cocinero hace velas.
    CHECK(r.batches == 4);
    CHECK(stock_count(&s, "utileria.material.pieles") == 2 && stock_count(&s, "utileria.material.cuero") == 1);
    CHECK(stock_count(&s, "utileria.piel.cabra") == 0 && stock_count(&s, "utileria.material.fieltro") == 1);
    CHECK(stock_count(&s, "utileria.material.troncos") == 6 && stock_count(&s, "utileria.material.madera_labrada") == 1);
    CHECK(stock_count(&s, "utileria.material.grasa") == 0 && stock_count(&s, "utileria.objeto.vela") == 3);
    int velas = 0;
    for (int i = 0; i < r.n; i++) velas += !strcmp(r.made[i].id, "utileria.objeto.vela") ? r.made[i].count : 0;
    CHECK(velas == 3);
    // Al otro dia: la reserva no se toca (2 pieles y 6 troncos quedan); el cazador pasa a los huesos si hay.
    r = economy_daily_work(&s, &t);
    CHECK(r.batches == 0 && stock_count(&s, "utileria.material.pieles") == 2 && stock_count(&s, "utileria.material.troncos") == 6);
    stock_add(&s, "utileria.material.hueso", 2);
    stock_add(&s, "utileria.material.barro", 4);
    stock_add(&s, "utileria.consumible.forraje", 3);
    r = economy_daily_work(&s, &t);
    CHECK(r.batches == 2 && stock_count(&s, "utileria.material.puntas_hueso") == 4 && stock_count(&s, "utileria.material.hueso") == 1);
    CHECK(stock_count(&s, "utileria.material.adobe") == 2 && stock_count(&s, "utileria.material.barro") == 2 && stock_count(&s, "utileria.consumible.forraje") == 2);
    // Sin oficio no se procesa nada; los que no estan activos, tampoco.
    Troop none;
    troop_init(&none, NULL);
    troop_recruit(&none, "Nadie", 0);
    CHECK(economy_daily_work(&s, &none).batches == 0);
    // Las casas de adobe y de troncos labrados se gastan menos y dan techo.
    CHECK(structure_wear_scale("estructura.vivienda.casa_adobe") < structure_wear_scale("estructura.vivienda.cabana_troncos") &&
          structure_wear_scale("estructura.vivienda.cabana_troncos") < structure_wear_scale("estructura.campamento.refugio") &&
          structure_wear_scale("estructura.campamento.refugio") == 1.0f && structure_wear_scale("estructura.defensa.muro_piedra") < 1.0f);
    const char *homes[3] = { "estructura.vivienda.casa_adobe", "estructura.vivienda.cabana_troncos", "estructura.vivienda.choza_fieltro" };
    CHECK(camp_effects(homes, 3).shelters == 8);
}

// Fase 7: las armas de la estepa (src/sim/combat.h, melee.h, riding.h, stealth.h, economy.h).
static void test_steppe_weapons(void) {
    // Los rasgos de cada arma.
    WeaponStats sable = weapon_stats("arma.corta.sable"), steel = weapon_stats("arma.corta.sable_acero");
    WeaponStats pick = weapon_stats("arma.corta.sagaris"), hammer = weapon_stats("arma.corta.sagaris_martillo");
    WeaponStats mace = weapon_stats("arma.corta.maza"), ring = weapon_stats("arma.corta.daga_anillo");
    WeaponStats light = weapon_stats("arma.larga.lanza"), heavy = weapon_stats("arma.larga.lanza_pesada");
    WeaponStats aki = weapon_stats("arma.corta.akinakes"), axe = weapon_stats("arma.corta.hacha_mano");
    CHECK(sable.clean_cut && steel.clean_cut && steel.damage > sable.damage && !axe.clean_cut);
    CHECK(pick.pierce && !pick.stun && hammer.stun && !hammer.pierce && hammer.wound == WOUND_BRUISE);
    CHECK(weapon_can_hook("arma.corta.sagaris") && weapon_can_hook("arma.corta.sagaris_martillo"));
    CHECK(melee_parry_kind("arma.corta.sagaris") == PARRY_HOOK && melee_parry_kind("arma.corta.daga_anillo") == PARRY_GRAPPLE);
    CHECK(mace.crush && weapon_stats("arma.especial.maza_tigre").crush && !sable.crush);
    CHECK(ring.ring && !weapon_stats("arma.corta.daga").ring && weapon_is_short("arma.corta.daga_anillo"));
    CHECK(heavy.spear && heavy.mounted_only && heavy.reach > light.reach + 0.8f && heavy.damage > light.damage && !light.mounted_only);
    CHECK(weapon_is_short("arma.corta.akinakes") && aki.damage > weapon_stats("arma.corta.daga").damage && aki.damage < sable.damage);
    CHECK(weapon_is_long("arma.larga.lanza_pesada"));

    // A caballo: el sable aprovecha la carrera entera y no se traba; las demas, la mitad, y se traban.
    CHECK(fabsf(weapon_mounted_scale("arma.corta.sable", 0.0f) - 1.0f) < 1e-5f);
    CHECK(weapon_mounted_scale("arma.corta.sable", 8.0f) > mounted_momentum(8.0f));
    CHECK(fabsf(weapon_mounted_scale("arma.larga.lanza", 8.0f) - mounted_momentum(8.0f)) < 1e-5f);
    CHECK(weapon_mounted_scale("arma.corta.hacha_mano", 8.0f) < mounted_momentum(8.0f) && weapon_mounted_scale("arma.corta.hacha_mano", 8.0f) > 1.0f);
    CHECK(weapon_snag_chance("arma.corta.sable", 9.0f) == 0.0f && weapon_snag_chance("arma.larga.lanza_pesada", 9.0f) == 0.0f);
    CHECK(weapon_snag_chance("arma.corta.hacha_mano", 9.0f) > 0.2f && weapon_snag_chance("arma.corta.hacha_mano", 2.0f) == 0.0f);
    CHECK(weapon_snag_chance("arma.corta.maza", 9.0f) > 0.0f && weapon_snag_chance("arma.corta.maza", 9.0f) < weapon_snag_chance("arma.corta.hacha_mano", 9.0f));
    CHECK(weapon_snag_chance("", 9.0f) == 0.0f && weapon_snag_chance("arma.distancia.arco_simple", 9.0f) == 0.0f);

    // El arco compuesto reflejo a caballo no tiene penalizacion; el simple, la de siempre; el largo, mas.
    const RangedDef *simple = ranged_def("arma.distancia.arco_simple"), *reflex = ranged_def("arma.distancia.arco_compuesto");
    const RangedDef *longbow = ranged_def("arma.distancia.arco_largo");
    CHECK(simple && reflex && longbow && reflex->saddle == 0.0f && simple->saddle == 1.0f && longbow->saddle > 1.0f);
    CHECK(reflex->power > simple->power && reflex->spread < simple->spread);
    float afoot = mounted_bow_spread(0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    CHECK(fabsf(mounted_bow_spread(9.0f, 0.0f, 0.0f, 0.0f, reflex->saddle) - afoot) < 1e-5f);
    CHECK(fabsf(mounted_bow_spread(9.0f, 3.0f, 0.0f, 0.0f, reflex->saddle) - afoot) < 1e-5f); // el disparo parto, tambien
    CHECK(fabsf(mounted_bow_spread(9.0f, 3.0f, 0.3f, 0.5f, 1.0f) - mounted_shot_spread(9.0f, 3.0f, 0.3f, 0.5f)) < 1e-5f);
    CHECK(mounted_bow_spread(9.0f, 0.0f, 0.0f, 0.0f, longbow->saddle) > mounted_bow_spread(9.0f, 0.0f, 0.0f, 0.0f, simple->saddle));

    // La lanza pesada derriba mas que la ligera, y el escudo la frena menos.
    CHECK(heavy_lance_knock(4.0f, false) == 0.0f && heavy_lance_knock(7.0f, false) > lance_charge_knock(7.0f, false));
    CHECK(heavy_lance_knock(7.0f, true) > lance_charge_knock(7.0f, true) && heavy_lance_knock(12.0f, false) <= 0.98f);
    CHECK(HEAVY_LANCE_BREAK >= 1 && HEAVY_LANCE_DEPTH > 2.0f);

    // Contra la armadura: el pico entra como una punta (la coraza de hierro para menos); la maza,
    // en la cabeza, pasa la mitad de lo que pararia el casco.
    Rng r1, r2;
    rng_seed(&r1, 7), rng_seed(&r2, 7);
    float cut_abs = 0.0f, pick_abs = 0.0f;
    for (int i = 0; i < 200; i++) {
        Armor a1, a2;
        Health h1, h2;
        memset(&a1, 0, sizeof(a1)), memset(&a2, 0, sizeof(a2));
        armor_equip(&a1, "armadura.torso.escamas_hierro"), armor_equip(&a2, "armadura.torso.escamas_hierro");
        health_init(&h1, 100.0f), health_init(&h2, 100.0f);
        float ab1 = 0.0f, ab2 = 0.0f;
        combat_apply_strike(&h1, &a1, &r1, 20.0f, WOUND_CUT, PART_THORAX, false, false, &ab1, NULL);
        combat_apply_strike(&h2, &a2, &r2, 20.0f, WOUND_CUT, PART_THORAX, true, false, &ab2, NULL);
        cut_abs += ab1, pick_abs += ab2;
    }
    CHECK(pick_abs > 0.0f && pick_abs < cut_abs * 0.85f);
    rng_seed(&r1, 9), rng_seed(&r2, 9);
    float plain_abs = 0.0f, crush_abs = 0.0f;
    for (int i = 0; i < 200; i++) {
        Armor a1, a2;
        Health h1, h2;
        memset(&a1, 0, sizeof(a1)), memset(&a2, 0, sizeof(a2));
        armor_equip(&a1, "armadura.casco.bronce"), armor_equip(&a2, "armadura.casco.bronce");
        health_init(&h1, 100.0f), health_init(&h2, 100.0f);
        float ab1 = 0.0f, ab2 = 0.0f;
        combat_apply_strike(&h1, &a1, &r1, 20.0f, WOUND_BRUISE, PART_HEAD, false, false, &ab1, NULL);
        combat_apply_strike(&h2, &a2, &r2, 20.0f, WOUND_BRUISE, PART_HEAD, false, true, &ab2, NULL);
        plain_abs += ab1, crush_abs += ab2;
    }
    CHECK(crush_abs > 0.0f && fabsf(crush_abs - plain_abs * 0.5f) < plain_abs * 0.01f);

    // En el golpe: la maza tumba mas que el sable; el martillo, si entra, aturde.
    Fighter att = { .armed = true, .facing = 1.0f, .strength = 1.0f, .health = 1.0f };
    Fighter def = { .armed = true, .facing = 1.0f, .strength = 1.0f, .health = 1.0f };
    Rng rm;
    rng_seed(&rm, 11);
    int knock_mace = 0, knock_sable = 0, dazed = 0;
    for (int i = 0; i < 2000; i++) {
        knock_mace += melee_resolve(MOVE_LIGHT, &att, &def, "arma.corta.maza", 1, &rm).knocked_down;
        knock_sable += melee_resolve(MOVE_LIGHT, &att, &def, "arma.corta.sable", 1, &rm).knocked_down;
        MeleeResult r = melee_resolve(MOVE_LIGHT, &att, &def, "arma.corta.sagaris_martillo", 1, &rm);
        dazed += r.landed && !r.blocked && r.staggered;
    }
    CHECK(knock_mace > 150 && knock_sable == 0 && dazed == 2000);
    MeleeResult rp = melee_resolve(MOVE_LIGHT, &att, &def, "arma.corta.sagaris", 1, &rm);
    CHECK(rp.pierce && !rp.crush && melee_resolve(MOVE_HEAVY, &att, &def, "arma.corta.maza", 1, &rm).crush);
    MeleeResult hook = melee_resolve(MOVE_HOOK, &att, &(Fighter){ .shield = true, .facing = 1.0f, .strength = 1.0f, .health = 1.0f },
                                     "arma.corta.sagaris", 1, &rm);
    CHECK(hook.landed && hook.staggered);

    // La daga de anillo: las llaves entran mas, la ejecucion se oye menos y el rehen se suelta menos.
    Fighter ringed = att;
    ringed.ring = true;
    int grab_plain = 0, grab_ring = 0;
    for (int i = 0; i < 2000; i++) {
        grab_plain += melee_resolve(MOVE_GRAPPLE, &att, &def, "", 1, &rm).landed;
        grab_ring += melee_resolve(MOVE_GRAPPLE, &ringed, &def, "", 1, &rm).landed;
    }
    CHECK(grab_ring > grab_plain + 150);
    CHECK(stealth_hears_kill_with(4.0f, false) && !stealth_hears_kill_with(4.0f, true) && stealth_hears_kill_with(2.5f, true));
    CHECK(stealth_hears_kill_with(SILENT_ALERT_RANGE, false) == stealth_hears_kill(SILENT_ALERT_RANGE));
    CHECK(hostage_jolted(HOSTAGE_JOLT, false, false, false) && !hostage_jolted(HOSTAGE_JOLT, false, false, true));
    CHECK(hostage_jolted(2.0f, false, true, false) && !hostage_jolted(2.0f, false, true, true));
    CHECK(hostage_jolted(2.0f, true, false, true) && hostage_jolted(2.0f * HOSTAGE_JOLT, false, false, true));

    // Los enemigos: el arquero a pie lleva el arco simple; el de a caballo, el reflejo y la daga de anillo.
    CHECK(!strcmp(enemy_def(ENEMY_ARCHER)->ranged, "arma.distancia.arco_simple"));
    CHECK(!strcmp(enemy_def(ENEMY_HORSE_ARCHER)->ranged, "arma.distancia.arco_compuesto"));
    CHECK(!strcmp(enemy_def(ENEMY_HORSE_ARCHER)->weapon, "arma.corta.daga_anillo"));

    // El arco reflejo, por etapas: el alma de madera, el asta y el tendon encolados (que secan en el
    // acopio) y la cola de hueso que lo termina. Lo que sale de cada etapa entra en la siguiente.
    const CraftDef *core = craft_def(CRAFT_BOW_CORE), *glued = craft_def(CRAFT_BOW_GLUED), *bow = craft_def(CRAFT_COMPOSITE_BOW);
    const CraftDef *glue = craft_def(CRAFT_BONE_GLUE);
    CHECK(core && glued && bow && glue && craft_by_hand(core) && craft_by_hand(glued) && craft_by_hand(bow));
    bool core_in = false, glue_in = false, dry_in = false, glue_bow = false;
    for (int i = 0; i < MAT_MAX && glued->mats[i].id; i++) {
        core_in |= !strcmp(glued->mats[i].id, core->produces);
        glue_in |= !strcmp(glued->mats[i].id, glue->produces);
    }
    for (int i = 0; i < MAT_MAX && bow->mats[i].id; i++) {
        dry_in |= !strcmp(bow->mats[i].id, "utileria.material.arco_seco");
        glue_bow |= !strcmp(bow->mats[i].id, glue->produces);
    }
    CHECK(core_in && glue_in && dry_in && glue_bow && glued->to_stock && !core->to_stock && !bow->to_stock);
    CHECK(!strcmp(bow->produces, "arma.distancia.arco_compuesto") && !strcmp(craft_def(CRAFT_SIMPLE_BOW)->produces, "arma.distancia.arco_simple"));
    Stockpile st;
    stock_init(&st);
    stock_add(&st, glued->produces, 2);
    int days = 0;
    while (stock_count(&st, "utileria.material.arco_seco") < 2 && days < 10) {
        CHECK(stock_dry_day(&st) == 2);
        days++;
    }
    CHECK(days == BOW_DRY_DAYS && stock_count(&st, glued->produces) == 0 && stock_count(&st, "utileria.material.arco_oreado") == 0);
    CHECK(stock_dry_day(&st) == 0 && stock_count(&st, "utileria.material.arco_seco") == 2); // seco, se queda seco
    stock_add(&st, glued->produces, 1);
    CHECK(stock_dry_day(&st) == 1 && stock_count(&st, "utileria.material.arco_oreado") == 1 && stock_count(&st, "utileria.material.arco_seco") == 2);
    // Las armas nuevas se forjan con herrero, en el horno.
    CraftId forged[] = { CRAFT_AKINAKES, CRAFT_SAGARIS, CRAFT_SAGARIS_HAMMER, CRAFT_MACE, CRAFT_RING_DAGGER, CRAFT_HEAVY_LANCE };
    for (size_t i = 0; i < sizeof(forged) / sizeof(forged[0]); i++) CHECK(!craft_by_hand(craft_def(forged[i])) && craft_def(forged[i])->building);
}

// Fase 7b: la forja (src/sim/forge.h y las recetas de src/sim/economy.h).
static void test_forge(void) {
    // Las vetas: siempre las mismas para una semilla, las de cielo abierto en el altiplano y las de
    // pantano junto a los lagos del bosque y de los fiordos, en seco y separadas.
    const World *w = world_for_seed(20261011u);
    IronSite a[IRON_SITES_MAX], b[IRON_SITES_MAX];
    int n = world_iron_sites(w, a, IRON_SITES_MAX), m = world_iron_sites(w, b, IRON_SITES_MAX);
    CHECK(n > 0 && n == m && !memcmp(a, b, sizeof(IronSite) * (size_t)n));
    int veins = 0, bogs = 0;
    for (int i = 0; i < n; i++) {
        Region rg = world_region(w, a[i].x, a[i].z);
        if (a[i].kind == IRON_VEIN) {
            veins++;
            CHECK(rg == REGION_HIGHLAND);
        } else {
            bogs++;
            CHECK(rg == REGION_FOREST || rg == REGION_FJORD);
        }
        CHECK(world_water(w, a[i].x, a[i].z, 0.0f, NULL) < world_height(w, a[i].x, a[i].z));
        for (int j = 0; j < i; j++)
            if (a[i].kind == IRON_VEIN && a[j].kind == IRON_VEIN)
                CHECK((a[i].x - a[j].x) * (a[i].x - a[j].x) + (a[i].z - a[j].z) * (a[i].z - a[j].z) >= 350.0f * 350.0f);
    }
    CHECK(veins >= 4 && bogs >= 1);
    CHECK(iron_site_near(a, n, a[0].x + 2.0f, a[0].z) == 0 && iron_site_near(a, n, a[0].x + IRON_NEAR + 1.0f, a[0].z + 50.0f) != 0);
    CHECK(iron_ore_yield(IRON_VEIN) == 2 && iron_ore_yield(IRON_BOG) == 1);
    CHECK(world_iron_sites(NULL, a, IRON_SITES_MAX) == 0 && world_iron_sites(w, a, 2) == 2); // respeta el maximo

    // La forja movil: lo suyo en cualquier sitio, y reparar lo que pide un horno; no lo del taller.
    CHECK(forge_station_ok(NULL, false, false, false, false, false));
    CHECK(forge_station_ok(FORGE_MOBILE_ID, true, false, false, false, false) && !forge_station_ok(FORGE_MOBILE_ID, false, false, false, false, false));
    CHECK(forge_station_ok(FORGE_MOBILE_ID, false, false, true, false, false) && forge_station_ok(FORGE_MOBILE_ID, false, false, false, true, false));
    CHECK(!forge_station_ok("estructura.campamento.horno_acero", true, false, false, false, false)); // forjar acero: el horno
    CHECK(forge_station_ok("estructura.campamento.horno_acero", true, false, false, false, true));   // reparar: la forja movil alcanza
    CHECK(forge_station_ok("estructura.campamento.horno_bronce", false, true, false, false, false));
    CHECK(!forge_station_ok(WORKSHOP_ID, true, true, true, false, false) && forge_station_ok(WORKSHOP_ID, false, false, false, true, false));

    // El temple: mas herreros (hasta 2) y mejores manos, mas probable; siempre entre 0,3 y 0,95.
    CHECK(temper_chance(1, 0.0f) > temper_chance(0, 0.0f) && temper_chance(2, 0.0f) > temper_chance(1, 0.0f));
    CHECK(fabsf(temper_chance(5, 0.0f) - temper_chance(2, 0.0f)) < 1e-6f && temper_chance(1, 1.0f) > temper_chance(1, 0.0f));
    CHECK(temper_chance(0, 0.0f) >= 0.3f && temper_chance(9, 9.0f) <= 0.95f && temper_chance(-3, -1.0f) >= 0.3f);

    // Lo templado pega mas; lo fragil algo mas, pero se quiebra (mas si se lo paran); el wootz, el mejor.
    WeaponStats steel = weapon_stats("arma.corta.sable_acero"), tempered = weapon_stats("arma.corta.sable_acero_templado");
    WeaponStats brittle = weapon_stats("arma.corta.sable_acero_fragil"), wootz = weapon_stats("arma.corta.sable_wootz");
    CHECK(tempered.damage > brittle.damage && brittle.damage > steel.damage && wootz.damage > steel.damage);
    CHECK(weapon_stats("arma.corta.sable_wootz_templado").damage > wootz.damage && tempered.clean_cut && wootz.clean_cut);
    CHECK(brittle.brittle && !tempered.brittle && !steel.brittle && weapon_stats("arma.corta.daga_anillo_fragil").ring);
    CHECK(weapon_break_chance("arma.corta.sable_acero_fragil", true) > weapon_break_chance("arma.corta.sable_acero_fragil", false));
    CHECK(weapon_break_chance("arma.corta.sable_acero_fragil", false) > 0.0f && weapon_break_chance("arma.corta.sable_acero_templado", true) == 0.0f);
    CHECK(weapon_stats("arma.larga.lanza_acero").spear && weapon_stats("arma.larga.lanza_acero").damage > weapon_stats("arma.larga.lanza").damage);

    // Las recetas: el temple, en el taller con herrero, sale templado o fragil; lo de la forja movil,
    // con tus manos; el mineral se funde en el horno de acero.
    CraftId temper[] = { CRAFT_TEMPER_SABLE, CRAFT_TEMPER_WOOTZ, CRAFT_TEMPER_DAGGER };
    for (size_t i = 0; i < sizeof(temper) / sizeof(temper[0]); i++) {
        const CraftDef *d = craft_def(temper[i]);
        CHECK(d->fails && strcmp(d->fails, d->produces) && strstr(d->produces, "_templad") && weapon_stats(d->fails).brittle);
        CHECK(d->building && !strcmp(d->building, WORKSHOP_ID) && d->role == ROLE_SMITH);
    }
    CraftId mobile[] = { CRAFT_IRON_POINTS, CRAFT_KNIFE, CRAFT_SABLE_FROM_BLADE };
    for (size_t i = 0; i < sizeof(mobile) / sizeof(mobile[0]); i++)
        CHECK(craft_def(mobile[i])->building && !strcmp(craft_def(mobile[i])->building, FORGE_MOBILE_ID) && craft_by_hand(craft_def(mobile[i])));
    const CraftDef *smelt = craft_def(CRAFT_SMELT_IRON);
    CHECK(!strcmp(smelt->produces, "utileria.material.hierro") && !strcmp(smelt->mats[0].id, IRON_ORE_ID) && smelt->role == ROLE_SMITH);
    CHECK(!strcmp(craft_def(CRAFT_MOBILE_FORGE)->produces, FORGE_MOBILE_ID) && !craft_def(CRAFT_SMELT_IRON)->fails);
    for (int c = 0; c < CRAFT_COUNT; c++) // solo el temple puede salir mal
        CHECK(!craft_def((CraftId)c)->fails || strstr(craft_def((CraftId)c)->name, "Templar"));

    // El taller: obra de campamento grande, con herrero.
    const BuildDef *ws = build_def(BUILD_WORKSHOP);
    CHECK(ws && !strcmp(ws->produces, WORKSHOP_ID) && ws->min_people == WORKSHOP_MIN_PEOPLE && ws->required_role == ROLE_SMITH);
    for (int k = 0; k < BUILD_COUNT; k++)
        if (k != BUILD_WORKSHOP) CHECK(build_def((BuildId)k)->min_people == 0);

    // La forja movil se lleva: en la mochila mediana o en las alforjas de un caballo, no en los bolsillos.
    char *ftext = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(ftext != NULL);
    if (ftext) {
        Inventory finv;
        inventory_parse(&finv, ftext);
        const InvItem *forge = inventory_find(&finv, FORGE_MOBILE_ID);
        CHECK(forge && item_storable(forge) && item_kg(forge) <= 12.0f && item_kg(forge) > 2.0f);
        Bag pack, horse, pockets;
        bag_init_pack(&pack, PACK_MEDIUM);
        bag_init(&horse, BAG_MOUNT, 50.0f);
        bag_init(&pockets, BAG_POCKETS, 0.0f);
        CHECK(bag_add(&pack, &finv, FORGE_MOBILE_ID, 1, 1.0f) == 1 && bag_add(&horse, &finv, FORGE_MOBILE_ID, 1, 1.0f) == 1);
        CHECK(bag_add(&pockets, &finv, FORGE_MOBILE_ID, 1, 1.0f) == 0);
        inventory_free(&finv);
        free(ftext);
    }
    // La forja movil viaja con la caravana: en el acopio de un campamento que migra sigue ahi, y en
    // la marcha (sin hornos ni taller) hace lo suyo y repara.
    CampSite camps[CAMPS_MAX];
    camps_init(camps, CAMPS_MAX);
    int home = camp_found(camps, CAMPS_MAX, 0.0f, 0.0f, 1);
    stock_add(&camps[home].stock, FORGE_MOBILE_ID, 1);
    CHECK(camp_migrate(&camps[home]) && stock_count(&camps[home].stock, FORGE_MOBILE_ID) == 1);
    bool on_road = stock_count(&camps[home].stock, FORGE_MOBILE_ID) > 0;
    CHECK(forge_station_ok(FORGE_MOBILE_ID, on_road, false, false, false, false) && forge_station_ok("estructura.campamento.horno_bronce", on_road, false, false, false, true));
    CHECK(camp_settle(camps, CAMPS_MAX, home, 900.0f, -600.0f) && stock_count(&camps[home].stock, FORGE_MOBILE_ID) == 1);

    // Los exploradores tambien marcan el hierro (de interes, no de peligro).
    ScoutCand cand[2] = { { 300.0f, 0.0f, FIND_IRON }, { 900.0f, 0.0f, FIND_WATER } };
    int pick[2];
    CHECK(!find_danger(FIND_IRON) && scout_pick(cand, 2, NULL, 0.0f, 0.0f, 1000.0f, 1, pick) == 1 && pick[0] == 0);
}

static int count_lots(const CityLot *l, int n, LotKind k) {
    int c = 0;
    for (int i = 0; i < n; i++) c += l[i].kind == k;
    return c;
}

static void test_cities(void) {
    // Arrancan segun su clase: la capital, mucha gente, tesoro y guarnicion; la aldea, poca. Siempre
    // igual para la misma semilla.
    City cap, vil, again;
    city_start(&cap, SETTLE_CAPITAL, REGION_STEPPE, 7u);
    city_start(&vil, SETTLE_VILLAGE, REGION_STEPPE, 7u);
    city_start(&again, SETTLE_CAPITAL, REGION_STEPPE, 7u);
    CHECK(!memcmp(&again, &cap, sizeof(City)));
    CHECK(cap.people > 1800.0f && vil.people > 200.0f && vil.people < 600.0f && cap.silver > vil.silver * 10.0f);
    CHECK(cap.soldiers > vil.soldiers && cap.grain >= cap.people * 50.0f && cap.fields == 1.0f && cap.grudge == 0.0f);
    // Las estaciones: la cosecha, en otoño; en invierno, nada. El bosque rinde mas que el desierto, y
    // la suerte es la misma toda la estacion.
    CHECK(city_season_yield(SEASON_AUTUMN) > city_season_yield(SEASON_SUMMER) && city_season_yield(SEASON_WINTER) == 0.0f);
    CHECK(city_fertility(REGION_FOREST) > city_fertility(REGION_DESERT) && city_land(SETTLE_CAPITAL) > city_land(SETTLE_VILLAGE));
    CHECK(city_scribes(SETTLE_CAPITAL) > city_scribes(SETTLE_VILLAGE));
    float l1 = city_season_luck(5u, 3, 1), l2 = city_season_luck(5u, 3, DAYS_PER_SEASON), l3 = city_season_luck(5u, 3, DAYS_PER_SEASON + 1);
    CHECK(l1 == l2 && l1 >= 0.8f && l1 <= 1.2f && l3 >= 0.8f && l3 <= 1.2f);
    CHECK(season_index(1) == 0 && season_index(DAYS_PER_SEASON) == 0 && season_index(DAYS_PER_SEASON + 1) == 1 && season_index(DAYS_PER_YEAR + 1) == 4);

    // En paz, la ciudad crece; con un saqueo de sus campos cada estacion, cae: menos gente y tesoro,
    // el granero vacio, los campos arrasados, descontento y rencor.
    City peace = cap, raided = cap;
    for (int day = 1; day <= 2 * DAYS_PER_YEAR; day++) {
        Season s = clock_season(day);
        float luck = city_season_luck(7u, 0, day);
        if (day % DAYS_PER_SEASON == 3) CHECK(city_raid_fields(&raided, s, day) >= 0);
        city_day(&peace, SETTLE_CAPITAL, REGION_STEPPE, s, luck);
        city_day(&raided, SETTLE_CAPITAL, REGION_STEPPE, s, luck);
    }
    CHECK(peace.people > cap.people && peace.silver > cap.silver && peace.fields == 1.0f && peace.grudge == 0.0f && peace.unrest < 0.05f);
    CHECK(raided.people < peace.people && raided.silver < peace.silver && raided.grain < peace.grain * 0.5f);
    CHECK(raided.unrest > peace.unrest + 0.3f && raided.fields < 0.5f && raided.grudge > 50.0f && city_taxes(&raided, SETTLE_CAPITAL) < city_taxes(&peace, SETTLE_CAPITAL));
    // Arrasados, no se saquean de nuevo hasta la otra estacion; se llevan mas en la cosecha.
    City f = cap;
    CHECK(city_raid_fields(&f, SEASON_AUTUMN, 10) == 120 && city_raid_fields(&f, SEASON_AUTUMN, 12) == -1);
    CHECK(city_raid_fields(&f, SEASON_WINTER, 10 + CITY_RAID_DAYS) == 30);
    CHECK(f.fields < cap.fields && f.grudge > 0.0f && f.unrest > cap.unrest && f.raided == 10 + CITY_RAID_DAYS);

    // El tesoro limita el ejercito: la ciudad arruinada (en revuelta, sin plata) no puede pagar: los
    // mercenarios se van y los soldados desertan hasta lo que alcanzan los impuestos. Con plata de
    // sobra llegan mercenarios; cuando se acaba, no se les renueva el contrato.
    City poor = raided, rich = peace;
    poor.silver = 0.0f, poor.mercs = 30, poor.unrest = 1.0f;
    int sold0 = poor.soldiers;
    for (int d = 0; d < 10; d++) city_day(&poor, SETTLE_CAPITAL, REGION_STEPPE, SEASON_WINTER, 1.0f);
    CHECK(sold0 > 0 && poor.mercs == 0 && poor.soldiers < sold0 && (float)poor.soldiers * CITY_SOLDIER_PAY > city_taxes(&poor, SETTLE_CAPITAL) * 0.5f);
    for (int d = 0; d < 20; d++) {
        rich.silver += 5000.0f;
        city_day(&rich, SETTLE_CAPITAL, REGION_STEPPE, SEASON_SUMMER, 1.0f);
    }
    int hired = rich.mercs;
    CHECK(hired > peace.mercs && rich.soldiers >= peace.soldiers);
    rich.silver = city_reserve(&rich) * 0.5f; // se gasto la plata: bajo la reserva
    for (int d = 0; d < 10; d++) city_day(&rich, SETTLE_CAPITAL, REGION_STEPPE, SEASON_SUMMER, 1.0f);
    CHECK(rich.mercs < hired && rich.silver >= 0.0f);
    City pay = peace;
    pay.silver = 10.0f, pay.mercs = 50;
    city_day(&pay, SETTLE_CAPITAL, REGION_STEPPE, SEASON_WINTER, 1.0f);
    CHECK(pay.mercs < 50 && pay.silver >= 0.0f);
    // Las aldeas no tienen con que pagar mercenarios.
    City v = vil;
    for (int day = 1; day <= DAYS_PER_YEAR; day++) city_day(&v, SETTLE_VILLAGE, REGION_STEPPE, clock_season(day), 1.0f);
    CHECK(v.mercs == 0 && v.soldiers > 0 && v.people > vil.people);

    // La guardia que sale a los campos: de la guarnicion, entre 2 y el maximo; sin soldados, nadie.
    // Los muertos se descuentan (primero los de oficio) y dejan rencor.
    City empty = cap, hurt = cap;
    empty.soldiers = empty.mercs = 0;
    CHECK(city_guard_party(&cap, 6) >= 2 && city_guard_party(&cap, 6) <= 6 && city_guard_party(&empty, 6) == 0);
    city_lose_soldiers(&hurt, 3);
    CHECK(hurt.soldiers == cap.soldiers - 3 && hurt.grudge > cap.grudge && hurt.people < cap.people);

    // Los precios: con hambre, la comida mas cara; con el granero lleno, mas barata; la armeria llena
    // abarata las armas; lo demas, igual.
    City hungry = cap, full = cap, armed = cap;
    hungry.grain = hungry.people * 5.0f, full.grain = full.people * 120.0f, armed.arms = (float)armed.soldiers * 3.0f;
    CHECK(city_price_factor(&hungry, GRAIN_SACK_ID) > 1.4f && city_price_factor(&full, "utileria.consumible.pan") < 1.0f);
    CHECK(city_price_factor(&cap, "utileria.material.cuero") == 1.0f && city_price_factor(&armed, "arma.corta.sable") < 1.0f);
    CHECK(city_price_factor(NULL, "arma.corta.sable") == 1.0f);
    // Con mucho rencor no comercian; el kanato, con la relacion por el suelo, tampoco.
    City angry = cap;
    angry.grudge = 80.0f;
    CHECK(!city_trades(&angry, false, 50.0f) && city_trades(&cap, true, 0.0f) && !city_trades(&cap, true, -50.0f) && city_trades(&cap, false, -90.0f));
    CHECK(tribute_due(7) > tribute_due(3) && tribute_due(0) > 0);

    // El trazado: siempre el mismo y mas grande con mas gente (los campos nuevos se suman: los de antes
    // no se mueven). El palacio en el centro de la capital; los barrios, solo en ella; los campos,
    // afuera de la muralla y en seco.
    const World *w = world_for_seed(20261011u);
    int ci = -1, vi = -1;
    for (int i = 0; i < w->settlement_count; i++) {
        if (w->settlements[i].kind == SETTLE_CAPITAL && ci < 0) ci = i;
        if (w->settlements[i].kind == SETTLE_VILLAGE && vi < 0) vi = i;
    }
    CHECK(ci >= 0 && vi >= 0);
    if (ci < 0 || vi < 0) return;
    static CityLot a[CITY_LOTS_MAX], b[CITY_LOTS_MAX], c2[CITY_LOTS_MAX];
    City small = cap, big = cap;
    small.people = 900.0f, big.people = 3200.0f, big.mercs = 40;
    int na = city_layout(w, ci, &small, a, CITY_LOTS_MAX), nb = city_layout(w, ci, &big, b, CITY_LOTS_MAX);
    CHECK(city_layout(w, ci, &small, c2, CITY_LOTS_MAX) == na && !memcmp(a, c2, sizeof(CityLot) * (size_t)na));
    CHECK(count_lots(b, nb, LOT_HOUSE) > count_lots(a, na, LOT_HOUSE) && count_lots(b, nb, LOT_FIELD) > count_lots(a, na, LOT_FIELD));
    CHECK(count_lots(a, na, LOT_PALACE) == 1 && count_lots(a, na, LOT_FORGE) == 1 && count_lots(a, na, LOT_BARRACKS) == 1);
    CHECK(count_lots(a, na, LOT_CARPENTRY) == 1 && count_lots(a, na, LOT_MERC_TENT) == 0 && count_lots(b, nb, LOT_MERC_TENT) > 0);
    const Settlement *cs = &w->settlements[ci];
    CHECK(a[0].kind == LOT_PALACE && a[0].x == cs->x && a[0].z == cs->z);
    for (int i = 0; i < nb; i++) {
        if (b[i].kind != LOT_FIELD && b[i].kind != LOT_CORRAL) continue;
        float d = sqrtf((b[i].x - cs->x) * (b[i].x - cs->x) + (b[i].z - cs->z) * (b[i].z - cs->z));
        CHECK(d > CITY_WALL_R + 4.0f && d < CITY_FIELDS_R1 && world_water(w, b[i].x, b[i].z, 0.0f, NULL) < world_height(w, b[i].x, b[i].z));
        CHECK(city_lot_at(b, nb, b[i].kind, b[i].x + 1.0f, b[i].z - 1.0f, 0.0f) == i);
    }
    for (int i = 0; i < na; i++) { // lo que ya habia, sigue en su lugar
        if (a[i].kind != LOT_FIELD) continue;
        bool kept = false;
        for (int j = 0; j < nb && !kept; j++) kept = b[j].kind == LOT_FIELD && b[j].x == a[i].x && b[j].z == a[i].z;
        CHECK(kept);
    }
    CHECK(city_lot_at(b, nb, LOT_FIELD, cs->x, cs->z, 0.0f) == -1);
    int nv = city_layout(w, vi, &vil, a, CITY_LOTS_MAX);
    CHECK(nv > 0 && count_lots(a, nv, LOT_PALACE) == 0 && count_lots(a, nv, LOT_FORGE) == 0 && count_lots(a, nv, LOT_HOUSE) >= 4);
    CHECK(count_lots(a, nv, LOT_FIELD) >= 1 && city_layout(w, -1, &vil, a, CITY_LOTS_MAX) == 0 && city_layout(NULL, 0, &vil, a, CITY_LOTS_MAX) == 0);
}

// El ejercito y el asedio (fase 8b, src/sim/army.h).
#define PI_T 3.14159265f
// Cuenta las matas de cada clase en un cuadrado de n x n celdas con centro en (x, z).
static int flora_count(const World *w, float x, float z, int n, int count[FLORA_KINDS]) {
    int total = 0, gx0 = (int)floorf(x / FLORA_CELL) - n / 2, gz0 = (int)floorf(z / FLORA_CELL) - n / 2;
    for (int k = 0; k < FLORA_KINDS; k++) count[k] = 0;
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            FloraTuft t[FLORA_PER_CELL];
            int m = flora_cell(w, w->seed, gx0 + i, gz0 + j, t);
            for (int q = 0; q < m; q++) count[t[q].kind]++;
            total += m;
        }
    return total;
}

// El decorado de OpenGameArt (src/sim/decor.h): cada norma con su modelo importado y sus medidas; lo natural
// sale solo en su region y con su agua; lo chico, al pie de los arboles del bosque; lo hecho por el hombre, en el
// anillo de su lugar y siempre igual para la misma semilla.
static void test_decor(void) {
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    for (int k = 0; k < DECOR_KINDS; k++) {
        const DecorNorm *n = decor_norm((DecorKind)k);
        const InvItem *it = inventory_find(&inv, n->id);
        CHECK(it != NULL);
        if (!it) continue;
        CHECK(it->state == INV_IMPORTADO);
        CHECK(fabsf(it->l - n->length) < 0.02f && fabsf(it->h - n->height) < 0.02f && fabsf(it->w - n->width) < 0.02f);
        CHECK(decor_radius((DecorKind)k, 1.0f) > 0.0f && n->scale_min <= n->scale_max && n->slope_min <= n->slope_max);
    }
    inventory_free(&inv);
    free(text);
    {   // Los pesos de lo que se ve (v0.15.3): suman 1; en el centro, estepa pura como siempre.
        const World *w = world_for_seed(1206u);
        float a[REGION_COUNT], b[REGION_COUNT];
        for (int i = 0; i < 300; i++) {
            float x = (float)(i * 131 % 7000) - 3500.0f, z = (float)(i * 71 % 7000) - 3500.0f, sum = 0.0f;
            world_region_weights_soft(w, x, z, a);
            for (int r = 0; r < REGION_COUNT; r++) sum += a[r];
            CHECK(fabsf(sum - 1.0f) < 1e-3f);
        }
        world_region_weights(w, 0.0f, 0.0f, a);
        world_region_weights_soft(w, 0.0f, 0.0f, b);
        CHECK(a[REGION_STEPPE] == 1.0f && b[REGION_STEPPE] == 1.0f);
    }
    // Se trepan las rocas (de la cresta a la roca baja), no lo demás (v0.15.1).
    CHECK(decor_climbable(DECOR_CRESTA) && decor_climbable(DECOR_ROCA_BAJA) && !decor_climbable(DECOR_ACACIA));
    {   // La arcilla del desierto: de 0 a 1, con zonas de arcilla y de arena.
        const World *w = world_for_seed(1206u);
        int clay = 0;
        for (int i = 0; i < 400; i++) {
            float c = world_desert_clay(w, (float)(i * 97 % 4000) - 2000.0f, (float)(i * 53 % 4000) - 2000.0f);
            CHECK(c >= 0.0f && c <= 1.0f && c == world_desert_clay(w, (float)(i * 97 % 4000) - 2000.0f, (float)(i * 53 % 4000) - 2000.0f));
            clay += c > 0.5f;
        }
        CHECK(clay > 0 && clay < 400);
    }
    // Lo natural: solo su clase, con su agua, y casi siempre nada (la suma de las chances, chica).
    for (int g = 0; g < REGION_COUNT; g++) {
        float k[REGION_COUNT] = { 0 };
        k[g] = 1.0f;
        for (int c = DECOR_CLASS_RIDGE; c <= DECOR_CLASS_MEDIUM; c++)
            for (int wet = 0; wet < 2; wet++) {
                int any = 0;
                for (int i = 0; i < 1000; i++) {
                    int kind = decor_pick((DecorClass)c, k, wet, (float)i / 1000.0f);
                    if (kind == DECOR_NONE) continue;
                    any++;
                    const DecorNorm *n = decor_norm((DecorKind)kind);
                    CHECK(n->cls == (DecorClass)c && n->wet == (bool)wet && n->chance[g] > 0.0f);
                }
                CHECK(any < (c == DECOR_CLASS_RIDGE ? 750 : 350)); // una casilla de cada tres, como mucho (las crestas, de 96 m, mas)
            }
    }
    float steppe[REGION_COUNT] = { 1, 0, 0, 0, 0 }, desert[REGION_COUNT] = { 0, 0, 0, 0, 1 }, high[REGION_COUNT] = { 0, 0, 1, 0, 0 };
    bool sand_in_steppe_big = false, ridge = false;
    for (int i = 0; i < 1000; i++) {
        float r = (float)i / 1000.0f;
        int a = decor_pick(DECOR_CLASS_RIDGE, steppe, false, r), b = decor_pick(DECOR_CLASS_RIDGE, desert, false, r);
        CHECK(a == DECOR_NONE && b == DECOR_NONE); // las crestas, solo en el altiplano y los fiordos
        ridge = ridge || decor_pick(DECOR_CLASS_RIDGE, high, false, r) != DECOR_NONE;
        int c = decor_pick(DECOR_CLASS_MEDIUM, high, false, r);
        CHECK(c != DECOR_ACACIA && c != DECOR_PENASCO_ARENISCA); // ni acacias ni arenisca en el altiplano
        sand_in_steppe_big = sand_in_steppe_big || decor_pick(DECOR_CLASS_BIG, steppe, false, r) == DECOR_ARENISCA_PARTIDA;
    }
    CHECK(ridge && sand_in_steppe_big);
    // Al pie de los arboles: solo bosque adentro, y solo hongos, ramas o raices.
    for (int i = 0; i < 1000; i++) {
        float r = (float)i / 1000.0f;
        CHECK(decor_pick_foot(0.4f, r) == DECOR_NONE);
        int f = decor_pick_foot(1.0f, r);
        CHECK(f == DECOR_NONE || decor_norm((DecorKind)f)->cls == DECOR_CLASS_FOOT);
        CHECK(r < 0.36f || f == DECOR_NONE);
    }
    // Lo hecho por el hombre: en el anillo de su lugar, siempre igual; las cercas de las afueras, a lo largo del
    // anillo; alrededor de las ruinas, solo restos (ni cercas sanas ni bancos).
    for (int p = 0; p < DECOR_PLACES; p++)
        for (uint32_t seed = 1; seed < 40; seed++) {
            DecorSpot a[DECOR_SPOTS_MAX], b[DECOR_SPOTS_MAX];
            float r0, r1;
            decor_ring((DecorPlace)p, 32.0f, &r0, &r1);
            int n = decor_layout((DecorPlace)p, seed, 32.0f, a, DECOR_SPOTS_MAX), m = decor_layout((DecorPlace)p, seed, 32.0f, b, DECOR_SPOTS_MAX);
            CHECK(n == m && n <= DECOR_SPOTS_MAX && (n > 0 || p == DECOR_PLACE_RUIN)); // una ruina puede quedar sin nada
            for (int i = 0; i < n && i < m; i++)
                CHECK(a[i].angle == b[i].angle && a[i].radius == b[i].radius && a[i].kind == b[i].kind && a[i].along == b[i].along);
            for (int i = 0; i < n; i++) {
                const DecorNorm *nm = decor_norm(a[i].kind);
                CHECK(nm->cls == DECOR_CLASS_HUMAN && a[i].radius >= r0 - 0.01f && a[i].radius <= r1 + 0.01f);
                bool fence = a[i].kind >= DECOR_CERCA_A && a[i].kind <= DECOR_CERCA_ALTA && a[i].kind != DECOR_CERCA_CAIDA;
                if (p == DECOR_PLACE_VILLAGE && fence) CHECK(a[i].along);
                if (p == DECOR_PLACE_RUIN) CHECK(a[i].kind != DECOR_BANCO && (!fence || a[i].kind == DECOR_CERCA_ROTA || a[i].kind == DECOR_CERCA_QUEBRADA));
            }
        }
    // Lo que se camina: el tablero del puente, en arco (mas alto en el medio), y nada fuera de los tableros.
    CHECK(fabsf(decor_deck(DECOR_PUENTE, 1.0f, 1.0f, 0.0f, 0.0f) - 0.95f) < 1e-3f && fabsf(decor_deck(DECOR_PUENTE, 1.0f, 1.0f, DECOR_BRIDGE_HALF, 0.0f) - 0.55f) < 1e-3f);
    CHECK(decor_deck(DECOR_PUENTE, 1.0f, 1.5f, 3.4f, 0.0f) > 0.55f && decor_deck(DECOR_PUENTE, 1.0f, 1.0f, 3.4f, 0.0f) < 0.0f && decor_deck(DECOR_PUENTE, 1.0f, 1.0f, 0.0f, 2.0f) < 0.0f);
    CHECK(decor_deck(DECOR_MUELLE, 1.0f, 1.0f, 0.0f, 0.0f) > 0.6f && decor_deck(DECOR_TARIMA, 1.0f, 1.0f, 0.0f, 0.0f) > 0.4f && decor_deck(DECOR_BARRIL, 1.0f, 1.0f, 0.0f, 0.0f) < 0.0f);
    // Lo que choca (las colisiones): lo que se camina y lo que se pisa, nada; los arboles, el tronco; el portal, sus
    // postes; lo demas, una capsula dentro de su planta.
    for (int k = 0; k < DECOR_KINDS; k++) {
        const DecorNorm *n = decor_norm((DecorKind)k);
        float r, half;
        DecorHit hit = decor_collider((DecorKind)k, &r, &half);
        bool walk = k == DECOR_PUENTE || k == DECOR_TARIMA || k == DECOR_MUELLE || k == DECOR_MUELLE_FIN;
        if (walk || n->cls == DECOR_CLASS_FOOT || n->height < 0.45f || k == DECOR_TABLAS || k == DECOR_CERCA_CAIDA || k == DECOR_ARBUSTO_SECO) CHECK(hit == DECOR_HIT_NONE);
        else CHECK(hit != DECOR_HIT_NONE && r > 0.1f);
        if (hit == DECOR_HIT_CAPSULE) CHECK(r + half <= 0.5f * n->length + 1e-4f && r <= 0.5f * fmaxf(n->width, 0.3f) + 1e-4f);
    }
    float hr, hh;
    CHECK(decor_collider(DECOR_ACACIA, &hr, &hh) == DECOR_HIT_CIRCLE && decor_collider(DECOR_PORTAL, &hr, &hh) == DECOR_HIT_POSTS && hh > 0.5f);
    CHECK(decor_collider(DECOR_CERCA_A, &hr, &hh) == DECOR_HIT_CAPSULE && hh > 0.5f);
    // Los puentes (docs/MUNDO.md): de orilla alta a orilla alta. Las dos puntas del tablero en el suelo (ni colgando ni
    // muy hundidas), el agua debajo y a 1,4 m o mas del tablero en el medio, y la mayoria de los pueblos con el suyo.
    static World bw;
    const unsigned bseeds[] = { 1206u, 42u, 7u };
    for (int si = 0; si < 3; si++) {
        world_generate(&bw, bseeds[si]);
        int bridges = 0;
        for (int i = 0; i < bw.settlement_count; i++) {
            DecorBridge b, b2;
            if (!decor_bridge(&bw, bw.settlements[i].x, bw.settlements[i].z, &b)) continue;
            bridges++;
            CHECK(decor_bridge(&bw, bw.settlements[i].x, bw.settlements[i].z, &b2) && memcmp(&b, &b2, sizeof b) == 0);
            CHECK(b.scale >= 1.0f && b.scale <= 1.2f && b.stretch >= 0.9f && b.stretch <= DECOR_BRIDGE_STRETCH + 1e-4f);
            float ux = cosf(b.yaw), uz = -sinf(b.yaw), half = DECOR_BRIDGE_HALF * b.scale * b.stretch * 0.999f, sunk = 0.0f;
            for (int e = -1; e <= 1; e += 2) {
                float x = b.x + ux * half * (float)e, z = b.z + uz * half * (float)e, deck = b.y + decor_deck(DECOR_PUENTE, b.scale, b.stretch, half * (float)e, 0.0f);
                float g = world_height(&bw, x, z);
                CHECK(deck >= g - 0.36f && deck <= g + 0.03f); // apoya: a lo sumo 35 cm hundido, nunca colgando
                CHECK(g >= b.water + DECOR_BRIDGE_CLEAR - 0.11f && world_water(&bw, x, z, 0.0f, NULL) < g); // en seco y alto
                float beyond = world_height(&bw, b.x + ux * (half / 0.999f + 1.5f) * (float)e, b.z + uz * (half / 0.999f + 1.5f) * (float)e);
                CHECK(fabsf(beyond - g) < 1.05f); // y se sale a una orilla pareja
                sunk += g - deck;
            }
            CHECK(sunk < 0.36f);
            CHECK(b.y + decor_deck(DECOR_PUENTE, b.scale, b.stretch, 0.0f, 0.0f) >= b.water + 1.4f);
            bool over_water = false;
            for (float t = -half; t <= half; t += 0.25f) over_water = over_water || world_water(&bw, b.x + ux * t, b.z + uz * t, 0.0f, NULL) > world_height(&bw, b.x + ux * t, b.z + uz * t);
            CHECK(over_water);
            for (int j = 0; j < bw.settlement_count; j++) {
                float dx = b.x - bw.settlements[j].x, dz = b.z - bw.settlements[j].z;
                CHECK(sqrtf(dx * dx + dz * dz) > (bw.settlements[j].kind == SETTLE_CAPITAL ? CITY_FIELDS_R1 : VILLAGE_FIELDS_R1));
            }
        }
        CHECK(bridges >= 4);
    }
}

// Los puentes largos (src/sim/decor.h, docs/AGUA.md «Los puentes»): las formas de los modulos y los cruces de los rios,
// los trenzados y el canal del bosque.
static void test_puentes_largos(void) {
    // Las formas (src/sim/puentes.inc, de tools/modelos/puentes.py): la rampa sube de punta a punta; el tramo es plano; el
    // arco apenas se arquea; la pila no se camina. Y la rampa, cortada del completo, da el tablero de su rampa de -X.
    const PuenteForma *rampa = puente_forma(PUENTE_RAMPA), *tramo = puente_forma(PUENTE_TRAMO), *arco = puente_forma(PUENTE_ARCO);
    const PuenteForma *pila = puente_forma(PUENTE_PILA), *completo = puente_forma(PUENTE_COMPLETO);
    CHECK(rampa && tramo && arco && pila && completo && !puente_forma(PUENTE_MODULOS));
    if (!rampa || !tramo || !arco || !pila || !completo) return;
    float tmin = 1e9f, tmax = -1e9f, amax = 0.0f;
    for (int k = 0; k < PUENTE_MUESTRAS; k++) {
        if (k > 0) CHECK(rampa->tablero[k] >= rampa->tablero[k - 1] - 0.01f);
        tmin = fminf(tmin, tramo->tablero[k]), tmax = fmaxf(tmax, tramo->tablero[k]), amax = fmaxf(amax, arco->tablero[k]);
    }
    CHECK(rampa->tablero[PUENTE_MUESTRAS - 1] - rampa->tablero[0] > 1.2f && tmax - tmin < 0.06f);
    CHECK(amax - arco->tablero[0] < 0.3f && amax - arco->tablero[PUENTE_MUESTRAS - 1] < 0.3f);
    CHECK(pila->medio_ancho == 0.0f && pila->tablero[0] == pila->alto && rampa->medio_ancho >= tramo->medio_ancho);
    for (float s = 0.3f; s < rampa->largo - 0.3f; s += 0.25f) // s, desde la punta baja de las dos
        CHECK(fabsf(puente_modulo_tablero(PUENTE_COMPLETO, 1.0f, s - 0.5f * completo->largo) -
                    puente_modulo_tablero(PUENTE_RAMPA, 1.0f, s - 0.5f * rampa->largo)) < 0.15f);
    CHECK(puente_modulo_tablero(PUENTE_TRAMO, 1.3f, 0.5f * tramo->largo * 1.29f) > 0.0f &&
          puente_modulo_tablero(PUENTE_TRAMO, 1.3f, 0.5f * tramo->largo * 1.31f) < 0.0f);
    // Los cruces, en tres mundos: siempre los mismos; de punta baja a punta baja, el tablero sin cortes y parejo sobre el
    // agua (el arco sube a lo sumo 0,3 m), con el suelo debajo (salvo en la mitad baja de una rampa, que puede ir
    // enterrada en la cuesta); en las puntas se sube desde el suelo seco; el agua debajo, 2,5 m o mas bajo el tablero; las
    // pilas, del suelo (o de sus cimientos) al tope de los tramos, sin colgar y nunca una sobre otra (con la pila alta del
    // usuario, que lo pidio asi; antes se apilaban); y lejos de los pueblos y sus campos.
    static World pw;
    const unsigned seeds[] = { 1206u, 77u, 555u };
    int rios = 0, canal = 0, arcos = 0, pilas_apiladas = 0;
    PuenteLargo uno_del_canal = { 0 }, uno_del_rio = { 0 };
    for (int si = 0; si < 3; si++) {
        world_generate(&pw, seeds[si]);
        for (int i = 0; i < pw.settlement_count + PUENTES_CANAL; i++) {
            bool es_canal = i >= pw.settlement_count;
            PuenteLargo p, p2;
            float sx = es_canal ? 0.0f : pw.settlements[i].x, sz = es_canal ? 0.0f : pw.settlements[i].z;
            if (es_canal ? !decor_bridge_canal(&pw, i - pw.settlement_count, &p) : !decor_bridge_long(&pw, sx, sz, &p)) continue;
            CHECK(es_canal ? decor_bridge_canal(&pw, i - pw.settlement_count, &p2) : decor_bridge_long(&pw, sx, sz, &p2));
            CHECK(memcmp(&p, &p2, sizeof p) == 0);
            if (es_canal) canal++, uno_del_canal = p;
            else rios++, uno_del_rio = p;
            CHECK(p.agua == (es_canal ? WATER_CANAL : WATER_RIVER) && p.luz > 10.0f && p.luz <= PUENTE_LARGO_MAX);
            CHECK(p.piezas > 3 && p.piezas <= PUENTE_PIEZAS_MAX && fabsf(p.ux * p.ux + p.uz * p.uz - 1.0f) < 1e-3f);
            float punta = 0.5f * p.luz + rampa->largo, wl_max = -1e9f;
            bool tiene_arco = false;
            for (float s = -punta + 0.05f; s <= punta - 0.05f; s += 0.25f) {
                float x = p.x + p.ux * s, z = p.z + p.uz * s, deck = puente_tablero(&p, x, z, NULL), g = world_height(&pw, x, z);
                CHECK(deck > -1e8f);
                if (fabsf(s) < 0.5f * p.luz - 0.1f) CHECK(deck >= p.tablero - 0.05f && deck <= p.tablero + 0.3f);
                if (fabsf(s) < 0.5f * p.luz + 0.5f * rampa->largo) CHECK(g <= deck + 0.05f);
                float wl = world_water(&pw, x, z, 0.0f, NULL);
                if (wl > g) wl_max = fmaxf(wl_max, wl);
            }
            CHECK(wl_max > -1e8f && p.tablero >= wl_max + 2.5f - 0.01f);
            for (int e = -1; e <= 1; e += 2) {
                float x = p.x + p.ux * punta * (float)e, z = p.z + p.uz * punta * (float)e, g = world_height(&pw, x, z);
                float deck = puente_tablero(&p, p.x + p.ux * (punta - 0.1f) * (float)e, p.z + p.uz * (punta - 0.1f) * (float)e, NULL);
                CHECK(deck - g <= 0.45f && world_water(&pw, x, z, 0.0f, NULL) < g);
            }
            for (int k = 0; k < p.piezas; k++) {
                const PuentePieza *q = &p.pieza[k];
                tiene_arco = tiene_arco || q->modulo == PUENTE_ARCO;
                if (q->modulo != PUENTE_PILA && q->modulo != PUENTE_PILA_ALTA) continue;
                const PuenteForma *f = puente_forma(q->modulo);
                CHECK(q->stretch > 0.0f && q->stretch <= 1.6f + 1e-3f);
                float top = q->y + q->stretch * f->alto;
                bool abajo = false, arriba = fabsf(top - (p.tablero - 0.5f * (tramo->tablero[0] + tramo->tablero[PUENTE_MUESTRAS - 1]))) < 0.02f;
                for (int j = 0; j < p.piezas; j++) { // debajo de una pila, un cimiento; otra pila en su junta, nunca
                    const PuentePieza *o = &p.pieza[j];
                    if (j == k || !puente_soporte(o->modulo) || fabsf(o->x - q->x) + fabsf(o->z - q->z) >= 1e-3f) continue;
                    if (o->modulo == PUENTE_CIMIENTO) abajo = abajo || fabsf(o->y + o->stretch * puente_forma(o->modulo)->alto - q->y) < 1e-3f;
                    else pilas_apiladas++;
                }
                CHECK(arriba && (abajo || q->y <= world_height(&pw, q->x, q->z) + 0.01f));
            }
            arcos += tiene_arco;
            for (int j = 0; j < pw.settlement_count; j++) {
                float dx = pw.settlements[j].x - p.x, dz = pw.settlements[j].z - p.z, a = dx * p.ux + dz * p.uz;
                a = fminf(fmaxf(a, -punta), punta);
                float qx = dx - p.ux * a, qz = dz - p.uz * a;
                CHECK(sqrtf(qx * qx + qz * qz) > (pw.settlements[j].kind == SETTLE_CAPITAL ? CITY_FIELDS_R1 : VILLAGE_FIELDS_R1));
            }
        }
    }
    CHECK(rios >= 8 && canal >= 6 && arcos >= 8 && pilas_apiladas == 0);
    // El paso de un puente del canal, mas alla de la frontera invisible: el tablero y la placita del otro lado, adentro; a
    // los costados, sobre el agua, afuera, y lleva al punto mas cercano del paso.
    const PuenteLargo *pc = &uno_del_canal;
    float punta = 0.5f * pc->luz + rampa->largo, cx, cz;
    CHECK(canal > 0 && puente_paso(pc, pc->x, pc->z, NULL, NULL) == 0.0f);
    CHECK(puente_paso(pc, pc->x + pc->ux * (punta + 0.5f * PUENTE_PLAZA) - pc->uz * 3.0f, pc->z + pc->uz * (punta + 0.5f * PUENTE_PLAZA) + pc->ux * 3.0f, NULL, NULL) == 0.0f);
    float d = puente_paso(pc, pc->x - pc->uz * 6.0f, pc->z + pc->ux * 6.0f, &cx, &cz);
    CHECK(d > 9.0f && d < 36.0f && puente_paso(pc, cx, cz, NULL, NULL) < 1e-4f);
    CHECK(puente_paso(pc, pc->x + pc->ux * (punta + PUENTE_PLAZA + 5.0f), pc->z + pc->uz * (punta + PUENTE_PLAZA + 5.0f), NULL, NULL) > 20.0f);
    // Lo que frena (src/sim/sweep.h): sobre el tablero, las barandas a los costados (por el medio se pasa; del otro lado
    // de la baranda, no); debajo, la pila, y arriba de ella, nada.
    const PuenteLargo *pr = &uno_del_rio;
    SweepShape sh[32];
    float depth, nx, nz;
    for (float s = -0.4f * pr->luz; s <= 0.4f * pr->luz; s += 0.1f * pr->luz) {
        float x = pr->x + pr->ux * s, z = pr->z + pr->uz * s, deck = puente_tablero(pr, x, z, NULL);
        int n = puente_obstaculos(pr, x, z, deck, 2.0f, sh, 32), libre = 1, fuera = 0;
        CHECK(n >= 2);
        float side = rampa->medio_ancho + 0.3f; // mas alla de la baranda del tramo y del arco
        for (int k = 0; k < n; k++) {
            libre = libre && !sweep_overlap(&sh[k], x, z, 0.35f, &depth, &nx, &nz);
            fuera = fuera || sweep_overlap(&sh[k], x - pr->uz * (side - 0.5f), z + pr->ux * (side - 0.5f), 0.35f, &depth, &nx, &nz);
        }
        CHECK(libre && fuera);
    }
    for (int k = 0; k < pr->piezas; k++) {
        const PuentePieza *q = &pr->pieza[k];
        if (q->modulo != PUENTE_PILA) continue;
        int n = puente_obstaculos(pr, q->x, q->z, q->y, 1.0f, sh, 32), toca = 0;
        for (int j = 0; j < n; j++) toca = toca || sweep_overlap(&sh[j], q->x + pr->ux * 0.5f, q->z + pr->uz * 0.5f, 0.35f, &depth, &nx, &nz);
        CHECK(toca);
        n = puente_obstaculos(pr, q->x, q->z, pr->tablero, 1.0f, sh, 32);
        for (int j = 0; j < n; j++) CHECK(!sweep_overlap(&sh[j], q->x, q->z, 0.35f, &depth, &nx, &nz));
        break;
    }
}

// Los rios y el canal mas anchos (v0.18.10, docs/AGUA.md «Los puentes»): ya puestos los lugares, los meandros y los
// tributarios hasta 1,5 veces mas anchos (cerca de un lugar, como antes); los arroyos y los trenzados, como antes; el
// canal del bosque, 30 m mas hacia afuera, con su orilla de adentro donde estaba. Con el agua de la v0.16
// (World.water_v16), todo como antes.
static void test_rios_anchos(void) {
    static World antes;
    const unsigned seeds[] = { 1206u, 77u };
    for (int si = 0; si < 2; si++) {
        const World *w = world_for_seed(seeds[si]);
        antes = *w, antes.water_v16 = true;
        int puntos = 0, anchos = 0, mojados = 0, secos_antes = 0;
        for (int i = 0; i < w->river_count; i++) {
            const River *r = &w->rivers[i];
            bool crece = r->kind == RIVER_MEANDER || r->kind == RIVER_TRIBUTARY;
            float maximo = 0.0f;
            for (int k = 0; k < r->n; k++) {
                CHECK(r->wide[k] >= r->width - 1e-4f && r->wide[k] <= r->width * 1.5f + 1e-3f);
                maximo = fmaxf(maximo, r->wide[k]);
                if (!crece) {
                    CHECK(r->wide[k] == r->width);
                    continue;
                }
                puntos++, anchos += r->wide[k] > r->width * 1.45f;
                for (int s = 0; s < w->settlement_count; s++) { // cerca de un pueblo (con sus campos), como antes
                    float d = hypotf(r->x[k] - w->settlements[s].x, r->z[k] - w->settlements[s].z) -
                              (w->settlements[s].kind == SETTLE_CAPITAL ? CITY_FIELDS_R1 : VILLAGE_FIELDS_R1);
                    if (d < 2.4f * 1.5f * r->width + 10.0f) CHECK(r->wide[k] == r->width);
                }
                // Mas ancho: a 1,1 anchos de antes del eje, ahora agua; con el agua de la v0.16, seco.
                if (r->wide[k] < r->width * 1.45f || k == 0 || k + 1 >= r->n) continue;
                float fx = r->x[k + 1] - r->x[k - 1], fz = r->z[k + 1] - r->z[k - 1], l = hypotf(fx, fz) + 1e-6f;
                float x = r->x[k] - fz / l * 1.1f * r->width, z = r->z[k] + fx / l * 1.1f * r->width;
                mojados += world_water(w, x, z, 0.0f, NULL) > world_height(w, x, z);
                secos_antes += world_water(&antes, x, z, 0.0f, NULL) <= world_height(&antes, x, z);
            }
            CHECK(fabsf(r->wide_max - fmaxf(maximo, r->width)) < 1e-4f);
        }
        CHECK(puntos > 0 && anchos > puntos / 3 && mojados > anchos * 7 / 10 && secos_antes > anchos / 2);
        // El canal, por dentro del bosque: 45 m hacia afuera de su eje, agua (antes, la orilla de afuera); 33 m hacia
        // adentro, la orilla de siempre, seca y a la misma altura.
        int canal = 0, ancho = 0, orilla = 0;
        for (float th = -3.14159f; th < 3.14159f; th += 0.01f) {
            float k[REGION_COUNT], re = world_edge_radius(w, th), ce = world_canal_offset(w, th);
            world_region_weights(w, cosf(th) * (re - ce), sinf(th) * (re - ce), k);
            if (k[REGION_FOREST] < 0.95f) continue;
            canal++;
            float ox = cosf(th) * (re - ce + 45.0f), oz = sinf(th) * (re - ce + 45.0f), ix = cosf(th) * (re - ce - 33.0f), iz = sinf(th) * (re - ce - 33.0f);
            WaterKind wk;
            ancho += world_water(w, ox, oz, 0.0f, &wk) > world_height(w, ox, oz) && wk == WATER_CANAL && world_water(&antes, ox, oz, 0.0f, NULL) <= world_height(&antes, ox, oz);
            orilla += world_water(w, ix, iz, 0.0f, NULL) <= world_height(w, ix, iz) && fabsf(world_height(w, ix, iz) - world_height(&antes, ix, iz)) < 0.01f;
        }
        CHECK(canal > 20 && ancho > canal * 9 / 10 && orilla > canal * 9 / 10);
    }
}

// Los puentes de los arroyos (v0.18.10, docs/AGUA.md «Los puentes»), en lugar del de OpenGameArt: el completo o, en una
// quebrada, las rampas y los tramos. En tres mundos: siempre los mismos, en tantos pueblos como el de antes o mas, y lejos
// de los pueblos y sus campos.
//  - El completo: una sola pieza, estirada de 1 a PUENTE_ARROYO_ESTIRA; el tablero sin cortes de punta a punta, arriba en
//    el medio; el agua bajo el arco, con sus vigas encima; los estribos, sin pisar lo hondo; las puntas, al ras del suelo
//    seco (o enterradas en la cuesta hasta 1 m). Sus barandas: por el medio se pasa, por encima de ellas no.
//  - El de modulos: una rampa en cada punta y tramos de hasta 16 m de luz, 2,5 m o mas sobre el agua.
static void test_puentes_arroyo(void) {
    static World aw;
    const unsigned seeds[] = { 1206u, 42u, 7u };
    const PuenteForma *completo = puente_forma(PUENTE_COMPLETO), *rampa = puente_forma(PUENTE_RAMPA);
    int puentes = 0, completos = 0, modulos = 0, antes = 0;
    PuenteLargo uno = { 0 };
    for (int si = 0; si < 3; si++) {
        world_generate(&aw, seeds[si]);
        int aca = 0;
        for (int i = 0; i < aw.settlement_count; i++) {
            float sx = aw.settlements[i].x, sz = aw.settlements[i].z;
            DecorBridge viejo;
            antes += decor_bridge(&aw, sx, sz, &viejo);
            PuenteLargo p, p2;
            if (!decor_bridge_creek(&aw, sx, sz, &p)) continue;
            CHECK(decor_bridge_creek(&aw, sx, sz, &p2) && memcmp(&p, &p2, sizeof p) == 0);
            puentes++, aca++;
            CHECK(p.agua == WATER_RIVER && fabsf(p.ux * p.ux + p.uz * p.uz - 1.0f) < 1e-3f);
            float punta = 0.5f * p.luz + rampa->largo;
            if (p.piezas == 1) {
                const PuentePieza *q = &p.pieza[0];
                completos++, uno = p;
                CHECK(q->modulo == PUENTE_COMPLETO && q->stretch >= 1.0f && q->stretch <= PUENTE_ARROYO_ESTIRA + 1e-4f);
                CHECK(fabsf(punta - 0.5f * completo->largo * q->stretch) < 1e-3f && fabsf(q->x - p.x) + fabsf(q->z - p.z) < 1e-3f);
                float antes_deck = -1e9f;
                for (float s = -punta + 0.1f; s <= punta - 0.1f; s += 0.25f) {
                    float deck = puente_tablero(&p, p.x + p.ux * s, p.z + p.uz * s, NULL);
                    CHECK(deck > -1e8f && (antes_deck < -1e8f || fabsf(deck - antes_deck) < 0.35f));
                    antes_deck = deck;
                }
                float medio = puente_tablero(&p, p.x, p.z, NULL), wl = world_water(&aw, p.x, p.z, 0.0f, NULL);
                CHECK(fabsf(medio - (q->y + puente_modulo_tablero(PUENTE_COMPLETO, q->stretch, 0.0f))) < 1e-3f && medio > q->y + 1.8f);
                CHECK(wl > world_height(&aw, p.x, p.z) && q->y + 1.3f >= wl); // el agua bajo el arco; sus vigas, encima
                for (int e = -1; e <= 1; e += 2) {
                    for (float s = PUENTE_ESTRIBO * q->stretch; s < punta; s += 0.25f) { // el estribo, sin pisar lo hondo
                        float x = p.x + p.ux * s * (float)e, z = p.z + p.uz * s * (float)e;
                        CHECK(world_water(&aw, x, z, 0.0f, NULL) <= world_height(&aw, x, z) + 1.0f);
                    }
                    float x = p.x + p.ux * punta * (float)e, z = p.z + p.uz * punta * (float)e, g = world_height(&aw, x, z);
                    float deck = puente_tablero(&p, p.x + p.ux * (punta - 0.1f) * (float)e, p.z + p.uz * (punta - 0.1f) * (float)e, NULL);
                    CHECK(deck - g <= 0.45f && g - deck <= 1.05f && world_water(&aw, x, z, 0.0f, NULL) < g);
                }
            } else {
                modulos++;
                int rampas = 0;
                for (int k = 0; k < p.piezas; k++) rampas += p.pieza[k].modulo == PUENTE_RAMPA;
                CHECK(p.piezas >= 3 && rampas == 2 && p.pieza[0].modulo == PUENTE_RAMPA && p.luz < 16.0f + 1e-3f);
                float wl_max = -1e9f;
                for (float s = -punta + 0.05f; s <= punta - 0.05f; s += 0.25f) {
                    float x = p.x + p.ux * s, z = p.z + p.uz * s, g = world_height(&aw, x, z), wl = world_water(&aw, x, z, 0.0f, NULL);
                    CHECK(puente_tablero(&p, x, z, NULL) > -1e8f);
                    if (wl > g) wl_max = fmaxf(wl_max, wl);
                }
                CHECK(wl_max > -1e8f && p.tablero >= wl_max + 2.5f - 0.01f);
                for (int e = -1; e <= 1; e += 2) {
                    float x = p.x + p.ux * punta * (float)e, z = p.z + p.uz * punta * (float)e, g = world_height(&aw, x, z);
                    float deck = puente_tablero(&p, p.x + p.ux * (punta - 0.1f) * (float)e, p.z + p.uz * (punta - 0.1f) * (float)e, NULL);
                    CHECK(deck - g <= 0.45f && world_water(&aw, x, z, 0.0f, NULL) < g);
                }
            }
            for (int j = 0; j < aw.settlement_count; j++) {
                float dx = aw.settlements[j].x - p.x, dz = aw.settlements[j].z - p.z, a = fminf(fmaxf(dx * p.ux + dz * p.uz, -punta), punta);
                float qx = dx - p.ux * a, qz = dz - p.uz * a;
                CHECK(sqrtf(qx * qx + qz * qz) > (aw.settlements[j].kind == SETTLE_CAPITAL ? CITY_FIELDS_R1 : VILLAGE_FIELDS_R1));
            }
        }
        CHECK(aca >= 4);
    }
    CHECK(completos >= 5 && modulos >= 3 && puentes >= antes);
    // Las barandas del completo: en el medio del tablero no frenan; donde estan, si.
    SweepShape sh[16];
    float depth, nx, nz, deck = puente_tablero(&uno, uno.x, uno.z, NULL), lado = completo->medio_ancho + PUENTE_BARANDA;
    int n = puente_obstaculos(&uno, uno.x, uno.z, deck, 2.0f, sh, 16), libre = 1, frena = 0;
    CHECK(completos > 0 && n >= 2);
    for (int k = 0; k < n; k++) {
        libre = libre && !sweep_overlap(&sh[k], uno.x, uno.z, 0.35f, &depth, &nx, &nz);
        frena = frena || sweep_overlap(&sh[k], uno.x - uno.uz * lado, uno.z + uno.ux * lado, 0.35f, &depth, &nx, &nz);
    }
    CHECK(libre && frena);
}

// Las pilas de los puentes largos, los del canal y los de modulos de los arroyos (docs/AGUA.md, «Los puentes»): nunca una
// sobre otra. En cada junta de los tramos, una sola pila, sin estirar, con su tope en la base de los tramos: la baja si
// llega al suelo mas bajo de su planta; si no, la alta y, si tampoco llega, debajo de ella los cimientos, uno sobre otro
// (cada uno con su tope en la base del de arriba) hasta pasar de ese suelo, el ultimo enterrado menos que su alto. Las
// formas (src/sim/puentes.inc): la pila alta, mas alta que la baja y con su planta; el cimiento, mas bajo que la alta y
// con la planta de su zocalo; los soportes no se caminan. Las piezas, con lugar de sobra (PUENTE_PIEZAS_MAX). Y lo que
// frena: abajo, junto a los cimientos, la pila alta de su junta; en el tablero, sobre ella, nada.
// Las murallas de piezas (src/sim/murallas.h): en cada capital de tres mundos, la ciudadela de su cultura
// (docs/PLAN_CIUDADELAS.md): una torre en cada esquina de su linea (y dos en cada antemuro, y cuatro en el recinto de
// adentro del desierto), sus puertas en el medio de sus tramos (con el hueco de CITY_GATE_HALF libre y sus cuerpos a
// los lados), las escaleras de su cultura y lo de cada region. El adarve se pisa solo desde arriba; la escalera sube de a
// menos de MURALLA_ESCALON hasta el adarve y de su descanso se pasa al muro (de costado, o derecho la que va hacia
// adentro); abajo los muros chocan y arriba no (los cortos, que van junto a las torres, pueden rozar su planta); las
// torres son modelos (la de cada region) y su puerta lleva a la terraza.
static void test_murallas(void) {
    static const char *IDS[MURALLA_MODULOS] = { "empalizada", "empalizada_corta", "muro_piedra", "muro_piedra_corto", "muro_adobe",
                                                "muro_adobe_corto", "puerta_madera", "puerta_adobe", "hoja_madera_izq", "hoja_madera_der",
                                                "hoja_adobe_izq", "hoja_adobe_der", "torre_adobe", "escalera_madera", "torre_madera",
                                                "torre_piedra", "torre_redonda", "torreon_redondo", "torre_puerta", "terraza_adobe",
                                                "empalizada_pendiente", "empalizada_escalonada", "empalizada_quiebre",
                                                "muro_piedra_escalonado", "muro_piedra_quiebre", "muro_adobe_escalonado",
                                                "muro_adobe_quiebre" };
    for (int k = 0; k < MURALLA_MODULOS; k++) {
        const MurallaForma *f = muralla_forma((MurallaModulo)k);
        char id[64];
        snprintf(id, sizeof(id), "estructura.muralla.%s", IDS[k]);
        CHECK(!strcmp(f->id, id) && f->largo > 1.0f && f->alto > 2.0f && f->x0 < 0.0f && f->x1 > 0.0f);
    }
    for (int k = MURO_EMPALIZADA; k <= MURO_PUERTA_ADOBE; k++) { // lo que se camina: adentro del muro, entre su cara y el parapeto
        const MurallaForma *f = muralla_forma((MurallaModulo)k);
        CHECK(f->ax0 < f->ax1 && f->ax0 >= f->x0 - 0.01f && f->ax1 < f->x1 && f->tope > f->adarve + 0.2f);
        CHECK(k <= MURO_EMPALIZADA_CORTA ? fabsf(f->adarve - 2.88f) < 0.2f : fabsf(f->adarve - CITY_WALL_HEIGHT) < 0.2f);
    }
    CHECK(fabsf(muralla_forma(MURO_PUERTA_MADERA)->hueco - CITY_GATE_HALF) < 0.01f && fabsf(muralla_forma(MURO_PUERTA_ADOBE)->hueco - CITY_GATE_HALF) < 0.01f);
    CHECK(muralla_muro(REGION_STEPPE) == MURO_EMPALIZADA && muralla_muro(REGION_DESERT) == MURO_ADOBE && muralla_muro(REGION_FOREST) == MURO_EMPALIZADA &&
          muralla_muro(REGION_HIGHLAND) == MURO_PIEDRA && muralla_muro(REGION_FJORD) == MURO_PIEDRA);
    static const MurallaModulo TORRES[3] = { MURO_TORRE_ADOBE, MURO_TORRE_MADERA, MURO_TORRE_PIEDRA };
    for (int k = 0; k < 3; k++) { // las torres: la terraza arriba del adarve, la puerta en su cara de adentro y su cuerpo
        const MurallaForma *f = muralla_forma(TORRES[k]);
        CHECK(f->adarve > CITY_WALL_HEIGHT + 1.5f && f->ax1 > 1.5f && f->ax1 < f->x1 && f->cuerpo > 1.5f && f->cuerpo <= f->x1);
        CHECK(f->hueco_alto > 1.9f && f->hueco_alto < 2.6f && f->hoja_x < -0.5f * f->cuerpo && f->hoja_x > f->x0 - 0.01f);
    }
    static World mw;
    static Muralla m;
    const unsigned seeds[] = { 1206u, 77u, 555u };
    int capitales = 0, malas = 0;
    for (int si = 0; si < 3; si++) {
        world_generate(&mw, seeds[si]);
        for (int i = 0; i < mw.settlement_count; i++) {
            const Settlement *s = &mw.settlements[i];
            if (!muralla_capital(&mw, i, &m)) {
                CHECK(s->kind != SETTLE_CAPITAL);
                continue;
            }
            capitales++;
            int torres = 0, puertas = 0, escaleras = 0, muros = 0;
            for (int k = 0; k < m.piezas; k++) {
                const MurallaPieza *q = &m.pieza[k];
                if (muralla_es_torre(q->modulo)) { // la de su region (en los fiordos, la redonda, y el torreon en su torre)
                    torres++;
                    malas += q->modulo != (s->region == REGION_DESERT     ? MURO_TORRE_ADOBE
                                           : s->region == REGION_HIGHLAND ? MURO_TORRE_PIEDRA
                                           : s->region == REGION_FJORD    ? (k + 1 == m.linea.keep ? MURO_TORREON : MURO_TORRE_REDONDA)
                                                                          : MURO_TORRE_MADERA);
                } else if (q->modulo == MURO_ESCALERA) escaleras++;
                else if (muralla_es_puerta(q->modulo)) {
                    puertas++;
                    bool adentro = m.linea.inner > 0.0f && (q->variante == MURALLA_PUERTA_ADENTRO || q->variante == MURALLA_PUERTA_ADENTRO + 1);
                    CHECK(q->modulo == muralla_puerta((Region)s->region) && (q->variante < m.linea.gates || adentro));
                    // En el medio del tramo de su puerta (las del recinto de adentro, en el medio de su lado y del opuesto): el
                    // hueco libre, sus cuerpos a los lados.
                    float mx, mz, ox, oz, signo = q->variante == MURALLA_PUERTA_ADENTRO ? 1.0f : -1.0f;
                    if (adentro) ox = cosf(m.linea.inner_yaw), oz = sinf(m.linea.inner_yaw), mx = signo * ox * m.linea.inner, mz = signo * oz * m.linea.inner;
                    else city_line_gate_mid(&m.linea, q->variante, &mx, &mz, &ox, &oz);
                    float gx = s->x + mx, gz = s->z + mz;
                    CHECK(fabsf(q->x - gx) < 0.05f && fabsf(q->z - gz) < 0.05f);
                    SweepShape sh[64];
                    int n = muralla_obstaculos(&m, gx, gz, q->y, 6.0f, sh, 64);
                    float dep, nx, nz;
                    bool libre = true, lado = false;
                    for (int j = 0; j < n; j++) {
                        libre &= !sweep_overlap(&sh[j], gx, gz, 0.35f, &dep, &nx, &nz);
                        lado |= sweep_overlap(&sh[j], gx - oz * (CITY_GATE_HALF + 1.0f), gz + ox * (CITY_GATE_HALF + 1.0f), 0.35f, &dep, &nx, &nz);
                    }
                    malas += !libre || !lado;
                } else if (q->modulo == muralla_muro((Region)s->region) || q->modulo == muralla_muro((Region)s->region) + 1) {
                    muros++;
                    CHECK(q->largo > 0.6f && q->largo < 1.45f);
                }
            }
            // Por cultura: el anillo, una escalera en cada tramo de muro; el ovalo, cuatro derechas hacia adentro; la cresta,
            // cuatro; el promontorio, tres; el desierto, una junto a cada esquina y dos en el recinto de adentro.
            static const int ESCALERAS[CITADEL_STYLES] = { 8, 4, 4, 3, 6, 0 };
            int adentro = m.linea.inner > 0.0f;
            CHECK(torres == m.linea.n + (m.linea.barbican ? 2 * m.linea.gates : 0) + 4 * adentro && puertas == m.linea.gates + 2 * adentro &&
                  escaleras == ESCALERAS[m.linea.style] && muros >= 2 * m.linea.n && m.linea.style == city_citadel_style((Region)s->region));
            CHECK(m.piezas <= MURALLA_PIEZAS_MAX);
            for (int k = 0; k < m.piezas; k++) {
                const MurallaPieza *q = &m.pieza[k];
                float at[3], ground = world_height(&mw, q->x, q->z);
                if (muralla_punto_adarve(&m, k, 0.0f, at)) { // el adarve: desde arriba se pisa; desde el suelo, no; arriba no choca
                    SweepShape sh[64];
                    int n = muralla_obstaculos(&m, at[0], at[2], at[1], 2.0f, sh, 64);
                    float dep, nx, nz;
                    bool choca = false;
                    for (int j = 0; j < n; j++) choca |= sweep_overlap(&sh[j], at[0], at[2], 0.3f, &dep, &nx, &nz);
                    bool corto = q->modulo == MURO_EMPALIZADA_CORTA || q->modulo == MURO_PIEDRA_CORTO || q->modulo == MURO_ADOBE_CORTO; // junto a las torres
                    malas += fabsf(muralla_adarve(&m, at[0], at[2], at[1], NULL) - at[1]) > 0.01f || muralla_adarve(&m, at[0], at[2], ground, NULL) > ground + 1.0f || (choca && !corto);
                    if (q->modulo == MURO_PUERTA_MADERA || q->modulo == MURO_PUERTA_ADOBE) // abajo, el muro choca (el del porton, al lado del hueco)
                        muralla_punto_adarve(&m, k, 0.8f, at);
                    n = muralla_obstaculos(&m, at[0], at[2], q->y, 2.0f, sh, 64);
                    choca = false;
                    for (int j = 0; j < n; j++) choca |= sweep_overlap(&sh[j], at[0], at[2], 0.3f, &dep, &nx, &nz);
                    malas += !choca;
                }
                if (q->modulo == MURO_ESCALERA) { // de su pie (+Z) a su descanso (-Z), y del descanso al adarve (+X; la derecha, por su -Z)
                    const MurallaForma *e = muralla_forma(MURO_ESCALERA);
                    float ux = cosf(q->yaw), uz = -sinf(q->yaw), l = 0.5f * e->largo * q->escala, xm = 0.5f * (e->ax0 + e->ax1) * q->escala;
                    float y = q->y + e->perfil[MURALLA_MUESTRAS - 1] * q->escala, sube = 0.0f;
                    for (float lz = l - 0.3f; lz > -l + 0.3f; lz -= 0.25f) {
                        float px = q->x + ux * xm - uz * lz, pz = q->z + uz * xm + ux * lz, d = muralla_adarve(&m, px, pz, y, NULL);
                        if (d < -1e8f) { malas++; break; }
                        sube = fmaxf(sube, d - y), y = d;
                    }
                    malas += sube > MURALLA_ESCALON || fabsf(y - (q->y + e->adarve * q->escala)) > 0.3f;
                    float tx = q->variante ? 0.0f : 1.0f, tz = q->variante ? -1.0f : 0.0f, hasta = q->variante ? 0.8f * q->escala + 1.2f : e->x1 * q->escala + 1.0f - xm;
                    for (float u = 0.0f; u < hasta; u += 0.25f) { // hacia el muro, siempre algo que pisar
                        float lx = xm + tx * u, lz = -l + 0.8f * q->escala + tz * u, px = q->x + ux * lx - uz * lz, pz = q->z + uz * lx + ux * lz;
                        float d = muralla_adarve(&m, px, pz, y, NULL);
                        if (d < -1e8f) { malas++; break; }
                        y = d;
                    }
                }
                if (muralla_es_torre(q->modulo)) { // la puerta lleva arriba
                    float pt[3], tp[3];
                    bool bajo = false;
                    muralla_torre_puerta(&m, k, pt);
                    muralla_torre_tope(&m, k, tp);
                    int t0 = muralla_torre_cerca(&m, pt[0], pt[2], pt[1], 1.6f, &bajo);
                    malas += t0 != k || !bajo || tp[1] < q->y + 3.0f;
                    int t1 = muralla_torre_cerca(&m, tp[0], tp[2], tp[1], 1.6f, &bajo);
                    malas += t1 != k || bajo || fabsf(muralla_adarve(&m, tp[0], tp[2], tp[1], NULL) - tp[1]) > 0.01f;
                }
            }
        }
    }
    CHECK(capitales >= 9 && malas == 0);
}

// Los fuertes con su guarnicion y las fortalezas derruidas, de piezas (muralla_sitio): en tres mundos, de 4 a 6 fuertes,
// todos al final de los sitios (los de antes quedan con sus indices); cada fuerte, al estilo de su region
// (docs/PLAN_CIUDADELAS.md), con una torre en cada esquina de su linea (con su puerta y su terraza), su porton (el hueco
// libre), las escaleras de su estilo y sus muros; cada fortaleza derruida, solo piezas rotas: ni adarve, ni escalera,
// ni torre que se suba.
static void test_murallas_fuertes(void) {
    static World fw;
    static Muralla m;
    const unsigned seeds[] = { 1206u, 77u, 555u };
    int malas = 0, ruinas = 0;
    for (int si = 0; si < 3; si++) {
        world_generate(&fw, seeds[si]);
        int fuertes = 0, primero = -1;
        for (int i = 0; i < fw.site_count; i++) {
            const WorldSite *st = &fw.sites[i];
            if (st->kind == SITE_FORT && primero < 0) primero = i;
            malas += primero >= 0 && st->kind != SITE_FORT && st->kind != SITE_QUEMADA; // los fuertes, al final (y despues, las tierras quemadas)
            if (!muralla_sitio(&fw, i, &m)) {
                malas += st->kind == SITE_FORT || st->kind == SITE_RUINED_FORT;
                continue;
            }
            int torres = 0, puertas = 0, escaleras = 0, muros = 0, rotas = 0;
            for (int k = 0; k < m.piezas; k++) {
                const MurallaPieza *q = &m.pieza[k];
                rotas += q->roto > 0;
                if (muralla_es_torre(q->modulo)) {
                    torres++;
                    float pt[3];
                    bool bajo = false;
                    muralla_torre_puerta(&m, k, pt);
                    malas += (muralla_torre_cerca(&m, pt[0], pt[2], pt[1], 1.6f, &bajo) == k) != (st->kind == SITE_FORT);
                } else if (q->modulo == MURO_ESCALERA) escaleras++;
                else if (muralla_es_puerta(q->modulo)) {
                    puertas++;
                    SweepShape sh[64];
                    int n = muralla_obstaculos(&m, q->x, q->z, q->y, 4.0f, sh, 64);
                    float dep, nx, nz;
                    for (int j = 0; j < n && st->kind == SITE_FORT; j++) malas += sweep_overlap(&sh[j], q->x, q->z, 0.35f, &dep, &nx, &nz);
                } else muros++;
                float at[3];
                if (q->modulo <= MURO_PUERTA_ADOBE) malas += muralla_punto_adarve(&m, k, 0.0f, at) == (st->kind != SITE_FORT); // el adarve, solo en el fuerte
            }
            if (st->kind == SITE_FORT) { // las escaleras: el poligono de la estepa seca, el ovalo, la cresta y el promontorio,
                // dos; el cuadrado del desierto, una
                static const int ESCALERAS_FUERTE[CITADEL_STYLES] = { 0, 2, 2, 2, 1, 2 };
                fuertes++;
                malas += torres != m.linea.n || puertas != 1 || escaleras != ESCALERAS_FUERTE[m.linea.style] || muros < m.linea.n - 1 || rotas != 0;
            } else {
                ruinas++;
                malas += rotas != m.piezas || escaleras != 0 || m.piezas == 0;
            }
        }
        CHECK(fuertes >= 4 && fuertes <= 6 && fw.site_count <= SITES_MAX);
    }
    CHECK(ruinas >= 30 && malas == 0);
}

// El bosque desde arriba (docs/MUNDO.md, «El bosque desde arriba»; las vistas del usuario en arte/fuentes/mundo/bosque):
// rodales cerrados y claros de pasto. En tres mundos, de lo que es bosque en tierra firme: abierto, de un sexto a casi
// la mitad; cerrado, al menos la mitad; los bordes, de varios metros (nada salta de golpe); la vega de los rios, mas
// abierta que el resto; y siempre igual para la misma semilla. En los rodales, arboles en casi todos sus lugares, de
// pinos casi todos; en los claros, sueltos (o en grupitos), con mas arces; en el claro, mas pasto y flores, y en el
// rodal, mas helechos.
static void test_bosque_claros(void) {
    static World fw;
    const unsigned seeds[] = { 1206u, 77u, 555u };
    double primera = 0.0;
    for (int si = 0; si < 3; si++) {
        world_generate(&fw, seeds[si]);
        int n = 0, abiertos = 0, cerrados = 0, rio = 0;
        double suma = 0.0, suma_rio = 0.0, firma = 0.0;
        float salto = 0.0f;
        for (float x = -3000.0f; x <= 3000.0f; x += 24.0f)
            for (float z = -3000.0f; z <= 3000.0f; z += 24.0f) {
                float k[REGION_COUNT];
                world_region_weights_soft(&fw, x, z, k);
                if (k[REGION_FOREST] < 0.9f || world_water(&fw, x, z, 0.0f, NULL) > world_height(&fw, x, z)) continue;
                float o = world_forest_open(&fw, x, z);
                CHECK(o >= 0.0f && o <= 1.0f);
                n++, suma += o, firma += o * (double)(n % 7 + 1);
                abiertos += o > 0.7f, cerrados += o < 0.3f;
                salto = fmaxf(salto, fmaxf(fabsf(world_forest_open(&fw, x + 1.0f, z) - o), fabsf(world_forest_open(&fw, x, z + 1.0f) - o)));
                if (world_river_bank(&fw, x, z, NULL) > 0.05f) rio++, suma_rio += o;
            }
        CHECK(n > 5000);
        if (n == 0) continue;
        CHECK((float)abiertos / (float)n > 0.16f && (float)abiertos / (float)n < 0.48f && (float)cerrados / (float)n > 0.45f);
        CHECK(salto < 0.3f); // los bordes, de varios metros
        CHECK(rio > 20 && suma_rio / rio > suma / n + 0.2); // la vega, mas abierta
        if (si == 0) primera = firma;
    }
    world_generate(&fw, seeds[0]); // la misma semilla, el mismo bosque
    double otra = 0.0;
    int n = 0;
    for (float x = -3000.0f; x <= 3000.0f; x += 24.0f)
        for (float z = -3000.0f; z <= 3000.0f; z += 24.0f) {
            float k[REGION_COUNT];
            world_region_weights_soft(&fw, x, z, k);
            if (k[REGION_FOREST] < 0.9f || world_water(&fw, x, z, 0.0f, NULL) > world_height(&fw, x, z)) continue;
            n++, otra += world_forest_open(&fw, x, z) * (double)(n % 7 + 1);
        }
    CHECK(otra == primera);
    // Los arboles y las matas.
    float forest[REGION_COUNT] = { 0 };
    forest[REGION_FOREST] = 1.0f;
    for (int i = 0; i <= 10; i++) {
        float c = (float)i / 10.0f;
        CHECK(flora_forest_trees(0.0f, c) > 0.9f && flora_forest_trees(1.0f, c) < 0.7f && flora_forest_trees(1.0f, c) >= 0.05f);
    }
    CHECK(flora_forest_trees(1.0f, 0.0f) < 0.1f && flora_forest_trees(1.0f, 1.0f) > 0.4f);
    int arces[2] = { 0, 0 };
    for (int i = 0; i < 1000; i++) {
        float r = ((float)i + 0.5f) / 1000.0f;
        arces[0] += flora_tree_kind_open(forest, 0.0f, 0.0f, r) == TREE_MAPLE;
        arces[1] += flora_tree_kind_open(forest, 0.0f, 1.0f, r) == TREE_MAPLE;
        CHECK(flora_tree_kind_open(forest, 0.0f, FLORA_OPEN_MEDIO, r) == flora_tree_kind(forest, 0.0f, r));
    }
    CHECK(arces[0] < 150 && arces[1] > 300);
    CHECK(flora_density_open(FLORA_GRASS, forest, 0.0f, 1.0f) > 2.0f * flora_density_open(FLORA_GRASS, forest, 0.0f, 0.0f));
    CHECK(flora_density_open(FLORA_FLOWER, forest, 0.0f, 1.0f) > 3.0f * flora_density_open(FLORA_FLOWER, forest, 0.0f, 0.0f));
    CHECK(flora_density_open(FLORA_FERN, forest, 0.0f, 0.0f) > 3.0f * flora_density_open(FLORA_FERN, forest, 0.0f, 1.0f));
    CHECK(flora_density(FLORA_FERN, forest, 0.0f) == flora_density_open(FLORA_FERN, forest, 0.0f, FLORA_OPEN_MEDIO));
}

// Los senderos del bosque (world_trail): en cada mundo hay, pero poco (de un 0,2 % a un 5 % de lo del bosque);
// sobre su linea, marcados; a mas de 1,5 m, nada; en los claros, mas marcados que bajo los rodales.
static void test_bosque_senderos(void) {
    static World fw;
    const unsigned seeds[] = { 1206u, 77u, 555u };
    for (int si = 0; si < 3; si++) {
        world_generate(&fw, seeds[si]);
        int n = 0, en = 0, linea_claro = 0, linea_rodal = 0, malos = 0;
        double suma_claro = 0.0, suma_rodal = 0.0;
        for (float x = -3000.0f; x <= 3000.0f; x += 5.0f)
            for (float z = -3000.0f; z <= 3000.0f; z += 37.0f) {
                float k[REGION_COUNT];
                world_region_weights_soft(&fw, x, z, k);
                if (k[REGION_FOREST] < 0.9f) continue;
                float t = world_trail(&fw, x, z), d = world_trail_dist(&fw, x, z);
                n++, en += t > 0.5f;
                malos += t < 0.0f || t > 1.0f || (d > 1.5f && t > 0.0f);
                if (d < 0.3f) {
                    float o = world_forest_open(&fw, x, z);
                    malos += t < 0.3f;
                    if (o > 0.8f) linea_claro++, suma_claro += t;
                    if (o < 0.2f) linea_rodal++, suma_rodal += t;
                }
            }
        CHECK(n > 10000 && malos == 0);
        if (n == 0) continue;
        CHECK((float)en / (float)n > 0.002f && (float)en / (float)n < 0.05f);
        CHECK(linea_claro > 5 && linea_rodal > 5);
        if (linea_claro && linea_rodal) CHECK(suma_claro / linea_claro > suma_rodal / linea_rodal + 0.3);
    }
}

// Las playas de cantos de las curvas (world_river_bank, como en las vistas del usuario): en las curvas cerradas de los
// rios (el seno del giro, mas de 0,5), la playa llega mas lejos del lado de adentro que del de afuera, donde queda la
// barranca. En tres mundos.
static void test_bosque_agua(void) {
    static World fw;
    const unsigned seeds[] = { 1206u, 77u, 555u };
    int curvas = 0, bien = 0;
    for (int si = 0; si < 3; si++) {
        world_generate(&fw, seeds[si]);
        for (int i = 0; i < fw.river_count; i++) {
            const River *r = &fw.rivers[i];
            if (r->kind == RIVER_BRAIDED) continue;
            for (int k = 1; k + 2 < r->n; k += 3) {
                float ux = r->x[k] - r->x[k - 1], uz = r->z[k] - r->z[k - 1], vx = r->x[k + 2] - r->x[k + 1], vz = r->z[k + 2] - r->z[k + 1];
                float lu = sqrtf(ux * ux + uz * uz), lv = sqrtf(vx * vx + vz * vz);
                float dx = r->x[k + 1] - r->x[k], dz = r->z[k + 1] - r->z[k], l = sqrtf(dx * dx + dz * dz);
                if (lu < 1.0f || lv < 1.0f || l < 1.0f) continue;
                float turn = (ux * vz - uz * vx) / (lu * lv);
                if (fabsf(turn) < 0.5f) continue;
                // El medio del tramo y su normal del lado hacia donde dobla (lo de adentro).
                float mx = 0.5f * (r->x[k] + r->x[k + 1]), mz = 0.5f * (r->z[k] + r->z[k + 1]), sg = turn > 0.0f ? 1.0f : -1.0f;
                float nx = -dz / l * sg, nz = dx / l * sg, rw = fmaxf(r->width, r->wide[k]), d = rw * 3.6f + 3.0f;
                float adentro = world_river_bank(&fw, mx + nx * d, mz + nz * d, NULL), afuera = world_river_bank(&fw, mx - nx * d, mz - nz * d, NULL);
                curvas++, bien += adentro > afuera + 0.05f;
            }
        }
    }
    CHECK(curvas >= 10 && bien * 10 >= curvas * 7);
}

// Las ciudadelas del mundo, por cultura y region (docs/PLAN_CIUDADELAS.md; las vistas del usuario en
// arte/fuentes/mundo/ciudadelas). En cada capital de tres mundos, la linea de su estilo, siempre la misma: cerrada, en
// orden y convexa; sus torres a no mas de 47 m del centro (adentro de la huella de la capital) y en seco, igual que el
// medio de cada tramo; sus puertas, en tramos que alcanzan para el porton. Desde afuera se llega al centro, y del centro
// afuera, siguiendo el rodeo (city_line_route) sin cruzar nunca el muro. Las casas y los barrios, adentro y lejos del
// muro; los campos y los corrales, afuera. Cada estilo de capital, en cada mundo. Y el anillo de la estepa es el de antes.
static void test_ciudadelas(void) {
    static World cw;
    const unsigned seeds[] = { 1206u, 77u, 555u };
    int capitales = 0, malas = 0, estilos[CITADEL_STYLES] = { 0 }, stuck = 0, crossed = 0, walks = 0, casas = 0;
    for (int si = 0; si < 3; si++) {
        world_generate(&cw, seeds[si]);
        for (int i = 0; i < cw.settlement_count; i++) {
            const Settlement *s = &cw.settlements[i];
            CityLine l, otra;
            if (!city_line_plan(&cw, i, &l)) {
                malas += s->kind == SETTLE_CAPITAL;
                continue;
            }
            capitales++, estilos[l.style]++;
            city_line_plan(&cw, i, &otra);
            malas += memcmp(&l, &otra, sizeof(l)) != 0 || l.style != city_citadel_style((Region)s->region);
            malas += l.n < 4 || l.n > CITY_LINE_MAX || l.gates < 1 || l.gates > CITY_GATES || l.a[l.n - 1] - l.a[0] >= 2.0f * PI_T;
            for (int k = 0; k < l.n; k++) {
                int j = (k + 1) % l.n, h = (k + 2) % l.n;
                float r = sqrtf(l.x[k] * l.x[k] + l.z[k] * l.z[k]), ex = l.x[j] - l.x[k], ez = l.z[j] - l.z[k];
                float mx = 0.5f * (l.x[k] + l.x[j]), mz = 0.5f * (l.z[k] + l.z[j]);
                malas += r > 47.01f || r < 26.0f || (k > 0 && l.a[k] <= l.a[k - 1]);    // en la huella, en orden
                malas += ex * (l.z[h] - l.z[k]) - ez * (l.x[h] - l.x[k]) < -0.01f;    // convexa
                malas += world_water(&cw, s->x + l.x[k], s->z + l.z[k], 0.0f, NULL) > world_height(&cw, s->x + l.x[k], s->z + l.z[k]) - 0.05f;
                malas += world_water(&cw, s->x + mx, s->z + mz, 0.0f, NULL) > world_height(&cw, s->x + mx, s->z + mz) - 0.05f;
            }
            for (int g = 0; g < l.gates; g++) { // el tramo de cada puerta: el porton y sus torres
                int a = l.gate_seg[g], b = (a + 1) % l.n;
                float len = a >= 0 && a < l.n ? sqrtf((l.x[b] - l.x[a]) * (l.x[b] - l.x[a]) + (l.z[b] - l.z[a]) * (l.z[b] - l.z[a])) : 0.0f;
                malas += len < 12.0f || city_line_gate(&l, a) != g;
            }
            malas += !city_line_inside(&l, 0.0f, 0.0f) || city_line_inside(&l, l.reach + 1.0f, 0.0f);
            for (int k = 0; k < 6; k++) { // de afuera al centro y de vuelta, a paso de medio metro
                float ao = (float)k * 1.047f + 0.3f, ro = l.reach + 4.0f, ai = (float)k * 2.1f, ri = 0.4f * l.in;
                float pts[2][2] = { { cosf(ao) * ro, sinf(ao) * ro }, { cosf(ai) * ri, sinf(ai) * ri } };
                for (int leg = 0; leg < 2; leg++, walks++) {
                    float x = pts[leg][0], z = pts[leg][1], gx = pts[1 - leg][0], gz = pts[1 - leg][1];
                    int n = 0;
                    for (; n < 900 && (x - gx) * (x - gx) + (z - gz) * (z - gz) > 0.3f; n++) {
                        float wx = gx, wz = gz;
                        city_line_route(&l, x, z, gx, gz, &wx, &wz);
                        float dx = wx - x, dz = wz - z, d = sqrtf(dx * dx + dz * dz), st = fminf(0.5f, d);
                        if (d < 1e-4f) break;
                        float nx = x + dx / d * st, nz = z + dz / d * st;
                        crossed += city_line_blocks(&l, NULL, false, x, z, nx, nz, NULL);
                        x = nx, z = nz;
                    }
                    stuck += n >= 900 || (x - gx) * (x - gx) + (z - gz) * (z - gz) > 0.3f;
                }
            }
            CityLot lots[CITY_LOTS_MAX];
            int n = city_layout(&cw, i, NULL, lots, CITY_LOTS_MAX);
            for (int k = 0; k < n; k++) { // lo de adentro, lejos del muro; lo de afuera, afuera
                float x = lots[k].x - s->x, z = lots[k].z - s->z, d = city_line_dist(&l, atan2f(z, x)) - sqrtf(x * x + z * z);
                if (lots[k].kind == LOT_FIELD || lots[k].kind == LOT_CORRAL || lots[k].kind == LOT_MERC_TENT) malas += d > -4.0f;
                else malas += d < (lots[k].kind == LOT_HOUSE ? 6.0f : 3.0f), casas += lots[k].kind == LOT_HOUSE;
            }
        }
    }
    CHECK(capitales == 15 && malas == 0);
    for (int e = 0; e < CITADEL_TERRACES; e++) CHECK(estilos[e] == 3); // cada estilo de capital, una en cada mundo
    CHECK(walks == 15 * 12 && stuck == 0 && crossed == 0 && casas >= 15 * 8);
    const CityLine *ring = city_line_ring(); // el anillo de antes
    CHECK(ring->n == CITY_WALL_SEGMENTS && ring->gates == CITY_GATES && ring->barbican && fabsf(city_line_dist(ring, 0.4f) - city_wall_dist(0.4f)) < 1e-4f);
    CHECK(fabsf(city_line_gate_angle(ring, 1) - city_gate_angle(1)) < 1e-4f && city_line_stair(ring, 1) == 1 && city_line_stair(ring, 3) == 0);
}

// La capital de los fiordos, en la costa (src/sim/world.c, fjord_cape; docs/PLAN_CIUDADELAS.md): el mar cerca (a 120 m,
// en al menos 6 de 24 direcciones), la huella y su muralla en seco, cerca del borde (la costa) y no tierra adentro, y su
// unica puerta hacia la tierra; siempre el mismo lugar para la misma semilla. Hasta el 24/12/2026 iba sobre un
// promontorio (el mar a 90 m en 10 de 24 direcciones), con hasta 34 m de desnivel bajo su muralla: el usuario la eligio en
// la costa, en lo mas llano (test_ciudadelas_en_llano).
static void test_capital_fiordos_costa(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    int halladas = 0;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        int ci = -1;
        for (int k = 0; k < w->settlement_count; k++)
            if (w->settlements[k].kind == SETTLE_CAPITAL && w->settlements[k].region == REGION_FJORD) ci = k;
        CHECK(ci >= 0);
        if (ci < 0) continue;
        const Settlement *s = &w->settlements[ci];
        int sea = 0;
        for (int k = 0; k < 24; k++) {
            float a = (float)k * 2.0f * PI_T / 24.0f, px = s->x + cosf(a) * 120.0f, pz = s->z + sinf(a) * 120.0f;
            WaterKind wk;
            sea += world_water(w, px, pz, 0.0f, &wk) > world_height(w, px, pz) - 0.05f && wk == WATER_SEA;
        }
        CHECK(sea >= 6);
        CHECK(world_region(w, s->x, s->z) == REGION_FJORD && world_footprint_dry(w, s->x, s->z, WORLD_FOOT_CAPITAL, false));
        CHECK(world_edge_distance(w, s->x, s->z) < 600.0f);
        CityLine l;
        CHECK(city_line_plan(w, ci, &l) && l.style == CITADEL_PROMONTORY && l.gates == 1);
        for (int k = 0; k < l.n; k++) { // las torres, en seco
            float tx = s->x + l.x[k], tz = s->z + l.z[k];
            CHECK(world_water(w, tx, tz, 0.0f, NULL) < world_height(w, tx, tz) - 0.3f);
        }
        float mx, mz, ox, oz; // delante de la puerta, tierra
        city_line_gate_mid(&l, 0, &mx, &mz, &ox, &oz);
        float gx = s->x + mx + ox * 10.0f, gz = s->z + mz + oz * 10.0f;
        CHECK(world_water(w, gx, gz, 0.0f, NULL) < world_height(w, gx, gz) - 0.3f);
        static World again;
        world_generate(&again, SEEDS[i]);
        CHECK(again.settlements[ci].x == s->x && again.settlements[ci].z == s->z);
        halladas++;
    }
    CHECK(halladas == (int)(sizeof(SEEDS) / sizeof(SEEDS[0])));
}

// Las piezas de los fiordos y de los fuertes de la estepa seca (de las imagenes de Gemini, docs/MODELOS_CIUDADES.md;
// src/sim/murallas.c). Sus medidas: las torres redondas, con su puerta (sin hojas) y su terraza arriba del adarve; el
// torreon, mas alto; la torre de la puerta, gruesa, con el paso de CITY_GATE_HALF y alto para las hojas de adobe; la
// terraza, con lo de arriba entre sus bordes y su escalera de adelante, que sube de a menos de MURALLA_ESCALON. En tres
// mundos: la capital de los fiordos, con sus torres redondas, el torreon en la torre de su linea (CityLine.keep), con su
// puerta que sube a su terraza y ninguna casa encima, y la torre de la puerta, que se cruza por su paso de afuera adentro
// sin chocar y choca a los lados; cada fuerte de la estepa seca, con sus dos terrazas, a las que se sube por su escalera
// y que abajo chocan.
static void test_murallas_fiordos_terrazas(void) {
    const MurallaForma *tr = muralla_forma(MURO_TORRE_REDONDA), *to = muralla_forma(MURO_TORREON);
    const MurallaForma *tp = muralla_forma(MURO_TORRE_PUERTA), *te = muralla_forma(MURO_TERRAZA);
    CHECK(tr->cuerpo > 2.5f && tr->cuerpo <= tr->x1 + 0.01f && tr->adarve > CITY_WALL_HEIGHT + 1.5f && tr->ax1 > 1.0f && tr->hueco_alto == 0.0f);
    CHECK(to->cuerpo > 4.5f && to->adarve > tr->adarve && to->ax1 > 2.0f && to->hueco_alto == 0.0f && fabsf(to->x1 - CITY_KEEP_R) < 0.5f);
    CHECK(fabsf(tp->hueco - CITY_GATE_HALF) < 0.01f && tp->hueco_alto >= muralla_forma(MURO_HOJA_ADOBE_IZQ)->alto && tp->hoja_x > 0.0f &&
          tp->hoja_x < tp->x1 && tp->x1 - tp->x0 > 4.0f && tp->alto > CITY_WALL_HEIGHT + 2.0f && tp->largo > 6.0f);
    CHECK(te->adarve > 1.2f && te->adarve < 2.8f && te->ax0 < te->ax1 && te->hueco > 0.5f && te->x0 < te->ax0 && te->x1 > te->ax1);
    int escalon = 0, k = MURALLA_MUESTRAS - 1;
    for (; k > 0 && te->perfil[k] < te->adarve - 0.1f; k--) escalon += te->perfil[k - 1] - te->perfil[k] > MURALLA_ESCALON;
    CHECK(escalon == 0 && k > 0 && te->perfil[MURALLA_MUESTRAS - 1] < 0.5f);
    CHECK(muralla_puerta(REGION_FJORD) == MURO_TORRE_PUERTA && muralla_es_puerta(MURO_TORRE_PUERTA) && muralla_es_torre(MURO_TORREON) &&
          muralla_es_torre(MURO_TORRE_REDONDA) && !muralla_es_torre(MURO_TERRAZA) && !muralla_es_puerta(MURO_TERRAZA));
    static World mw;
    static Muralla m;
    const unsigned seeds[] = { 1206u, 77u, 555u };
    int capitales = 0, fuertes = 0, malas = 0;
    for (int si = 0; si < 3; si++) {
        world_generate(&mw, seeds[si]);
        for (int i = 0; i < mw.settlement_count; i++) {
            const Settlement *s = &mw.settlements[i];
            if (s->kind != SETTLE_CAPITAL || s->region != REGION_FJORD || !muralla_capital(&mw, i, &m)) continue;
            capitales++;
            int keep = m.linea.keep - 1, redondas = 0, torreones = 0, puertas = 0;
            malas += keep < 0 || keep >= m.linea.n;
            if (keep < 0 || keep >= m.linea.n) continue;
            for (int k2 = 0; k2 < m.piezas; k2++) {
                const MurallaPieza *q = &m.pieza[k2];
                redondas += q->modulo == MURO_TORRE_REDONDA, torreones += q->modulo == MURO_TORREON;
                if (q->modulo == MURO_TORREON) { // en su torre de la linea; su puerta lleva a su terraza
                    float pt[3], tope[3];
                    bool bajo = false;
                    muralla_torre_puerta(&m, k2, pt);
                    muralla_torre_tope(&m, k2, tope);
                    malas += k2 != keep || fabsf(q->x - (s->x + m.linea.x[keep])) > 0.05f || fabsf(q->z - (s->z + m.linea.z[keep])) > 0.05f;
                    malas += muralla_torre_cerca(&m, pt[0], pt[2], pt[1], 1.6f, &bajo) != k2 || !bajo || tope[1] < q->y + 8.0f;
                }
                if (q->modulo == MURO_TORRE_PUERTA) { // de afuera adentro por su paso, a medio metro por paso: nada choca
                    puertas++;
                    float ux = cosf(q->yaw), uz = -sinf(q->yaw), dep, nx, nz;
                    SweepShape sh[64];
                    for (float u = tp->x1 + 2.0f; u > tp->x0 - 2.0f; u -= 0.5f) {
                        float px = q->x + ux * u, pz = q->z + uz * u;
                        int n = muralla_obstaculos(&m, px, pz, q->y, 2.0f, sh, 64);
                        for (int j = 0; j < n; j++) malas += sweep_overlap(&sh[j], px, pz, 0.35f, &dep, &nx, &nz);
                    }
                    float lx = 0.5f * (tp->x0 + tp->x1), lz = tp->hueco + 1.0f, px = q->x + ux * lx - uz * lz, pz = q->z + uz * lx + ux * lz;
                    int n = muralla_obstaculos(&m, px, pz, q->y, 2.0f, sh, 64);
                    bool lado = false;
                    for (int j = 0; j < n; j++) lado |= sweep_overlap(&sh[j], px, pz, 0.35f, &dep, &nx, &nz);
                    malas += !lado;
                }
            }
            malas += torreones != 1 || redondas != m.linea.n - 1 || puertas != m.linea.gates;
            CityLot lots[CITY_LOTS_MAX];
            int n = city_layout(&mw, i, NULL, lots, CITY_LOTS_MAX);
            for (int j = 0; j < n; j++) { // ninguna casa sobre el torreon
                float dx = lots[j].x - (s->x + m.linea.x[keep]), dz = lots[j].z - (s->z + m.linea.z[keep]);
                malas += lots[j].kind == LOT_HOUSE && dx * dx + dz * dz < (CITY_KEEP_R + 4.0f) * (CITY_KEEP_R + 4.0f);
            }
        }
        for (int i = 0; i < mw.site_count; i++) {
            const WorldSite *st = &mw.sites[i];
            if (st->kind != SITE_FORT || st->region != REGION_STEPPE || !muralla_sitio(&mw, i, &m)) continue;
            fuertes++;
            int terrazas = 0;
            for (int k2 = 0; k2 < m.piezas; k2++) {
                const MurallaPieza *q = &m.pieza[k2];
                if (q->modulo != MURO_TERRAZA) continue;
                terrazas++;
                // De su pie (+X) arriba, por el medio de su escalera: de a menos de MURALLA_ESCALON, hasta lo de arriba.
                float ux = cosf(q->yaw), uz = -sinf(q->yaw), y = q->y + te->perfil[MURALLA_MUESTRAS - 1], peor = 0.0f, dep, nx, nz;
                for (float u = te->x1 - 0.2f; u > 0.0f; u -= 0.25f) {
                    float d = muralla_adarve(&m, q->x + ux * u, q->z + uz * u, y, NULL);
                    if (d < -1e8f) {
                        malas++;
                        break;
                    }
                    peor = fmaxf(peor, d - y), y = d;
                }
                malas += peor > MURALLA_ESCALON || fabsf(y - (q->y + te->adarve)) > 0.3f;
                // A un costado, desde el suelo, choca; arriba, no.
                float lz = 0.5f * te->largo - 1.2f, px = q->x - uz * lz, pz = q->z + ux * lz;
                SweepShape sh[64];
                bool abajo = false, arriba = false;
                int n = muralla_obstaculos(&m, px, pz, q->y, 2.0f, sh, 64);
                for (int j = 0; j < n; j++) abajo |= sweep_overlap(&sh[j], px, pz, 0.35f, &dep, &nx, &nz);
                n = muralla_obstaculos(&m, px, pz, q->y + te->adarve, 2.0f, sh, 64);
                for (int j = 0; j < n; j++) arriba |= sweep_overlap(&sh[j], px, pz, 0.35f, &dep, &nx, &nz);
                malas += !abajo || arriba || fabsf(muralla_adarve(&m, px, pz, q->y + te->adarve, NULL) - (q->y + te->adarve)) > 0.01f;
            }
            malas += terrazas != 2;
        }
    }
    CHECK(capitales == 3 && fuertes >= 1 && malas == 0);
}

// Las casas de los modelos caben en sus lotes (city_fit_houses; src/game/city_game.c las dibuja asi): en cada ciudad y
// aldea de seis mundos, con toda la gente y con la de siempre, con la casa de su region (las medidas de sus modelos, a
// escala 1) y con la casa larga de los fiordos, la mas grande, en todas. Ninguna huella toca a otra (CITY_HOUSE_GAP
// entre las dos, en uno de sus ejes), ninguna crece ni queda mas chica que CITY_HOUSE_FIT_MIN, lo del kit no cambia, en
// las aldeas no se saca ninguna y en las capitales, pocas.
static void test_ciudades_casas_caben(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    // La mitad de la huella de cada casa (de frente y de lado): la yurta, la cabana de troncos, la casa de lajas y la casa
    // larga; el desierto, del kit (no se achica).
    static const float HX[REGION_COUNT] = { 2.25f, 3.04f, 3.17f, 2.84f, 3.5f }, HZ[REGION_COUNT] = { 2.25f, 3.0f, 4.0f, 5.5f, 3.5f };
    int casas = 0, sacadas = 0, en_aldeas = 0, malas = 0, chicas = 0, kit = 0, distintas = 0;
    for (size_t si = 0; si < sizeof(SEEDS) / sizeof(SEEDS[0]); si++) {
        const World *w = world_for_seed(SEEDS[si]);
        for (int k = 0; k < w->settlement_count; k++)
            for (int caso = 0; caso < 4; caso++) { // con toda la gente o con la de siempre; la casa de su region o la larga
                const Settlement *s = &w->settlements[k];
                City c;
                memset(&c, 0, sizeof(c));
                c.people = caso & 1 ? 100000.0f : 0.0f;
                CityLot lots[CITY_LOTS_MAX];
                CityLotSize size[CITY_LOTS_MAX], again[CITY_LOTS_MAX];
                int n = city_layout(w, k, caso & 1 ? &c : NULL, lots, CITY_LOTS_MAX), first = 1;
                int rg = caso & 2 ? REGION_FJORD : (int)s->region;
                for (int i = 0; i < n; i++) {
                    size[i] = (CityLotSize){ 0.0f, 0.0f, 1.0f, false };
                    if (lots[i].kind == LOT_HOUSE) {
                        size[i] = (CityLotSize){ HX[rg], HZ[rg], first && s->kind != SETTLE_CAPITAL ? 1.15f : 1.0f, rg != REGION_DESERT };
                        first = 0;
                    } else if (lots[i].kind == LOT_PALACE)
                        size[i] = (CityLotSize){ 7.0f, 8.13f, 1.0f, false };
                    else if (lots[i].kind == LOT_FORGE || lots[i].kind == LOT_BARRACKS || lots[i].kind == LOT_CARPENTRY)
                        size[i] = (CityLotSize){ 3.0f, 3.0f, 1.0f, false };
                    else if (lots[i].kind == LOT_MERC_TENT)
                        size[i] = (CityLotSize){ 1.5f, 1.5f, 0.55f, false };
                }
                CityLotSize before[CITY_LOTS_MAX];
                memcpy(again, size, sizeof(size[0]) * (size_t)n);
                memcpy(before, size, sizeof(size[0]) * (size_t)n);
                city_fit_houses(lots, n, size);
                city_fit_houses(lots, n, again);
                distintas += memcmp(size, again, sizeof(size[0]) * (size_t)n) != 0;
                for (int i = 0; i < n; i++) {
                    if (!before[i].fits) {
                        kit += size[i].esc != before[i].esc || size[i].hx != before[i].hx || size[i].hz != before[i].hz;
                        continue;
                    }
                    casas++;
                    if (size[i].esc <= 0.0f) {
                        sacadas++, en_aldeas += s->kind != SETTLE_CAPITAL;
                        continue;
                    }
                    chicas += size[i].esc < CITY_HOUSE_FIT_MIN || size[i].esc > before[i].esc;
                    for (int j = 0; j < n; j++) { // separadas por uno de sus ejes: la recta de los centros o un lado
                        if (j == i || size[j].hx <= 0.0f || size[j].esc <= 0.0f) continue;
                        float cx = lots[j].x - lots[i].x, cz = lots[j].z - lots[i].z, d = sqrtf(cx * cx + cz * cz);
                        if (d < 0.01f) {
                            malas++;
                            continue;
                        }
                        float ax[5][2] = { { cx / d, cz / d },
                                           { cosf(lots[i].yaw), sinf(lots[i].yaw) },
                                           { -sinf(lots[i].yaw), cosf(lots[i].yaw) },
                                           { cosf(lots[j].yaw), sinf(lots[j].yaw) },
                                           { -sinf(lots[j].yaw), cosf(lots[j].yaw) } };
                        bool apart = false;
                        for (int a = 0; a < 5; a++) {
                            float ra = city_lot_reach(&lots[i], size[i].hx * size[i].esc, size[i].hz * size[i].esc, ax[a][0], ax[a][1]);
                            float rb = city_lot_reach(&lots[j], size[j].hx * size[j].esc, size[j].hz * size[j].esc, ax[a][0], ax[a][1]);
                            apart |= fabsf(cx * ax[a][0] + cz * ax[a][1]) >= ra + rb + CITY_HOUSE_GAP - 0.001f;
                        }
                        malas += !apart;
                    }
                }
            }
    }
    CHECK(casas > 1000);
    CHECK(malas == 0 && chicas == 0 && kit == 0 && distintas == 0);
    CHECK(en_aldeas == 0 && sacadas * 20 < casas);
    // La regla, de a pocas (giro 0: el largo de la casa larga, de 11 m, va a lo largo de z). Dos en fila, punta con punta,
    // a 9 m: las dos a la misma escala, hasta dejar el hueco. Una junto al palacio, a 14 m: hasta su huella, y el palacio
    // no cambia. Tres en fila, la ultima a 4 m de la primera: no llega a CITY_HOUSE_FIT_MIN, no va, y las otras dos, a 20 m,
    // quedan a su escala.
    CityLot par[2] = { { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, LOT_HOUSE }, { 0.0f, 9.0f, 0.0f, 0.0f, 0.0f, LOT_HOUSE } };
    CityLotSize ps[2] = { { 2.84f, 5.5f, 1.0f, true }, { 2.84f, 5.5f, 1.0f, true } };
    city_fit_houses(par, 2, ps);
    CHECK(fabsf(ps[0].esc - (9.0f - CITY_HOUSE_GAP) / 11.0f) < 0.001f && fabsf(ps[1].esc - ps[0].esc) < 0.001f);
    CityLot junto[2] = { { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, LOT_HOUSE }, { 0.0f, 14.0f, 0.0f, 0.0f, 0.0f, LOT_PALACE } };
    CityLotSize pp[2] = { { 2.84f, 5.5f, 1.0f, true }, { 7.0f, 8.13f, 1.0f, false } };
    city_fit_houses(junto, 2, pp);
    CHECK(fabsf(pp[0].esc - (14.0f - CITY_HOUSE_GAP - 8.13f) / 5.5f) < 0.001f && pp[1].esc == 1.0f && pp[1].hz == 8.13f);
    CityLot fila[3] = { { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, LOT_HOUSE }, { 0.0f, 20.0f, 0.0f, 0.0f, 0.0f, LOT_HOUSE },
                        { 0.0f, 4.0f, 0.0f, 0.0f, 0.0f, LOT_HOUSE } };
    CityLotSize tres[3] = { { 2.84f, 5.5f, 1.0f, true }, { 2.84f, 5.5f, 1.0f, true }, { 2.84f, 5.5f, 1.0f, true } };
    city_fit_houses(fila, 3, tres);
    CHECK(tres[2].esc == 0.0f && tres[2].hx == 0.0f && tres[0].esc == 1.0f && tres[1].esc == 1.0f);
}

// Las capitales y los fuertes, en llano (src/sim/world.c: flat_settle y fjord_cape; el pedido del usuario del 24/12/2026:
// sus murallas no suben en escalones). En ocho mundos, el desnivel bajo la huella (world_relief): las capitales, de 3,5 m
// como mucho (antes, hasta 17,6); la de los fiordos, en la costa, de 8 (antes, de 23 a 34 en su promontorio); los
// fuertes con guarnicion y las fortalezas derruidas, de 5 como mucho y 2 de media (antes, hasta 27). Siempre en el mismo
// lugar para la misma semilla, en seco y en su region. world_relief, de lo mas bajo a lo mas alto: 0 en lo llano.
static void test_ciudadelas_en_llano(void) {
    static const uint32_t SEEDS[] = { 1206u, 77u, 555u, 7u, 42u, 1984u, 2024u, 31337u };
    static World again;
    int capitales = 0, fiordos = 0, fuertes = 0, malas = 0, distintas = 0;
    float max_cap = 0.0f, max_fj = 0.0f, max_fuerte = 0.0f, suma = 0.0f;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        world_generate(&again, SEEDS[i]);
        const World *w = world_for_seed(SEEDS[i]);
        for (int k = 0; k < w->settlement_count; k++) {
            const Settlement *s = &w->settlements[k];
            if (s->kind != SETTLE_CAPITAL) continue;
            float r = world_relief(w, s->x, s->z, WORLD_FOOT_CAPITAL);
            if (s->region == REGION_FJORD) fiordos++, max_fj = fmaxf(max_fj, r);
            else capitales++, max_cap = fmaxf(max_cap, r);
            malas += world_region(w, s->x, s->z) != s->region || !world_footprint_dry(w, s->x, s->z, WORLD_FOOT_CAPITAL, false);
            distintas += again.settlements[k].x != s->x || again.settlements[k].z != s->z;
        }
        for (int k = 0; k < w->site_count; k++) {
            const WorldSite *st = &w->sites[k];
            if (st->kind != SITE_FORT && st->kind != SITE_RUINED_FORT) continue;
            float r = world_relief(w, st->x, st->z, WORLD_FOOT_FORT);
            fuertes++, suma += r, max_fuerte = fmaxf(max_fuerte, r);
            malas += world_region(w, st->x, st->z) != st->region || !world_footprint_dry(w, st->x, st->z, WORLD_FOOT_SITE, false);
            distintas += again.sites[k].x != st->x || again.sites[k].z != st->z;
        }
    }
    CHECK(capitales == 32 && fiordos == 8 && fuertes >= 200);
    CHECK(max_cap < 3.5f && max_fj < 8.0f && max_fuerte < 5.0f && suma < 2.0f * (float)fuertes);
    CHECK(malas == 0 && distintas == 0);
    // La medida: en un llano, poco; en una ladera, lo que sube en el ancho de la huella.
    const World *w = world_for_seed(1206u);
    const Settlement *s = NULL;
    for (int k = 0; k < w->settlement_count && !s; k++)
        if (w->settlements[k].kind == SETTLE_CAPITAL && w->settlements[k].region == REGION_HIGHLAND) s = &w->settlements[k];
    CHECK(s && world_relief(w, s->x, s->z, 1.0f) < world_relief(w, s->x, s->z, WORLD_FOOT_CAPITAL) + 1e-4f);
    CHECK(s && world_relief(w, s->x, s->z, 0.0f) == 0.0f);
}

// Las murallas en las laderas (tramo, src/sim/murallas.c): en ocho mundos, en cada capital y cada fuerte, el adarve de dos
// muros seguidos se junta sin escalon; ninguno flota sobre el suelo; los muros llanos van en rampa (de menos de 30 %); y
// donde el suelo sube lo que la escalonada de su cultura (en los fiordos), ella, con su quiebre, que se camina de punta a
// punta.
static void test_murallas_laderas(void) {
    static const uint32_t SEEDS[] = { 1206u, 77u, 555u, 7u, 42u, 1984u, 2024u, 31337u };
    static Muralla m;
    int juntas = 0, saltos = 0, muros = 0, flotan = 0, escalonadas = 0, quiebres = 0, laderas = 0, malas = 0;
    float peor_junta = 0.0f, peor_flota = 0.0f, peor_rampa = 0.0f, sube_max = 0.0f;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        for (int c = 0; c < w->settlement_count + w->site_count; c++) {
            bool hay = c < w->settlement_count ? muralla_capital(w, c, &m)
                                               : w->sites[c - w->settlement_count].kind == SITE_FORT && muralla_sitio(w, c - w->settlement_count, &m);
            if (!hay) continue;
            for (int k = 0; k < m.piezas; k++) {
                const MurallaPieza *p = &m.pieza[k];
                if (!muralla_es_muro(p->modulo)) continue;
                const MurallaForma *f = muralla_forma((MurallaModulo)p->modulo);
                float l = f->largo * p->largo, zx = sinf(p->yaw), zz = cosf(p->yaw), ux = cosf(p->yaw), uz = -sinf(p->yaw);
                muros++;
                // Que no flote: su base, a lo largo y a lo ancho, nunca sobre el suelo.
                for (int a = -2; a <= 2; a++)
                    for (int b = -1; b <= 1; b++) {
                        float lz = 0.22f * (float)a * l, lx = b < 0 ? 0.8f * f->x0 : b > 0 ? 0.8f * f->x1 : 0.0f;
                        float gx = p->x + ux * lx + zx * lz, gz = p->z + uz * lx + zz * lz, sobra = muralla_pieza_base(p, lz) - world_height(w, gx, gz);
                        peor_flota = fmaxf(peor_flota, sobra), flotan += sobra > 0.35f;
                    }
                bool esc = p->modulo == MURO_EMPALIZADA_ESCALONADA || p->modulo == MURO_PIEDRA_ESCALONADO || p->modulo == MURO_ADOBE_ESCALONADO;
                bool qb = p->modulo == MURO_EMPALIZADA_QUIEBRE || p->modulo == MURO_PIEDRA_QUIEBRE || p->modulo == MURO_ADOBE_QUIEBRE;
                escalonadas += esc, quiebres += qb, laderas += p->modulo == MURO_EMPALIZADA_PENDIENTE;
                if (!esc) peor_rampa = fmaxf(peor_rampa, fabsf(muralla_pieza_adarve(p, 0.5f * l) - muralla_pieza_adarve(p, -0.5f * l)) / l);
                if (esc) { // se camina de su punta baja a la alta, de a pasos
                    float y0 = fminf(muralla_pieza_adarve(p, -0.5f * l), muralla_pieza_adarve(p, 0.5f * l)), y = y0;
                    float desde = muralla_pieza_adarve(p, -0.5f * l) < muralla_pieza_adarve(p, 0.5f * l) ? -1.0f : 1.0f;
                    float xm = 0.5f * (f->ax0 + f->ax1), paso = 0.0f;
                    for (float t = 0.48f; t >= -0.48f; t -= 0.02f) {
                        float lz = desde * t * l, d = muralla_adarve(&m, p->x + ux * xm + zx * lz, p->z + uz * xm + zz * lz, y, NULL);
                        if (d < -1e8f) { malas++; break; }
                        paso = fmaxf(paso, d - y), y = fmaxf(y, d);
                    }
                    malas += paso > MURALLA_ESCALON || y - y0 < 1.5f;
                    sube_max = fmaxf(sube_max, y - y0);
                }
                // La junta con el siguiente: si es un muro y sus puntas se tocan, el adarve sigue a la misma altura.
                if (k + 1 >= m.piezas || !muralla_es_muro(m.pieza[k + 1].modulo)) continue;
                const MurallaPieza *q = &m.pieza[k + 1];
                float lq = muralla_forma((MurallaModulo)q->modulo)->largo * q->largo, qx = sinf(q->yaw), qz = cosf(q->yaw), best = 1e9f, dy = 0.0f;
                for (int sa = -1; sa <= 1; sa += 2)
                    for (int sb = -1; sb <= 1; sb += 2) {
                        float ax = p->x + zx * 0.5f * l * (float)sa, az = p->z + zz * 0.5f * l * (float)sa;
                        float bx = q->x + qx * 0.5f * lq * (float)sb, bz = q->z + qz * 0.5f * lq * (float)sb, d = hypotf(ax - bx, az - bz);
                        if (d < best) best = d, dy = muralla_pieza_adarve(p, 0.5f * l * (float)sa) - muralla_pieza_adarve(q, 0.5f * lq * (float)sb);
                    }
                if (best > 1.0f || cosf(p->yaw - q->yaw) < 0.95f) continue; // la del tramo siguiente, del otro lado de una torre
                juntas++, saltos += fabsf(dy) > 0.05f, peor_junta = fmaxf(peor_junta, fabsf(dy));
            }
        }
    }
    CHECK(muros > 2000 && juntas > 1000 && saltos == 0 && peor_junta < 0.05f);
    CHECK(flotan == 0 && peor_flota < 0.35f && peor_rampa < 0.3f);
    CHECK(escalonadas > 0 && quiebres > 0 && laderas > 0 && malas == 0 && sube_max > 1.5f);
}

static void test_puentes_pilas(void) {
    const PuenteForma *baja = puente_forma(PUENTE_PILA), *alta = puente_forma(PUENTE_PILA_ALTA), *cim = puente_forma(PUENTE_CIMIENTO);
    const PuenteForma *tramo = puente_forma(PUENTE_TRAMO), *rampa = puente_forma(PUENTE_RAMPA);
    CHECK(baja && alta && cim && tramo && rampa && !puente_forma(PUENTE_MODULOS));
    if (!baja || !alta || !cim || !tramo || !rampa) return;
    CHECK(alta->alto > baja->alto + 0.4f && cim->alto > 0.5f && cim->alto < alta->alto);
    CHECK(fabsf(alta->largo - baja->largo) < 0.3f && fabsf(cim->largo - alta->largo) < 0.15f);
    CHECK(alta->medio_ancho == 0.0f && cim->medio_ancho == 0.0f && alta->tablero[0] == alta->alto && cim->tablero[0] == cim->alto);
    CHECK(puente_soporte(PUENTE_PILA) && puente_soporte(PUENTE_PILA_ALTA) && puente_soporte(PUENTE_CIMIENTO));
    CHECK(!puente_soporte(PUENTE_TRAMO) && !puente_soporte(PUENTE_RAMPA) && !puente_soporte(PUENTE_ARCO) && !puente_soporte(PUENTE_COMPLETO));
    static World pw;
    static PuenteLargo hondo;
    const unsigned seeds[] = { 1206u, 77u, 555u };
    int puentes = 0, juntas = 0, bajas = 0, altas = 0, cimientos = 0, hondas = 0, piezas = 0;
    float hondo_x = 0.0f, hondo_z = 0.0f, hondo_fondo = 0.0f, hondo_alto = -1.0f;
    for (int si = 0; si < 3; si++) {
        world_generate(&pw, seeds[si]);
        int n = pw.settlement_count;
        for (int i = 0; i < 2 * n + PUENTES_CANAL; i++) { // los de los rios, los del canal y los de los arroyos
            PuenteLargo p;
            bool hay = i < n ? decor_bridge_long(&pw, pw.settlements[i].x, pw.settlements[i].z, &p)
                     : i < n + PUENTES_CANAL ? decor_bridge_canal(&pw, i - n, &p)
                     : decor_bridge_creek(&pw, pw.settlements[i - n - PUENTES_CANAL].x, pw.settlements[i - n - PUENTES_CANAL].z, &p);
            if (!hay) continue;
            puentes++, piezas = p.piezas > piezas ? p.piezas : piezas;
            float tope = p.tablero - 0.5f * (tramo->tablero[0] + tramo->tablero[PUENTE_MUESTRAS - 1]);
            for (int k = 0; k < p.piezas; k++) {
                const PuentePieza *q = &p.pieza[k];
                if (!puente_soporte(q->modulo)) continue;
                const PuenteForma *f = puente_forma(q->modulo);
                CHECK(q->stretch == 1.0f);
                int otras = 0, nc = 0;
                bool encima = false;
                float fondo = q->y;
                for (int j = 0; j < p.piezas; j++) { // los soportes de su junta
                    const PuentePieza *o = &p.pieza[j];
                    if (j == k || !puente_soporte(o->modulo) || fabsf(o->x - q->x) + fabsf(o->z - q->z) >= 1e-3f) continue;
                    if (o->modulo == PUENTE_CIMIENTO) nc++, fondo = fminf(fondo, o->y);
                    else otras++;
                    encima = encima || (o->modulo != PUENTE_PILA && fabsf(o->y - (q->y + f->alto)) < 1e-3f);
                }
                if (q->modulo == PUENTE_CIMIENTO) { // bajo la pila alta de su junta o bajo otro cimiento, pegado
                    CHECK(otras == 1 && encima);
                    continue;
                }
                juntas++;
                CHECK(otras == 0 && fabsf(q->y + f->alto - tope) < 0.02f); // una sola pila: su tope, la base de los tramos
                float g = world_height(&pw, q->x, q->z); // el suelo mas bajo de su planta, donde lo mira armar
                for (int e = -1; e <= 1; e += 2) {
                    float a = 0.45f * baja->largo * (float)e, c = 0.85f * rampa->medio_ancho * (float)e;
                    g = fminf(g, fminf(world_height(&pw, q->x + p.ux * a, q->z + p.uz * a), world_height(&pw, q->x - p.uz * c, q->z + p.ux * c)));
                }
                if (q->modulo == PUENTE_PILA) {
                    bajas++;
                    CHECK(nc == 0 && q->y <= g + 1e-3f);
                    continue;
                }
                altas++, cimientos += nc, hondas += nc > 0;
                CHECK(tope - baja->alto > g - 1e-3f); // la alta, solo donde la baja no llega
                CHECK(fondo <= g + 1e-3f && fondo > g - cim->alto - 1e-3f); // hasta pasar del suelo, sin un cimiento de mas
                CHECK(nc == 0 ? q->y <= g + 1e-3f : q->y > g - 1e-3f);
                if (nc > 0 && q->y - fondo > hondo_alto) hondo = p, hondo_x = q->x, hondo_z = q->z, hondo_fondo = fondo, hondo_alto = q->y - fondo;
            }
        }
    }
    CHECK(puentes >= 20 && juntas >= 100 && bajas > 0 && altas > 0 && hondas > 0 && cimientos >= hondas);
    CHECK(piezas <= PUENTE_PIEZAS_MAX / 2);
    // Lo que frena junto a la junta mas honda: abajo, a la altura de su primer cimiento, la pila alta de arriba (con la
    // misma planta); en el tablero, sobre ella, nada en el medio.
    CHECK(hondo_alto > 0.0f);
    SweepShape sh[32];
    float depth, nx, nz;
    int n = puente_obstaculos(&hondo, hondo_x, hondo_z, hondo_fondo + 0.2f, 1.0f, sh, 32), toca = 0;
    for (int j = 0; j < n; j++) toca = toca || sweep_overlap(&sh[j], hondo_x + hondo.ux * 0.5f, hondo_z + hondo.uz * 0.5f, 0.35f, &depth, &nx, &nz);
    CHECK(toca);
    n = puente_obstaculos(&hondo, hondo_x, hondo_z, puente_tablero(&hondo, hondo_x, hondo_z, NULL), 1.0f, sh, 32);
    for (int j = 0; j < n; j++) CHECK(!sweep_overlap(&sh[j], hondo_x, hondo_z, 0.35f, &depth, &nx, &nz));
}

static void test_flora(void) {
    // La densidad: mas pasto en la estepa que en el bosque; la stipa, en lo seco; el desierto, casi
    // nada lejos del agua y algo en los oasis; los juncos, solo en la orilla; los helechos, en el bosque.
    float steppe[REGION_COUNT] = { 0 }, forest[REGION_COUNT] = { 0 }, desert[REGION_COUNT] = { 0 };
    steppe[REGION_STEPPE] = forest[REGION_FOREST] = desert[REGION_DESERT] = 1.0f;
    CHECK(flora_density(FLORA_GRASS, steppe, 0.0f) > flora_density(FLORA_GRASS, forest, 0.0f));
    CHECK(flora_density(FLORA_STIPA, steppe, 0.0f) > flora_density(FLORA_STIPA, steppe, 1.0f) && flora_density(FLORA_STIPA, forest, 0.0f) == 0.0f);
    CHECK(flora_density(FLORA_GRASS, desert, 0.0f) < 0.05f && flora_density(FLORA_GRASS, desert, 1.0f) > 0.3f);
    CHECK(flora_density(FLORA_REED, steppe, 0.0f) == 0.0f && flora_density(FLORA_REED, steppe, 1.0f) > 0.3f);
    CHECK(flora_density(FLORA_FERN, forest, 0.0f) > 0.1f && flora_density(FLORA_FERN, steppe, 0.0f) == 0.0f);
    // La estepa, tupida (mas de dos matas por m2, con sus hierbas aromaticas); el bosque, con pasto entre los helechos.
    float dense = 0.0f;
    for (int k = 0; k < FLORA_KINDS; k++) dense += flora_density((FloraKind)k, steppe, 0.0f);
    CHECK(dense > 2.2f && flora_density(FLORA_HERB, steppe, 0.0f) > 0.2f && flora_density(FLORA_HERB, forest, 0.0f) < 0.1f);
    CHECK(flora_density(FLORA_GRASS, forest, 0.0f) > 0.9f && flora_density(FLORA_GRASS, forest, 0.0f) > flora_density(FLORA_FERN, forest, 0.0f));
    // Cada candidato da una mata con la probabilidad de su densidad por lo que ocupa (y nunca mas de una).
    int count[FLORA_KINDS] = { 0 }, none = 0;
    for (int i = 0; i < 10000; i++) {
        int k = flora_pick(steppe, 0.0f, ((float)i + 0.5f) / 10000.0f);
        if (k < 0) none++;
        else count[k]++;
    }
    CHECK(fabsf((float)count[FLORA_GRASS] / 10000.0f - flora_density(FLORA_GRASS, steppe, 0.0f) * FLORA_CANDIDATE_M2) < 0.01f);
    CHECK(fabsf((float)count[FLORA_STIPA] / 10000.0f - flora_density(FLORA_STIPA, steppe, 0.0f) * FLORA_CANDIDATE_M2) < 0.01f);
    float sum = 0.0f;
    for (int k = 0; k < FLORA_KINDS; k++) sum += flora_density((FloraKind)k, steppe, 0.0f) * FLORA_CANDIDATE_M2;
    CHECK(count[FLORA_REED] == 0 && count[FLORA_FERN] == 0 && sum < 1.0f && fabsf((float)none / 10000.0f - (1.0f - sum)) < 0.01f);
    int crowded = 0;
    for (int i = 0; i < 1000; i++) crowded += flora_pick(steppe, 1.0f, ((float)i + 0.5f) / 1000.0f) >= 0;
    CHECK(crowded == 1000); // en la orilla de la estepa no queda un m2 sin nada

    // La siembra: siempre la misma; nada en el campamento; la base sobre el facetado del suelo, en su
    // celda; en el agua, solo juncos y en el agua baja.
    const World *w = world_for_seed(1206u);
    FloraTuft a[FLORA_PER_CELL], b[FLORA_PER_CELL];
    CHECK(flora_cell(w, w->seed, 0, 0, a) == 0 && flora_cell(w, w->seed, 5, -3, a) == 0 && flora_cell(w, w->seed, -8, 2, a) == 0);
    int bad = 0, total = 0, wet = 0;
    for (int gz = -160; gz < 160; gz += 7)
        for (int gx = -160; gx < 160; gx += 7) {
            int n = flora_cell(w, w->seed, gx, gz, a);
            if (n != flora_cell(w, w->seed, gx, gz, b) || (n && memcmp(a, b, sizeof(FloraTuft) * (size_t)n))) bad++;
            float x0 = (float)gx * FLORA_CELL, z0 = (float)gz * FLORA_CELL;
            float h[4] = { world_height(w, x0, z0), world_height(w, x0 + FLORA_CELL, z0), world_height(w, x0, z0 + FLORA_CELL),
                           world_height(w, x0 + FLORA_CELL, z0 + FLORA_CELL) };
            float lo = fminf(fminf(h[0], h[1]), fminf(h[2], h[3])), hi = fmaxf(fmaxf(h[0], h[1]), fmaxf(h[2], h[3]));
            for (int i = 0; i < n; i++) {
                const FloraTuft *t = &a[i];
                if (t->x < x0 || t->x > x0 + FLORA_CELL || t->z < z0 || t->z > z0 + FLORA_CELL) bad++;
                if (t->y < lo - 0.01f || t->y > hi + 0.01f || t->kind >= FLORA_KINDS || t->size < 0.69f || t->size > 1.31f) bad++;
                if (t->x * t->x + t->z * t->z < FLORA_CAMP_R * FLORA_CAMP_R) bad++;
                float dist;
                int si = world_nearest_settlement(w, t->x, t->z, &dist);
                if (si >= 0 && dist < (w->settlements[si].kind == SETTLE_CAPITAL ? CITY_FIELDS_R1 : VILLAGE_FIELDS_R1)) bad++;
                WaterKind wk;
                float wl = world_water(w, t->x, t->z, 0.0f, &wk);
                if (wl > t->y + 0.05f) {
                    wet++;
                    if (t->kind != FLORA_REED || wl > t->y + 0.6f || wk == WATER_SEA) bad++;
                }
            }
            total += n;
        }
    CHECK(bad == 0 && total > 1000 && wet > 0); // y hay juncos en el agua baja
    // Cada region con lo suyo: la estepa, pasto y stipa; el bosque, helechos; los lagos, juncos en la orilla.
    float x, z;
    world_region_point(w, REGION_STEPPE, 260.0f, &x, &z);
    int st = flora_count(w, x, z, 24, count);
    CHECK(st > 2 * 24 * 24 && count[FLORA_GRASS] > count[FLORA_STIPA] && count[FLORA_STIPA] > 0 && count[FLORA_FERN] == 0);
    CHECK(count[FLORA_HERB] > 0 && count[FLORA_HERB] < count[FLORA_STIPA]);
    world_edge_point(w, REGION_FOREST, 420.0f, &x, &z);
    flora_count(w, x, z, 24, count);
    CHECK(count[FLORA_FERN] > 0 && count[FLORA_STIPA] == 0);
    int reeds = 0;
    for (int i = 0; i < w->lake_count && !reeds; i++) {
        const Lake *l = &w->lakes[i];
        for (int q = 0; q < 16; q++) { // alrededor de la orilla
            float ang = (float)q * 0.3927f;
            reeds += flora_count(w, l->x + cosf(ang) * l->r, l->z + sinf(ang) * l->r, 6, count) > 0 ? count[FLORA_REED] : 0;
        }
    }
    CHECK(reeds > 0);

    // La estacion: el pasto crece en primavera, se seca de pie y el invierno lo aplasta; las flores,
    // solo en primavera; los juncos secos, de pie en invierno; las plumas de la stipa, en verano.
    float spring = flora_height(FLORA_GRASS, 0.22f, 1.0f, 0.0f), early = flora_height(FLORA_GRASS, 0.03f, 0.3f, 0.0f);
    float winter = flora_height(FLORA_GRASS, 0.85f, 0.0f, 0.1f), dry = flora_height(FLORA_GRASS, 0.47f, 0.5f, 0.0f);
    CHECK(winter < early && early < spring && dry > winter && dry <= spring);
    CHECK(flora_height(FLORA_FLOWER, 0.2f, 0.9f, 0.0f) > 0.2f && flora_height(FLORA_FLOWER, 0.5f, 0.5f, 0.0f) == 0.0f &&
          flora_height(FLORA_FLOWER, 0.85f, 0.0f, 0.0f) == 0.0f && flora_height(FLORA_FLOWER, 0.2f, 0.0f, 0.0f) == 0.0f);
    CHECK(flora_height(FLORA_REED, 0.85f, 0.0f, 0.0f) >= 0.7f * flora_height(FLORA_REED, 0.3f, 1.0f, 0.0f));
    CHECK(flora_height(FLORA_FERN, 0.85f, 0.0f, 0.0f) < 0.3f * flora_height(FLORA_FERN, 0.3f, 1.0f, 0.0f));
    CHECK(flora_height(FLORA_HERB, 0.85f, 0.0f, 0.0f) >= 0.4f * flora_height(FLORA_HERB, 0.3f, 1.0f, 0.0f)); // lenosas: no se tumban
    CHECK(flora_plume(0.3f) > 0.99f && flora_plume(0.02f) == 0.0f && flora_plume(0.7f) == 0.0f && flora_plume(0.95f) == 0.0f);
    // Con el clima del juego: el pasto de verano, mas alto que el del invierno.
    Climate cs = climate_at((float)(DAYS_PER_SEASON + 3) * GAME_SECONDS_PER_DAY + 400.0f, 1206u);
    Climate cw = climate_at((float)(3 * DAYS_PER_SEASON + 3) * GAME_SECONDS_PER_DAY + 400.0f, 1206u);
    CHECK(flora_height(FLORA_GRASS, cs.year, cs.greenness, cs.autumn) > 1.5f * flora_height(FLORA_GRASS, cw.year, cw.greenness, cw.autumn));
    CHECK(flora_height(FLORA_FLOWER, cw.year, cw.greenness, cw.autumn) == 0.0f);

    // El viento: con mas viento se inclina y se mece mas; nunca pasa de su amplitud. Al pasar, se aparta.
    CHECK(flora_lean(1.0f) > flora_lean(0.4f) && flora_lean(0.4f) > flora_lean(0.0f) && flora_lean(0.0f) > 0.0f);
    float calm = 0.0f, storm = 0.0f;
    for (int i = 0; i < 400; i++) {
        float t = (float)i * 0.05f;
        calm = fmaxf(calm, fabsf(flora_sway(t, 0.0f, 1.3f)));
        storm = fmaxf(storm, fabsf(flora_sway(t, 1.0f, 1.3f)));
    }
    CHECK(calm > 0.0f && calm <= 0.05f + 1e-4f && storm > 2.0f * calm && storm <= 0.27f + 1e-4f);
    CHECK(flora_trample(0.0f) == 1.0f && flora_trample(FLORA_TRAMPLE_R) == 0.0f && flora_trample(0.3f) > flora_trample(0.7f));

    // Los arboles: en el bosque, el pino y menos arces; junto al agua dulce, sauces (sobre todo en el bosque y la
    // costa); lejos del agua, ningun sauce; fuera del bosque, ningun arce.
    float fjord[REGION_COUNT] = { 0 };
    fjord[REGION_FJORD] = 1.0f;
    int trees[4][TREE_KINDS] = { { 0 } };
    for (int i = 0; i < 1000; i++) {
        float r = ((float)i + 0.5f) / 1000.0f;
        trees[0][flora_tree_kind(forest, 0.0f, r)]++;
        trees[1][flora_tree_kind(forest, 1.0f, r)]++;
        trees[2][flora_tree_kind(steppe, 1.0f, r)]++;
        trees[3][flora_tree_kind(fjord, 1.0f, r)]++;
        CHECK(flora_tree_kind(steppe, 0.0f, r) == TREE_PINE && flora_tree_kind(fjord, 0.0f, r) == TREE_PINE);
    }
    CHECK(trees[0][TREE_WILLOW] == 0 && trees[0][TREE_MAPLE] > 200 && trees[0][TREE_MAPLE] < trees[0][TREE_PINE]);
    CHECK(trees[1][TREE_WILLOW] > 700 && trees[3][TREE_WILLOW] > 700 && trees[2][TREE_WILLOW] > 500 && trees[2][TREE_WILLOW] < trees[1][TREE_WILLOW]);
    CHECK(trees[2][TREE_MAPLE] == 0 && trees[3][TREE_MAPLE] == 0);
    // Sus estaciones a lo largo del año (el clima de la semilla 1206): verdes en verano, de colores en otoño, pelados
    // al caer las hojas y nevados en invierno; nunca nevados en verano.
    int seen[TREES_SEASONS] = { 0 };
    for (int d = 0; d < DAYS_PER_YEAR; d++) {
        Climate cd = climate_at(((float)d + 0.5f) * GAME_SECONDS_PER_DAY, 1206u);
        TreeSeason ts = flora_tree_season(cd.greenness, cd.autumn, cd.snow_cover);
        seen[ts]++;
        if (cd.year > 0.25f && cd.year < 0.45f) CHECK(ts == TREES_SUMMER);
    }
    CHECK(seen[TREES_SUMMER] > 0 && seen[TREES_AUTUMN] > 0 && seen[TREES_BARE] + seen[TREES_SNOW] > 0 && seen[TREES_SNOW] > 0);
    CHECK(flora_tree_season(0.8f, 0.0f, 0.0f) == TREES_SUMMER && flora_tree_season(0.0f, 0.9f, 0.0f) == TREES_AUTUMN);
    CHECK(flora_tree_season(0.0f, 0.2f, 0.1f) == TREES_BARE && flora_tree_season(0.0f, 0.0f, 0.9f) == TREES_SNOW);
}

static void test_army(void) {
    City cap;
    city_start(&cap, SETTLE_CAPITAL, REGION_STEPPE, 7u);
    // El tesoro limita el ejercito que sale: con la misma guarnicion, una ciudad pobre manda menos
    // (y sin plata, nadie); lo que cuesta nunca pasa de lo que se gasta en una campaña. Siempre queda
    // un tercio de la guarnicion en casa.
    City rich = cap, poor = cap, broke = cap;
    rich.soldiers = poor.soldiers = broke.soldiers = 60, rich.mercs = poor.mercs = broke.mercs = 0;
    rich.silver = 5000.0f, poor.silver = 60.0f, broke.silver = 0.0f;
    ArmyComp ar, ap, ab;
    int nr = army_compose(&rich, SETTLE_CAPITAL, PUNITIVE_MAX_UNITS, true, &ar), np = army_compose(&poor, SETTLE_CAPITAL, PUNITIVE_MAX_UNITS, true, &ap);
    CHECK(nr == PUNITIVE_MAX_UNITS && np > 0 && np < nr && army_compose(&broke, SETTLE_CAPITAL, PUNITIVE_MAX_UNITS, true, &ab) == 0);
    CHECK(army_cost(&ap) <= poor.silver * ARMY_BUDGET && army_cost(&ar) <= rich.silver * ARMY_BUDGET && army_units(&ap) == np);
    CHECK(ar.n[ARMY_HEAVY] > 0 && ar.n[ARMY_CROSSBOW] > 0 && ar.n[ARMY_ARCHER] > 0 && ar.n[ARMY_CHARIOT] > 0 && ar.n[ARMY_SOLDIER] > 0);
    CHECK(army_men(&ar) == nr + ar.n[ARMY_CHARIOT] && army_men(&ar) <= 40);
    City few = rich;
    few.soldiers = 6; // 4 salen: dos tercios
    ArmyComp af;
    CHECK(army_compose(&few, SETTLE_CAPITAL, PUNITIVE_MAX_UNITS, true, &af) > 0 && army_men(&af) <= 4);
    // Una salida en defensa no la paga el tesoro (pero no lleva carros); la aldea no tiene paveses ni
    // carros; una ciudad tomada no tiene ejercito.
    ArmyComp sally, va;
    CHECK(army_compose(&broke, SETTLE_CAPITAL, 6, false, &sally) == 6 && sally.n[ARMY_CHARIOT] == 0);
    City vil;
    city_start(&vil, SETTLE_VILLAGE, REGION_STEPPE, 7u);
    vil.silver = 5000.0f, vil.soldiers = 20;
    CHECK(army_compose(&vil, SETTLE_VILLAGE, 8, true, &va) > 0 && va.n[ARMY_HEAVY] == 0 && va.n[ARMY_CHARIOT] == 0);
    City owned = rich;
    city_take(&owned, 30);
    CHECK(army_compose(&owned, SETTLE_CAPITAL, 8, true, &va) == 0 && owned.soldiers == 0 && owned.taken == 30);

    // La formacion cerrada: la primera fila delante (hacia donde mira), a la distancia justa, y la
    // ultima fila, centrada.
    float x0, z0, x1, z1, x5, z5;
    formation_slot(0, 7, 3, 1.5f, 0.0f, 0.0f, 0.0f, &x0, &z0);
    formation_slot(1, 7, 3, 1.5f, 0.0f, 0.0f, 0.0f, &x1, &z1);
    formation_slot(6, 7, 3, 1.5f, 0.0f, 0.0f, 0.0f, &x5, &z5);
    CHECK(fabsf(fabsf(x1 - x0) - 1.5f) < 1e-4f && fabsf(z1 - z0) < 1e-4f && fabsf(z0) < 1e-4f);
    CHECK(fabsf(x5) < 1e-4f && fabsf(z5 + 3.0f) < 1e-4f); // la tercera fila, sola y al medio, 3 m detras
    formation_slot(0, 4, 2, 2.0f, 10.0f, 10.0f, PI_T / 2.0f, &x0, &z0);
    formation_slot(2, 4, 2, 2.0f, 10.0f, 10.0f, PI_T / 2.0f, &x1, &z1);
    CHECK(x1 < x0 - 1.9f); // mirando a +x: la segunda fila, mas atras en x

    // El carro pierde velocidad en terreno roto y vadeando; en el llano va mas rapido que un hombre
    // a la carrera, y en lo roto, mas lento.
    float flat = chariot_speed(CHARIOT_SPEED, 0.02f, 0.0f), rough = chariot_speed(CHARIOT_SPEED, 0.3f, 0.0f);
    float wading = chariot_speed(CHARIOT_SPEED, 0.0f, 0.5f), steep = chariot_speed(CHARIOT_SPEED, -0.6f, 0.0f);
    CHECK(flat == CHARIOT_SPEED && rough < flat * 0.5f && wading < flat * 0.4f && steep > 0.0f && steep <= rough);
    CHECK(flat > enemy_def(ENEMY_SOLDIER)->speed * 2.0f && rough < enemy_def(ENEMY_SOLDIER)->speed);
    CHECK(chariot_speed(CHARIOT_SPEED, 0.3f, 0.6f) < rough);

    // La expedicion de castigo sale con la relacion baja (de la capital del kanato) o con mucho
    // rencor (de cualquier ciudad), y no mas de una por estacion.
    CHECK(punitive_due(true, -50.0f, 0.0f, 10, 0) && !punitive_due(true, -10.0f, 0.0f, 10, 0) && !punitive_due(false, -90.0f, 0.0f, 10, 0));
    CHECK(punitive_due(false, 0.0f, 85.0f, 10, 0) && !punitive_due(true, -50.0f, 0.0f, 10, 8) && punitive_due(true, -50.0f, 0.0f, 8 + PUNITIVE_DAYS, 8));
    ArmyComp exp;
    CHECK(army_compose(&cap, SETTLE_CAPITAL, PUNITIVE_MAX_UNITS, true, &exp) > 0 && exp.n[ARMY_HEAVY] > 0 && exp.n[ARMY_CHARIOT] > 0);
    // Lo que se llevan: mas con mas hombres, menos con defensores; solo la comida, el grano y la plata.
    CHECK(punitive_share(20, 0) > punitive_share(20, 10) && punitive_share(0, 0) == 0.0f && punitive_share(200, 0) <= 0.6f);
    CHECK(punitive_share(1, 50) >= 0.1f);
    Stockpile st;
    stock_init(&st);
    stock_add(&st, "utileria.consumible.carne_seca", 20);
    stock_add(&st, "utileria.material.plata", 50);
    stock_add(&st, GRAIN_SACK_ID, 4);
    stock_add(&st, "utileria.material.cuero", 10);
    CHECK(stock_plunder(&st, 0.5f) == 10 + 25 + 2 && stock_count(&st, "utileria.consumible.carne_seca") == 10);
    CHECK(stock_count(&st, "utileria.material.cuero") == 10 && stock_count(&st, "utileria.material.plata") == 25 && stock_plunder(&st, 0.0f) == 0);

    // La muralla: doce tramos rectos entre las torres; las puertas, a 15, 105, 195 y 285 grados.
    CHECK(city_segment_gate(city_wall_segment(city_gate_angle(0))) == 0 && city_segment_gate(city_wall_segment(city_gate_angle(3))) == 3);
    CHECK(city_segment_gate(city_wall_segment(45.0f * PI_T / 180.0f)) == -1 && city_segment_gate(city_wall_segment(-80.0f * PI_T / 180.0f)) == 3);
    CHECK(fabsf(city_wall_dist(city_gate_angle(1)) - CITY_WALL_R * cosf(PI_T / 12.0f)) < 0.01f && fabsf(city_wall_dist(0.001f) - CITY_WALL_R) < 0.1f);
    float a45 = 45.0f * PI_T / 180.0f, a15 = city_gate_angle(0);
    int seg = -1;
    CHECK(city_wall_crossed(cosf(a45) * 30.0f, sinf(a45) * 30.0f, cosf(a45) * 50.0f, sinf(a45) * 50.0f, &seg) && seg == 1);
    CHECK(city_wall_crossed(cosf(a15) * 50.0f, sinf(a15) * 50.0f, cosf(a15) * 39.0f, sinf(a15) * 39.0f, &seg) && seg == 0);
    CHECK(!city_wall_crossed(10.0f, 0.0f, 30.0f, 5.0f, &seg) && !city_wall_crossed(60.0f, 0.0f, 0.0f, 70.0f, &seg));

    // La guerra cierra las puertas (y una puerta quemada queda abierta); tomada, no hay guerra.
    City foe = cap;
    foe.grudge = 70.0f;
    CHECK(city_at_war(&foe, false, 0.0f) && city_at_war(&cap, true, -35.0f) && !city_at_war(&cap, true, 0.0f) && !city_at_war(&owned, true, -90.0f));
    foe.gates_burnt = 1 << 2;
    CHECK(!city_gate_open(&foe, 0, true) && city_gate_open(&foe, 2, true) && city_gate_open(&foe, 0, false) && !city_gate_open(&foe, 7, false));
    // La muralla corta el paso: el muro siempre; por la puerta se pasa si esta abierta (en paz, o
    // quemada), pero no por sus lienzos de los costados.
    float a105 = city_gate_angle(1), tx = -sinf(a105), tz = cosf(a105); // tx, tz: de costado
    int gt = -1;
    float p1[CITY_GATE_PATH][2], p2[CITY_GATE_PATH][2];
    city_gate_path(1, p1), city_gate_path(2, p2);
    enum { OUT_CLOSED, OUT_MOUTH, MOUTH, COURT, IN };
    CHECK(city_wall_blocks(&foe, false, cosf(a45) * 30.0f, sinf(a45) * 30.0f, cosf(a45) * 50.0f, sinf(a45) * 50.0f, &gt) && gt == -1);
    CHECK(!city_wall_blocks(&foe, false, p1[IN][0], p1[IN][1], p1[COURT][0], p1[COURT][1], &gt) && gt == 1);   // en paz, abierta
    CHECK(city_wall_blocks(&foe, true, p1[IN][0], p1[IN][1], p1[COURT][0], p1[COURT][1], &gt) && gt == 1);     // en guerra, cerrada
    CHECK(!city_wall_blocks(&foe, true, p2[IN][0], p2[IN][1], p2[COURT][0], p2[COURT][1], &gt) && gt == 2);    // quemada, abierta
    CHECK(!city_wall_blocks(NULL, true, p1[IN][0], p1[IN][1], p1[COURT][0], p1[COURT][1], &gt));               // sin ciudad: abiertas
    CHECK(city_wall_blocks(&foe, false, cosf(a105) * 30.0f + tx * 6.0f, sinf(a105) * 30.0f + tz * 6.0f, cosf(a105) * 50.0f + tx * 6.0f,
                           sinf(a105) * 50.0f + tz * 6.0f, &gt));
    // La puerta acodada: el antemuro de adelante corta el paso derecho; se entra por la boca, a lo
    // largo de la muralla, y se rodea el antemuro por afuera. El costado cerrado tambien corta.
    WallHit hit;
    float d105 = city_wall_dist(a105);
    CHECK(city_wall_hit(&foe, false, cosf(a105) * 30.0f, sinf(a105) * 30.0f, cosf(a105) * 50.0f, sinf(a105) * 50.0f, &hit) && hit.gate == -1);
    CHECK(fabsf(hit.t - (d105 + CITY_BARBICAN_OUT - 30.0f) / 20.0f) < 0.01f && fabsf(hit.tx * cosf(a105) + hit.tz * sinf(a105)) < 0.01f);
    int open_path = 0;
    for (int k = 0; k + 1 < CITY_GATE_PATH; k++) open_path += !city_wall_blocks(&foe, false, p1[k][0], p1[k][1], p1[k + 1][0], p1[k + 1][1], NULL);
    CHECK(open_path == CITY_GATE_PATH - 1);                                                                   // el camino entero, abierto
    CHECK(city_wall_blocks(&foe, false, p1[MOUTH][0], p1[MOUTH][1], p1[IN][0], p1[IN][1], NULL));             // de la boca, derecho adentro: el muro
    CHECK(city_wall_blocks(&foe, false, cosf(a105) * 62.0f, sinf(a105) * 62.0f, p1[COURT][0], p1[COURT][1], NULL)); // de frente al patio: el antemuro
    float sd = (float)city_gate_closed_side(1);
    CHECK(sd == -(float)city_gate_closed_side(2) && city_wall_blocks(&foe, false, p1[COURT][0], p1[COURT][1], p1[COURT][0] + tx * sd * 12.0f,
                                                                      p1[COURT][1] + tz * sd * 12.0f, NULL)); // el costado cerrado
    CHECK(!city_wall_blocks(&foe, false, p1[COURT][0], p1[COURT][1], p1[COURT][0] - tx * sd * 12.0f, p1[COURT][1] - tz * sd * 12.0f, NULL));
    // El rodeo: quien va de adentro hacia afuera (o al reves), de un lado al otro de la ciudad por
    // afuera, o sale del patio de un antemuro, sigue los puntos de city_route a paso de medio metro y
    // llega sin atravesar nunca la muralla ni un antemuro (por la boca de una puerta).
    float walk[4][2]; // de, a
    int stuck = 0, crossed = 0, walks = 0;
    for (int k = 0; k < 24; k++) {
        float ain = (float)k * 0.2618f + 0.1f, aout = (float)(k * 7) * 0.2618f + 0.3f, rin = 12.0f + (float)(k % 4) * 6.0f, rout = 58.0f + (float)(k % 3) * 9.0f;
        float court[CITY_GATE_PATH][2];
        city_gate_path(k % CITY_GATES, court);
        walk[0][0] = cosf(ain) * rin, walk[0][1] = sinf(ain) * rin;          // adentro
        walk[1][0] = cosf(aout) * rout, walk[1][1] = sinf(aout) * rout;      // afuera
        walk[2][0] = -walk[1][0] * 0.9f, walk[2][1] = -walk[1][1] * 0.9f;    // afuera, del otro lado
        walk[3][0] = court[COURT][0], walk[3][1] = court[COURT][1];          // en el patio del antemuro
        static const int legs[5][2] = { { 0, 1 }, { 1, 0 }, { 1, 2 }, { 3, 2 }, { 3, 0 } };
        for (int l = 0; l < 5; l++, walks++) {
            float x = walk[legs[l][0]][0], z = walk[legs[l][0]][1], gx = walk[legs[l][1]][0], gz = walk[legs[l][1]][1];
            int n = 0;
            for (; n < 800 && (x - gx) * (x - gx) + (z - gz) * (z - gz) > 0.3f; n++) {
                float wx = gx, wz = gz;
                city_route(x, z, gx, gz, &wx, &wz);
                float dx = wx - x, dz = wz - z, d = sqrtf(dx * dx + dz * dz), st = fminf(0.5f, d);
                if (d < 1e-4f) break;
                float nx = x + dx / d * st, nz = z + dz / d * st;
                crossed += city_wall_blocks(NULL, false, x, z, nx, nz, NULL);
                x = nx, z = nz;
            }
            stuck += n >= 800 || (x - gx) * (x - gx) + (z - gz) * (z - gz) > 0.3f;
        }
    }
    CHECK(walks == 120 && stuck == 0 && crossed == 0);
    // Adentro, o lejos, se va derecho; y el rodeo nunca cruza el muro al lado de la puerta.
    float wx = 0.0f, wz = 0.0f;
    CHECK(!city_route(-10.0f, 5.0f, 20.0f, -12.0f, &wx, &wz) && !city_route(80.0f, 70.0f, -90.0f, 75.0f, &wx, &wz));
    CHECK(city_route(p1[IN][0], p1[IN][1], cosf(a105) * 62.0f, sinf(a105) * 62.0f, &wx, &wz) && !city_wall_blocks(NULL, false, p1[IN][0], p1[IN][1], wx, wz, NULL));

    // El cerco: sin cosecha y con la gente del campo adentro, el granero baja mas rapido y crece el
    // descontento; el fuego quema grano y asusta.
    City free_c = cap, sieged = cap;
    for (int day = 1; day <= DAYS_PER_SEASON; day++) {
        city_day(&free_c, SETTLE_CAPITAL, REGION_STEPPE, SEASON_SUMMER, 1.0f);
        city_day(&sieged, SETTLE_CAPITAL, REGION_STEPPE, SEASON_SUMMER, 0.0f);
        city_siege_day(&sieged, SETTLE_CAPITAL);
    }
    CHECK(sieged.grain < free_c.grain - cap.people * 3.0f && sieged.unrest > free_c.unrest && sieged.silver < free_c.silver);
    City burn = cap;
    int burnt = city_burn_grain(&burn);
    CHECK(burnt >= 40 && burn.grain < cap.grain && burn.unrest > cap.unrest);

    // La rendicion: con la guarnicion entera y grano, no; sin guarnicion, con hambre o en revuelta, si.
    CHECK(!city_surrenders(&cap, SETTLE_CAPITAL) && city_garrison_floor(&cap, SETTLE_CAPITAL) >= 2);
    City beaten = cap, starving = cap, revolt = cap;
    beaten.soldiers = city_garrison_floor(&cap, SETTLE_CAPITAL), beaten.mercs = 0;
    starving.grain = starving.people * 2.0f, revolt.unrest = 0.95f;
    CHECK(city_surrenders(&beaten, SETTLE_CAPITAL) && city_surrenders(&starving, SETTLE_CAPITAL) && city_surrenders(&revolt, SETTLE_CAPITAL));
    // Tomada: sin ejercito aunque le sobre plata, comercia con la tribu y le paga tributo.
    City vassal = rich;
    city_take(&vassal, 12);
    for (int day = 1; day <= DAYS_PER_SEASON; day++) city_day(&vassal, SETTLE_CAPITAL, REGION_STEPPE, SEASON_SUMMER, 1.0f);
    float before = vassal.silver;
    int paid = city_vassal_tribute(&vassal, SETTLE_CAPITAL);
    CHECK(vassal.soldiers == 0 && vassal.mercs == 0 && city_trades(&vassal, true, -90.0f) && !city_surrenders(&vassal, SETTLE_CAPITAL));
    CHECK(paid > 0 && fabsf(vassal.silver - (before - (float)paid)) < 0.01f && city_vassal_tribute(&cap, SETTLE_CAPITAL) == 0);
    CHECK(peace_price(5) > tribute_due(5));
}

// Las celdas vacias de la capa y que se alcanzan desde el borde de la rejilla (de a cuatro vecinas),
// con la columna bx tapada de bz0 a bz1 (la puerta cerrada; bx = -1: abierta). Marca seen.
static int test_bk_flood(const VoxGrid *g, int y, int bx, int bz0, int bz1, unsigned char *seen) {
    int nx = g->nx, nz = g->nz, sp = 0, n = 0;
    int *st = malloc(sizeof(int) * (size_t)nx * (size_t)nz);
    memset(seen, 0, (size_t)nx * (size_t)nz);
#define BK_OPEN(x, z) (!vox_get(g, x, y, z) && !((x) == bx && (z) >= bz0 && (z) <= bz1))
    for (int z = 0; z < nz; z++)
        for (int x = 0; x < nx; x++)
            if ((x == 0 || z == 0 || x == nx - 1 || z == nz - 1) && BK_OPEN(x, z)) seen[x + nx * z] = 1, st[sp++] = x + nx * z;
    while (sp > 0) {
        int c = st[--sp], x = c % nx, z = c / nx;
        static const int D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        n++;
        for (int i = 0; i < 4; i++) {
            int a = x + D[i][0], b = z + D[i][1];
            if (a < 0 || b < 0 || a >= nx || b >= nz || seen[a + nx * b] || !BK_OPEN(a, b)) continue;
            seen[a + nx * b] = 1, st[sp++] = a + nx * b;
        }
    }
#undef BK_OPEN
    free(st);
    return n;
}

static uint32_t test_bk_hash(const VoxGrid *g) {
    uint32_t h = 2166136261u ^ (uint32_t)(g->nx * 73856093 ^ g->ny * 19349663 ^ g->nz * 83492791);
    for (int i = 0; i < g->nx * g->ny * g->nz; i++) h = (h ^ g->m[i]) * 16777619u;
    return h;
}

// El kit de edificios (src/sim/buildkit.h): cada tipo de cada region arma siempre lo mismo con su
// semilla y otra cosa con otra; las chicas caben en su huella; la puerta da al frente, a ras del
// piso, y lleva a su vestibulo (cerrada, de afuera no se llega adentro); lo de adentro, que no se
// ve, queda relleno (ningun hueco techado sin salida) y las caras, ya refinadas, no se pasan.
// Los vestigios de los asentamientos antiguos (src/sim/ancient.h): la misma planta de la misma semilla; el
// palacio con su patio de al menos 4 m y las casas, sin pisarse y con su calle, adentro de su cuadrado; todos
// los cuartos se alcanzan desde afuera por sus puertas (la planta entera, antes del tiempo); lo que queda,
// casi todo a ras del suelo, con brechas y nunca mas alto que ANC_HEIGHT_MAX; de dos a cuatro tramos de pie,
// sobre muros de afuera y lejos de las puertas.
#define ANC_TEST_N 184 // 2 * (ANC_HALF + 1) / 0.25: celdas de 0.25 m con un metro de calle alrededor
static bool anc_rect_same(AncRect a, AncRect b) { return a.x0 == b.x0 && a.z0 == b.z0 && a.x1 == b.x1 && a.z1 == b.z1; }
// Dos plantas iguales, campo por campo: memcmp no sirve, el relleno de AncWall (tras su bool) no tiene valor
// definido y en MSVC sale distinto en cada copia.
static bool anc_same(const AncientPlan *a, const AncientPlan *b) {
    if (a->seed != b->seed || a->building_count != b->building_count || a->wall_count != b->wall_count || a->door_count != b->door_count ||
        a->standing_count != b->standing_count || a->rooms != b->rooms || !anc_rect_same(a->court, b->court))
        return false;
    for (int i = 0; i < a->building_count; i++)
        if (!anc_rect_same(a->buildings[i], b->buildings[i])) return false;
    for (int i = 0; i < a->wall_count; i++)
        if (!anc_rect_same(a->walls[i].r, b->walls[i].r) || a->walls[i].h != b->walls[i].h || a->walls[i].outer != b->walls[i].outer) return false;
    for (int i = 0; i < a->door_count; i++)
        if (!anc_rect_same(a->doors[i], b->doors[i])) return false;
    for (int i = 0; i < a->standing_count; i++) {
        const AncStanding *s = &a->standing[i], *t = &b->standing[i];
        if (s->x != t->x || s->z != t->z || s->yaw != t->yaw || !anc_rect_same(s->r, t->r)) return false;
    }
    return true;
}

static void test_ancient(void) {
    static AncientPlan a, b;
    static uint8_t reached[ANC_TEST_N * ANC_TEST_N];
    static int queue[ANC_TEST_N * ANC_TEST_N];
    ancient_plan(&a, 77u);
    ancient_plan(&b, 77u);
    CHECK(anc_same(&a, &b));
    ancient_plan(&b, 78u);
    CHECK(!anc_same(&a, &b));
    int few = 0, small_court = 0, overlap = 0, out = 0, standing_bad = 0, too_tall = 0, unreachable = 0, inside = 0, samples = 0, breaches = 0;
    double sum_h = 0.0;
    const int N = ANC_TEST_N;
    const float c0 = -(ANC_HALF + 1.0f);
    CHECK((float)N * 0.25f == 2.0f * (ANC_HALF + 1.0f));
    for (uint32_t s = 1; s <= 40; s++) {
        AncientPlan *p = &a;
        ancient_plan(p, s * 2654435761u);
        few += p->building_count < 3 || p->rooms < 8;
        small_court += p->court.x1 - p->court.x0 < 3.99f || p->court.z1 - p->court.z0 < 3.99f;
        for (int i = 0; i < p->building_count; i++) {
            const AncRect *r = &p->buildings[i];
            out += r->x0 < -ANC_HALF || r->z0 < -ANC_HALF || r->x1 > ANC_HALF || r->z1 > ANC_HALF;
            for (int j = i + 1; j < p->building_count; j++) {
                const AncRect *q = &p->buildings[j];
                overlap += r->x0 - 2.49f < q->x1 && q->x0 - 2.49f < r->x1 && r->z0 - 2.49f < q->z1 && q->z0 - 2.49f < r->z1;
            }
        }
        standing_bad += p->standing_count < 2 || p->standing_count > ANC_STANDING_MAX;
        for (int i = 0; i < p->standing_count; i++) {
            const AncStanding *st = &p->standing[i];
            bool on_outer = false;
            for (int w = 0; w < p->wall_count; w++) {
                const AncRect *r = &p->walls[w].r;
                on_outer |= p->walls[w].outer && st->x >= r->x0 && st->x <= r->x1 && st->z >= r->z0 && st->z <= r->z1;
            }
            for (int d = 0; d < p->door_count; d++) {
                const AncRect *r = &p->doors[d];
                on_outer &= !(st->r.x0 < r->x1 && r->x0 < st->r.x1 && st->r.z0 < r->z1 && r->z0 < st->r.z1);
            }
            standing_bad += !on_outer;
        }
        // Lo que queda de alto y, en la planta entera, que se llegue a todos los cuartos desde afuera.
        memset(reached, 0, sizeof(reached));
        int head = 0, tail = 0;
        reached[0] = 1, queue[tail++] = 0;
        while (head < tail) {
            int k = queue[head++], x = k % N, z = k / N;
            static const int D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
            for (int d = 0; d < 4; d++) {
                int nx = x + D[d][0], nz = z + D[d][1];
                if (nx < 0 || nz < 0 || nx >= N || nz >= N || reached[nx + nz * N]) continue;
                if (ancient_wall_at(p, c0 + ((float)nx + 0.5f) * 0.25f, c0 + ((float)nz + 0.5f) * 0.25f)) continue;
                reached[nx + nz * N] = 1, queue[tail++] = nx + nz * N;
            }
        }
        for (int z = 0; z < N; z++)
            for (int x = 0; x < N; x++) {
                float px = c0 + ((float)x + 0.5f) * 0.25f, pz = c0 + ((float)z + 0.5f) * 0.25f;
                bool wall = ancient_wall_at(p, px, pz);
                if (wall) {
                    float h = ancient_height(p, px, pz);
                    samples++, sum_h += h, breaches += h == 0.0f, too_tall += h > ANC_HEIGHT_MAX + 1e-4f;
                    continue;
                }
                for (int i = 0; i < p->building_count; i++) {
                    const AncRect *r = &p->buildings[i];
                    if (px > r->x0 && px < r->x1 && pz > r->z0 && pz < r->z1) inside++, unreachable += !reached[x + z * N];
                }
            }
    }
    CHECK(few == 0 && small_court == 0 && overlap == 0 && out == 0 && standing_bad == 0);
    CHECK(inside > 1000 && unreachable == 0);
    CHECK(samples > 1000 && too_tall == 0 && breaches > 0 && sum_h / samples < 1.0 && sum_h / samples > 0.3);
}

static void test_buildkit(void) {
    for (int r = 0; r < REGION_COUNT; r++) {
        CHECK(bk_available(BK_HOUSE, (Region)r) && bk_available(BK_PALACE, (Region)r) && bk_available(BK_GRANARY, (Region)r));
        CHECK(bk_available(BK_TEMPLE, (Region)r) == (r == REGION_DESERT || r == REGION_HIGHLAND)); // el templo del fuego
        CHECK(bk_available(BK_WAGON, (Region)r) == (r == REGION_STEPPE));                          // la carreta-casa
    }
    VoxGrid g, h;
    BkInfo in, in2;
    CHECK(!bk_build(BK_TEMPLE, REGION_FJORD, 1u, false, &g, &in) && g.m == NULL && in.door_x == -1);
    CHECK(!bk_available(BK_KINDS, REGION_STEPPE) && !bk_build(BK_KINDS, REGION_STEPPE, 1u, false, &g, NULL));
    int built = 0, enclosed = 0, bad_det = 0, same = 0, too_big = 0, bad_door = 0, leaks = 0, short_vest = 0, hollow = 0, over = 0;
    for (int t = 0; t < BK_KINDS; t++)
        for (int r = 0; r < REGION_COUNT; r++) {
            if (!bk_available((BkType)t, (Region)r)) continue;
            CHECK(bk_name((BkType)t, (Region)r)[0] != '\0');
            uint32_t prev = 0;
            for (int v = 0; v < BK_VARIANTS; v++) {
                bool small = v < 2;
                uint32_t seed = bk_variant_seed((BkType)t, (Region)r, v);
                if (!bk_build((BkType)t, (Region)r, seed, small, &g, &in)) {
                    CHECK(false);
                    continue;
                }
                built++;
                // Siempre lo mismo con la misma semilla; la variante impar, distinta de la par.
                if (!bk_build((BkType)t, (Region)r, seed, small, &h, &in2) || h.nx != g.nx || h.ny != g.ny || h.nz != g.nz ||
                    memcmp(g.m, h.m, (size_t)g.nx * (size_t)g.ny * (size_t)g.nz) || in2.l != in.l || in2.door_x != in.door_x)
                    bad_det++;
                vox_free(&h);
                uint32_t hash = test_bk_hash(&g);
                bool wall = t == BK_WALL || t == BK_TOWER || t == BK_GATE, ruin = t == BK_RUIN_FORT || t == BK_RUIN_CITY || t == BK_RUIN_TOWN; // la muralla; las ruinas
                bool big = t == BK_PALACE || t == BK_BARRACKS || wall || ruin || t == BK_CORRAL; // sin chicas
                if (v % 2 == 1 && hash == prev && t != BK_WALL && t != BK_TOWER) same++; // los tramos y las torres pueden repetirse
                prev = hash;
                // Las chicas caben en BK_SMALL x BK_SMALL (el palacio, el cuartel, la muralla, las ruinas y el corral no tienen chicas).
                if (small && !big && (in.l > BK_SMALL || in.w > BK_SMALL)) too_big++;
                if (in.l <= 0.0f || in.w <= 0.0f || in.h <= 0.0f || in.front <= 0.0f || in.found <= 0.0f) too_big++;
                if (in.enclosed) {
                    enclosed++;
                    int y = in.door_y + 1, nx = g.nx, zc = (in.door_z0 + in.door_z1) / 2;
                    // La puerta: al frente, abierta, sobre el piso (a ras del suelo, o del metro de la terraza).
                    if (in.door_x < nx / 2 || vox_get(&g, in.door_x, in.door_y, zc) || vox_get(&g, in.door_x, y, zc) ||
                        vox_get(&g, in.door_x + 1, in.door_y, zc) || !vox_get(&g, in.door_x, in.door_y - 1, zc) || in.door_along <= 0.0f ||
                        in.door_along > in.front + 1e-4f || in.door_up < 0.0f || in.door_up > 1.01f || in.door_z1 - in.door_z0 < 2)
                        bad_door++;
                    unsigned char *open = malloc((size_t)nx * (size_t)g.nz), *shut = malloc((size_t)nx * (size_t)g.nz);
                    int n_open = test_bk_flood(&g, y, -1, 0, -1, open), n_shut = test_bk_flood(&g, y, in.door_x, in.door_z0, in.door_z1, shut);
                    // Cerrada, nada de lo de atras de la puerta se alcanza; abierta, si: el vestibulo, de un metro al menos.
                    for (int z = in.door_z0; z <= in.door_z1; z++)
                        if (shut[in.door_x - 1 + nx * z] || !open[in.door_x - 1 + nx * z]) leaks++;
                    float vest = (float)(n_open - n_shut) * g.size * g.size, door_w = (float)(in.door_z1 - in.door_z0 + 1) * g.size;
                    if (vest < door_w * 1.0f) short_vest++;
                    // Adentro, relleno: con la puerta abierta, no queda una celda vacia techada que no se alcance.
                    int dark = 0;
                    for (int i = 0; i < nx * g.ny * g.nz; i++) dark += g.m[i] == M_SHADOW;
                    if (!dark) hollow++;
                    for (int z = 0; z < g.nz; z++)
                        for (int x = 0; x < nx; x++) {
                            if (open[x + nx * z] || vox_get(&g, x, y, z)) continue;
                            for (int yy = y + 1; yy < g.ny; yy++)
                                if (vox_get(&g, x, yy, z)) {
                                    hollow++;
                                    break;
                                }
                        }
                    free(open), free(shut);
                } else if (t == BK_HOUSE || t == BK_PALACE || t == BK_BARRACKS || t == BK_TEMPLE) {
                    bad_door++; // las casas tienen muros y puerta
                }
                // Las caras, refinadas como se dibujan de cerca: las chicas, pocas; las ruinas (una por sitio), mas.
                // (la fortaleza, con su torreon de tres pisos y sus torres huecas, hasta 48000)
                if (vox_refine(&g) && vox_exposed_faces(&g) > (t == BK_RUIN_FORT ? 48000 : ruin ? 36000 : small && !big ? 18000 : 28000)) over++;
                vox_free(&g);
            }
        }
    // Sin 3 templos ni 4 carretas, ni 4 ciudades enterradas, ni las obras de la tribu fuera de la estepa.
    int camp_kinds = BK_ASHES - BK_SHELTER + 1;
    CHECK(camp_kinds == 11 && built == 4 * (BK_KINDS * REGION_COUNT - 3 - 4 - 4 - camp_kinds * (REGION_COUNT - 1)) && enclosed > 60);
    for (int r = 0; r < REGION_COUNT; r++) {
        CHECK(bk_available(BK_RUIN_FORT, (Region)r) && bk_available(BK_RUIN_CITY, (Region)r) == (r == REGION_DESERT));
        for (int t = BK_SHELTER; t <= BK_ASHES; t++) CHECK(bk_available((BkType)t, (Region)r) == (r == REGION_STEPPE));
    }
    // La muralla que se ve es la que choca (src/sim/army.h): el adarve a la altura que se trepa; en la
    // puerta, el hueco libre en la linea de la muralla; el antemuro adelante y el costado cerrado
    // llenos; la boca y el patio, libres.
    for (int r = 0; r < REGION_COUNT; r++)
        for (int v = 0; v < 2; v++) {
            CHECK(bk_build(BK_WALL, (Region)r, bk_variant_seed(BK_WALL, (Region)r, v), false, &g, &in));
            CHECK(in.h >= CITY_WALL_HEIGHT - 0.5f && in.h <= CITY_WALL_HEIGHT + 1.6f && in.w >= 2.0f * CITY_WALL_R * sinf(PI_T / 12.0f) / 3.0f);
            vox_free(&g);
            CHECK(bk_build(BK_GATE, (Region)r, bk_variant_seed(BK_GATE, (Region)r, v), false, &g, &in));
            float sd = (float)city_gate_closed_side(v), cs = g.size, hx = (float)g.nx * cs * 0.5f, hz = (float)g.nz * cs * 0.5f;
#define AT(X, Y, Z) vox_get(&g, (int)floorf(((X) + hx) / cs), BK_FOUND + (int)floorf((Y) / cs), (int)floorf(((Z) + hz) / cs))
            int bad = 0;
            for (float y = 0.25f; y < 4.0f; y += 0.5f)
                for (float z = -CITY_GATE_HALF + 0.25f; z < CITY_GATE_HALF; z += 0.5f) bad += AT(0.25f, y, z) != 0 || AT(-0.25f, y, z) != 0; // el hueco
            for (float z = -CITY_BARBICAN_HALF + 0.75f; z < CITY_BARBICAN_HALF - 0.5f; z += 0.5f) bad += !AT(CITY_BARBICAN_OUT + 0.25f, 2.0f, z); // el antemuro
            for (float x = 1.75f; x < CITY_BARBICAN_OUT - 0.5f; x += 0.5f) bad += !AT(x, 2.0f, sd * (CITY_BARBICAN_HALF + 0.25f)); // el costado cerrado
            for (float x = 1.25f; x < CITY_BARBICAN_OUT - 1.0f; x += 0.5f) // la boca y el patio, entre la muralla y el antemuro
                bad += AT(x, 1.25f, -sd * CITY_BARBICAN_HALF) != 0 || AT(x, 1.25f, 0.25f) != 0;
#undef AT
            CHECK(bad == 0 && in.l >= CITY_BARBICAN_OUT + 1.0f);
            vox_free(&g);
        }
    CHECK(bad_det == 0 && same == 0 && too_big == 0);
    CHECK(bad_door == 0 && leaks == 0 && short_vest == 0 && hollow == 0);
    CHECK(over == 0);
    // Las ruinas: lo alto cayo (las torres, rotas), pero queda; la puerta de la fortaleza, libre; la
    // ciudad enterrada, en la arena. Las fortalezas grandes, con el torreon del homenaje de tres pisos de 3 m (sus dos
    // entrepisos de vigas y tablas, a medio caer) y las torres de las esquinas; las chicas, una torre sola de dos o tres
    // pisos con su puerta al frente.
    for (int r = 0; r < REGION_COUNT; r++) {
        CHECK(bk_build(BK_RUIN_FORT, (Region)r, bk_variant_seed(BK_RUIN_FORT, (Region)r, 2), false, &g, &in));
        float cs = g.size, hx = (float)g.nx * cs * 0.5f, hz = (float)g.nz * cs * 0.5f;
        int gate = 0, deck[3] = { 0, 0, 0 };
        for (float x = in.front - 4.0f; x < in.front; x += cs)
            for (float z = -1.5f; z < 1.5f; z += cs) gate += vox_get(&g, (int)floorf((x + hx) / cs), BK_FOUND + 1, (int)floorf((z + hz) / cs)) != 0;
        for (int f = 1; f <= 2; f++) // los entrepisos (a 3 y a 6 m)
            for (int z = 0; z < g.nz; z++)
                for (int x = 0; x < g.nx; x++) {
                    uint8_t m = vox_get(&g, x, BK_FOUND + (int)(3.0f * (float)f / cs), z);
                    deck[f] += m == M_WOOD || m == M_WOOD_DARK;
                }
        CHECK(in.h >= 9.0f && in.h <= 10.5f && in.l > 18.0f && gate == 0);
        CHECK(deck[1] >= 20 && deck[2] >= 20);
        vox_free(&g);
        for (int v = 0; v < 2; v++) {
            CHECK(bk_build(BK_RUIN_FORT, (Region)r, bk_variant_seed(BK_RUIN_FORT, (Region)r, v), true, &g, &in));
            cs = g.size, hx = (float)g.nx * cs * 0.5f, hz = (float)g.nz * cs * 0.5f;
            int door = 0;
            for (float x = 1.0f; x < 4.5f; x += cs) // la puerta de la torre, al frente (+X), libre hasta afuera
                door += vox_get(&g, (int)floorf((x + hx) / cs), BK_FOUND + 1, (int)floorf((0.1f + hz) / cs)) != 0;
            CHECK(in.h >= 6.0f && in.h <= 10.5f && in.l < 21.0f && in.w < 21.0f && door == 0);
            vox_free(&g);
        }
    }
    CHECK(bk_build(BK_RUIN_CITY, REGION_DESERT, bk_variant_seed(BK_RUIN_CITY, REGION_DESERT, 0), false, &g, &in));
    int sand = 0, ground = 0;
    for (int z = 0; z < g.nz; z++)
        for (int x = 0; x < g.nx; x++) ground++, sand += vox_get(&g, x, BK_FOUND, z) == M_SAND1 || vox_get(&g, x, BK_FOUND, z) == M_SAND2;
    CHECK(sand * 2 > ground && in.h > 2.0f);
    vox_free(&g);
    // Las obras de la tribu sin modelo se dibujan con el kit, a la medida de su id del inventario (las
    // casas, que el kit hace de muchas medidas, se escalan a su lugar). Las que ya tienen su modelo
    // importado (la atalaya, con la escalera larga de su hoja) lo dibujan a el: el kit queda de
    // respaldo y no tiene que medir lo mismo, pero se sigue armando.
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    static const char *const WORKS[] = { "estructura.campamento.refugio", "estructura.campamento.empalizada", "estructura.defensa.muro_piedra",
                                         "estructura.campamento.horno_cocina", "estructura.campamento.horno_bronce", "estructura.campamento.horno_acero",
                                         "estructura.campamento.atalaya", "estructura.campamento.corral", WORKSHOP_ID,
                                         "estructura.vivienda.tienda_ligera", "estructura.vivienda.choza_fieltro", "estructura.vivienda.yurta_comun",
                                         "estructura.vivienda.yurta_jefe", "estructura.vivienda.casa_adobe", "estructura.vivienda.cabana_troncos",
                                         "estructura.ruina.escombros", "estructura.ruina.muro", "estructura.ruina.cenizas", "estructura.ruina.yurta_quemada" };
    int mapped = 0, misfit = 0;
    for (size_t i = 0; i < sizeof(WORKS) / sizeof(WORKS[0]); i++) {
        BkType t = BK_KINDS;
        Region r = REGION_COUNT;
        int v = -1;
        const InvItem *it = inventory_find(&inv, WORKS[i]);
        if (!it || !bk_for_item(WORKS[i], &t, &r, &v) || !bk_available(t, r) || (v != 0 && v != 2)) continue;
        mapped++;
        for (int k = v; k <= v + 1; k++) {
            if (!bk_build(t, r, bk_variant_seed(t, r, k), k < 2, &g, &in)) {
                misfit++;
                continue;
            }
            bool own_model = it->state == INV_IMPORTADO || it->state == INV_REFINADO;
            if (t != BK_HOUSE && !own_model && (fabsf(in.l - it->l) > 1.5f || fabsf(in.w - it->w) > 1.5f || fabsf(in.h - it->h) > 0.75f)) misfit++;
            vox_free(&g);
        }
    }
    BkType t0;
    CHECK(mapped == (int)(sizeof(WORKS) / sizeof(WORKS[0])) && misfit == 0);
    CHECK(!bk_for_item("utileria.objeto.odre", &t0, NULL, NULL) && !bk_for_item(NULL, &t0, NULL, NULL));
    free(text);
}

// ¿Hay agua sobre el suelo en algun punto del circulo (cada 5 m), en verano o con la crecida de la
// primavera? sea_ok: el mar no cuenta (el embarcadero da al mar).
static bool test_wet_circle(const World *w, float x, float z, float r, bool sea_ok) {
    for (float dz = -r; dz <= r; dz += 5.0f)
        for (float dx = -r; dx <= r; dx += 5.0f) {
            if (dx * dx + dz * dz > r * r) continue;
            float px = x + dx, pz = z + dz, h = world_height(w, px, pz);
            for (int f = 0; f < 2; f++) {
                WaterKind k;
                if (world_water(w, px, pz, f ? 3.0f : 0.0f, &k) > h - 0.05f && !(sea_ok && k == WATER_SEA)) return true;
            }
        }
    return false;
}

// El generador del mundo no pone nada sobre el agua ni dentro de ella: ni las capitales con su
// muralla, ni las aldeas con sus casas, ni las tribus, las estructuras o las guaridas caen en un lago
// (ni en un rio, el canal o el mar). Los pueblos y las tribus, ademas, quedan por debajo de la nieve
// de todo el año (el glaciar).
// ---------------------------------------------------------------- el agua baja (v0.11.0, docs/AGUA.md)
// La hidrologia (src/sim/hydro.h) sobre un terreno de prueba de 48 x 48 celdas de 10 m: una ladera que baja
// al mar (al oeste, x < 10), dos valles que se juntan en uno (de z = +-80 a z = 0) y, en la loma entre ellos,
// un pozo de 8 m (centro (300, 0), radio 60), un poco mas bajo hacia el sur. Le llueve igual a todo; al este
// de x = 420, ademas, el deshielo.
static float hydro_test_ground(float x, float z) {
    float c = 80.0f * fminf(1.0f, fmaxf(0.0f, (x - 100.0f) / 100.0f)); // los dos valles se abren despues de x = 100
    float g = 0.04f * x + 0.02f * fminf(fabsf(z - c), fabsf(z + c)) + 0.003f * z;
    float d = sqrtf((x - 300.0f) * (x - 300.0f) + z * z);
    if (d < 60.0f) g -= 8.0f * (1.0f - (d / 60.0f) * (d / 60.0f));
    return g;
}

static HydroCell hydro_test_cell(const void *ud, float x, float z, float *h, float *rain, float *melt) {
    (void)ud;
    *h = hydro_test_ground(x, z), *rain = 1.0f, *melt = x > 420.0f ? 3.0f : 0.0f;
    return x < 10.0f ? HCELL_SEA : HCELL_LAND;
}

static void test_hydro_basics(void) {
    HydroGrid g = { 48, 10.0f, 0.0f, -240.0f };
    CHECK(hydro_run(&g, hydro_test_cell, NULL) && hydro_cells() == 48 * 48);
    HydroGrid big = { HYDRO_SIDE + 1, 10.0f, 0.0f, 0.0f };
    CHECK(!hydro_run(&big, hydro_test_cell, NULL) && hydro_run(&g, hydro_test_cell, NULL)); // no cabe; la buena otra vez
    // El agua siempre baja (o corre por lo lleno, que nunca sube) y llega a una salida; nada se pierde.
    double rain = 0.0, melt = 0.0, out = 0.0, out_melt = 0.0;
    int lost = 0, uphill = 0;
    for (int c = 0; c < hydro_cells(); c++) {
        if (hydro_kind(c) != HCELL_LAND) continue;
        float x, z;
        hydro_center(c, &x, &z);
        rain += 1.0, melt += x > 420.0f ? 3.0 : 0.0;
        int d = hydro_down(c), steps = 0;
        if (d >= 0 && hydro_surface(d) > hydro_surface(c)) uphill++;
        if (d >= 0 && hydro_kind(d) != HCELL_LAND) out += hydro_flow(c), out_melt += hydro_melt(c);
        for (int k = c; k >= 0 && hydro_kind(k) == HCELL_LAND && steps <= hydro_cells(); k = hydro_down(k)) steps++;
        lost += steps > hydro_cells();
    }
    CHECK(lost == 0 && uphill == 0);
    CHECK(fabs(out - (rain + melt)) < 0.01 * rain && fabs(out_melt - melt) < 0.01 * (melt + 1.0));
    // El pozo es un lago: su nivel es el de su desborde, lo mas bajo de su borde; de ahi sale el agua.
    HydroBasin b[8];
    int nb = hydro_basins(1.5f, 2, b, 8);
    CHECK(nb == 1);
    if (nb >= 1) {
        float sx, sz, rim = 1e9f;
        hydro_center(b[0].spill, &sx, &sz);
        for (int c = 0; c < hydro_cells(); c++) { // lo mas bajo de la primera corona de celdas fuera del lago
            float x, z;
            hydro_center(c, &x, &z);
            bool ring = hydro_basin_of(c) < 0 && sqrtf((x - b[0].x) * (x - b[0].x) + (z - b[0].z) * (z - b[0].z)) < 85.0f;
            for (int k = 0; k < 8 && ring; k++) {
                int nb2 = hydro_cell_at(x + (float)((k % 3) - 1) * 10.0f, z + (float)((k / 3) - 1) * 10.0f);
                if (nb2 >= 0 && hydro_basin_of(nb2) == b[0].id) rim = fminf(rim, hydro_ground(c)), ring = false;
            }
        }
        CHECK(fabsf(b[0].x - 300.0f) < 25.0f && fabsf(b[0].z) < 25.0f && b[0].depth > 3.0f && b[0].cells > 20);
        CHECK(sqrtf((sx - 300.0f) * (sx - 300.0f) + sz * sz) > 40.0f && sz < 0.0f); // en el borde, del lado mas bajo (el sur)
        CHECK(fabsf(b[0].level - hydro_test_ground(sx, sz)) < 0.01f && fabsf(b[0].level - rim) < 0.01f); // el nivel: el desborde, lo mas bajo del borde
        CHECK(hydro_basin_of(hydro_cell_at(300.0f, 0.0f)) == b[0].id && hydro_basin_of(hydro_cell_at(100.0f, 0.0f)) < 0);
        // Los rios: el mayor llega al mar; los valles se juntan (un afluente termina en otro rio); el lago
        // desborda en un rio que nace en su desborde.
        static HydroPath p[16];
        int np = hydro_paths(60.0f, b, 1, p, 16), merged = 0, from_lake = 0, chained = 0;
        CHECK(np >= 2 && p[0].end == HEND_OUTLET && hydro_kind(p[0].cells[p[0].n - 1]) == HCELL_SEA);
        for (int i = 0; i < np; i++) {
            merged += p[i].end == HEND_RIVER && p[i].into >= 0 && p[i].into < i;
            if (p[i].from_lake == 0) {
                from_lake++;
                CHECK(p[i].cells[0] == b[0].spill);
            }
            for (int k = 0; k + 2 < p[i].n; k++) chained += hydro_down(p[i].cells[k]) != p[i].cells[k + 1];
            if (i > 0) CHECK(p[i].flow <= p[0].flow);
        }
        CHECK(merged >= 1 && from_lake == 1 && chained == 0);
    }
}

// El agua del mundo (docs/AGUA.md): cada lago tiene su nivel bajo su orilla y desborda por un rio que pasa
// por su desborde; cada rio, siguiendo sus tramos, llega al mar, al canal o al cañon; el mas grande lleva el
// deshielo del glaciar; las cascadas caen de verdad; hay lagos en la estepa, el bosque y el altiplano.
static void test_water_flows_down(void) {
    static const uint32_t SEEDS[] = { 42u, 1206u, 7u };
    for (int s = 0; s < 3; s++) {
        const World *w = world_for_seed(SEEDS[s]);
        int lakes_in[REGION_COUNT] = { 0 };
        for (int i = 0; i < w->lake_count; i++) {
            const Lake *l = &w->lakes[i];
            if (l->oasis) continue; // los oasis son manantiales: no desbordan
            lakes_in[world_region(w, l->x, l->z)]++;
            CHECK(l->level <= world_lake_shore(w, i) - 0.39f);
            CHECK(l->outflow >= 0 && l->outflow < w->river_count);
            if (l->outflow < 0 || l->outflow >= w->river_count) continue;
            const River *o = &w->rivers[l->outflow];
            float dx = o->x[0] - l->x, dz = o->z[0] - l->z, best = 1e18f;
            CHECK(o->source == RIVER_FROM_LAKE && o->level[0] <= l->level + 0.01f && dx * dx + dz * dz < l->r * l->r);
            for (int r = l->outflow, k = 0; r >= 0 && k < 3; k++, r = w->rivers[r].end == RIVER_TO_NEXT ? w->rivers[r].into : -1)
                for (int j = 0; j < w->rivers[r].n; j++) {
                    float ex = w->rivers[r].x[j] - l->spill_x, ez = w->rivers[r].z[j] - l->spill_z;
                    best = fminf(best, ex * ex + ez * ez);
                }
            CHECK(best < 45.0f * 45.0f); // su rio pasa por el desborde
        }
        CHECK(lakes_in[REGION_STEPPE] > 0 && lakes_in[REGION_FOREST] > 0 && lakes_in[REGION_HIGHLAND] > 0 && lakes_in[REGION_DESERT] == 0);
        // Cada tramo, siguiendo por donde termina, llega a una salida; las juntas, sin saltos.
        int biggest = 0;
        for (int i = 0; i < w->river_count; i++) {
            const River *rv = &w->rivers[i];
            if (rv->flow > w->rivers[biggest].flow) biggest = i;
            if (rv->end == RIVER_TO_RIVER && rv->into >= 0) { // termina en un punto de su rio
                const River *t = &w->rivers[rv->into];
                bool on = false;
                for (int j = 0; j < t->n; j++) on |= t->x[j] == rv->x[rv->n - 1] && t->z[j] == rv->z[rv->n - 1];
                CHECK(on);
            }
            if (rv->end == RIVER_TO_LAKE) {
                const Lake *l = &w->lakes[rv->into];
                float dx = rv->x[rv->n - 1] - l->x, dz = rv->z[rv->n - 1] - l->z;
                CHECK(dx * dx + dz * dz < l->r * l->r); // termina adentro del lago
            }
            int r = i, steps = 0;
            while (r >= 0 && steps++ < 4 * RIVERS_MAX) {
                RiverEnd e = w->rivers[r].end;
                if (e == RIVER_TO_SEA || e == RIVER_TO_CANAL || e == RIVER_TO_SINK || e == RIVER_TO_EDGE) break;
                r = e == RIVER_TO_LAKE ? w->lakes[w->rivers[r].into].outflow : w->rivers[r].into;
            }
            CHECK(r >= 0 && steps < 4 * RIVERS_MAX);
        }
        // El rio mas grande: mucho deshielo del glaciar, y llega al mar o al canal.
        const River *big = &w->rivers[biggest];
        int r = biggest;
        while (w->rivers[r].end == RIVER_TO_NEXT || w->rivers[r].end == RIVER_TO_RIVER) r = w->rivers[r].into;
        CHECK(big->melt > 0.3f && (w->rivers[r].end == RIVER_TO_SEA || w->rivers[r].end == RIVER_TO_CANAL));
        // Las cascadas: el agua cae de verdad, en su rio.
        CHECK(w->fall_count > 0);
        for (int f = 0; f < w->fall_count; f++) {
            const Waterfall *fa = &w->falls[f];
            CHECK(fa->top - fa->bottom >= 3.0f && fa->river >= 0 && fa->width > 0.0f);
        }
    }
}

// Las estaciones del agua (docs/AGUA.md, fase 2): el agua de un dia del año (con su hora, 5 min).
static WaterSeason test_season(float day, uint32_t seed) {
    Climate c = climate_at(day_time((int)day, 5.0f) + (day - floorf(day)) * GAME_SECONDS_PER_DAY, seed);
    return (WaterSeason){ c.water_level, c.temp_mean, c.temp_late, c.melt, c.sea_ice };
}

// El dia del otoño en que el hielo de un lago empieza a aguantar.
static float test_lake_freeze_day(const World *w, int lake, uint32_t seed) {
    for (float d = 15.0f; d < 29.0f; d += 0.05f) {
        WaterSeason s = test_season(d, seed);
        if (hazard_ice_walkable(world_lake_ice(w, lake, &s))) return d;
    }
    return 99.0f;
}

// Los bordes (docs/AGUA.md, fase 5): el mar abierto mas alla de la linea del tiburon, el muro de roca del otro
// lado del canal del bosque, y las secuelas de la mordida (no se curan solas).
static void test_borders_and_sequelae(void) {
    static const uint32_t SEEDS[] = { 1206u, 42u, 7u };
    for (int si = 0; si < 3; si++) {
        const World *w = world_for_seed(SEEDS[si]);
        float x, z;
        // El mar: mar adentro de la linea, si; cerca de la costa, no; fuera de la costa, nunca.
        world_edge_point(w, REGION_FJORD, 60.0f, &x, &z);
        CHECK(world_open_sea(w, x, z) > 50.0f);
        world_edge_point(w, REGION_FJORD, WORLD_SHARK_E + 40.0f, &x, &z);
        CHECK(world_open_sea(w, x, z) <= 0.0f);
        for (int r = 0; r < REGION_COUNT; r++) {
            if (r == REGION_FJORD) continue;
            world_edge_point(w, (Region)r, 60.0f, &x, &z);
            CHECK(world_open_sea(w, x, z) <= 0.0f);
        }
        // Se llega nadando hasta la linea (la frontera invisible queda mas alla).
        world_edge_point(w, REGION_FJORD, WORLD_SHARK_E - 10.0f, &x, &z);
        CHECK(!world_clamp(w, &x, &z));
        // El muro: del otro lado del canal sube mas de 70 m sobre el agua del canal, en escalones (estratos), y a lo
        // largo sube y baja (levantados). Del lado de adentro no hay muro, y la frontera deja al jugador ahi.
        float fa = 225.0f * 0.0174533f - w->warp_phase;
        float ce = world_canal_offset(w, fa), er = world_edge_radius(w, fa);
        WaterKind wk;
        float canal = world_water(w, cosf(fa) * (er - ce), sinf(fa) * (er - ce), 0.0f, &wk);
        CHECK(wk == WATER_CANAL);
        float top_r = er - (ce - 30.0f - 20.0f - 90.0f), tx = cosf(fa) * top_r, tz = sinf(fa) * top_r;
        CHECK(world_height(w, tx, tz) > canal + 70.0f && world_forest_wall(w, tx, tz) > 0.9f);
        float in_r = er - (ce + 45.0f);
        CHECK(world_forest_wall(w, cosf(fa) * in_r, sinf(fa) * in_r) == 0.0f);
        int cliffs = 0;
        float prev = world_height(w, cosf(fa) * (er - ce + 50.0f), sinf(fa) * (er - ce + 50.0f));
        for (float e = ce - 50.0f; e > ce - 130.0f; e -= 2.0f) {
            float h = world_height(w, cosf(fa) * (er - e), sinf(fa) * (er - e));
            cliffs += h - prev > 3.0f; // un escalon del muro: mas de 3 m en 2 m
            prev = h;
        }
        CHECK(cliffs >= 4);
        float lo = 1e9f, hi = -1e9f;
        for (float da = -0.2f; da <= 0.2f; da += 0.01f) {
            float a = fa + da, r = world_edge_radius(w, a) - (world_canal_offset(w, a) - 140.0f);
            float h = world_height(w, cosf(a) * r, sinf(a) * r);
            lo = fminf(lo, h), hi = fmaxf(hi, h);
        }
        CHECK(hi - lo > 25.0f);
        float cx = tx, cz = tz;
        CHECK(world_clamp(w, &cx, &cz) && world_forest_wall(w, cx, cz) == 0.0f);
    }
    // Las secuelas: suman hasta 1, frenan y cansan, no se van con el descanso; el curandero las cura de a poco y
    // el druida de una vez.
    Health h;
    health_init(&h, 100.0f);
    CHECK(h.sequela == 0.0f && health_speed_scale(&h) == 1.0f && health_endurance_scale(&h) == 1.0f);
    health_add_sequela(&h, SEQUELA_BITE);
    float half = health_speed_scale(&h);
    health_add_sequela(&h, SEQUELA_BITE);
    health_add_sequela(&h, SEQUELA_BITE);
    CHECK(h.sequela == 1.0f && half < 1.0f && fabsf(health_speed_scale(&h) - 0.75f) < 1e-4f && health_speed_scale(&h) < half);
    CHECK(fabsf(health_endurance_scale(&h) - 0.55f) < 1e-4f);
    for (int d = 0; d < 10; d++) health_daily(&h, 1.0f);
    CHECK(h.sequela == 1.0f); // ni con descanso ni con curandero en el dia: no se curan solas
    health_sequela_tend(&h, SEQUELA_TEND_SECONDS * 0.5f);
    CHECK(fabsf(h.sequela - 0.5f) < 1e-4f);
    health_sequela_tend(&h, SEQUELA_TEND_SECONDS);
    CHECK(h.sequela == 0.0f && health_speed_scale(&h) == 1.0f);
    health_add_sequela(&h, SEQUELA_BITE);
    health_sequela_cure(&h);
    CHECK(h.sequela == 0.0f);
}

// La corriente que se ve (docs/AGUA.md, fase 4): en cada trecho de cada tramo, aguas abajo y a lo largo del
// trecho; el agua nunca sube.
static void test_river_flow(void) {
    const World *w = world_for_seed(1206u);
    int checked = 0;
    for (int i = 0; i < w->river_count; i++) {
        const River *rv = &w->rivers[i];
        for (int k = 0; k + 1 < rv->n; k++) {
            float vx = rv->x[k + 1] - rv->x[k], vz = rv->z[k + 1] - rv->z[k], l = sqrtf(vx * vx + vz * vz);
            if (l < 0.5f || rv->along[k + 1] - rv->along[k] < 0.5f) continue;
            float dx = 0.0f, dz = 0.0f, slope = -1.0f, mid = 0.5f * (rv->along[k] + rv->along[k + 1]);
            CHECK(world_river_flow(w, i, mid, &dx, &dz, &slope));
            CHECK(fabsf(dx * dx + dz * dz - 1.0f) < 1e-3f && (dx * vx + dz * vz) / l > 0.999f && slope >= 0.0f);
            checked++;
        }
    }
    CHECK(checked > 500);
    float dx, dz;
    CHECK(!world_river_flow(w, -1, 0.0f, &dx, &dz, NULL) && !world_river_flow(w, w->river_count, 0.0f, &dx, &dz, NULL));
}

// La corriente del agua (src/sim/corriente.h): en los rios va aguas abajo por el cauce y nunca pasa de CORRIENTE_MAX;
// en los lagos y el mar es una deriva leve; en un cauce seco o helado no corre; en tierra firme no hay.
static void test_water_current(void) {
    static const uint32_t SEEDS[] = { 42u, 1206u, 7u };
    for (int si = 0; si < 3; si++) {
        const World *w = world_for_seed(SEEDS[si]);
        WaterSeason summer = test_season(11.2f, SEEDS[si]), winter = test_season(26.2f, SEEDS[si]);
        int river_pts = 0, frozen_pts = 0, dry_bad = 0;
        for (int i = 0; i < w->river_count; i++) {
            const River *rv = &w->rivers[i];
            for (int k = 0; k + 1 < rv->n; k += 3) {
                float x = 0.5f * (rv->x[k] + rv->x[k + 1]), z = 0.5f * (rv->z[k] + rv->z[k + 1]);
                float dx = rv->x[k + 1] - rv->x[k], dz = rv->z[k + 1] - rv->z[k], l = sqrtf(dx * dx + dz * dz);
                if (l < 0.5f) continue;
                float vx = 0.0f, vz = 0.0f;
                bool hay = corriente_en_punto(w, x, z, &summer, &vx, &vz);
                WaterNow n;
                world_water_now(w, x, z, &summer, &n);
                if (n.kind == WATER_RIVER && n.river == i) {
                    CHECK(hay && (vx * dx + vz * dz) / l > 0.0f); // aguas abajo
                    float v = sqrtf(vx * vx + vz * vz);
                    CHECK(v > 0.05f && v <= CORRIENTE_MAX + 1e-3f);
                    river_pts++;
                }
                // Con helado, el cauce no corre; seco, tampoco (aunque quede un charco: el agua no corre).
                ChannelState st = world_channel_state(w, i, &winter);
                if (st != CHANNEL_WET) {
                    float wx = 1.0f, wz = 1.0f;
                    bool h2 = corriente_en_punto(w, x, z, &winter, &wx, &wz);
                    world_water_now(w, x, z, &winter, &n);
                    if (n.kind == WATER_RIVER && n.river == i) { // su agua (no un lago o el mar que pase por ahi)
                        if (h2) dry_bad++;
                        else CHECK(wx == 0.0f && wz == 0.0f);
                        if (st == CHANNEL_FROZEN && hazard_ice_walkable(n.ice)) frozen_pts++;
                    }
                }
            }
        }
        CHECK(river_pts > 100 && frozen_pts > 20 && dry_bad == 0);
        // Los lagos: una deriva leve (0,11 m/s), no la corriente de un rio.
        int lakes = 0;
        for (int l = 0; l < w->lake_count; l++) {
            const Lake *lk = &w->lakes[l];
            WaterNow n;
            float lv = world_water_now(w, lk->x, lk->z, &summer, &n);
            if (n.kind != WATER_LAKE || n.ice > 0.0f || lv < -1e8f) continue;
            float vx = 0.0f, vz = 0.0f;
            CHECK(corriente_en_punto(w, lk->x, lk->z, &summer, &vx, &vz));
            CHECK(sqrtf(vx * vx + vz * vz) <= 0.21f);
            lakes++;
        }
        CHECK(lakes > 3);
        // En tierra firme (un asentamiento), no hay corriente.
        if (w->settlement_count > 0) {
            float vx = 1.0f, vz = 1.0f;
            CHECK(!corriente_en_punto(w, w->settlements[0].x, w->settlements[0].z, &summer, &vx, &vz) && vx == 0.0f && vz == 0.0f);
        }
    }
}

// La lamina de los rios sobre el terreno (world_river_film, src/sim/world.h): donde el rio pasa por encima del
// suelo sin hondura (el suelo entre 0 y RIVER_FILM_GAP sobre el agua: los bancos de grava del trenzado quedan 12 cm
// sobre ella con los cauces llenos), la lamina lo continua; en lo hondo, en los bancos mas altos, en un cauce seco o
// helado, no.
static void test_river_film(void) {
    static const uint32_t SEEDS[] = { 42u, 1206u, 7u };
    int bars = 0, deep = 0, high = 0, dry_checked = 0;
    for (int si = 0; si < 3; si++) {
        const World *w = world_for_seed(SEEDS[si]);
        WaterSeason full = world_full_season(0.0f), winter = test_season(26.2f, SEEDS[si]);
        for (int i = 0; i < w->river_count; i++) {
            const River *rv = &w->rivers[i];
            for (int k = 0; k + 1 < rv->n; k += 4) {
                float dx = rv->x[k + 1] - rv->x[k], dz = rv->z[k + 1] - rv->z[k], l = sqrtf(dx * dx + dz * dz);
                if (l < 0.5f) continue;
                float nx = -dz / l, nz = dx / l;
                for (int a = -1; a <= 1; a++) { // el medio del cauce y los dos costados
                    float x = 0.5f * (rv->x[k] + rv->x[k + 1]) + nx * 0.5f * rv->wide[k] * (float)a;
                    float z = 0.5f * (rv->z[k] + rv->z[k + 1]) + nz * 0.5f * rv->wide[k] * (float)a;
                    WaterBodies b;
                    WaterNow n;
                    world_water_bodies(w, x, z, &b);
                    float lv = world_water_resolve(w, &b, x, z, &full, &n);
                    if (n.kind != WATER_RIVER || n.river != i) continue;
                    float g = world_height(w, x, z), flv = -1e9f;
                    bool film = world_river_film(w, &b, i, x, z, &full, &flv);
                    if (lv <= g && g - lv <= RIVER_FILM_GAP) {
                        CHECK(film && fabsf(flv - lv) < 1e-3f); // a ras del suelo: la lamina lo continua
                        if (lv < g) bars++;                    // banco de grava sobre el agua
                    } else if (lv > g) { // con agua: no es lamina (o es hondura)
                        CHECK(!film);
                        if (lv - g > RIVER_FILM_GAP) deep++;
                    } else { // el suelo queda mas de 15 cm sobre el agua: banco alto
                        CHECK(!film);
                        high++;
                    }
                }
                // Un cauce seco o helado que aguanta no tiene lamina.
                ChannelState st = world_channel_state(w, i, &winter);
                if (st != CHANNEL_WET) {
                    float x = rv->x[k], z = rv->z[k];
                    WaterBodies b;
                    world_water_bodies(w, x, z, &b);
                    CHECK(!world_river_film(w, &b, i, x, z, &winter, NULL));
                    dry_checked++;
                }
            }
        }
    }
    CHECK(bars > 100 && deep > 200 && high > 0 && dry_checked > 20);
}

// La flotacion (src/sim/flotacion.h): una caja flota en su calado (Arquimedes: masa / (rho * eslora * manga)), se
// escora con una superficie ladeada, vuelve a su sitio desde el aire o del fondo sin saltos ni NaN, duerme quieta y
// despierta si el agua sube; la corriente la arrastra.
static float test_agua_plana(const void *ud, float x, float z) {
    (void)x, (void)z;
    return *(const float *)ud;
}
static float test_agua_ladeada(const void *ud, float x, float z) {
    (void)z;
    return *(const float *)ud + 0.01f * x; // con yaw 0, estribor es -x: su agua queda 0,01 rad mas baja
}

static void test_buoyancy_equilibrium(void) {
    const float largo = 8.0f, manga = 2.5f, alto = 1.2f, masa = FLOTA_RHO * largo * manga * 0.3f; // calado 0,3 m
    float agua = 10.0f;
    Flota f;
    // Soltada honda (quilla en 8,2): sube, se mece y queda a flote en 10 - 0,3, sin oscilaciones que crezcan.
    flota_init(&f, 0.0f, 0.0f, 8.2f, 0.0f, largo, manga, alto, masa);
    float maxv = 0.0f;
    for (int i = 0; i < 60 * 20; i++) {
        flota_paso(&f, test_agua_plana, &agua, 0.0f, 0.0f, 1.0f / 60.0f);
        if (i >= 60 * 17) maxv = fmaxf(maxv, fabsf(f.vy)); // ya asentada: ni oscilaciones que crezcan
        CHECK(isfinite(f.y) && isfinite(f.cabeceo) && isfinite(f.escora));
    }
    CHECK(fabsf(f.calado - 0.3f) < 1e-4f);
    CHECK(fabsf(f.y - (agua - f.calado)) < 0.005f);
    CHECK(fabsf(f.cabeceo) < 1e-3f && fabsf(f.escora) < 1e-3f);
    CHECK(maxv < 0.05f);
    CHECK(f.dormido);
    CHECK(!flota_paso(&f, test_agua_plana, &agua, 0.0f, 0.0f, 1.0f / 60.0f)); // dormida no hace nada
    // El agua sube 0,2 m: despierta y sube con ella.
    agua = 10.2f;
    for (int i = 0; i < 60 * 8; i++) flota_paso(&f, test_agua_plana, &agua, 0.0f, 0.0f, 1.0f / 60.0f);
    CHECK(fabsf(f.y - (agua - f.calado)) < 0.01f);

    // Superficie ladeada: la caja se escora con ella (estribor abajo: escora +0,01) y la proa queda igual.
    agua = 10.0f;
    flota_init(&f, 0.0f, 0.0f, 9.0f, 0.0f, largo, manga, alto, masa);
    for (int i = 0; i < 60 * 20; i++) flota_paso(&f, test_agua_ladeada, &agua, 0.0f, 0.0f, 1.0f / 60.0f);
    CHECK(fabsf(f.escora - 0.01f) < 0.002f && fabsf(f.cabeceo) < 0.002f);
    CHECK(fabsf(flota_altura(&f, 0.0f, 0.5f * manga) - (agua - 0.01f * 0.5f * manga - f.calado)) < 0.03f);

    // Desde el aire: cae, salpica y queda a flote. Desde el fondo: sube. Un paso grande (0,1 s) no la revienta.
    flota_init(&f, 0.0f, 0.0f, agua + 0.6f, 0.0f, largo, manga, alto, masa);
    for (int i = 0; i < 60 * 15; i++) flota_paso(&f, test_agua_plana, &agua, 0.0f, 0.0f, 1.0f / 60.0f);
    CHECK(isfinite(f.y) && fabsf(f.y - (agua - f.calado)) < 0.01f && f.y < agua);
    flota_init(&f, 0.0f, 0.0f, agua - 2.0f, 0.0f, largo, manga, alto, masa);
    for (int i = 0; i < 60 * 15; i++) flota_paso(&f, test_agua_plana, &agua, 0.0f, 0.0f, 1.0f / 60.0f);
    CHECK(isfinite(f.y) && fabsf(f.y - (agua - f.calado)) < 0.01f && f.y < agua);
    flota_init(&f, 0.0f, 0.0f, agua - 1.0f, 0.0f, largo, manga, alto, masa);
    for (int i = 0; i < 300; i++) flota_paso(&f, test_agua_plana, &agua, 0.0f, 0.0f, 0.1f);
    CHECK(isfinite(f.y) && fabsf(f.y - (agua - f.calado)) < 0.02f);

    // La corriente la arrastra a la velocidad del agua (sumergida hasta su calado): 10 s a (0,8, -0,6).
    flota_init(&f, 0.0f, 0.0f, agua - 0.3f, 0.0f, largo, manga, alto, masa);
    for (int i = 0; i < 60 * 10; i++) flota_paso(&f, test_agua_plana, &agua, 0.8f, -0.6f, 1.0f / 60.0f);
    CHECK(fabsf(f.x - 8.0f) < 0.3f && fabsf(f.z + 6.0f) < 0.3f && !f.dormido);
}

// Las cascadas, sin rendijas (src/sim/world.h, world_fall_curtain): la cortina tapa toda la caida (de la cresta al
// pie) y su punta de abajo llega al agua que la recibe o pasa de ella: nunca queda el acantilado a la vista.
static void test_waterfall_no_gap(void) {
    static const uint32_t SEEDS[] = { 42u, 1206u, 7u };
    int checked = 0;
    for (int si = 0; si < 3; si++) {
        const World *w = world_for_seed(SEEDS[si]);
        WaterSeason s = test_season(11.2f, SEEDS[si]); // verano: todos los cauces llevan agua
        CHECK(w->fall_count > 0);
        for (int i = 0; i < w->fall_count; i++) {
            const Waterfall *f = &w->falls[i];
            if (f->river < 0 || world_channel_state(w, f->river, &s) != CHANNEL_WET) continue;
            float top = 0.0f, bot = 0.0f;
            world_fall_curtain(w, f, &s, &top, &bot);
            CHECK(top > bot && top - bot >= 3.0f - 0.01f && top - bot >= f->top - f->bottom - 0.01f);
            WaterNow n;
            float arriba = world_water_now(w, f->x, f->z, &s, &n);
            if (arriba > -1e8f && n.kind == WATER_RIVER) CHECK(top >= arriba - 0.05f); // la cresta cubre el agua de arriba
            float pie = world_water_now(w, f->bx, f->bz, &s, &n);
            CHECK(pie < -1e8f || bot <= pie + 0.05f); // el pie llega al agua que la recibe (o pasa de ella)
            checked++;
        }
    }
    CHECK(checked > 20);
}

static void test_water_seasons(void) {
    // El clima del agua: el glaciar suelta agua en verano y nada con helada; el mar se hiela al final del
    // invierno y sigue helado al empezar la primavera; los tempanos llegan antes y se van despues; el frente
    // del glaciar avanza en invierno y retrocede en verano. Todo sin saltos.
    const uint32_t seed = 1206u;
    Climate su = climate_at(day_time(11, 5), seed), au = climate_at(day_time(16, 5), seed), wi = climate_at(day_time(26, 5), seed);
    Climate sp = climate_at(day_time(2, 5), seed), late_sp = climate_at(day_time(8, 5), seed);
    CHECK(su.melt > 0.99f && au.melt > 0.9f && wi.melt == 0.0f && sp.melt == 0.0f);
    CHECK(su.sea_ice == 0.0f && au.sea_ice == 0.0f && late_sp.sea_ice == 0.0f && wi.sea_ice > 0.9f && sp.sea_ice > 0.9f);
    CHECK(su.floes == 0.0f && wi.floes == 1.0f && wi.temp_late > wi.temp_mean - 3.0f && su.temp_late < su.temp_mean + 3.0f);
    CHECK(sp.glacier > 0.95f && au.glacier < 0.05f && wi.glacier > su.glacier);
    float first_floes = -1.0f, first_sea_ice = -1.0f, prev_g = climate_at(14.0f * GAME_SECONDS_PER_DAY, seed).glacier;
    for (float t = 14.0f * GAME_SECONDS_PER_DAY; t < 28.0f * GAME_SECONDS_PER_DAY; t += 60.0f) {
        Climate c = climate_at(t, seed);
        if (c.floes > 0.0f && first_floes < 0.0f) first_floes = t;
        if (c.sea_ice > 0.0f && first_sea_ice < 0.0f) first_sea_ice = t;
        CHECK(fabsf(c.glacier - prev_g) < 0.01f && fabsf(c.temp_late - climate_at(t - 60.0f, seed).temp_late) < 0.2f);
        prev_g = c.glacier;
    }
    CHECK(first_floes > 0.0f && first_sea_ice > first_floes);

    static const uint32_t SEEDS[] = { 42u, 1206u, 7u };
    for (int si = 0; si < 3; si++) {
        const World *w = world_for_seed(SEEDS[si]);
        WaterSeason summer = test_season(11.2f, SEEDS[si]), winter = test_season(26.2f, SEEDS[si]), full = world_full_season(0.0f);
        // La estacion llena es el agua de siempre (world_water: la de los cauces, para construir).
        int same = 0, cells = 0;
        for (float x = -4600.0f; x <= 4600.0f; x += 97.0f)
            for (float z = -4600.0f; z <= 4600.0f; z += 89.0f) {
                WaterKind k;
                WaterNow n;
                float a = world_water(w, x, z, 0.0f, &k), b = world_water_now(w, x, z, &full, &n);
                same += a == b && k == n.kind && n.ice == 0.0f;
                cells++;
            }
        CHECK(same == cells);
        // Los cauces: en verano todos llevan agua. En invierno, los del glaciar se secan y los de la lluvia y
        // los lagos se hielan; seco, un rio deja su cauce sin agua o con unos charcos helados.
        int dry = 0, frozen = 0, gone = 0, puddles = 0;
        for (int i = 0; i < w->river_count; i++) {
            const River *rv = &w->rivers[i];
            CHECK(world_channel_state(w, i, &summer) == CHANNEL_WET);
            ChannelState st = world_channel_state(w, i, &winter);
            if (rv->melt > 1.0f - WORLD_DRY_SHARE + 0.02f) {
                CHECK(st == CHANNEL_DRY);
                dry++;
            } else if (rv->melt < 0.5f) {
                CHECK(st == CHANNEL_FROZEN);
                frozen++;
            }
            for (int k = 0; k < rv->n; k++) {
                float ice, lv = world_river_level(w, i, k, &winter, &ice), lsu = world_river_level(w, i, k, &summer, NULL);
                CHECK(lsu > rv->level[k] - 0.01f - 0.5f * fabsf(summer.flood) && lsu <= rv->level[k] + 0.5f * fabsf(summer.flood) + 0.01f);
                if (st != CHANNEL_DRY) continue;
                if (lv < -1e8f) {
                    gone++;
                } else {
                    puddles++;
                    CHECK(lv < rv->level[k] - 0.3f && hazard_ice_walkable(ice));
                }
            }
        }
        CHECK(dry > 10 && frozen > 3 && gone > 0 && puddles > 0);
        // El agua baja tambien en cada estacion: un tramo no sube y no queda mas colgado sobre el agua que lo recibe
        // que con los cauces llenos.
        int steps = 0;
        for (float d = 1.0f; d < 29.0f; d += 0.5f) {
            WaterSeason s = test_season(d, SEEDS[si]);
            for (int i = 0; i < w->river_count; i++) {
                const River *rv = &w->rivers[i];
                if (world_channel_state(w, i, &s) == CHANNEL_DRY) continue;
                for (int k = 0; k + 1 < rv->n; k++) CHECK(world_river_level(w, i, k + 1, &s, NULL) <= world_river_level(w, i, k, &s, NULL) + 0.01f);
                if ((rv->end != RIVER_TO_NEXT && rv->end != RIVER_TO_RIVER) || rv->into < 0 || world_channel_state(w, rv->into, &s) == CHANNEL_DRY) continue;
                const River *t = &w->rivers[rv->into];
                for (int j = 0; j < t->n; j++)
                    if (t->x[j] == rv->x[rv->n - 1] && t->z[j] == rv->z[rv->n - 1]) {
                        float up = world_river_level(w, i, rv->n - 1, &s, NULL) - rv->level[rv->n - 1];
                        CHECK(up <= world_river_level(w, rv->into, j, &s, NULL) - t->level[j] + 0.05f);
                        steps++;
                        break;
                    }
            }
            for (int l = 0; l < w->lake_count; l++) { // el rio de un lago nunca queda mas alto que el lago
                int o = w->lakes[l].outflow;
                if (o >= 0 && world_channel_state(w, o, &s) != CHANNEL_DRY) CHECK(world_river_level(w, o, 0, &s, NULL) <= w->lakes[l].level + s.flood + 0.01f);
            }
        }
        CHECK(steps > 50);
        // Los lagos: ninguno helado en verano, todos en lo hondo del invierno. Se hielan antes los chicos (el del
        // campamento, los oasis) que los grandes, y los altos que los bajos.
        float freeze[LAKES_MAX];
        for (int l = 0; l < w->lake_count; l++) {
            CHECK(world_lake_ice(w, l, &summer) == 0.0f && hazard_ice_walkable(world_lake_ice(w, l, &winter)));
            freeze[l] = test_lake_freeze_day(w, l, SEEDS[si]);
            CHECK(freeze[l] > 18.0f && freeze[l] < 25.0f);
        }
        int pairs = 0;
        for (int a = 0; a < w->lake_count; a++)
            for (int b = 0; b < w->lake_count; b++) {
                const Lake *la = &w->lakes[a], *lb = &w->lakes[b];
                if (la->r <= lb->r + 0.01f && la->level >= lb->level + 3.0f) {
                    CHECK(freeze[a] <= freeze[b]);
                    pairs++;
                }
                if (la->r < 60.0f && lb->r > 100.0f && la->level >= lb->level - 15.0f) {
                    CHECK(freeze[a] < freeze[b] - 0.5f);
                    pairs++;
                }
            }
        CHECK(pairs > 100);
        // Un lago helado aguanta: world_water_now dice su hielo (y en verano, agua para nadar).
        const Lake *big = &w->lakes[1];
        WaterNow n;
        world_water_now(w, big->x, big->z, &winter, &n);
        CHECK(n.kind == WATER_LAKE && n.lake == 1 && hazard_ice_walkable(n.ice));
        world_water_now(w, big->x, big->z, &summer, &n);
        CHECK(n.kind == WATER_LAKE && n.ice == 0.0f && n.level == big->level + summer.flood);
        // El mar: en invierno se hiela donde es bajo, junto a la costa; mar adentro, no. En verano, nada.
        int shallow = 0, deep = 0;
        for (float in = -900.0f; in < 400.0f; in += 7.0f)
            for (float a = -0.6f; a <= 0.6f; a += 0.05f) {
                float x0, z0;
                world_edge_point(w, REGION_FJORD, 0.0f, &x0, &z0);
                float th = atan2f(z0, x0) + a, r = world_edge_radius(w, th) - in, x = cosf(th) * r, z = sinf(th) * r;
                WaterBodies b;
                world_water_bodies(w, x, z, &b);
                if (b.sea_floor < -1e8f) continue;
                world_water_resolve(w, &b, x, z, &summer, &n);
                CHECK(n.ice == 0.0f);
                world_water_resolve(w, &b, x, z, &winter, &n);
                if (n.kind != WATER_SEA) continue;
                if (SEA_LEVEL - b.sea_floor < 3.0f) {
                    CHECK(hazard_ice_walkable(n.ice));
                    shallow++;
                }
                if (SEA_LEVEL - b.sea_floor > 18.0f) {
                    CHECK(n.ice == 0.0f);
                    deep++;
                }
            }
        CHECK(shallow > 10 && deep > 10);
        // El glaciar: al pie del muro de hielo, siempre; mas lejos, solo en invierno; fuera del altiplano, nunca.
        float x, z;
        world_edge_point(w, REGION_HIGHLAND, 140.0f, &x, &z);
        CHECK(world_glacier_reach(w, x, z) <= 0.0f);
        world_edge_point(w, REGION_HIGHLAND, 700.0f, &x, &z);
        CHECK(world_glacier_reach(w, x, z) > 1.0f);
        int winter_only = 0;
        for (float in = 160.0f; in < 560.0f; in += 20.0f) {
            world_edge_point(w, REGION_HIGHLAND, in, &x, &z);
            float g = world_glacier_reach(w, x, z);
            winter_only += g > au.glacier && g <= wi.glacier;
        }
        CHECK(winter_only > 3);
        for (int r = REGION_FOREST; r < REGION_COUNT; r++) { // (la estepa no tiene borde)
            if (r == REGION_HIGHLAND) continue;
            world_edge_point(w, (Region)r, 200.0f, &x, &z);
            CHECK(world_glacier_reach(w, x, z) > 1.0f);
        }
    }
}

// Los vestigios de los asentamientos antiguos en el mundo: van despues de los demas sitios (los indices de
// antes, que las partidas guardan como vistos, no se mueven), en un llano (a una sola altura los arma el kit),
// lejos de los pueblos, las tribus, las guaridas y los otros sitios; son ruinas y tienen nombre.
static void test_ancient_towns_in_world(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    int towns = 0, order = 0, steep = 0, close = 0, worlds_without = 0;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        int here = 0;
        bool seen_town = false, seen_more = false; // despues de los asentamientos, solo las ruinas de mas (y al final)
        CHECK(w->site_count <= SITES_MAX);
        for (int k = 0; k < w->site_count; k++) {
            const WorldSite *st = &w->sites[k];
            if (st->kind != SITE_ANCIENT_TOWN) {
                order += seen_town && st->kind != SITE_RUINED_FORT && st->kind != SITE_BURIED_CITY && st->kind != SITE_FORT &&
                         st->kind != SITE_QUEMADA; // y los fuertes y las tierras quemadas, al final
                seen_more |= seen_town;
                continue;
            }
            order += seen_more;
            seen_town = true, here++;
            float lo = world_height(w, st->x, st->z), hi = lo;
            for (int a = 0; a < 16; a++) {
                float r = a < 8 ? 9.0f : 19.0f, ang = (float)a * 0.785398f + 0.2f;
                float h = world_height(w, st->x + cosf(ang) * r, st->z + sinf(ang) * r);
                lo = fminf(lo, h), hi = fmaxf(hi, h);
            }
            steep += hi - lo > 1.6f;
            for (int o = 0; o < w->site_count; o++)
                close += o != k && hypotf(w->sites[o].x - st->x, w->sites[o].z - st->z) < 160.0f;
            for (int o = 0; o < w->settlement_count; o++) close += hypotf(w->settlements[o].x - st->x, w->settlements[o].z - st->z) < 140.0f;
            for (int o = 0; o < w->tribe_count; o++) close += hypotf(w->tribes[o].x - st->x, w->tribes[o].z - st->z) < 120.0f;
            for (int o = 0; o < w->den_count; o++) close += hypotf(w->dens[o].x - st->x, w->dens[o].z - st->z) < 70.0f;
        }
        towns += here, worlds_without += here == 0;
    }
    CHECK(towns >= 6 * 5 && worlds_without == 0 && order == 0 && steep == 0 && close == 0);
    CHECK(site_is_ruin(SITE_ANCIENT_TOWN) && site_name(SITE_ANCIENT_TOWN)[0] != '?' && WORLD_FOOT_TOWN >= ANC_HALF * 1.41f);
}

// Las ruinas de mas (src/sim/world.c, place_more_forts y place_more_ruins): al final de la lista, despues de los
// asentamientos antiguos (lo de antes queda con sus indices, que las partidas guardan como vistos), con las mismas
// distancias que los demas sitios; despues de ellas, los fuertes con su guarnicion (place_garrison_forts). Las fortalezas derruidas, en todas las regiones: unas veintiseis por mundo (eran
// cinco, y despues catorce); las ciudades enterradas, solo en el desierto: seis (eran dos).
static void test_more_forts_in_world(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    int few = 0, close = 0, missing_region = 0, cities_out = 0;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        int forts = 0, cities = 0, last_town = -1, per[REGION_COUNT] = { 0 };
        for (int k = 0; k < w->site_count; k++) {
            if (w->sites[k].kind == SITE_ANCIENT_TOWN) last_town = k;
            if (w->sites[k].kind == SITE_RUINED_FORT) forts++, per[w->sites[k].region]++;
            if (w->sites[k].kind == SITE_BURIED_CITY) cities++, cities_out += w->sites[k].region != REGION_DESERT;
        }
        for (int k = last_town + 1; k < w->site_count; k++) { // las de mas
            const WorldSite *st = &w->sites[k];
            CHECK(st->kind == SITE_RUINED_FORT || st->kind == SITE_BURIED_CITY || st->kind == SITE_FORT ||
                  st->kind == SITE_QUEMADA); // y despues, los fuertes y las tierras quemadas
            for (int o = 0; o < w->site_count; o++) close += o != k && hypotf(w->sites[o].x - st->x, w->sites[o].z - st->z) < 160.0f;
            for (int o = 0; o < w->settlement_count; o++) close += hypotf(w->settlements[o].x - st->x, w->settlements[o].z - st->z) < 140.0f;
            for (int o = 0; o < w->tribe_count; o++) close += hypotf(w->tribes[o].x - st->x, w->tribes[o].z - st->z) < 120.0f;
        }
        few += forts < 22 || cities < 5;
        for (int r = 0; r < REGION_COUNT; r++) missing_region += per[r] < 3;
        CHECK(w->site_count <= SITES_MAX && w->site_count > 64); // pasan de 64: las vistas de despues, en seen_sites_hi
    }
    CHECK(few == 0 && close == 0 && missing_region == 0 && cities_out == 0);
}

// Las tierras quemadas (src/sim/quemadas.h, docs/MUNDO.md): una por region (en cada mundo, al menos cuatro), al final
// de los sitios, despues de los fuertes (lo de antes queda con sus indices, que las partidas guardan como vistos). Cada
// mancha, con su radio (la de la estepa, mas chica), lejos de los pueblos, del campamento, de las tribus, de las
// guaridas y de los otros sitios; la fortaleza del medio, en seco, en su region y rota (muralla_sitio). El suelo,
// quemado del todo en el medio y sano pasado su alcance, con el borde torcido (no es un circulo). Adentro: las grietas
// en abanico desde la fortaleza, los focos, lo tirado (fuera de la fortaleza y de las grietas, en seco y en lo
// quemado; las lanzas, de casi derechas a unos 60 grados) y de dos a cuatro brutos, cada uno con su modelo. Lo que
// quema, sobre las grietas y los focos, y nada lejos de ellos. Y todo, igual para la misma semilla.
static void test_quemadas(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    static Quemada q, otra;
    static Muralla m;
    int manchas = 0, pocas = 0, orden = 0, cerca = 0, mojadas = 0, radios = 0, suelo = 0, redondas = 0, grietas = 0;
    int focos = 0, cosas = 0, lanzas = 0, brutos = 0, calor = 0, rotas = 0, distintas = 0, per[REGION_COUNT] = { 0 };
    float primera_x = 0.0f, primera_z = 0.0f;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        int here = 0, primera = -1;
        CHECK(w->site_count <= SITES_MAX);
        for (int k = 0; k < w->site_count; k++) {
            const WorldSite *st = &w->sites[k];
            if (st->kind != SITE_QUEMADA) {
                orden += primera >= 0; // al final de todo
                continue;
            }
            if (primera < 0) primera = k;
            if (i == 0 && here == 0) primera_x = st->x, primera_z = st->z;
            here++, per[st->region]++;
            float r = quemada_radio(w, k), lejos = QUEMADA_ALCANCE(r);
            radios += r < QUEMADA_R_MIN || r > (st->region == REGION_STEPPE ? QUEMADA_R_ESTEPA : QUEMADA_R_MAX);
            mojadas += world_region(w, st->x, st->z) != st->region || world_water(w, st->x, st->z, 0.0f, NULL) > world_height(w, st->x, st->z) - 0.5f;
            cerca += hypotf(st->x, st->z) < lejos + QUEMADA_LEJOS_CAMPAMENTO;
            for (int o = 0; o < w->settlement_count; o++) cerca += hypotf(w->settlements[o].x - st->x, w->settlements[o].z - st->z) < lejos + QUEMADA_LEJOS_PUEBLO;
            for (int o = 0; o < w->tribe_count; o++) cerca += hypotf(w->tribes[o].x - st->x, w->tribes[o].z - st->z) < lejos + QUEMADA_LEJOS_TRIBU;
            for (int o = 0; o < w->den_count; o++) cerca += hypotf(w->dens[o].x - st->x, w->dens[o].z - st->z) < lejos + QUEMADA_LEJOS_SITIO;
            for (int o = 0; o < w->site_count; o++) cerca += o != k && hypotf(w->sites[o].x - st->x, w->sites[o].z - st->z) < lejos + QUEMADA_LEJOS_SITIO;
            // El suelo: quemado del todo hasta donde el borde no llega, sano pasado su alcance y, en el medio, el borde
            // torcido: donde pasa de la mitad cambia con el rumbo.
            int s = -2;
            suelo += world_quemada(w, st->x, st->z, &s) < 0.999f || s != k;
            float cruce_min = 1e9f, cruce_max = 0.0f;
            for (int a = 0; a < 24; a++) {
                float ca = cosf((float)a * 0.2618f), sa = sinf((float)a * 0.2618f), adentro = r * (1.0f - QUEMADA_TORCIDO) - QUEMADA_BORDE;
                suelo += world_quemada(w, st->x + ca * adentro, st->z + sa * adentro, NULL) < 0.999f;
                suelo += world_quemada(w, st->x + ca * (lejos + 1.0f), st->z + sa * (lejos + 1.0f), &s) > 0.0f || s != -1;
                float cruce = lejos;
                for (float d = adentro; d <= lejos; d += 2.0f)
                    if (world_quemada(w, st->x + ca * d, st->z + sa * d, NULL) < 0.5f) {
                        cruce = d;
                        break;
                    }
                cruce_min = fminf(cruce_min, cruce), cruce_max = fmaxf(cruce_max, cruce);
            }
            redondas += cruce_max - cruce_min < 0.1f * r;
            // La fortaleza del medio, rota (como las grandes de las fortalezas derruidas).
            int piezas_rotas = 0;
            CHECK(muralla_sitio(w, k, &m));
            for (int p = 0; p < m.piezas; p++) piezas_rotas += m.pieza[p].roto > 0;
            rotas += m.piezas == 0 || piezas_rotas != m.piezas;
            // Lo de adentro.
            CHECK(quemada_armar(w, k, &q));
            CHECK(q.sitio == k && q.x == st->x && q.z == st->z && q.r == r && q.region == st->region);
            grietas += q.tramos < QUEMADA_GRIETAS * QUEMADA_TRAMOS / 2;
            for (int t = 0; t < q.tramos; t++) {
                const QuemadaTramo *tr = &q.tramo[t];
                float mx = 0.5f * (tr->x0 + tr->x1), mz = 0.5f * (tr->z0 + tr->z1);
                grietas += hypotf(tr->x0 - q.x, tr->z0 - q.z) < QUEMADA_FUERTE - 5.0f || world_quemada(w, tr->x1, tr->z1, NULL) < 0.9f;
                grietas += tr->ancho <= 0.2f || tr->ancho > 3.0f || quemada_grieta(&q, mx, mz) > -0.5f * tr->ancho + 0.01f;
                calor += quemada_calor(&q, mx, mz) < 0.999f; // sobre la grieta, quema
            }
            focos += q.focos < QUEMADA_FOCOS / 2;
            for (int f = 0; f < q.focos; f++) {
                const QuemadaFoco *fo = &q.foco[f];
                focos += fo->alto <= 0.5f || world_quemada(w, fo->x, fo->z, NULL) < 0.9f || world_water(w, fo->x, fo->z, 0.0f, NULL) > world_height(w, fo->x, fo->z) - 0.5f;
                calor += quemada_calor(&q, fo->x, fo->z) < 0.999f;
            }
            int de[QCOSA_KINDS] = { 0 };
            cosas += q.cosas < QUEMADA_COSAS / 2;
            for (int c = 0; c < q.cosas; c++) {
                const QuemadaCosa *co = &q.cosa[c];
                if (co->kind >= QCOSA_KINDS) {
                    cosas++;
                    continue;
                }
                de[co->kind]++;
                cosas += hypotf(co->x - q.x, co->z - q.z) < QUEMADA_FUERTE || quemada_grieta(&q, co->x, co->z) < 1.0f;
                cosas += world_quemada(w, co->x, co->z, NULL) < 0.5f || world_water(w, co->x, co->z, 0.0f, NULL) > world_height(w, co->x, co->z) - 0.5f;
                if (co->kind == QCOSA_LANZA) lanzas += co->inclina < 0.05f || co->inclina > 1.1f;
                // Lo que quema esta sobre las grietas y los focos: lejos de todos, nada.
                bool lejos_de_todo = quemada_grieta(&q, co->x, co->z) > 1.0f;
                for (int f = 0; f < q.focos && lejos_de_todo; f++) lejos_de_todo = hypotf(co->x - q.foco[f].x, co->z - q.foco[f].z) > 2.5f + 0.25f * q.foco[f].alto;
                if (lejos_de_todo) calor += quemada_calor(&q, co->x, co->z) > 0.0f;
            }
            for (int kd = 0; kd < QCOSA_KINDS; kd++) cosas += de[kd] == 0; // de todo un poco
            brutos += q.brutos < 2 || q.brutos > QUEMADA_BRUTOS;
            for (int b = 0; b < q.brutos; b++) {
                brutos += q.bruto_modelo[b] >= QUEMADA_BRUTO_MODELOS || world_quemada(w, q.bruto_x[b], q.bruto_z[b], NULL) < 0.9f;
                for (int o = 0; o < b; o++) brutos += q.bruto_modelo[o] == q.bruto_modelo[b];
            }
            CHECK(quemada_armar(w, k, &otra)); // la misma mancha, otra vez
            distintas += memcmp(&q, &otra, sizeof(q)) != 0;
        }
        manchas += here, pocas += here < 4;
    }
    for (int rg = 0; rg < REGION_COUNT; rg++) CHECK(per[rg] >= 5); // cada region, en casi todos los mundos
    static World again; // la misma semilla, las mismas manchas
    world_generate(&again, SEEDS[0]);
    int hay = 0;
    for (int k = 0; k < again.site_count; k++) hay += again.sites[k].kind == SITE_QUEMADA && again.sites[k].x == primera_x && again.sites[k].z == primera_z;
    CHECK(hay == 1 && manchas >= 6 * 4 + 3 && pocas == 0 && orden == 0 && cerca == 0 && mojadas == 0 && radios == 0);
    CHECK(suelo == 0 && redondas == 0 && rotas == 0 && grietas == 0 && focos == 0 && cosas == 0 && lanzas == 0 && brutos == 0);
    CHECK(calor == 0 && distintas == 0);
    CHECK(site_is_ruin(SITE_QUEMADA) && site_name(SITE_QUEMADA)[0] != '?');
}

// Los soldados caidos de las tierras quemadas (QCOSA_CUERPO): las mallas de la gente con casco o armadura, cada una
// en una de las posturas quietas de los clips del cuerpo comun. Muchos por mancha y de todas las mallas y posturas.
static void test_quemadas_cuerpos(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    static Quemada q;
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (text) {
        inventory_parse(&inv, text);
        for (int k = 0; k < QUEMADA_SOLDADOS; k++) {
            const InvItem *it = inventory_find(&inv, quemada_soldado_id(k));
            CHECK(it != NULL && !strcmp(it->category, "personaje"));
            for (int o = 0; o < k; o++) CHECK(strcmp(quemada_soldado_id(k), quemada_soldado_id(o)) != 0);
        }
        inventory_free(&inv);
        free(text);
    }
    CHECK(!strcmp(quemada_soldado_id(-1), quemada_soldado_id(0)) && !strcmp(quemada_soldado_id(QUEMADA_SOLDADOS), quemada_soldado_id(0)));
    for (int k = 0; k < QUEMADA_POSTURAS; k++) {
        const QuemadaPostura *p = quemada_postura(k);
        CHECK(p && p->clip[0] && p->tiempo > 0.0f && p->tiempo <= 4.5f && p->sube >= 0.0f && p->sube < 0.2f);
        if (k > 0) CHECK(strcmp(p->clip, quemada_postura(k - 1)->clip) != 0 || p->tiempo != quemada_postura(k - 1)->tiempo);
    }
    CHECK(!strcmp(quemada_postura(-1)->clip, quemada_postura(0)->clip) && !strcmp(quemada_postura(QUEMADA_POSTURAS)->clip, quemada_postura(0)->clip));
    int usados[QUEMADA_SOLDADOS] = { 0 }, posturas[QUEMADA_POSTURAS] = { 0 };
    int manchas = 0, cuerpos = 0, caidos = 0, malos = 0;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        for (int k = 0; k < w->site_count; k++) {
            if (!quemada_armar(w, k, &q)) continue;
            manchas++;
            for (int c = 0; c < q.cosas; c++) {
                const QuemadaCosa *co = &q.cosa[c];
                if (co->kind == QCOSA_CUERPO) {
                    cuerpos++;
                    if (co->variante >= QUEMADA_SOLDADOS || co->pose >= QUEMADA_POSTURAS) malos++;
                    else usados[co->variante]++, posturas[co->pose]++;
                } else if (co->kind == QCOSA_CAIDO_ESPALDAS || co->kind == QCOSA_CAIDO_BOCA_ABAJO) caidos++;
            }
        }
    }
    int ns = 0, np = 0;
    for (int k = 0; k < QUEMADA_SOLDADOS; k++) ns += usados[k] > 0;
    for (int k = 0; k < QUEMADA_POSTURAS; k++) np += posturas[k] > 0;
    CHECK(manchas >= 6 * 4 + 3 && malos == 0 && ns == QUEMADA_SOLDADOS && np == QUEMADA_POSTURAS);
    CHECK(cuerpos >= manchas * 60 && caidos >= manchas * 25); // densos: decenas de soldados y de caidos por mancha
}

// La quemadura de las brasas (quemada_quema): lejos o en el borde del calor, nada; sobre una grieta o en un foco, el daño
// (de a poco en su borde); y el jugador nunca muere: si la quemadura lo dejaria con menos de QUEMADA_DESMAYO de su vida (o
// ya perdio mucha sangre), se desmaya. Quemadura tras quemadura, nunca baja de ahi.
static void test_quemadas_quema(void) {
    float dmg = -1.0f;
    CHECK(quemada_quema(0.0f, 100.0f, 100.0f, 1.0f, &dmg) == QUEMA_NADA && dmg == 0.0f);
    CHECK(quemada_quema(QUEMADA_CALOR_MIN, 100.0f, 100.0f, 1.0f, &dmg) == QUEMA_NADA);
    CHECK(quemada_quema(1.0f, 100.0f, 100.0f, 1.0f, &dmg) == QUEMA_DANO && fabsf(dmg - QUEMADA_DMG) < 1e-4f);
    float medio;
    CHECK(quemada_quema(0.6f, 100.0f, 100.0f, 1.0f, &medio) == QUEMA_DANO && medio > 0.0f && medio < QUEMADA_DMG);
    CHECK(quemada_quema(3.0f, 100.0f, 100.0f, 1.0f, &dmg) == QUEMA_DANO && fabsf(dmg - QUEMADA_DMG) < 1e-4f); // no pasa del maximo
    CHECK(quemada_quema(1.0f, 34.0f, 100.0f, 1.0f, &dmg) == QUEMA_DESMAYO);
    CHECK(quemada_quema(1.0f, 90.0f, 100.0f, QUEMADA_SANGRE_MIN - 0.05f, &dmg) == QUEMA_DESMAYO);
    float hp = 100.0f, minimo = hp;
    int desmayos = 0;
    for (int k = 0; k < 400; k++) { // de pie en la lava: quemadura tras quemadura
        QuemaEfecto ef = quemada_quema(1.0f, hp, 100.0f, 1.0f, &dmg);
        if (ef == QUEMA_DESMAYO) desmayos++, hp = 100.0f; // despierta afuera (y se cura de a poco: aca, de golpe)
        else if (ef == QUEMA_DANO) hp -= dmg;
        minimo = fminf(minimo, hp);
    }
    CHECK(desmayos > 0 && minimo >= QUEMADA_DESMAYO * 100.0f);
}

// Una tierra quemada de prueba para la fauna (FaunaCtx.burnt y carrion): un disco de 60 m en el origen, que pasa de
// quemado a sano en 10 m, con dos caidos adentro.
static float fauna_burnt_test(void *ud, float x, float z) {
    (void)ud;
    float k = (60.0f - sqrtf(x * x + z * z)) / 10.0f;
    return k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k;
}
static bool fauna_carrion_test(void *ud, float x, float z, float range, float *cx, float *cz) {
    (void)ud;
    static const float C[2][2] = { { 12.0f, 3.0f }, { -20.0f, 8.0f } };
    float best = range;
    bool hay = false;
    for (int k = 0; k < 2; k++) {
        float d = hypotf(C[k][0] - x, C[k][1] - z);
        if (d < best) best = d, *cx = C[k][0], *cz = C[k][1], hay = true;
    }
    return hay;
}

// Los animales y las tierras quemadas (src/sim/animals.h, FaunaCtx.burnt y carrion): el que esta adentro sale y no vuelve
// a entrar; el que vive al lado no entra; el carroñero con hambre va a un caido y come (y se le pasa el hambre); sin
// hambre, no va. Los que comen de los muertos: el lobo, el perro salvaje, la hiena y el coyote; el ciervo, no.
static void test_quemadas_fauna(void) {
    Rng r;
    rng_seed(&r, 1206);
    CHECK(species_carrion(SPECIES_WOLF) && species_carrion(SPECIES_DOG) && species_carrion(SPECIES_HYENA) && species_carrion(SPECIES_COYOTE));
    CHECK(!species_carrion(SPECIES_DEER) && !species_carrion(SPECIES_HORSE) && !species_carrion(SPECIES_TIGER));
    FaunaHuman lejos = { 900.0f, 900.0f, false, false, false, false, false };
    FaunaCtx c = { &lejos, 1, 900.0f, 900.0f, false, 0, 0, false, NULL, NULL, true, false, NULL, fauna_burnt_test, fauna_carrion_test, NULL, 0, false, NULL };
    // Un ciervo adentro (y su querencia tambien): sale, y despues no vuelve a entrar.
    Animal deer;
    animal_init(&deer, SPECIES_DEER, 5.0f, 0.0f);
    deer.home_x = 5.0f, deer.home_z = 0.0f;
    int salio = -1, volvio = 0;
    for (int i = 0; i < 3000; i++) {
        fauna_update(&deer, 1, &c, &r, 0.1f, NULL);
        float b = fauna_burnt_test(NULL, deer.x, deer.z);
        if (salio < 0 && b <= FAUNA_BURNT_AVOID) salio = i;
        else if (salio >= 0 && b > 0.5f) volvio++;
    }
    CHECK(salio >= 0 && salio < 1500 && volvio == 0);
    // Uno que vive al lado (su querencia a 66 m del medio): ronda, pero no entra.
    Animal vecino;
    animal_init(&vecino, SPECIES_DEER, 66.0f, 0.0f);
    int adentro = 0;
    for (int i = 0; i < 3000; i++) {
        fauna_update(&vecino, 1, &c, &r, 0.1f, NULL);
        adentro += fauna_burnt_test(NULL, vecino.x, vecino.z) > 0.5f;
    }
    CHECK(adentro == 0);
    // La hiena con hambre, afuera: entra, llega a un caido y come; se le pasa el hambre.
    Animal hyena;
    animal_init(&hyena, SPECIES_HYENA, 90.0f, 0.0f);
    hyena.hunger = 0.9f;
    bool comio = false;
    for (int i = 0; i < 2000 && !comio; i++) {
        fauna_update(&hyena, 1, &c, &r, 0.1f, NULL);
        comio = hyena.mode == MODE_EAT && hypotf(hyena.x - 12.0f, hyena.z - 3.0f) < 2.0f;
    }
    CHECK(comio && hyena.hunger < FAUNA_CARRION_HUNGER);
    // Sin hambre, no va.
    Animal harta;
    animal_init(&harta, SPECIES_HYENA, 90.0f, 0.0f);
    harta.hunger = 0.0f;
    float cerca = 1e9f;
    for (int i = 0; i < 300; i++) {
        fauna_update(&harta, 1, &c, &r, 0.1f, NULL);
        cerca = fminf(cerca, hypotf(harta.x - 12.0f, harta.z - 3.0f));
    }
    CHECK(cerca > 40.0f && harta.mode != MODE_EAT);
}

// Los brutos (src/sim/quemadas.h): cada uno con su modelo del inventario, sin repetir en su mancha, y donde empiezan a rondar,
// adentro de lo quemado del todo. quemada_atar no los deja salir: lo de adentro queda donde esta; lo de afuera, en el borde
// de adentro, en el camino del medio hacia alla. Y el bruto es un enemigo de mucha vida y golpes pesados que no huye.
static void test_quemadas_brutos(void) {
    static const uint32_t SEEDS[] = { 1206u, 42u, 2024u };
    static Quemada q;
    int manchas = 0, afuera = 0, repetidos = 0, quietos = 0, atados = 0, sueltos = 0, camino = 0, borde = 0;
    for (int m = 0; m < QUEMADA_BRUTO_MODELOS; m++) {
        CHECK(!strncmp(quemada_bruto_id(m), "personaje.bruto.", 16));
        for (int o = 0; o < m; o++) CHECK(strcmp(quemada_bruto_id(m), quemada_bruto_id(o)) != 0);
    }
    CHECK(!strcmp(quemada_bruto_id(-1), quemada_bruto_id(0)) && !strcmp(quemada_bruto_id(QUEMADA_BRUTO_MODELOS), quemada_bruto_id(0)));
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        for (int k = 0; k < w->site_count; k++) {
            const WorldSite *st = &w->sites[k];
            if (st->kind != SITE_QUEMADA || !quemada_armar(w, k, &q)) continue;
            manchas++;
            CHECK(q.brutos >= 2 && q.brutos <= QUEMADA_BRUTOS);
            for (int b = 0; b < q.brutos; b++) {
                afuera += world_quemada(w, q.bruto_x[b], q.bruto_z[b], NULL) < QUEMADA_BRUTO_DENTRO || q.bruto_modelo[b] >= QUEMADA_BRUTO_MODELOS;
                for (int o = 0; o < b; o++) repetidos += q.bruto_modelo[o] == q.bruto_modelo[b];
                float x = q.bruto_x[b], z = q.bruto_z[b];
                quemada_atar(w, st->x, st->z, &x, &z); // adentro: no se mueve
                quietos += x == q.bruto_x[b] && z == q.bruto_z[b];
            }
            float lejos = QUEMADA_ALCANCE(q.r) + 40.0f;
            for (int a = 0; a < 16; a++) { // hacia afuera, en todos los rumbos: al borde, de este lado
                float ca = cosf((float)a * 0.3927f), sa = sinf((float)a * 0.3927f), x = st->x + ca * lejos, z = st->z + sa * lejos;
                quemada_atar(w, st->x, st->z, &x, &z);
                float dx = x - st->x, dz = z - st->z, d = sqrtf(dx * dx + dz * dz);
                atados += world_quemada(w, x, z, NULL) >= QUEMADA_BRUTO_DENTRO;
                sueltos++;
                camino += d > 1.0f && fabsf(dx * sa - dz * ca) < 0.01f * d && dx * ca + dz * sa > 0.0f;
                borde += d > q.r * (1.0f - QUEMADA_TORCIDO) - QUEMADA_BORDE - 1.0f && d < QUEMADA_ALCANCE(q.r);
            }
        }
    }
    CHECK(manchas >= 12 && afuera == 0 && repetidos == 0 && quietos > 0);
    CHECK(sueltos == manchas * 16 && atados == sueltos && camino == sueltos && borde == sueltos);
    const EnemyDef *d = enemy_def(ENEMY_BRUTE), *bandido = enemy_def(ENEMY_BANDIT);
    CHECK(!d->beast && !d->ranged && !d->weapon && !d->shield && d->flee_at == 0.0f && !d->mounted);
    CHECK(d->hp >= 3.0f * bandido->hp && d->damage > bandido->damage && d->cooldown > bandido->cooldown && d->speed < bandido->speed);
    CHECK(d->reach > bandido->reach && !strncmp(d->model, "personaje.bruto.", 16));
}

// Las ruinas de las tierras quemadas (src/sim/quemadas.h): cada modulo, con su fila del inventario y lo que choca dentro de
// sus medidas; en cada mancha, afuera del recinto del medio, sin pisarse, ni sobre las grietas, ni donde empieza a rondar
// un bruto, y sin nada tirado debajo; la puerta de la muralla de afuera en casi todas. Lo que choca (quemada_choques): en el
// medio de cada caja de una ruina no se puede estar, ni en el tronco de un arbol muerto; en el recinto del medio, nada.
static void test_quemadas_ruinas(void) {
    static const uint32_t SEEDS[] = { 1206u, 42u, 2024u };
    static Quemada q;
    static QuemadaChoques ch;
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    for (int k = 0; k < QRUINA_KINDS + QUEMADA_ARBOLES; k++) {
        const QuemadaForma *f = k < QRUINA_KINDS ? quemada_ruina_forma(k) : quemada_arbol_forma(k - QRUINA_KINDS);
        const InvItem *it = inventory_find(&inv, f->id);
        CHECK(it != NULL && f->radio > 0.0f && f->cajas >= 0 && f->cajas <= 2);
        if (!it) continue;
        CHECK(f->radio <= 0.5f * hypotf(it->l, it->w) + 0.05f); // lo que ocupa, dentro de su caja del inventario
        for (int c = 0; c < f->cajas; c++) {
            const QuemadaCaja *b = &f->caja[c];
            CHECK(b->hx > 0.3f && b->hz > 0.3f && fabsf(b->cx) + b->hx <= 0.5f * it->l + 0.05f && fabsf(b->cz) + b->hz <= 0.5f * it->w + 0.05f);
        }
        bool campo = k >= QRUINA_CAMPO_LANZAS && k < QRUINA_KINDS;
        CHECK(campo ? (f->cajas == 0 && f->hundir > 0.0f && f->hundir < it->h) : (f->cajas > 0 && f->hundir == 0.0f));
    }
    CHECK(quemada_ruina_forma(QRUINA_PORTAL)->cajas == 2); // la puerta: sus dos torres, con el paso en el medio
    int manchas = 0, portales = 0, pocas = 0, adentro = 0, pisadas = 0, grietas = 0, brutos = 0, debajo = 0, chocan = 0, cajas = 0, libres = 0;
    int troncos = 0, arboles = 0;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        for (int s = 0; s < w->site_count; s++) {
            if (!quemada_armar(w, s, &q)) continue;
            manchas++;
            int puertas = 0;
            for (int k = 0; k < q.ruinas; k++) {
                const QuemadaRuina *r = &q.ruina[k];
                const QuemadaForma *f = quemada_ruina_forma(r->kind);
                puertas += r->kind == QRUINA_PORTAL;
                adentro += hypotf(r->x - q.x, r->z - q.z) < QUEMADA_LIBRE + f->radio;
                grietas += quemada_grieta(&q, r->x, r->z) < f->radio;
                for (int o = 0; o < k; o++)
                    pisadas += hypotf(q.ruina[o].x - r->x, q.ruina[o].z - r->z) < f->radio + quemada_ruina_forma(q.ruina[o].kind)->radio;
                for (int b = 0; b < q.brutos; b++) brutos += hypotf(q.bruto_x[b] - r->x, q.bruto_z[b] - r->z) < f->radio;
                for (int c = 0; c < q.cosas; c++) debajo += hypotf(q.cosa[c].x - r->x, q.cosa[c].z - r->z) < f->radio;
            }
            portales += puertas > 0;
            pocas += q.ruinas < 40;
            quemada_choques(&q, &ch);
            SweepShape sh[64];
            for (int k = 0; k < q.ruinas; k++) { // en el medio de cada caja, se choca
                const QuemadaRuina *r = &q.ruina[k];
                const QuemadaForma *f = quemada_ruina_forma(r->kind);
                float ux = cosf(r->yaw), uz = -sinf(r->yaw);
                for (int c = 0; c < f->cajas; c++) {
                    float x = r->x + ux * f->caja[c].cx - uz * f->caja[c].cz, z = r->z + uz * f->caja[c].cx + ux * f->caja[c].cz, depth, nx, nz;
                    int n = quemada_obstaculos(&ch, x, z, 1.0f, sh, 64);
                    bool toca = false;
                    for (int o = 0; o < n && !toca; o++) toca = sweep_overlap(&sh[o], x, z, 0.35f, &depth, &nx, &nz);
                    cajas++, chocan += toca;
                }
            }
            for (int c = 0; c < q.cosas; c++) arboles += q.cosa[c].kind == QCOSA_ARBOL;
            troncos += ch.troncos;
            libres += quemada_obstaculos(&ch, q.x, q.z, 20.0f, sh, 64) == 0; // el recinto del medio: lo suyo es de la muralla
        }
    }
    CHECK(manchas >= 12 && portales >= manchas - 1 && pocas == 0);
    CHECK(adentro == 0 && pisadas == 0 && grietas == 0 && brutos == 0 && debajo == 0);
    CHECK(cajas > manchas * 6 && chocan == cajas && libres == manchas && troncos == arboles && troncos > 0);
    inventory_free(&inv);
    free(text);
}

// El borde de las tierras quemadas, a manchones (world_quemada, como en las vistas del usuario): en la franja, a lo largo de
// cada rumbo, lo negro va y viene (un borde liso cambiaria una sola vez); lo negro vuelve despues de un hueco (las lenguas
// y las manchas sueltas de afuera) y hay islas sin quemar cerca de lo quemado del todo; lo chamuscado (de 0 a QUEMADA_SECO)
// rodea lo negro. Pasado su alcance, nada.
static void test_quemadas_borde(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    int manchas = 0, lisas = 0, sin_sueltas = 0, con_islas = 0, sin_secas = 0, raras = 0, afuera = 0;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        for (int k = 0; k < w->site_count; k++) {
            const WorldSite *st = &w->sites[k];
            if (st->kind != SITE_QUEMADA) continue;
            manchas++;
            float r = quemada_radio(w, k), lejos = QUEMADA_ALCANCE(r), adentro = r * (1.0f - QUEMADA_TORCIDO) - QUEMADA_BORDE;
            int cambios = 0, sueltas = 0, islas = 0, secas = 0, negras = 0, muestras = 0;
            for (int a = 0; a < 48; a++) {
                float ca = cosf((float)a * 0.1309f), sa = sinf((float)a * 0.1309f);
                bool era = true, salio = false, volvio = false;
                for (float d = adentro; d <= lejos; d += 2.0f) {
                    float v = world_quemada(w, st->x + ca * d, st->z + sa * d, NULL);
                    bool negro = v > 0.7f;
                    if (negro != era) cambios++, era = negro;
                    if (v < 0.3f) salio = true;
                    volvio = volvio || (salio && negro); // lo negro, otra vez, mas afuera de un hueco
                    islas += (d - adentro) / (lejos - adentro) < 0.45f && v < 0.05f;
                    secas += v > 0.05f && v < QUEMADA_SECO;
                    negras += negro, muestras++;
                }
                sueltas += volvio;
                for (float d = lejos + 0.5f; d < lejos + 30.0f; d += 3.0f) afuera += world_quemada(w, st->x + ca * d, st->z + sa * d, NULL) > 0.0f;
            }
            lisas += cambios < 48 * 3 / 2; // menos de uno y medio por rumbo
            sin_sueltas += sueltas < 2;
            con_islas += islas > 0;
            sin_secas += secas * 100 < muestras * 15; // lo chamuscado, al menos el 15 % de la franja
            raras += negras * 100 < muestras * 30 || negras * 100 > muestras * 75;
        }
    }
    CHECK(manchas >= 6 * 4 + 3);
    CHECK(lisas == 0 && sin_sueltas == 0 && con_islas * 3 >= manchas * 2 && sin_secas == 0 && raras == 0 && afuera == 0);
}

// Los arboles de las tierras quemadas: los del terreno (quemada_arbol_terreno), vivos lejos, secos en lo chamuscado,
// carbonizados en el filo de lo negro y ninguno en lo quemado del todo; ahi solo estan los retorcidos de la mancha
// (QCOSA_ARBOL), tantos como lo boscosa que es su region, separados, cada uno con su tronco que choca.
static void test_quemadas_arboles(void) {
    CHECK(quemada_arbol_terreno(0.0f, 0.5f) == QARBOL_VIVO && quemada_arbol_terreno(0.04f, 0.0f) == QARBOL_VIVO);
    CHECK(quemada_arbol_terreno(0.2f, 0.0f) == QARBOL_SECO && quemada_arbol_terreno(0.2f, 1.0f) == QARBOL_VIVO);
    CHECK(quemada_arbol_terreno(0.31f, 0.99f) == QARBOL_SECO && quemada_arbol_terreno(QUEMADA_SECO, 0.99f) == QARBOL_SECO);
    CHECK(quemada_arbol_terreno(0.5f, 0.0f) == QARBOL_CARBON && quemada_arbol_terreno(0.5f, 1.0f) == QARBOL_CARBON);
    CHECK(quemada_arbol_terreno(QUEMADA_SIN_ARBOLES, 0.5f) == QARBOL_NINGUNO && quemada_arbol_terreno(1.0f, 0.0f) == QARBOL_NINGUNO);
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    static Quemada q;
    static QuemadaChoques ch;
    int manchas = 0, pocos = 0, afuera = 0, juntos = 0, troncos = 0, sueltos = 0, por[REGION_COUNT] = { 0 }, de[REGION_COUNT] = { 0 };
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        for (int k = 0; k < w->site_count; k++) {
            if (!quemada_armar(w, k, &q)) continue;
            manchas++;
            int arboles = 0;
            for (int c = 0; c < q.cosas; c++) {
                const QuemadaCosa *a = &q.cosa[c];
                if (a->kind != QCOSA_ARBOL) continue;
                arboles++;
                afuera += quemada_arbol_terreno(world_quemada(w, a->x, a->z, NULL), 0.0f) != QARBOL_NINGUNO; // donde no crecen los otros
                for (int o = 0; o < c; o++) juntos += q.cosa[o].kind == QCOSA_ARBOL && hypotf(q.cosa[o].x - a->x, q.cosa[o].z - a->z) < QUEMADA_ARBOL_SEPARA - 0.01f;
            }
            quemada_choques(&q, &ch);
            troncos += ch.troncos != arboles;
            pocos += arboles < 20;
            por[q.region] += arboles, de[q.region]++;
            // En lo quemado del todo, ningun arbol del terreno (se mira a lo largo de unos rumbos).
            for (int a = 0; a < 16; a++)
                for (float d = 30.0f; d < QUEMADA_ALCANCE(q.r); d += 9.0f) {
                    float x = q.x + cosf((float)a * 0.3927f) * d, z = q.z + sinf((float)a * 0.3927f) * d, v = world_quemada(w, x, z, NULL);
                    if (v >= QUEMADA_SIN_ARBOLES) sueltos += quemada_arbol_terreno(v, (float)(a % 4) / 4.0f) != QARBOL_NINGUNO;
                    else if (v > 0.3f) sueltos += quemada_arbol_terreno(v, 0.99f) == QARBOL_VIVO; // en lo chamuscado, ninguno vivo
                }
        }
    }
    CHECK(manchas >= 6 * 4 + 3 && pocos == 0 && afuera == 0 && juntos == 0 && troncos == 0 && sueltos == 0);
    // El bosque, el mas lleno; la estepa y el desierto, los mas pelados (de media).
    CHECK(de[REGION_FOREST] > 0 && de[REGION_STEPPE] > 0 && de[REGION_DESERT] > 0);
    CHECK(por[REGION_FOREST] * de[REGION_STEPPE] > 2 * por[REGION_STEPPE] * de[REGION_FOREST]);
    CHECK(por[REGION_FOREST] * de[REGION_DESERT] > 2 * por[REGION_DESERT] * de[REGION_FOREST]);
}

// El pasto de las tierras quemadas (flora_cell): en lo chamuscado, seco (FloraTuft.arid, como lo de la transicion al
// desierto) y sin carbonizar; en lo negro, ralo y carbonizado (FloraTuft.quemada); donde arde del todo, nada; y ni flores
// ni helechos desde lo chamuscado del todo. Afuera, como siempre.
static void test_quemadas_pasto(void) {
    const World *w = world_for_seed(1206u);
    FloraTuft t[FLORA_PER_CELL];
    int secas = 0, negras = 0, sanas = 0, verdes = 0, sin_carbon = 0, carbon_de_mas = 0, enteras = 0, flores = 0;
    for (int k = 0; k < w->site_count; k++) {
        const WorldSite *st = &w->sites[k];
        if (st->kind != SITE_QUEMADA) continue;
        float lejos = QUEMADA_ALCANCE(quemada_radio(w, k)) + 20.0f;
        for (int a = 0; a < 24; a++)
            for (float d = 40.0f; d < lejos; d += 3.0f) {
                float x = st->x + cosf((float)a * 0.2618f) * d, z = st->z + sinf((float)a * 0.2618f) * d;
                int gx = (int)floorf(x / FLORA_CELL), gz = (int)floorf(z / FLORA_CELL);
                float v = world_quemada(w, ((float)gx + 0.5f) * FLORA_CELL, ((float)gz + 0.5f) * FLORA_CELL, NULL);
                int n = flora_cell(w, w->seed, gx, gz, t);
                if (v > 0.97f) {
                    enteras += n > 0;
                    continue;
                }
                for (int i = 0; i < n; i++) {
                    float seco = fminf(v / QUEMADA_SECO, 1.0f);
                    flores += v >= QUEMADA_SECO && (t[i].kind == FLORA_FLOWER || t[i].kind == FLORA_FERN);
                    if (t[i].kind == FLORA_REED) continue; // los juncos de la orilla, con su color (no pasan por lo seco)
                    verdes += (float)t[i].arid + 1.0f < seco * 255.0f; // lo chamuscado, seco
                    if (v <= 0.0f) sanas++;
                    else if (v <= QUEMADA_SECO) secas++, carbon_de_mas += t[i].quemada != 0;
                    else negras++, sin_carbon += v > QUEMADA_SECO + 0.05f && t[i].quemada == 0;
                }
            }
    }
    CHECK(secas > 200 && negras > 20 && sanas > 200);
    CHECK(verdes == 0 && sin_carbon == 0 && carbon_de_mas == 0 && enteras == 0 && flores == 0);
}

// Los senderos de las tierras quemadas (quemada_sendero): el camino cruza cada mancha por el medio de la puerta de la
// muralla de afuera, de la fortaleza a pasado su alcance; los otros van de la fortaleza al pueblo y al torreon. Ninguno
// pisa una ruina (salvo el camino, la puerta) y el terreno los guarda (quemada_choques). Y los pedregales (quemada_pedregal):
// manchones de roca en lo negro, nada afuera de el.
static void test_quemadas_senderos(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    static Quemada q;
    static QuemadaChoques ch;
    int manchas = 0, pocos = 0, por_la_puerta = 0, puertas = 0, cortos = 0, pisan = 0, guardados = 0, raros = 0;
    int pedregal = 0, negro = 0, pedregal_fuera = 0;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        for (int k = 0; k < w->site_count; k++) {
            if (!quemada_armar(w, k, &q)) continue;
            manchas++;
            pocos += q.senderos < 2;
            const QuemadaSendero *camino = &q.sendero[0];
            raros += camino->ancho != QUEMADA_CAMINO_ANCHO || camino->puntos < 3;
            for (int s = 1; s < q.senderos; s++) raros += q.sendero[s].ancho != QUEMADA_SENDERO_ANCHO || q.sendero[s].puntos < 2;
            float d0 = hypotf(camino->x[0] - q.x, camino->z[0] - q.z), d1 = hypotf(camino->x[camino->puntos - 1] - q.x, camino->z[camino->puntos - 1] - q.z);
            cortos += fabsf(d0 - QUEMADA_FUERTE) > 0.5f || d1 < QUEMADA_ALCANCE(q.r);
            for (int r = 0; r < q.ruinas; r++) {
                const QuemadaRuina *ru = &q.ruina[r];
                if (ru->kind == QRUINA_PORTAL) {
                    puertas++;
                    por_la_puerta += quemada_sendero(camino, 1, ru->x, ru->z) < -0.5f * QUEMADA_CAMINO_ANCHO + 0.05f; // por su medio
                    continue;
                }
                pisan += quemada_sendero(q.sendero, q.senderos, ru->x, ru->z) < quemada_ruina_forma(ru->kind)->radio + 0.99f;
            }
            quemada_choques(&q, &ch);
            guardados += ch.senderos != q.senderos || memcmp(ch.sendero, q.sendero, sizeof(QuemadaSendero) * (size_t)q.senderos) != 0;
            // Los pedregales, por los rumbos.
            for (int a = 0; a < 24; a++)
                for (float d = 30.0f; d < QUEMADA_ALCANCE(q.r) + 10.0f; d += 5.0f) {
                    float x = q.x + cosf((float)a * 0.2618f) * d, z = q.z + sinf((float)a * 0.2618f) * d, v = world_quemada(w, x, z, NULL);
                    float p = quemada_pedregal(w, v, x, z);
                    if (v > 0.9f) negro++, pedregal += p > 0.5f;
                    else pedregal_fuera += v <= QUEMADA_SECO && p > 0.0f;
                }
        }
    }
    CHECK(manchas >= 6 * 4 + 3 && pocos == 0 && raros == 0 && cortos == 0 && pisan == 0 && guardados == 0);
    CHECK(puertas >= manchas - 1 && por_la_puerta == puertas);
    CHECK(pedregal * 100 > negro * 8 && pedregal * 100 < negro * 40 && pedregal_fuera == 0);
}

// El frente que arde (como en las vistas del usuario): en cada mancha, focos en el filo de lo negro, en lo quemado del todo
// pero con lo sano a unos pasos; y los troncos caidos que dejo el incendio, echados y carbonizados, en lo quemado.
static void test_quemadas_frente(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    static Quemada q;
    int manchas = 0, sin_frente = 0, troncos = 0, malos = 0;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        for (int k = 0; k < w->site_count; k++) {
            if (!quemada_armar(w, k, &q)) continue;
            manchas++;
            int filo = 0;
            for (int f = 0; f < q.focos; f++) {
                bool sano = false;
                for (int a = 0; a < 8 && !sano; a++)
                    sano = world_quemada(w, q.foco[f].x + cosf((float)a * 0.785f) * 8.5f, q.foco[f].z + sinf((float)a * 0.785f) * 8.5f, NULL) <= QUEMADA_SECO;
                filo += sano && world_quemada(w, q.foco[f].x, q.foco[f].z, NULL) >= 0.9f;
            }
            sin_frente += filo < 8;
            for (int c = 0; c < q.cosas; c++) {
                const QuemadaCosa *t = &q.cosa[c];
                if (t->kind != QCOSA_TRONCO) continue;
                troncos++;
                malos += fabsf(t->inclina - 1.5707963f) > 0.01f || t->quemado < 190 || world_quemada(w, t->x, t->z, NULL) < 0.5f;
            }
        }
    }
    CHECK(manchas >= 6 * 4 + 3 && sin_frente == 0 && troncos >= manchas * 6 && malos == 0);
}

// El nivel del mar en una ventana de la costa, cada 4 m: el mar de verdad es lo que queda bajo el nivel del mar y se
// alcanza desde afuera del borde por celdas bajo el nivel del mar (tambien de esquina a esquina). dry: los m2 de fondo
// que se alcanzan, bajo el nivel del mar y sin agua; isolated: los m2 de mar en un pozo que no se alcanza.
#define SEA_WX 175
#define SEA_WZ 225
static void sea_window(const World *w, float x0, float z0, float *dry, float *isolated) {
    static float h[SEA_WX * SEA_WZ];
    static uint8_t reach[SEA_WX * SEA_WZ], sea[SEA_WX * SEA_WZ], wet[SEA_WX * SEA_WZ];
    static int queue[SEA_WX * SEA_WZ];
    int head = 0, tail = 0;
    for (int j = 0; j < SEA_WZ; j++)
        for (int i = 0; i < SEA_WX; i++) {
            float x = x0 + ((float)i + 0.5f) * 4.0f, z = z0 + ((float)j + 0.5f) * 4.0f;
            int k = j * SEA_WX + i;
            WaterBodies b;
            world_water_bodies(w, x, z, &b);
            h[k] = world_height(w, x, z), sea[k] = b.sea_floor > -1e8f;
            wet[k] = world_water(w, x, z, 0.0f, NULL) > h[k] + 0.05f;
            reach[k] = h[k] < SEA_LEVEL && world_edge_distance(w, x, z) < 0.0f;
            if (reach[k]) queue[tail++] = k;
        }
    while (head < tail) {
        int k = queue[head++], i = k % SEA_WX, j = k / SEA_WX;
        for (int dj = -1; dj <= 1; dj++)
            for (int di = -1; di <= 1; di++) {
                int a = i + di, b = j + dj, m = b * SEA_WX + a;
                if (a >= 0 && b >= 0 && a < SEA_WX && b < SEA_WZ && !reach[m] && h[m] < SEA_LEVEL) reach[m] = 1, queue[tail++] = m;
            }
    }
    *dry = *isolated = 0.0f;
    for (int k = 0; k < SEA_WX * SEA_WZ; k++) {
        if (reach[k] && !wet[k] && h[k] < SEA_LEVEL - 0.3f) *dry += 16.0f;
        if (sea[k] && h[k] < SEA_LEVEL && !reach[k]) *isolated += 16.0f;
    }
}

// El nivel del mar (v0.17.0, docs/MUNDO.md): el mar es lo que se alcanza desde mar abierto por debajo del nivel del mar
// (World.ocean), y lo de tierra no nace bajo el nivel del mar (world_submerged).
static void test_sea_level(void) {
    // La regla: bajo el nivel del mar, aunque este seco, no es tierra; sobre el, segun el agua y su margen.
    CHECK(world_submerged(SEA_LEVEL - 0.1f, -1e9f, 0.5f) && !world_submerged(SEA_LEVEL + 0.1f, -1e9f, 0.5f));
    CHECK(world_submerged(3.0f, 2.7f, 0.5f) && !world_submerged(3.0f, 2.3f, 0.5f));
    // La junta del canal del bosque con la costa de los fiordos de la semilla 31337 (700 x 900 m): con el agua de la v0.16
    // (World.water_v16) habia una zanja seca bajo el nivel del mar abierta al mar (el fondo poblado como tierra) y mar en
    // pozos sin entrada; ahora, ni una cosa ni la otra.
    static World w;
    world_generate(&w, 31337u);
    CHECK(!w.water_v16 && !w.shore_v14);
    float dry, isolated;
    sea_window(&w, -4900.0f, -100.0f, &dry, &isolated);
    CHECK(dry < 50.0f && isolated < 50.0f);
    w.water_v16 = true;
    float dry16, isolated16;
    sea_window(&w, -4900.0f, -100.0f, &dry16, &isolated16);
    CHECK(dry16 > 2000.0f && isolated16 > 2000.0f);
    w.water_v16 = false;
    // El canal entra al mar sin escalon: a lo largo de su eje, donde ya es mar (canal_sea), su agua queda al nivel del
    // mar, tambien con la crecida de la primavera.
    int joined = 0;
    for (float th = -PI_T; th < PI_T; th += 0.0005f) {
        float e = world_canal_offset(&w, th), r = world_edge_radius(&w, th) - e, x = cosf(th) * r, z = sinf(th) * r;
        WaterBodies b;
        world_water_bodies(&w, x, z, &b);
        if (b.canal < -1e8f || b.sea_floor < -1e8f || b.canal_sea < 0.999f) continue;
        joined++;
        CHECK(b.canal <= SEA_LEVEL + 0.001f && fabsf(world_water(&w, x, z, 3.0f, NULL) - SEA_LEVEL) < 0.001f);
    }
    CHECK(joined > 0);
    // La mascara sale de la semilla: igual cada vez.
    CHECK(memcmp(w.ocean, world_for_seed(31337u)->ocean, sizeof(w.ocean)) == 0);
    // El fondo del mar (src/sim/flora.c): sobre el arrecife, pasto marino en lo bajo y algas mas hondo; mas alla, nada; y
    // en el mar, nada de tierra. A lo largo de la costa de los fiordos de la semilla 1206, de la playa al mar hondo.
    const World *v = world_for_seed(1206u);
    int grass = 0, kelp = 0, bad = 0;
    float grass_depth = 0.0f, kelp_depth = 0.0f;
    for (float th = -PI_T; th < PI_T; th += 0.004f) {
        float r0 = world_edge_radius(v, th), k[REGION_COUNT];
        world_region_weights(v, cosf(th) * (r0 - 200.0f), sinf(th) * (r0 - 200.0f), k);
        if (k[REGION_FJORD] < 0.9f) continue;
        for (float e = 140.0f; e < 260.0f; e += FLORA_CELL) {
            float x = cosf(th) * (r0 - e), z = sinf(th) * (r0 - e);
            FloraTuft t[FLORA_PER_CELL];
            int n = flora_cell(v, v->seed, (int)floorf(x / FLORA_CELL), (int)floorf(z / FLORA_CELL), t);
            for (int i = 0; i < n; i++) {
                WaterKind wk;
                float wl = world_water(v, t[i].x, t[i].z, 0.0f, &wk), depth = SEA_LEVEL - t[i].y;
                bool marine = FLORA_MARINE(t[i].kind), sea = wk == WATER_SEA && wl > t[i].y;
                if (marine != sea || (marine && (depth < 0.39f || depth > FLORA_REEF_DEPTH))) bad++;
                if (t[i].kind == FLORA_SEAGRASS) grass++, grass_depth += depth;
                if (t[i].kind == FLORA_KELP) kelp++, kelp_depth += depth;
            }
        }
    }
    CHECK(bad == 0 && grass > 200 && kelp > 200 && grass_depth / (float)grass < kelp_depth / (float)kelp);
    // Fuera del mar, nunca: ninguna region las elige en tierra. Bajo el agua, el año se les nota poco.
    float any[REGION_COUNT] = { 0.2f, 0.2f, 0.2f, 0.2f, 0.2f };
    for (int i = 0; i < 1000; i++) {
        int kind = flora_pick(any, (float)(i % 3) * 0.5f, ((float)i + 0.5f) / 1000.0f);
        CHECK(kind < 0 || !FLORA_MARINE(kind));
    }
    CHECK(flora_height(FLORA_KELP, 0.85f, 0.0f, 0.0f) >= 0.65f * flora_height(FLORA_KELP, 0.3f, 1.0f, 0.0f));
    CHECK(flora_height(FLORA_SEAGRASS, 0.3f, 1.0f, 0.0f) > 0.4f && flora_height(FLORA_KELP, 0.3f, 1.0f, 0.0f) > 2.0f);
}

// Las transiciones (v0.17.0, docs/MUNDO.md): hacia el desierto, nada fresco lejos del agua; hacia el bosque, en manchas.
static void test_transitions(void) {
    // Lo seco: nada en la estepa o el bosque puros; entero desde que el desierto pesa 0,15; junto al agua, nada.
    float k[REGION_COUNT] = { 0.8f, 0.2f, 0.0f, 0.0f, 0.0f };
    CHECK(flora_arid(k, 0.0f) == 0.0f);
    k[REGION_FOREST] = 0.0f, k[REGION_DESERT] = 0.2f;
    CHECK(flora_arid(k, 0.0f) == 1.0f && flora_arid(k, 1.0f) == 0.0f);
    CHECK(flora_density(FLORA_FLOWER, k, 0.0f) == 0.0f && flora_density(FLORA_FERN, k, 0.0f) == 0.0f && flora_density(FLORA_GRASS, k, 0.0f) > 0.0f);
    CHECK(flora_density(FLORA_FLOWER, k, 1.0f) > 0.0f); // junto al agua, las flores vuelven
    // Los arboles: donde todo es seco, ninguno verde, y hay secos y muertos; donde no, todos de la estacion.
    int dry = 0, dead = 0, green = 0;
    for (int i = 0; i < 1000; i++) {
        float r = ((float)i + 0.5f) / 1000.0f;
        TreeSeason s = flora_tree_state(1.0f, r);
        dry += s == TREES_DRY, dead += s == TREES_DEAD, green += s == TREES_SUMMER;
        CHECK(flora_tree_state(0.0f, r) == TREES_SUMMER);
    }
    CHECK(green == 0 && dry > 300 && dead > 300);
    // En el mundo: la frontera del bosque con el desierto de la semilla 1206 (r 2800 m), donde el desierto pesa algo: sus
    // matas, secas, sin flores ni helechos (salvo junto al agua, con lo seco en 0).
    const World *w = world_for_seed(1206u);
    int tufts = 0, fresh = 0, arid = 0;
    for (float th = -2.2f; th < -1.0f; th += 0.002f) {
        float x = cosf(th) * 2800.0f, z = sinf(th) * 2800.0f, kk[REGION_COUNT];
        world_region_weights_soft(w, x, z, kk);
        if (kk[REGION_DESERT] < 0.2f || kk[REGION_DESERT] > 0.6f) continue;
        FloraTuft t[FLORA_PER_CELL];
        int n = flora_cell(w, w->seed, (int)floorf(x / FLORA_CELL), (int)floorf(z / FLORA_CELL), t);
        for (int i = 0; i < n; i++, tufts++) {
            arid += t[i].arid == 255;
            fresh += (t[i].kind == FLORA_FLOWER || t[i].kind == FLORA_FERN) && t[i].arid > 0;
        }
    }
    CHECK(tufts > 20 && fresh == 0 && arid > tufts / 2);
    // Hacia el bosque, en manchas: en el medio de la franja, la estepa pesa casi todo en unas partes y casi nada en
    // otras (antes, la mitad en todas); adentro de la estepa, nada cambia.
    float ex, ez;
    world_edge_point(w, REGION_FOREST, 600.0f, &ex, &ez);
    float th0 = atan2f(ez, ex), mid = 0.0f;
    for (float r = 800.0f; r < 4000.0f && mid == 0.0f; r += 10.0f) {
        float kk[REGION_COUNT];
        world_region_weights_soft(w, cosf(th0) * r, sinf(th0) * r, kk);
        if (kk[REGION_STEPPE] < 0.5f) mid = r;
    }
    int steppe = 0, forest = 0, between = 0;
    for (float a = -0.25f; a <= 0.25f; a += 0.001f) {
        float kk[REGION_COUNT];
        world_region_weights_soft(w, cosf(th0 + a) * mid, sinf(th0 + a) * mid, kk);
        steppe += kk[REGION_STEPPE] > 0.85f, forest += kk[REGION_STEPPE] < 0.15f, between += kk[REGION_STEPPE] >= 0.15f && kk[REGION_STEPPE] <= 0.85f;
    }
    CHECK(mid > 0.0f && steppe > 40 && forest > 40);
    float kc[REGION_COUNT];
    world_region_weights_soft(w, cosf(th0) * 600.0f, sinf(th0) * 600.0f, kc);
    CHECK(kc[REGION_STEPPE] > 0.999f);
}

static void test_world_dry(void) {
    // La linea de nieve del verano de world.h es la de src/sim/climate.c (la mas alta del año).
    float top = -1e9f;
    for (int d = 0; d < DAYS_PER_YEAR * 4; d++) top = fmaxf(top, climate_at(((float)d + 0.5f) * GAME_SECONDS_PER_DAY * 0.25f, 1u).snowline);
    CHECK(top <= WORLD_SNOWLINE_MAX + 0.01f && top >= WORLD_SNOWLINE_MAX - 0.5f);
    CHECK(WORLD_FOOT_CAPITAL >= CITY_WALL_R + 4.0f && WORLD_FOOT_VILLAGE >= 17.0f + 5.0f); // la muralla y sus torres; el anillo de casas
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    int wet = 0, snowy = 0, lots_wet = 0, things = 0;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        float snow = w->camp_height + WORLD_SNOW_FREE;
        CHECK(w->settlement_count == REGION_COUNT * 4 && w->tribe_count >= 15 && w->site_count >= 40); // no se pierde nada
        for (int k = 0; k < w->settlement_count; k++) {
            const Settlement *s = &w->settlements[k];
            float r = s->kind == SETTLE_CAPITAL ? WORLD_FOOT_CAPITAL : WORLD_FOOT_VILLAGE;
            wet += test_wet_circle(w, s->x, s->z, r, false);
            snowy += world_height(w, s->x, s->z) > snow;
            CityLot lots[CITY_LOTS_MAX];
            int n = city_layout(w, k, NULL, lots, CITY_LOTS_MAX);
            for (int l = 0; l < n; l++) // las casas, el palacio, los talleres, los campos y los corrales
                lots_wet += world_water(w, lots[l].x, lots[l].z, 0.0f, NULL) > world_height(w, lots[l].x, lots[l].z) - 0.05f;
            things++;
        }
        for (int k = 0; k < w->tribe_count; k++) {
            wet += test_wet_circle(w, w->tribes[k].x, w->tribes[k].z, WORLD_FOOT_TRIBE, false);
            snowy += world_height(w, w->tribes[k].x, w->tribes[k].z) > snow;
            things++;
        }
        for (int k = 0; k < w->site_count; k++, things++) {
            float foot = w->sites[k].kind == SITE_ANCIENT_TOWN ? WORLD_FOOT_TOWN : WORLD_FOOT_SITE;
            wet += test_wet_circle(w, w->sites[k].x, w->sites[k].z, foot, w->sites[k].kind == SITE_HARBOR);
        }
        for (int k = 0; k < w->den_count; k++, things++) wet += test_wet_circle(w, w->dens[k].x, w->dens[k].z, WORLD_FOOT_DEN, false);
    }
    CHECK(things > 700 && wet == 0 && snowy == 0 && lots_wet == 0);
    // La huella en seco: un punto en medio de un lago no lo esta; uno lejos de toda el agua, si.
    const World *w = world_for_seed(1206u);
    CHECK(!world_footprint_dry(w, w->lakes[0].x, w->lakes[0].z, 1.0f, false));
    CHECK(world_footprint_dry(w, w->settlements[0].x, w->settlements[0].z, WORLD_FOOT_CAPITAL, false));
}

// B1 a B3 (las cuevas, docs/PLAN_TACTICO_Y_CUEVAS.md): la planta de la hoja, el suelo que se pisa, la
// bajada sin vuelta, siempre una salida, lo de adentro segun el tipo, el botin y los prisioneros.
// La huella de los objetos de las cuevas (tipo, sala, prisionero, encendida y huevos, en orden): la de la v0.13. Los
// objetos se guardan por su numero (GameActions.cave_done), asi que la planta nueva no los cambia.
static uint32_t cave_objects_print(const World *w) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < w->cave_count; i++) {
        const Cave *c = &w->caves[i];
        h = (h ^ (uint32_t)c->object_count) * 16777619u;
        h = (h ^ (uint32_t)c->kind) * 16777619u;
        h = (h ^ (uint32_t)c->room_count) * 16777619u;
        for (int o = 0; o < c->object_count; o++) {
            const CaveObject *ob = &c->objects[o];
            uint32_t v = ob->kind | (uint32_t)ob->room << 8 | (uint32_t)ob->prisoner << 16 | (ob->lit ? 1u : 0u) << 24;
            if (ob->kind == COBJ_EGGS) v ^= (uint32_t)(int)ob->size << 28;
            h = (h ^ v) * 16777619u;
        }
    }
    return h;
}

// Las cuevas grandes (v0.14.0, docs/PLAN_CUEVAS_GRANDES.md), en el mundo de la ultima semilla de test_caves.
// ---------------------------------------------------------------------------------------- los .vox
static void put32(uint8_t *p, int32_t v) {
    uint32_t u = (uint32_t)v;
    p[0] = (uint8_t)u, p[1] = (uint8_t)(u >> 8), p[2] = (uint8_t)(u >> 16), p[3] = (uint8_t)(u >> 24);
}

// Un .vox chico a mano: 2 (x) x 3 (y, fondo) x 4 (z, alto), una celda en (0, 0, 0) con el color 9, sin paleta.
static size_t tiny_vox(uint8_t f[64]) {
    memcpy(f, "VOX ", 4), put32(f + 4, 150);
    memcpy(f + 8, "MAIN", 4), put32(f + 12, 0), put32(f + 16, 44);
    memcpy(f + 20, "SIZE", 4), put32(f + 24, 12), put32(f + 28, 0), put32(f + 32, 2), put32(f + 36, 3), put32(f + 40, 4);
    memcpy(f + 44, "XYZI", 4), put32(f + 48, 8), put32(f + 52, 0), put32(f + 56, 1);
    f[60] = 0, f[61] = 0, f[62] = 0, f[63] = 9;
    return 64;
}

static void test_voxfile(void) {
    // Ida y vuelta: lo que se escribe se lee igual, la rejilla y la paleta.
    VoxGrid g, r;
    uint8_t pal[256][4], pal2[256][4];
    CHECK(vox_init(&g, 3, 4, 5, 0.1f));
    vox_set(&g, 0, 0, 0, 1), vox_set(&g, 2, 3, 4, 200), vox_set(&g, 1, 2, 3, 7);
    for (int i = 0; i < 256; i++) pal[i][0] = (uint8_t)i, pal[i][1] = (uint8_t)(255 - i), pal[i][2] = (uint8_t)(i * 3), pal[i][3] = 255;
    static uint8_t buf[4096];
    size_t n = voxfile_write(&g, (const uint8_t(*)[4])pal, buf, sizeof(buf));
    CHECK(n > 0 && voxfile_write(&g, (const uint8_t(*)[4])pal, buf, n - 1) == 0);
    CHECK(voxfile_read(buf, n, 0.25f, &r, pal2));
    CHECK(r.nx == 3 && r.ny == 4 && r.nz == 5 && fabsf(r.size - 0.25f) < 1e-6f && vox_count(&r) == 3);
    CHECK(vox_get(&r, 0, 0, 0) == 1 && vox_get(&r, 2, 3, 4) == 200 && vox_get(&r, 1, 2, 3) == 7);
    bool same = true;
    for (int i = 1; i < 255; i++) same = same && !memcmp(pal[i], pal2[i], 4);
    CHECK(same);
    vox_free(&r);
    vox_free(&g);
    // Los ejes: el frente del .vox (y = 0) va a +X del juego, lo de arriba (z) a y y la x (a la derecha, de
    // frente) a -Z. Sin paleta, grises.
    uint8_t f[64];
    size_t fl = tiny_vox(f);
    CHECK(voxfile_read(f, fl, 0.1f, &r, pal2));
    CHECK(r.nx == 3 && r.ny == 4 && r.nz == 2 && vox_count(&r) == 1 && vox_get(&r, 2, 0, 1) == 9);
    CHECK(pal2[9][0] == pal2[9][1] && pal2[9][1] == pal2[9][2] && pal2[9][3] == 255 && pal2[0][3] == 0);
    vox_free(&r);
    // Roto, de mas o sin modelo: no se lee y no queda nada reservado.
    CHECK(!voxfile_read(buf, n - 1, 0.1f, &r, pal2) && !r.m);
    CHECK(!voxfile_read(f, 10, 0.1f, &r, pal2) && !voxfile_read(NULL, 0, 0.1f, &r, pal2));
    tiny_vox(f), put32(f + 32, 0);
    CHECK(!voxfile_read(f, fl, 0.1f, &r, pal2)); // tamaño 0
    tiny_vox(f), put32(f + 36, VOXFILE_MAX + 1);
    CHECK(!voxfile_read(f, fl, 0.1f, &r, pal2)); // demasiado grande
    tiny_vox(f), put32(f + 56, 1000);
    CHECK(!voxfile_read(f, fl, 0.1f, &r, pal2)); // mas celdas de las que trae
    tiny_vox(f), put32(f + 24, 1000);
    CHECK(!voxfile_read(f, fl, 0.1f, &r, pal2)); // un trozo que se sale del archivo
    tiny_vox(f), memcpy(f + 44, "XXXX", 4);
    CHECK(!voxfile_read(f, fl, 0.1f, &r, pal2) && !r.m); // sin celdas
    tiny_vox(f), f[60] = 5; // una celda fuera de la rejilla: se salta
    CHECK(voxfile_read(f, fl, 0.1f, &r, pal2) && vox_count(&r) == 0);
    vox_free(&r);
}

static void test_caves_big(const World *a) {
    int tortuous = 0, corridors = 0;
    for (int i = 0; i < a->cave_count; i++) {
        const Cave *c = &a->caves[i];
        CHECK(c->rooms[0].radius >= 13.0f - 1e-3f); // la Cisterna, de 13 a 17 m
        for (int r = 1; r < c->room_count; r++) CHECK(c->rooms[r].radius >= 6.5f - 1e-3f); // las recamaras, de 6,5 a 9,5
        // Sobre todo el suelo de cada sala, el techo a mas de tres personas.
        for (int r = 0; r < c->room_count; r++) {
            const CaveRoom *rm = &c->rooms[r];
            for (int k = 0; k < 24; k++)
                for (float f = 0.0f; f < 1.2f; f += 0.1f) {
                    float ang = (float)k * 0.2618f, x = rm->x + sinf(ang) * rm->radius * f, z = rm->z + cosf(ang) * rm->radius * f, y = 0.0f;
                    int w = 0;
                    if (!cave_floor(c, x, z, &y, &w) || w != r) continue;
                    CHECK(cave_rock_above(c, x, z, w, y) - y >= 3.0f * CAVE_PERSON_HEIGHT);
                }
            // El perfil: la pared recta (hasta el techo de los pasillos y hasta la boveda) y la boveda hasta la clave.
            float f0, h0, f1, h1;
            cave_room_profile(c, r, 1, &f0, &h0);
            CHECK(f0 == 1.0f && h0 == CAVE_CORRIDOR_HEIGHT);
            cave_room_profile(c, r, 2, &f0, &h0);
            CHECK(f0 == 1.0f && h0 >= 3.0f * CAVE_PERSON_HEIGHT);
            cave_room_profile(c, r, CAVE_PROFILE_PTS - 1, &f1, &h1);
            CHECK(f1 == 0.0f && fabsf(rm->floor_y + h1 - cave_ceiling(c, r, rm->floor_y)) < 1e-3f);
        }
        for (int k = 0; k < c->corridor_count; k++) {
            const CaveCorridor *cr = &c->corridors[k];
            float ax, az, ay, bx, bz, by;
            cave_corridor_ends(c, k, &ax, &az, &ay, &bx, &bz, &by);
            float chord = sqrtf((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
            CHECK(cr->length >= CAVE_CORRIDOR_MIN && cr->length >= chord - 1e-3f);
            if (k == 0) CHECK(cr->length < chord + 1e-3f); // la bajada, recta
            else corridors++, tortuous += cr->length > 1.03f * chord; // los demas, con vueltas
            // Por su eje se camina de punta a punta: en el suelo, a la altura que toca, y lejos de los otros pasillos (salvo
            // junto a la sala que comparten).
            for (float t = 0.04f; t < 0.97f; t += 0.03f) {
                float x, z, y, dx, dz, fy = 0.0f;
                int w = 0;
                cave_corridor_at(c, k, t, &x, &z, &y, &dx, &dz);
                CHECK(fabsf(dx * dx + dz * dz - 1.0f) < 1e-3f);
                CHECK(cave_floor(c, x, z, &fy, &w));
                if (w != CAVE_IN_CORRIDOR + k) continue; // junto a una sala, es de la sala
                CHECK(fabsf(fy - y) < 1e-3f && cave_corridor_distance(c, k, x, z) < 1e-3f);
                for (int m = 0; m < c->corridor_count; m++) {
                    if (m == k) continue;
                    const CaveCorridor *o = &c->corridors[m];
                    bool shared = o->from == cr->from || o->to == cr->from || o->from == cr->to || o->to == cr->to;
                    if (!shared) CHECK(cave_corridor_distance(c, m, x, z) > 2.0f * CAVE_CORRIDOR_HALF);
                }
            }
        }
        // El decorado: determinista, en el suelo de su sala, lejos de las puertas; lo que tapa, junto a la pared, de modo que
        // del centro de la sala se llega a cada puerta.
        CaveDecor d[CAVE_DECOR_MAX], d2[CAVE_DECOR_MAX];
        int n = cave_decor(c, d, CAVE_DECOR_MAX);
        CHECK(n > 0 && n == cave_decor(c, d2, CAVE_DECOR_MAX) && memcmp(d, d2, sizeof(CaveDecor) * (size_t)n) == 0);
        for (int k = 0; k < n; k++) {
            const CaveRoom *rm = &c->rooms[d[k].room];
            float y = 0.0f;
            int w = 0;
            CHECK(d[k].kind < CDEC_KINDS && d[k].variant < 4 && d[k].radius > 0.0f && d[k].size > 0.0f);
            CHECK(cave_floor(c, d[k].x, d[k].z, &y, &w) && w == d[k].room && y == d[k].y);
            float dc = sqrtf((d[k].x - rm->x) * (d[k].x - rm->x) + (d[k].z - rm->z) * (d[k].z - rm->z));
            if (d[k].blocks) CHECK(dc - d[k].radius >= rm->radius * 0.5f - 1e-3f);
        }
        for (int r = 0; r < c->room_count; r++) {
            const CaveRoom *rm = &c->rooms[r];
            CHECK(!cave_decor_blocked(d, n, rm->x, rm->z)); // el centro, libre
            for (int k = 0; k < 72; k++) {
                float ang = (float)k * 0.0873f;
                if (!cave_door_at(c, r, ang)) continue;
                for (float f = 0.0f; f < 0.97f; f += 0.05f)
                    CHECK(!cave_decor_blocked(d, n, rm->x + sinf(ang) * rm->radius * f, rm->z + cosf(ang) * rm->radius * f));
            }
        }
    }
    CHECK(corridors > 0 && tortuous * 10 >= corridors * 9); // casi todos con vueltas
}

// El plan de cada tipo (docs/PLAN_CUEVAS_GRANDES.md, «El plan de cada tipo»): la forma de la pared y lo que lleva cada
// sala. Lo que define el tipo esta siempre; lo de los otros tipos, no.
static void test_cave_style(const Cave *c) {
    // La pared: entre radius + 0,3 y radius * 1,1 + 0,3 (los pasillos pasan lejos); las labradas, de lados rectos.
    for (int r = 0; r < c->room_count; r++) {
        float rad = c->rooms[r].radius;
        int sides = cave_room_sides(c, r);
        CHECK((sides > 0) == (c->kind == CAVE_EMPIRE));
        for (int k = 0; k < 90; k++) {
            float a = (float)k * 0.0698f, w = cave_wall_radius(c, r, a);
            if (sides > 0) {
                float s = 2.0f * 3.14159265f / (float)sides, u = fmodf(a + s * 0.5f, s) - s * 0.5f;
                CHECK(fabsf(w * cosf(u) - (rad + 0.45f)) < 1e-3f); // sobre una recta: la distancia al lado es la misma
                CHECK(w <= (rad + 0.45f) / cosf(s * 0.5f) + 1e-3f);
            } else CHECK(w >= rad + 0.3f - 1e-3f && w <= rad * 1.1f + 0.3f + 1e-3f);
        }
    }
    CaveDecor d[CAVE_DECOR_MAX];
    int n = cave_decor(c, d, CAVE_DECOR_MAX), has[CDEC_KINDS] = { 0 }, hall[CDEC_KINDS] = { 0 };
    for (int k = 0; k < n; k++) {
        has[d[k].kind]++, hall[d[k].kind] += d[k].room == 0;
        if (cave_decor_on_ceiling(d[k].kind) || cave_decor_on_wall(d[k].kind)) CHECK(!d[k].blocks);
        // Lo que cuelga queda alto (el racimo, a mas de 2,5 m del suelo); lo que tapa, lejos de las celdas.
        if (d[k].kind == CDEC_STALACTITES) CHECK(cave_rock_above(c, d[k].x, d[k].z, d[k].room, d[k].y) + 0.3f - d[k].size - d[k].y >= 2.5f);
        for (int o = 0; o < c->object_count && d[k].blocks; o++) {
            const CaveObject *ob = &c->objects[o];
            if (ob->kind != COBJ_CELL || ob->room != d[k].room) continue;
            float ox, oz;
            cave_object_at(c, o, &ox, NULL, &oz, NULL);
            CHECK(sqrtf((d[k].x - ox) * (d[k].x - ox) + (d[k].z - oz) * (d[k].z - oz)) >= d[k].radius + 1.7f - 1e-3f);
        }
        // Las pilastras, en una esquina de su sala, sin tapar el paso.
        if (d[k].kind == CDEC_PILASTER) {
            int sides = cave_room_sides(c, d[k].room);
            float s = 2.0f * 3.14159265f / (float)sides, u = fmodf(d[k].yaw, s);
            CHECK(sides > 0 && !d[k].blocks && fabsf(u - s * 0.5f) < 1e-3f);
        }
    }
    // Los jergones de los forajidos, alrededor del fuego de la Cisterna.
    if (c->kind == CAVE_BANDITS) {
        float fx = 0.0f, fz = 0.0f;
        for (int o = 0; o < c->object_count; o++)
            if (c->objects[o].kind == COBJ_FIRE && c->objects[o].room == 0) fx = c->objects[o].x, fz = c->objects[o].z;
        for (int k = 0; k < n; k++)
            if (d[k].kind == CDEC_BEDROLL && d[k].room == 0) CHECK(sqrtf((d[k].x - fx) * (d[k].x - fx) + (d[k].z - fz) * (d[k].z - fz)) < 5.0f);
    }
    bool lived = c->kind >= CAVE_BANDITS;
    switch (c->kind) {
    // Las referencias de Perchance: la luz que baja sobre el lago, las columnas en pie de la abandonada, las antorchas y
    // los marcos de los forajidos, los tapices de la tribu y el oculo del imperio.
    case CAVE_ANIMAL:
        CHECK(hall[CDEC_POOL] == 1 && hall[CDEC_SHAFT] == 1 && hall[CDEC_STALACTITES] >= 6 && has[CDEC_STALAGMITES] > 0 && hall[CDEC_PILLAR] > 0);
        break;
    case CAVE_ABANDONED: CHECK(hall[CDEC_SHAFT] == 1 && hall[CDEC_RUBBLE] > 0 && hall[CDEC_RUIN_COLUMN] > 0 && has[CDEC_MOSS] > 0); break;
    case CAVE_BANDITS: CHECK(hall[CDEC_BEDROLL] >= 2 && has[CDEC_CRATES] > 0 && hall[CDEC_WALL_TORCH] >= 3 && has[CDEC_TIMBER] > 0); break;
    case CAVE_TRIBE: CHECK(hall[CDEC_RUG] >= 2 && hall[CDEC_LAMP] >= 2 && has[CDEC_BEDROLL] > 0 && hall[CDEC_TAPESTRY] > 0); break;
    default:
        CHECK(hall[CDEC_BRAZIER] >= 6 && hall[CDEC_STELE] > 0 && hall[CDEC_SHAFT] == 1 && has[CDEC_PILASTER] > 0 && has[CDEC_CRATES] > 0);
        break;
    }
    // Lo de la pared, en la pared de su sala (a su pie, del lado de la sala) y lejos de lo que ya cuelga de ella.
    for (int k = 0; k < n; k++) {
        if (!cave_decor_on_wall(d[k].kind)) continue;
        const CaveRoom *rm = &c->rooms[d[k].room];
        float dc = sqrtf((d[k].x - rm->x) * (d[k].x - rm->x) + (d[k].z - rm->z) * (d[k].z - rm->z));
        CHECK(fabsf(dc - (rm->radius - 0.65f)) < 1e-3f);
        CHECK(fabsf(atan2f(d[k].x - rm->x, d[k].z - rm->z) - atan2f(sinf(d[k].yaw), cosf(d[k].yaw))) < 1e-3f);
    }
    // Las fuentes (docs/PLAN_CUEVAS_GRANDES.md, C5): la pila contra la pared (su borde de atras, a 0,35 m del borde del
    // suelo), de cara a ella; tapa solo lo suyo. En la Cisterna de las de fieras, siempre una; en las de los forajidos y
    // del imperio, ninguna.
    for (int k = 0; k < n; k++) {
        if (d[k].kind != CDEC_SPRING) continue;
        const CaveRoom *rm = &c->rooms[d[k].room];
        float dc = sqrtf((d[k].x - rm->x) * (d[k].x - rm->x) + (d[k].z - rm->z) * (d[k].z - rm->z));
        float da = atan2f(d[k].x - rm->x, d[k].z - rm->z) - d[k].yaw;
        CHECK(d[k].blocks && fabsf(d[k].radius - d[k].size * 0.42f) < 1e-3f && fabsf(dc + d[k].radius - (rm->radius - 0.35f)) < 1e-3f);
        CHECK(fabsf(sinf(da)) < 1e-3f && cosf(da) > 0.0f);
        CHECK(c->kind != CAVE_BANDITS && c->kind != CAVE_EMPIRE && !cave_decor_on_wall(d[k].kind) && !cave_decor_on_ceiling(d[k].kind));
    }
    if (c->kind == CAVE_ANIMAL) CHECK(hall[CDEC_SPRING] == 1);
    // El lago de la Cisterna de las de fieras (C6): lo hondo (la mitad del medio de su agua) tapa el paso; la orilla, en el
    // suelo de la sala; nada del decorado ni de los objetos en su agua (lo que cuelga, si); y encima, la luz que baja.
    int lakes = 0;
    for (int k = 0; k < n; k++) {
        if (d[k].kind != CDEC_POOL || !d[k].blocks) continue;
        const CaveRoom *rm = &c->rooms[d[k].room];
        float shore = d[k].size * 0.5f, dc = sqrtf((d[k].x - rm->x) * (d[k].x - rm->x) + (d[k].z - rm->z) * (d[k].z - rm->z));
        lakes++;
        CHECK(c->kind == CAVE_ANIMAL && d[k].room == 0 && fabsf(d[k].radius - d[k].size * 0.25f) < 1e-3f && dc + shore <= rm->radius - 0.3f + 1e-3f);
        bool lit = false;
        for (int m = 0; m < n; m++) {
            float dm = sqrtf((d[m].x - d[k].x) * (d[m].x - d[k].x) + (d[m].z - d[k].z) * (d[m].z - d[k].z));
            if (d[m].kind == CDEC_SHAFT && d[m].room == d[k].room && dm < shore) lit = true;
            if (m != k && d[m].room == d[k].room && !cave_decor_on_ceiling(d[m].kind)) CHECK(dm >= shore);
        }
        CHECK(lit);
        for (int o = 0; o < c->object_count; o++) {
            if (c->objects[o].room != d[k].room || c->objects[o].kind == COBJ_STALACTITE) continue;
            float ox, oz;
            cave_object_at(c, o, &ox, NULL, &oz, NULL);
            CHECK(sqrtf((ox - d[k].x) * (ox - d[k].x) + (oz - d[k].z) * (oz - d[k].z)) >= shore);
        }
    }
    CHECK(lakes == (c->kind == CAVE_ANIMAL));
    // La puerta del calabozo (C12): en las habitadas, una, en una abertura de la sala de las celdas (yaw, su medio). Sus
    // hojas, a los lados, contra la roca: ninguna sobre esa abertura ni sobre otra, asi que no tapa el paso.
    int doors = 0;
    for (int k = 0; k < n; k++) {
        if (d[k].kind != CDEC_DOOR) continue;
        bool cells = false;
        for (int o = 0; o < c->object_count; o++) cells |= c->objects[o].kind == COBJ_CELL && c->objects[o].room == d[k].room;
        float lo, hi;
        cave_door_edges(c, d[k].room, d[k].yaw, &lo, &hi);
        doors++;
        CHECK(lived && cells && !d[k].blocks && (d[k].variant & 3) != 0 && cave_door_at(c, d[k].room, d[k].yaw));
        CHECK(hi - lo > 0.1f && fabsf((lo + hi) * 0.5f - d[k].yaw) < 1e-3f);
        for (int side = 0; side < 2; side++) {
            float h, t;
            if (!cave_door_leaf(c, &d[k], side, &h, &t)) continue;
            CHECK((side ? h > hi && t > h : h < lo && t < h) && fabsf(t - h) * cave_wall_radius(c, d[k].room, h) >= 1.1f - 1e-3f);
            for (float u = 0.0f; u <= 1.0f; u += 0.05f) CHECK(!cave_door_at(c, d[k].room, h + (t - h) * u));
        }
    }
    CHECK(doors == (lived ? 1 : 0));
    // Las escaleras del imperio (C13): en los pasillos de subida con mas de 0,3 de pendiente, escalones de 12 a 22 cm que
    // van de un suelo al otro y siguen la rampa (por la que se camina) a menos de medio escalon: ni se flota ni se hunde.
    for (int k = 0; k < c->corridor_count; k++) {
        const CaveCorridor *cr = &c->corridors[k];
        float riser = 0.0f, ax, az, y0, bx, bz, y1;
        cave_corridor_ends(c, k, &ax, &az, &y0, &bx, &bz, &y1);
        int steps = cave_corridor_steps(c, k, &riser);
        CHECK((steps > 0) == (c->kind == CAVE_EMPIRE && k > 0 && cr->slope > 0.3f));
        if (!steps) {
            CHECK(fabsf(cave_step_height(c, k, cr->length * 0.37f) - (y0 + (y1 - y0) * 0.37f)) < 1e-4f);
            continue;
        }
        CHECK(fabsf(riser) >= 0.12f && fabsf(riser) <= 0.22f && fabsf(riser * (float)steps - (y1 - y0)) < 1e-3f);
        CHECK(fabsf(cave_step_height(c, k, 0.0f) - y0) < 1e-4f && fabsf(cave_step_height(c, k, cr->length) - y1) < 1e-4f);
        float last = y0;
        for (int s = 0; s <= 400; s++) {
            float u = (float)s / 400.0f, st = cave_step_height(c, k, u * cr->length);
            CHECK(fabsf(st - (y0 + (y1 - y0) * u)) <= fabsf(riser) * 0.5f + 1e-4f);
            CHECK(fabsf(st - last) < 1e-4f || fabsf(st - last - riser) < 1e-4f); // de a un escalon
            last = st;
        }
        // Y donde entra a una sala, el arco labrado (o, si es la de las celdas, la puerta del calabozo): uno por abertura.
        for (int e = 0; e < 2; e++) {
            int rm = e ? cr->to : cr->from;
            if (rm < 0) continue;
            float lo, hi;
            cave_door_edges(c, rm, atan2f((e ? bx : ax) - c->rooms[rm].x, (e ? bz : az) - c->rooms[rm].z), &lo, &hi);
            int framed = 0;
            for (int m = 0; m < n; m++)
                framed += (d[m].kind == CDEC_ARCH || d[m].kind == CDEC_DOOR) && d[m].room == rm && fabsf((lo + hi) * 0.5f - d[m].yaw) < 1e-3f;
            CHECK(hi > lo && framed == 1);
        }
    }
    for (int m = 0; m < n; m++)
        if (d[m].kind == CDEC_ARCH) CHECK(c->kind == CAVE_EMPIRE && !d[m].blocks && cave_door_at(c, d[m].room, d[m].yaw));
    // Los murcielagos (D2): una colonia en la boveda de la Cisterna de las de fieras y de las abandonadas, lejos de la luz
    // del agujero; en las demas, ninguna.
    for (int k = 0; k < n; k++) {
        if (d[k].kind != CDEC_BATS) continue;
        CHECK(d[k].room == 0 && !d[k].blocks && cave_decor_on_ceiling(d[k].kind) && c->kind <= CAVE_ABANDONED);
        for (int m = 0; m < n; m++)
            if (d[m].kind == CDEC_SHAFT && d[m].room == d[k].room)
                CHECK(sqrtf((d[m].x - d[k].x) * (d[m].x - d[k].x) + (d[m].z - d[k].z) * (d[m].z - d[k].z)) >= d[m].size * 0.5f + d[k].radius + 2.0f - 1e-3f);
    }
    CHECK(hall[CDEC_BATS] == (c->kind <= CAVE_ABANDONED ? 1 : 0));
    // El agua de adentro (D6): delante de cada fuente, mirandola, la limpia; en la orilla del lago o de una poza, mirando
    // el agua, la cruda; de espaldas a una fuente, la de la fuente no; en el medio de una sala sin agua, ninguna.
    for (int k = 0; k < n; k++) {
        if (d[k].kind != CDEC_SPRING && d[k].kind != CDEC_POOL) continue;
        const CaveRoom *rm = &c->rooms[d[k].room];
        float a = atan2f(rm->x - d[k].x, rm->z - d[k].z), reach = d[k].kind == CDEC_SPRING ? d[k].radius + 0.6f : d[k].size * 0.5f + 0.4f;
        float x = d[k].x + sinf(a) * reach, z = d[k].z + cosf(a) * reach;
        CaveWater w = cave_water_at(d, n, d[k].room, x, z, -sinf(a), -cosf(a));
        if (d[k].kind == CDEC_SPRING) {
            CHECK(w == CAVE_WATER_SPRING);
            CHECK(cave_water_at(d, n, d[k].room, x, z, sinf(a), cosf(a)) != CAVE_WATER_SPRING);
            float far = d[k].radius + 1.6f; // donde se para --cueva tipo:fuente, a un paso de la pila
            CHECK(cave_water_at(d, n, d[k].room, d[k].x + sinf(a) * far, d[k].z + cosf(a) * far, -sinf(a), -cosf(a)) == CAVE_WATER_SPRING);
        } else CHECK(w != CAVE_WATER_NONE);
    }
    for (int r = 0; r < c->room_count; r++) {
        bool wet = false;
        for (int k = 0; k < n; k++) wet |= d[k].room == r && (d[k].kind == CDEC_SPRING || d[k].kind == CDEC_POOL);
        if (!wet) CHECK(cave_water_at(d, n, r, c->rooms[r].x, c->rooms[r].z, 1.0f, 0.0f) == CAVE_WATER_NONE);
    }
    // El aire de adentro (D7): en la boca, el de afuera; lejos de la boca, el de la roca (mas tibio junto a las llamas),
    // haga el frio o el calor que haga afuera: en el desierto, mas tibia que en la estepa, y en el altiplano, mas fresca;
    // en el vestibulo, entre uno y otro. Junto a la fogata encendida el aire se entibia y su calor se siente.
    float rock = cave_rock_temperature(c);
    CHECK(rock >= 4.0f && rock <= 17.0f && (c->region != REGION_DESERT || rock > CAVE_ROCK_TEMP) &&
          (c->region != REGION_HIGHLAND || rock < CAVE_ROCK_TEMP) && (c->region != REGION_STEPPE || rock == CAVE_ROCK_TEMP));
    CHECK(fabsf(cave_temperature(c, d, n, -20.0f, 0.0f, 0.0f, NULL) + 20.0f) < 1e-3f);
    CHECK(fabsf(cave_temperature(c, d, n, 35.0f, 0.0f, 0.0f, NULL) - 35.0f) < 1e-3f);
    float vest_cold = cave_temperature(c, d, n, -20.0f, 0.0f, CAVE_VEST_Z, NULL), vest_hot = cave_temperature(c, d, n, 35.0f, 0.0f, CAVE_VEST_Z, NULL);
    CHECK(vest_cold > -20.0f && vest_cold < rock && vest_hot < 35.0f && vest_hot > rock);
    for (int r = 0; r < c->room_count; r++) {
        float x = c->rooms[r].x, z = c->rooms[r].z, t = cave_temperature(c, d, n, -20.0f, x, z, NULL);
        CHECK(sqrtf(x * x + z * z) >= CAVE_MOUTH_AIR && fabsf(t - cave_temperature(c, d, n, 35.0f, x, z, NULL)) < 1e-3f);
        CHECK(t >= rock - 1e-3f && t <= rock + 8.0f + 1e-3f);
    }
    for (int o = 0; o < c->object_count; o++) {
        if (c->objects[o].kind != COBJ_FIRE || !c->objects[o].lit) continue;
        float fire = 0.0f, t = cave_temperature(c, d, n, -20.0f, c->objects[o].x + 1.0f, c->objects[o].z, &fire);
        CHECK(fire > 20.0f && t >= rock + 4.0f);
    }
    // Quien vive adentro (D8): en las de fieras, su fiera; en las abandonadas, a lo sumo una; en las habitadas, de tres a
    // cinco, uno que tira y, si hay celdas, uno de guardia en su sala. Cada uno en el suelo de su sala, libre, lejos de las
    // puertas y de los demas; siempre los mismos.
    CaveDweller dw[CAVE_DWELLERS_MAX], dw2[CAVE_DWELLERS_MAX];
    int nd = cave_dwellers(c, d, n, dw, CAVE_DWELLERS_MAX), beasts = 0, shooters = 0, guards = 0, cell_room = -1;
    CHECK(nd == cave_dwellers(c, d, n, dw2, CAVE_DWELLERS_MAX) && memcmp(dw, dw2, sizeof(CaveDweller) * (size_t)nd) == 0);
    for (int o = 0; o < c->object_count; o++)
        if (c->objects[o].kind == COBJ_CELL) cell_room = c->objects[o].room;
    for (int i = 0; i < nd; i++) {
        float y = 0.0f;
        int where = -1;
        CHECK(cave_floor(c, dw[i].x, dw[i].z, &y, &where) && where == dw[i].room && !cave_decor_blocked(d, n, dw[i].x, dw[i].z));
        beasts += dw[i].kind == ENEMY_BEAST;
        shooters += dw[i].kind == ENEMY_ARCHER || dw[i].kind == ENEMY_CROSSBOWMAN;
        guards += dw[i].guard;
        CHECK(!dw[i].guard || dw[i].room == cell_room);
        for (int j = 0; j < i; j++)
            CHECK(dw[j].room != dw[i].room || sqrtf((dw[j].x - dw[i].x) * (dw[j].x - dw[i].x) + (dw[j].z - dw[i].z) * (dw[j].z - dw[i].z)) >= 1.4f - 1e-3f);
        for (int k = 0; k < c->corridor_count; k++) {
            const CaveCorridor *cr = &c->corridors[k];
            int e = cr->from == dw[i].room ? 0 : cr->to == dw[i].room ? CAVE_PATH_PTS - 1 : -1;
            if (e >= 0) CHECK(sqrtf((cr->px[e] - dw[i].x) * (cr->px[e] - dw[i].x) + (cr->pz[e] - dw[i].z) * (cr->pz[e] - dw[i].z)) >= 2.5f - 1e-3f);
        }
    }
    if (c->kind == CAVE_ANIMAL) CHECK(nd == 1 && beasts == 1);
    if (c->kind == CAVE_ABANDONED) CHECK(nd <= 1 && beasts == nd);
    if (lived) CHECK(nd >= 3 && nd <= 5 && beasts == 0 && shooters == 1 && guards == (cell_room >= 0 ? 1 : 0));
    // El camino adentro (D8): de cada sala a la boca, y de la boca a cada sala a la que se llega, siguiendo cave_route a
    // pasos de medio metro sin atravesar la roca ni subir por la bajada.
    for (int r = 0; r < c->room_count; r++)
        for (int back = 0; back < 2; back++) {
            if (back && !cave_room_reachable(c, CAVE_MOUTH, r)) continue;
            float x = back ? 0.0f : c->rooms[r].x, z = back ? CAVE_VEST_Z : c->rooms[r].z;
            float tx = back ? c->rooms[r].x : 0.0f, tz = back ? c->rooms[r].z : CAVE_VEST_Z;
            int steps = 0;
            bool ok = true;
            while (steps < 4000 && (fabsf(x - tx) > 0.3f || fabsf(z - tz) > 0.3f)) {
                float wx = 0.0f, wz = 0.0f;
                if (!cave_route(c, x, z, tx, tz, &wx, &wz)) {
                    ok = false;
                    break;
                }
                float dx = wx - x, dz = wz - z, dd = sqrtf(dx * dx + dz * dz), st = fminf(0.5f, dd);
                if (dd < 1e-4f) {
                    ok = false;
                    break;
                }
                float nx = x + dx / dd * st, nz = z + dz / dd * st;
                if (!cave_step_ok(c, x, z, nx, nz)) {
                    ok = false;
                    break;
                }
                x = nx, z = nz, steps++;
            }
            CHECK(ok && steps < 4000);
        }
    // Lo de unos no esta en los otros: en las naturales, nada labrado ni encendido; en las labradas, nada natural.
    if (!lived) CHECK(!has[CDEC_BRAZIER] && !has[CDEC_LAMP] && !has[CDEC_BEDROLL] && !has[CDEC_RUG] && !has[CDEC_STELE] && !has[CDEC_PILASTER] &&
                      !has[CDEC_TIMBER] && !has[CDEC_WALL_TORCH] && !has[CDEC_TAPESTRY] && !has[CDEC_POST]);
    if (lived) CHECK(!has[CDEC_PILLAR] && !has[CDEC_RUIN_COLUMN]);
    if (c->kind == CAVE_EMPIRE) CHECK(!has[CDEC_STALACTITES] && !has[CDEC_STALAGMITES] && !has[CDEC_ROCK] && !has[CDEC_MOSS] && !has[CDEC_RUBBLE]);
    if (c->kind != CAVE_EMPIRE) CHECK(!has[CDEC_BRAZIER] || c->kind == CAVE_BANDITS);
    if (c->kind == CAVE_BANDITS) CHECK(!has[CDEC_SHAFT]);
    if (c->kind != CAVE_ABANDONED) CHECK(!has[CDEC_RUIN_COLUMN]);
    // Las trampas (D9): en las del imperio y las abandonadas, una o dos, cada una en su pasillo (no la bajada, sin escalera),
    // lejos de las salas y de la boca, siempre las mismas. Quien va por el medio la pisa; por el lado libre se pasa.
    CaveTrap tr[CAVE_TRAPS_MAX], tr2[CAVE_TRAPS_MAX];
    int nt = cave_traps(c, tr, CAVE_TRAPS_MAX);
    CHECK(nt == cave_traps(c, tr2, CAVE_TRAPS_MAX) && memcmp(tr, tr2, sizeof(CaveTrap) * (size_t)nt) == 0);
    if (c->kind == CAVE_EMPIRE || c->kind == CAVE_ABANDONED) CHECK(nt >= 1 && nt <= 2);
    else CHECK(nt == 0);
    for (int i = 0; i < nt; i++) {
        const CaveTrap *t = &tr[i];
        const CaveCorridor *cr = &c->corridors[t->corridor];
        CHECK(t->corridor > 0 && t->corridor < c->corridor_count && !cr->one_way && cave_corridor_steps(c, t->corridor, NULL) == 0);
        CHECK(t->along >= 3.0f + CAVE_TRAP_LEN * 0.5f - 1e-3f && t->along <= cr->length - 3.0f - CAVE_TRAP_LEN * 0.5f + 1e-3f);
        CHECK(sqrtf(t->x * t->x + t->z * t->z) >= CAVE_TRAP_MOUTH);
        for (int j = 0; j < i; j++) CHECK(tr[j].corridor != t->corridor);
        int where = -1;
        float px = 0.0f, pz = 0.0f;
        CHECK(cave_floor(c, t->x, t->z, NULL, &where) && where == CAVE_IN_CORRIDOR + t->corridor);
        cave_trap_point(t, 0.0f, 0.9f, &px, &pz);
        CHECK(cave_trap_under(t, t->x, t->z) && cave_trap_under(t, px, pz));
        cave_trap_point(t, 0.0f, -0.5f, &px, &pz);
        CHECK(!cave_trap_under(t, px, pz));
        // A lo largo del pasillo, de 3 m antes a 3 m despues: por el medio se la pisa; por el lado libre, a paso, nunca.
        bool mid = false, ok = true;
        float lx = 0.0f, lz = 0.0f;
        for (int s = 0; s <= 24; s++) {
            float along = t->along - 3.0f + 0.25f * (float)s, x, z, y, dx, dz;
            cave_corridor_at(c, t->corridor, along / cr->length, &x, &z, &y, &dx, &dz);
            mid |= cave_trap_under(t, x, z);
            float fx = x + dz * 0.65f * t->side, fz = z - dx * 0.65f * t->side;
            ok &= !cave_trap_under(t, fx, fz) && (s == 0 || cave_step_ok(c, lx, lz, fx, fz));
            lx = fx, lz = fz;
        }
        CHECK(mid && ok);
    }
}

static void test_caves(void) {
    static World a, b; // static: un World pesa cientos de KB (la pila de Windows es de 1 MB)
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    const unsigned seeds[] = { 1206u, 42u, 7u };
    int kinds[CAVE_KINDS] = { 0 }, prisoners = 0, loot = 0, rings[CAVE_ROOMS_MAX] = { 0 }, stairs = 0;
    for (int si = 0; si < 3; si++) {
        world_generate(&a, seeds[si]);
        world_generate(&b, seeds[si]);
        CHECK(a.cave_count == a.den_count && a.cave_count > 0 && a.cave_count == b.cave_count);
        static const uint32_t PRINTS[3] = { 0x96FCB157u, 0xD3F64685u, 0xEC1C1BDBu }; // los de la v0.13 (partidas viejas)
        CHECK(cave_objects_print(&a) == PRINTS[si]);
        for (int i = 0; i < a.cave_count; i++) {
            const Cave *c = &a.caves[i];
            CHECK(memcmp(c, &b.caves[i], sizeof(Cave)) == 0); // determinista
            CHECK(cave_layout_valid(c));
            test_cave_style(c);
            // Los escondites (D10): en las abandonadas, las del imperio y las de los forajidos, uno en una recamara, delante
            // de un tramo libre de la pared, siempre el mismo; lo que trae existe (el trozo de mapa, primero), y el trozo marca
            // un lugar que no es la cueva misma (con ese ya marcado, otro, a mas de 60 m).
            {
                static CaveDecor dd[CAVE_DECOR_MAX];
                int nd = cave_decor(c, dd, CAVE_DECOR_MAX), nl = 0;
                CaveHideout h, h2;
                CaveLoot lt[CAVE_HIDEOUT_ITEMS];
                bool want = c->kind == CAVE_ABANDONED || c->kind == CAVE_EMPIRE || c->kind == CAVE_BANDITS, has = cave_hideout(c, dd, nd, &h);
                nl = cave_hideout_loot(c, lt, CAVE_HIDEOUT_ITEMS);
                CHECK(has == want && (want ? nl == 7 : nl == 0));
                if (has) {
                    int where = -1;
                    CHECK(cave_hideout(c, dd, nd, &h2) && memcmp(&h, &h2, sizeof(h)) == 0);
                    CHECK(h.room >= 1 && h.room < c->room_count && cave_floor(c, h.x, h.z, NULL, &where) && where == h.room &&
                          !cave_decor_blocked(dd, nd, h.x, h.z) && h.y == c->rooms[h.room].floor_y);
                    for (int j = -3; j <= 3; j++) CHECK(!cave_door_at(c, h.room, h.a + (float)j * 0.5f / c->rooms[h.room].radius));
                    CHECK(!strcmp(lt[0].id, CAVE_MAP_PIECE_ID));
                    for (int j = 0; j < nl; j++) CHECK(lt[j].count > 0 && inventory_find(&inv, lt[j].id) != NULL);
                    float px = 0.0f, pz = 0.0f, qx = 0.0f, qz = 0.0f;
                    MapPieceKind pk = MAP_PIECE_KINDS;
                    CHECK(world_map_piece_place(&a, i, NULL, 0, &px, &pz, &pk) && pk < MAP_PIECE_KINDS && cave_map_piece_name(pk)[0] != '?');
                    CHECK(sqrtf((px - c->x) * (px - c->x) + (pz - c->z) * (pz - c->z)) > 1.0f);
                    float skip[2] = { px, pz };
                    if (world_map_piece_place(&a, i, skip, 1, &qx, &qz, NULL)) CHECK(sqrtf((qx - px) * (qx - px) + (qz - pz) * (qz - pz)) >= 60.0f);
                }
            }
            for (int k = 0; k < c->corridor_count; k++) stairs += cave_corridor_steps(c, k, NULL) > 0;
            CHECK(c->x == a.dens[i].x && c->z == a.dens[i].z);
            CHECK(world_water(&a, c->x, c->z, 0.0f, NULL) < world_height(&a, c->x, c->z) - 0.5f); // la boca, en seco
            kinds[c->kind]++;
            rings[c->room_count - 1]++;
            // El suelo: el centro de cada sala es suyo y a su altura; lejos de todo, roca.
            for (int r = 0; r < c->room_count; r++) {
                float y;
                int w;
                CHECK(cave_floor(c, c->rooms[r].x, c->rooms[r].z, &y, &w) && w == r && y == c->rooms[r].floor_y);
            }
            CHECK(!cave_floor(c, 300.0f, -300.0f, NULL, NULL));
            // La bajada: a mitad de camino (del borde del vestibulo al de la Cisterna) se baja, no se sube.
            float mid = (CAVE_VEST_Z + CAVE_VEST_R + c->rooms[0].z - c->rooms[0].radius) * 0.5f;
            CHECK(cave_step_ok(c, 0.0f, mid, 0.0f, mid + 0.3f));
            CHECK(!cave_step_ok(c, 0.0f, mid, 0.0f, mid - 0.3f));
            CHECK(!cave_step_ok(c, 0.0f, mid, 4.0f, mid)); // ni se atraviesa la roca
            // Desde la Cisterna no se sube la bajada: al entrar en ella por abajo, el paso no vale.
            float cz = c->rooms[0].z - c->rooms[0].radius + 0.3f;
            CHECK(!cave_step_ok(c, 0.0f, cz, 0.0f, cz - 0.6f));
            // La entrada: en el suelo y aun junto a la boca (se puede volver); a la boca, se sale.
            float ex, ez, eyaw;
            cave_entry(c, &ex, &ez, &eyaw);
            CHECK(cave_floor(c, ex, ez, NULL, NULL) && !cave_at_exit(c, ex, ez));
            CHECK(cave_step_ok(c, ex, ez, ex, ez - 0.5f) && cave_at_exit(c, ex, ez - 0.85f));
            // Siempre una salida: de cada sala se vuelve a la boca (por el anillo, no por la bajada).
            for (int r = 0; r < c->room_count; r++) CHECK(cave_room_reachable(c, r, CAVE_MOUTH));
            // La bajada, de 1,1 a 1,3; los demas pasillos, 0,8 o menos (se caminan en las dos direcciones).
            CHECK(c->corridors[0].slope >= 1.1f - 1e-3f && c->corridors[0].slope <= 1.3f + 1e-3f);
            for (int k = 1; k < c->corridor_count; k++) CHECK(c->corridors[k].slope <= 0.8f + 1e-3f);
            // Del mundo a la cueva y de vuelta: la boca en (0, 0) y +z hacia adentro, (sin yaw, cos yaw).
            float wx, wz, lx, lz;
            cave_to_world(c, 1.5f, 6.0f, &wx, &wz);
            cave_from_world(c, wx, wz, &lx, &lz);
            CHECK(fabsf(lx - 1.5f) < 1e-3f && fabsf(lz - 6.0f) < 1e-3f);
            cave_to_world(c, 0.0f, 1.0f, &wx, &wz);
            CHECK(fabsf(wx - c->x - sinf(c->yaw)) < 1e-3f && fabsf(wz - c->z - cosf(c->yaw)) < 1e-3f);
            // El techo: sobre cada sala, su altura (la Cisterna, el doble); en un pasillo, el del pasillo.
            CHECK(cave_ceiling(c, 0, c->rooms[0].floor_y) == c->rooms[0].floor_y + 2.0f * CAVE_ROOM_HEIGHT);
            CHECK(cave_ceiling(c, 1, c->rooms[1].floor_y) == c->rooms[1].floor_y + CAVE_ROOM_HEIGHT);
            CHECK(cave_ceiling(c, CAVE_IN_CORRIDOR + 1, -2.0f) == -2.0f + CAVE_CORRIDOR_HEIGHT);
            // El vestibulo: llano, tras la boca; de su borde salen los tres pasillos de la boca, sin pisarse al salir.
            {
                float vy = -1.0f;
                int vw = 0;
                CHECK(cave_floor(c, 0.0f, CAVE_VEST_Z, &vy, &vw) && vw == CAVE_VESTIBULE && vy == 0.0f);
                CHECK(cave_ceiling(c, CAVE_VESTIBULE, 0.0f) == CAVE_VEST_HEIGHT);
                int from_mouth = 0;
                for (int k = 0; k < c->corridor_count; k++) {
                    if (c->corridors[k].from != CAVE_MOUTH) continue;
                    from_mouth++;
                    float ax, az, ay, bx, bz, by;
                    cave_corridor_ends(c, k, &ax, &az, &ay, &bx, &bz, &by);
                    CHECK(fabsf(sqrtf(ax * ax + (az - CAVE_VEST_Z) * (az - CAVE_VEST_Z)) - CAVE_VEST_R) < 1e-3f && ay == 0.0f);
                    // A 2 m de su comienzo (por su eje), cada pasillo de la boca es solo suyo (ni el vestibulo ni otro pasillo).
                    float px, pz;
                    cave_corridor_at(c, k, 2.0f / c->corridors[k].length, &px, &pz, NULL, NULL, NULL);
                    int pw = 0;
                    CHECK(cave_floor(c, px, pz, NULL, &pw) && pw == CAVE_IN_CORRIDOR + k);
                }
                CHECK(from_mouth == 3);
            }
            // Lo de adentro: cada objeto en su sala, en el suelo de la cueva; lo que se toma existe.
            int nest = 0, torch = 0, lit = 0, cell = 0, chest = 0, stal = 0;
            for (int o = 0; o < c->object_count; o++) {
                const CaveObject *ob = &c->objects[o];
                CHECK(ob->room < c->room_count && cave_floor(c, ob->x, ob->z, NULL, NULL));
                int n = 0;
                const char *id = cave_object_loot(c, o, &n);
                if (id) {
                    loot++;
                    CHECK(n > 0 && inventory_find(&inv, id) != NULL);
                }
                nest += ob->kind == COBJ_NEST, torch += ob->kind == COBJ_TORCH, lit += ob->kind == COBJ_TORCH && ob->lit;
                cell += ob->kind == COBJ_CELL, chest += ob->kind == COBJ_CHEST, stal += ob->kind == COBJ_STALACTITE;
                if (ob->kind == COBJ_CELL && ob->prisoner) {
                    prisoners++;
                    int pct = cave_betray_percent(c, o);
                    CHECK(pct >= 5 && pct <= 90 && cave_prisoner_joins(c, o, 0.999f) && !cave_prisoner_joins(c, o, 0.0f));
                }
                if (ob->kind != COBJ_CELL) CHECK(!ob->prisoner);
                // Lo de la pared no tapa la entrada de un pasillo (ni a un metro de cada lado).
                bool on_wall = ob->kind == COBJ_TORCH || ob->kind == COBJ_VEIN || ob->kind == COBJ_WEB || ob->kind == COBJ_PAINTING ||
                               ob->kind == COBJ_ARMS || ob->kind == COBJ_CELL;
                const CaveRoom *rm = &c->rooms[ob->room];
                float wall_ang = atan2f(ob->x - rm->x, ob->z - rm->z);
                for (int k = -1; k <= 1 && on_wall; k++) CHECK(!cave_door_at(c, ob->room, wall_ang + (float)k / rm->radius));
                CHECK(on_wall == cave_object_on_wall(ob->kind));
                // Donde se dibuja: lo de la pared, sobre la roca (no mas alla); las estalactitas, de la boveda, y a mas de
                // la pared recta sobre el suelo (no tapan el paso).
                float ox, oy, oz, oyaw;
                cave_object_at(c, o, &ox, &oy, &oz, &oyaw);
                float wd = sqrtf((ox - rm->x) * (ox - rm->x) + (oz - rm->z) * (oz - rm->z));
                if (on_wall) CHECK(wd <= cave_wall_radius(c, ob->room, wall_ang) + 1e-3f && wd > rm->radius - 0.5f);
                if (ob->kind == COBJ_STALACTITE) CHECK(oy - rm->floor_y >= CAVE_WALL_HEIGHT - 1e-3f && oy <= cave_ceiling(c, ob->room, rm->floor_y) + 1e-3f);
            }
            CHECK(stal > 0); // todas tienen estalactitas
            if (c->kind == CAVE_ANIMAL) CHECK(nest > 0 && torch == 0 && cell == 0);
            if (c->kind == CAVE_ABANDONED) CHECK(lit == 0); // las antorchas de las abandonadas, apagadas
            if (c->kind >= CAVE_BANDITS) CHECK(lit > 0 && cell > 0 && chest > 0);
        }
    }
    for (int k = 0; k < CAVE_KINDS; k++) CHECK(kinds[k] > 0); // de todos los tipos
    CHECK(prisoners > 0 && loot > 0 && stairs > 0); // y alguna escalera (C13)
    CHECK(rings[3] + rings[4] > 0 && rings[8] + rings[9] > 0); // de 3 a 9 recamaras
    test_caves_big(&a);
    // Un forajido traiciona mas que un pastor, y en una cueva de forajidos mas que en la de una tribu.
    Cave t;
    memset(&t, 0, sizeof(t));
    t.object_count = 2;
    t.objects[0] = (CaveObject){ .kind = COBJ_CELL, .prisoner = 1 + PRISONER_SHEPHERD };
    t.objects[1] = (CaveObject){ .kind = COBJ_CELL, .prisoner = 1 + PRISONER_OUTLAW };
    t.kind = CAVE_TRIBE;
    int shepherd_tribe = cave_betray_percent(&t, 0), outlaw_tribe = cave_betray_percent(&t, 1);
    t.kind = CAVE_BANDITS;
    CHECK(outlaw_tribe > shepherd_tribe && cave_betray_percent(&t, 1) > outlaw_tribe);
    free(text);
}

// Los tuneles del caminante (docs/PLAN_CUEVAS_GRANDES.md, «El caminante al azar»): cada cueva se cava con un caminante
// que tuerce al azar y el destino llama; la planta es mas honda, las salas y los pasillos mas altos, y los pasillos
// (salvo la bajada) mas enrevesados. Se prueba con cuevas sueltas, de todos los tipos, y siempre las mismas.
static void test_cave_walker(void) {
    static Cave a, b;
    const unsigned seeds[] = { 1206u, 42u, 7u };
    int kinds[CAVE_KINDS] = { 0 }, corridors = 0, tort = 0, tort120 = 0;
    double sum = 0.0;
    float max_ratio = 0.0f;
    CHECK(CAVE_ROOM_HEIGHT >= 12.0f - 1e-3f && CAVE_WALL_HEIGHT >= 8.0f - 1e-3f && CAVE_CORRIDOR_HEIGHT >= 3.8f - 1e-3f &&
          CAVE_VEST_HEIGHT >= 4.4f - 1e-3f && CAVE_DEPTH_MIN >= 26.0f);
    for (int si = 0; si < 3; si++)
        for (int i = 0; i < 16; i++) {
            cave_generate(&a, seeds[si], i, 120.0f + 7.0f * (float)i, -80.0f - 3.0f * (float)i, (si + i) % REGION_COUNT, 1 + (i % 4));
            cave_generate(&b, seeds[si], i, 120.0f + 7.0f * (float)i, -80.0f - 3.0f * (float)i, (si + i) % REGION_COUNT, 1 + (i % 4));
            CHECK(memcmp(&a, &b, sizeof(Cave)) == 0);
            CHECK(cave_layout_valid(&a));
            kinds[a.kind]++;
            // Mas honda y mas alta: la Cisterna pasa de 26 m bajo la boca; las salas y los pasillos, mas altos.
            CHECK(-a.rooms[0].floor_y >= CAVE_DEPTH_MIN - 1.0f);
            CHECK(cave_ceiling(&a, 0, a.rooms[0].floor_y) - a.rooms[0].floor_y >= 2.0f * 12.0f - 1e-3f);
            for (int r = 1; r < a.room_count; r++)
                CHECK(cave_ceiling(&a, r, a.rooms[r].floor_y) - a.rooms[r].floor_y >= 12.0f - 1e-3f);
            CHECK(cave_ceiling(&a, CAVE_IN_CORRIDOR + 1, -2.0f) - (-2.0f) >= 3.8f - 1e-3f);
            CHECK(cave_ceiling(&a, CAVE_VESTIBULE, 0.0f) >= 4.4f - 1e-3f);
            // Los pasillos: todos los que no son la bajada, con vueltas; la mayoria rodea bastante al camino recto.
            for (int k = 1; k < a.corridor_count; k++) {
                float ax, az, ay, bx, bz, by;
                cave_corridor_ends(&a, k, &ax, &az, &ay, &bx, &bz, &by);
                float chord = sqrtf((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
                double ratio = (double)a.corridors[k].length / (double)chord;
                corridors++;
                sum += ratio;
                if (ratio > 1.06) tort++;
                if (ratio > 1.2) tort120++;
                if (ratio > max_ratio) max_ratio = (float)ratio;
            }
        }
    for (int k = 0; k < CAVE_KINDS; k++) CHECK(kinds[k] > 0);
    CHECK(corridors > 0 && tort * 10 >= corridors * 9 && tort120 * 5 >= corridors);
    CHECK(sum / (double)corridors > 1.15 && max_ratio > 1.5f);
}

// ---------------------------------------------------------------- las monturas y los corrales (v0.22.0)
// Las razas (src/sim/animals.h): cada una con su modelo en el inventario y de una especie de montura, siempre la misma
// para el mismo id. Las caravanas van en camellos; en las capitales, la mitad son caballos de guerra; en las aldeas, la
// mitad son mulas y burros; en las tribus del desierto, la mitad son camellos.
static void test_monturas_razas(void) {
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    for (int b = 0; b < BREED_COUNT; b++) {
        const BreedDef *d = breed_def((MountBreed)b);
        CHECK(d != NULL);
        if (!d) continue;
        CHECK(d->model && d->name && d->value > 0.0f && species_def(d->species)->cls == CLASS_MOUNT);
        CHECK(inventory_find(&inv, d->model) != NULL);
    }
    CHECK(breed_def(BREED_COUNT) == NULL);
    int war = 0, village = 0, desert = 0, steppe_tribe_camel = 0;
    for (uint32_t id = 0; id < 400; id++) {
        for (int r = 0; r < REGION_COUNT; r++) {
            CHECK(breed_def(mount_breed_for(r, MPLACE_CARAVAN, id))->species == SPECIES_CAMEL);
            CHECK(mount_breed_for(r, MPLACE_CAPITAL, id * 7u) == mount_breed_for(r, MPLACE_CAPITAL, id * 7u));
        }
        war += mount_breed_for(REGION_STEPPE, MPLACE_CAPITAL, id) == BREED_WARHORSE;
        Species v = breed_def(mount_breed_for(REGION_FOREST, MPLACE_VILLAGE, id))->species;
        village += v == SPECIES_MULE || v == SPECIES_DONKEY;
        desert += breed_def(mount_breed_for(REGION_DESERT, MPLACE_TRIBE, id))->species == SPECIES_CAMEL;
        steppe_tribe_camel += breed_def(mount_breed_for(REGION_STEPPE, MPLACE_TRIBE, id))->species == SPECIES_CAMEL;
    }
    CHECK(war > 140 && war < 260);
    CHECK(village > 140 && village < 260);
    CHECK(desert > 140 && desert < 260);
    CHECK(steppe_tribe_camel == 0); // en la estepa, caballos
    free(text);
}

// Comprar monturas (src/sim/trade.h): de 1 a 4 por dia en los campamentos de las tribus, las aldeas, las capitales y los
// caravasares, las mismas todo el dia; ninguna en los puertos ni en las naves. El caballo es barato en la estepa y caro en
// el bosque; el camello, barato en el desierto; el de guerra vale mas que el estepario.
static void test_monturas_mercado(void) {
    static const MarketKind SELL[4] = { MARKET_TRIBE, MARKET_VILLAGE, MARKET_CAPITAL, MARKET_CARAVAN };
    MountBreed out[MOUNT_OFFER_MAX], again[MOUNT_OFFER_MAX];
    for (int k = 0; k < 4; k++)
        for (int day = 0; day < 20; day++) {
            int n = market_mounts(SELL[k], REGION_STEPPE, 7u, day, out);
            CHECK(n >= 1 && n <= MOUNT_OFFER_MAX);
            CHECK(market_mounts(SELL[k], REGION_STEPPE, 7u, day, again) == n && !memcmp(out, again, sizeof(MountBreed) * (size_t)n));
            for (int i = 0; i < n; i++) CHECK(breed_def(out[i]) != NULL && mount_price(out[i], REGION_STEPPE) > 0);
        }
    int n0 = market_mounts(MARKET_VILLAGE, REGION_FOREST, 3u, 0, out);
    MountBreed first = out[0];
    bool changes = false; // otro dia, otras
    for (int day = 1; day < 10; day++) {
        int n = market_mounts(MARKET_VILLAGE, REGION_FOREST, 3u, day, out);
        changes |= n != n0 || out[0] != first;
    }
    CHECK(changes);
    CHECK(market_mounts(MARKET_PUERTO, REGION_FJORD, 1u, 3, out) == 0);
    CHECK(market_mounts(MARKET_NAVE, REGION_FJORD, 1u, 3, out) == 0);
    CHECK(market_mounts(MARKET_NAVE_CHICA, REGION_FJORD, 1u, 3, out) == 0);
    for (int day = 0; day < 30; day++) {
        int n = market_mounts(MARKET_CARAVAN, REGION_FOREST, 11u, day, out);
        for (int i = 0; i < n; i++) CHECK(breed_def(out[i])->species == SPECIES_CAMEL);
    }
    CHECK(mount_price(BREED_STEPPE, REGION_STEPPE) < mount_price(BREED_STEPPE, REGION_FOREST));
    CHECK(mount_price(BREED_BACTRIAN, REGION_DESERT) < mount_price(BREED_BACTRIAN, REGION_STEPPE));
    CHECK(mount_price(BREED_DONKEY, REGION_DESERT) < mount_price(BREED_DONKEY, REGION_STEPPE));
    CHECK(mount_price(BREED_WARHORSE, REGION_STEPPE) > mount_price(BREED_STEPPE, REGION_STEPPE));
    CHECK(mount_price(BREED_MULE, REGION_FOREST) < mount_price(BREED_STEPPE, REGION_FOREST));
}

// El corral (src/sim/animals.h, AnimalPen): adentro y afuera, la tranquera en el medio del lado +u, cuantos caben, y la
// cerca que choca salvo en la tranquera (la del jugador, en src/main.c, con los mismos tramos).
static void test_corrales_cerca(void) {
    AnimalPen pen = { 100.0f, 50.0f, 0.6f, 5.0f, 5.0f };
    float c = cosf(pen.yaw), s = sinf(pen.yaw), ux = c, uz = -s, vx = s, vz = c; // sus ejes en el mundo
    CHECK(animal_pen_at(&pen, 1, pen.x, pen.z, PEN_MARGIN) == 0);
    CHECK(animal_pen_at(&pen, 1, pen.x + ux * 4.5f, pen.z + uz * 4.5f, 0.0f) == 0);
    CHECK(animal_pen_at(&pen, 1, pen.x + ux * 4.5f, pen.z + uz * 4.5f, PEN_MARGIN) == -1);
    CHECK(animal_pen_at(&pen, 1, pen.x + vx * 6.0f, pen.z + vz * 6.0f, 0.0f) == -1);
    CHECK(animal_pen_at(NULL, 0, pen.x, pen.z, 0.0f) == -1);
    CHECK(animal_pen_room(&pen) == 12);
    float gx, gz;
    animal_pen_gate(&pen, &gx, &gz);
    CHECK(fabsf(gx - (pen.x + ux * 5.0f)) < 1e-3f && fabsf(gz - (pen.z + uz * 5.0f)) < 1e-3f);
    float w[PEN_WALLS][4];
    int nw = animal_pen_walls(&pen, w);
    CHECK(nw == PEN_WALLS);
    SweepShape sh[PEN_WALLS];
    for (int j = 0; j < nw; j++) sh[j] = (SweepShape){ SWEEP_BOX, w[j][0], w[j][1], c, -s, w[j][2], w[j][3], 0.0f };
    // Por la tranquera, de afuera al medio: pasa, a pie y a caballo.
    for (int k = 0; k < 2; k++) {
        float r = k ? 0.55f : 0.35f, x = pen.x + ux * 9.0f, z = pen.z + uz * 9.0f;
        sweep_move(sh, nw, r, &x, &z, -ux * 9.0f, -uz * 9.0f);
        CHECK(sqrtf((x - pen.x) * (x - pen.x) + (z - pen.z) * (z - pen.z)) < 0.05f);
    }
    // Al lado de la tranquera, de frente contra la cerca: se queda afuera.
    float x = pen.x + ux * 9.0f + vx * 3.0f, z = pen.z + uz * 9.0f + vz * 3.0f;
    sweep_move(sh, nw, 0.35f, &x, &z, -ux * 9.0f, -uz * 9.0f);
    CHECK((x - pen.x) * ux + (z - pen.z) * uz > pen.hl);
    // De adentro contra la cerca de atras y la del costado: se queda adentro.
    x = pen.x, z = pen.z;
    sweep_move(sh, nw, 0.35f, &x, &z, -ux * 9.0f, -uz * 9.0f);
    CHECK((x - pen.x) * ux + (z - pen.z) * uz > -pen.hl);
    x = pen.x, z = pen.z;
    sweep_move(sh, nw, 0.35f, &x, &z, vx * 9.0f, vz * 9.0f);
    CHECK((x - pen.x) * vx + (z - pen.z) * vz < pen.hw);
}

// Los encerrados (Animal.penned): el de afuera rodea la cerca y entra por la tranquera, y ya no sale aunque el jugador
// este cerca; bebe del bebedero; el lobo con hambre no lo caza (al suelto, si); sin su corral, o al volverse salvaje,
// deja de estar encerrado; al sacarlo, sigue al jugador.
static void test_corrales_encierro(void) {
    Rng r;
    rng_seed(&r, 31);
    AnimalPen pen = { 0.0f, 0.0f, 0.3f, 5.0f, 5.0f };
    float pc = cosf(pen.yaw), ps = sinf(pen.yaw);
    FaunaHuman hu = { 12.0f, 4.0f, false, false, false, false, false };
    FaunaCtx c = { &hu, 1, 12.0f, 4.0f, false, 0, 0, false, NULL, NULL, true, false, NULL, NULL, NULL, &pen, 1, false, NULL };
    Animal a[2];
    animal_init(&a[0], SPECIES_SHEEP, -12.0f, 3.0f); // detras del corral
    animal_init(&a[1], SPECIES_HORSE, 10.0f, -8.0f); // adelante, a un costado
    a[0].state = ANIMAL_TAMED, a[1].state = ANIMAL_SADDLED;
    Animal wild;
    animal_init(&wild, SPECIES_HORSE, 0, 0);
    CHECK(!animal_pen_in(&wild, &pen));
    CHECK(animal_pen_in(&a[0], &pen) && animal_pen_in(&a[1], &pen));
    CHECK(a[0].penned && a[0].home_x == pen.x && a[0].home_z == pen.z && a[0].mode == MODE_GRAZE);
    bool in[2] = { false, false }, gate[2] = { false, false }, left = false;
    for (int step = 0; step < 6000; step++) { // diez minutos
        fauna_update(a, 2, &c, &r, 0.1f, NULL);
        for (int k = 0; k < 2; k++) {
            float dx = a[k].x - pen.x, dz = a[k].z - pen.z, u = pc * dx - ps * dz, v = ps * dx + pc * dz;
            bool inside = fabsf(u) < pen.hl && fabsf(v) < pen.hw;
            if (inside && !in[k]) gate[k] = u > pen.hl - 0.6f && fabsf(v) < PEN_GATE - 0.3f; // entro por la tranquera
            if (in[k] && !inside) left = true;
            in[k] |= inside;
        }
    }
    CHECK(in[0] && in[1] && gate[0] && gate[1] && !left);
    // El bebedero: encerrado no pasa sed; suelto y sin agua, si.
    Animal t2[2];
    animal_init(&t2[0], SPECIES_SHEEP, 0.0f, 0.0f);
    animal_init(&t2[1], SPECIES_SHEEP, 60.0f, 60.0f);
    t2[0].state = t2[1].state = ANIMAL_TAMED;
    animal_pen_in(&t2[0], &pen);
    t2[0].thirst = t2[1].thirst = 0.5f;
    for (int i = 0; i < 600; i++) fauna_update(t2, 2, &c, &r, 0.5f, NULL);
    CHECK(t2[0].thirst < 0.1f && t2[1].thirst > 0.9f && t2[0].penned);
    // El lobo con hambre no caza al encerrado; al suelto, si (con el jugador lejos: si no, va por el).
    FaunaHuman away = { 500.0f, 500.0f, false, false, false, false, false };
    FaunaCtx cw = c;
    cw.humans = &away, cw.px = cw.pz = 500.0f;
    for (int penned = 1; penned >= 0; penned--) {
        Animal z[2];
        animal_init(&z[0], SPECIES_SHEEP, 0.0f, 0.0f);
        animal_init(&z[1], SPECIES_WOLF, 9.0f, 0.0f);
        z[0].state = ANIMAL_TAMED;
        if (penned) animal_pen_in(&z[0], &pen);
        z[1].hunger = 1.0f;
        bool hunted = false;
        for (int i = 0; i < 300; i++) {
            fauna_update(z, 2, &cw, &r, 0.1f, NULL);
            hunted |= z[1].tkind == TGT_ANIMAL && z[1].target == 0;
        }
        CHECK(hunted == !penned);
        if (penned) CHECK(z[0].state == ANIMAL_TAMED && z[0].h.hp == z[0].h.hp_max);
    }
    // Sin su corral (lo desarmaron): deja de estar encerrado.
    FaunaCtx bare = c;
    bare.pens = NULL, bare.pen_count = 0;
    fauna_update(&t2[0], 1, &bare, &r, 0.1f, NULL);
    CHECK(!t2[0].penned);
    // El que se vuelve salvaje (de hambre) salta la cerca.
    Animal g;
    animal_init(&g, SPECIES_SHEEP, 0.0f, 0.0f);
    g.state = ANIMAL_TAMED;
    animal_pen_in(&g, &pen);
    g.hunger = 2.5f;
    FaunaCtx dry = c;
    dry.grass = false;
    fauna_update(&g, 1, &dry, &r, 0.1f, NULL);
    CHECK(g.state == ANIMAL_WILD && !g.penned);
    // Sacarlo: sigue al jugador, con la casa en el campamento.
    animal_pen_out(&a[1], 20.0f, 30.0f);
    CHECK(!a[1].penned && a[1].home_x == 20.0f && a[1].home_z == 30.0f && a[1].mode == MODE_FOLLOW);
    for (int i = 0; i < 200; i++) fauna_update(&a[1], 1, &c, &r, 0.1f, NULL);
    CHECK(sqrtf((a[1].x - hu.x) * (a[1].x - hu.x) + (a[1].z - hu.z) * (a[1].z - hu.z)) < 6.0f);
}

// ---------------------------------------------------------------- las armas de la gente (v0.23.0)
// El GLB del id del inventario (assets/models/<categoria>/<sub>/<nombre>.glb): si existe.
static bool glb_exists(const char *id) {
    char path[512], tail[INV_ID_LEN];
    snprintf(tail, sizeof(tail), "%s", id);
    for (char *c = tail; *c; c++)
        if (*c == '.') *c = '/';
    snprintf(path, sizeof(path), "%s/assets/models/%s.glb", ESTEPA_SOURCE_DIR, tail);
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

// La calidad de la parada (src/sim/melee.h): de 0 al abrirse la ventana a 1 en el golpe; fuera, 0. La perfecta (los
// ultimos 75 ms) desarma al que golpeo, si estaba armado y la parada entro.
static void test_parada_calidad(void) {
    CHECK(melee_parry_quality(0.0f) == 0.0f && melee_parry_quality(PARRY_WINDOW + 0.01f) == 0.0f && melee_parry_quality(0.3f) == 0.0f);
    CHECK(melee_parry_quality(PARRY_WINDOW) < 0.01f);
    CHECK(melee_parry_quality(0.01f) > 0.95f && melee_parry_quality(0.01f) <= 1.0f);
    CHECK(melee_parry_quality(0.07f) >= PARRY_PERFECT && melee_parry_quality(0.08f) < PARRY_PERFECT); // 75 ms
    float last = 1.0f;
    for (int k = 1; k <= 25; k++) { // cuanto mas cerca del golpe, mejor
        float q = melee_parry_quality(0.01f * (float)k);
        CHECK(q <= last);
        last = q;
    }
    Fighter armed = { 0 }, bare = { 0 };
    armed.armed = true;
    MeleeResult r = { 0 };
    r.landed = true;
    melee_parry_perfect(&r, &armed, 0.9f);
    CHECK(r.disarmed);
    r.disarmed = false;
    melee_parry_perfect(&r, &armed, 0.5f); // buena, no perfecta: no desarma
    CHECK(!r.disarmed);
    melee_parry_perfect(&r, &bare, 0.95f); // sin arma, nada que soltar
    CHECK(!r.disarmed);
    r.landed = false; // la llave que no entro
    melee_parry_perfect(&r, &armed, 0.95f);
    CHECK(!r.disarmed);
}

// Las paradas de la gente (melee_npc_parry): solo el golpe de arma que se ve venir de frente, con un arma en la mano, de
// pie y sin desequilibrio; tantas como su destreza; los jinetes, las fieras y los brutos nunca paran.
static void test_paradas_npc(void) {
    Rng r;
    rng_seed(&r, 77);
    Fighter f = { 0 };
    f.armed = true, f.facing = 1.0f;
    CHECK(melee_npc_parry(&f, MOVE_LIGHT, 1.0f, &r) > 0.0f && melee_npc_parry(&f, MOVE_HEAVY, 1.0f, &r) > 0.0f);
    CHECK(melee_npc_parry(&f, MOVE_GRAPPLE, 1.0f, &r) == 0.0f && melee_npc_parry(&f, MOVE_KICK, 1.0f, &r) == 0.0f);
    CHECK(melee_npc_parry(&f, MOVE_LIGHT, 0.0f, &r) == 0.0f);
    Fighter g = f;
    g.armed = false;
    CHECK(melee_npc_parry(&g, MOVE_LIGHT, 1.0f, &r) == 0.0f); // a puño no para un sable
    g = f, g.staggered = true;
    CHECK(melee_npc_parry(&g, MOVE_LIGHT, 1.0f, &r) == 0.0f);
    g = f, g.down = true;
    CHECK(melee_npc_parry(&g, MOVE_LIGHT, 1.0f, &r) == 0.0f);
    g = f, g.attacking = true;
    CHECK(melee_npc_parry(&g, MOVE_LIGHT, 1.0f, &r) == 0.0f);
    g = f, g.facing = -0.5f; // de espaldas
    CHECK(melee_npc_parry(&g, MOVE_LIGHT, 1.0f, &r) == 0.0f);
    int parried = 0, disarms = 0, n = 20000;
    float lo = 2.0f, hi = -1.0f;
    for (int i = 0; i < n; i++) {
        float q = melee_npc_parry(&f, MOVE_LIGHT, 0.3f, &r);
        if (q <= 0.0f) continue;
        parried++;
        disarms += q >= NPC_PARRY_DISARM;
        lo = fminf(lo, q), hi = fmaxf(hi, q);
    }
    CHECK(parried > n * 27 / 100 && parried < n * 33 / 100); // tantas como su destreza
    CHECK(disarms > parried * 15 / 100 && disarms < parried * 25 / 100 && lo > 0.0f && hi <= 1.0f);
    // La destreza de cada tipo.
    CHECK(enemy_parry_skill(ENEMY_SOLDIER) > enemy_parry_skill(ENEMY_BANDIT) && enemy_parry_skill(ENEMY_BANDIT) > enemy_parry_skill(ENEMY_ARCHER));
    CHECK(enemy_parry_skill(ENEMY_ARCHER) > 0.0f && enemy_parry_skill(ENEMY_HEAVY_INFANTRY) > 0.0f);
    CHECK(enemy_parry_skill(ENEMY_RIDER) == 0.0f && enemy_parry_skill(ENEMY_HORSE_ARCHER) == 0.0f && enemy_parry_skill(ENEMY_CHARIOT) == 0.0f);
    CHECK(enemy_parry_skill(ENEMY_BEAST) == 0.0f && enemy_parry_skill(ENEMY_BRUTE) == 0.0f);
    for (int k = 0; k < ENEMY_COUNT; k++) CHECK(enemy_parry_skill((EnemyKind)k) >= 0.0f && enemy_parry_skill((EnemyKind)k) < 0.5f);
}

// Las armas de la tribu por oficio (squad_arms) y las de los brutos (quemada_bruto_arma): todas en el inventario; los de
// las armas, con escudo; los campeones, la guja a dos manos; los brutos, una grande de cuerpo a cuerpo con su modelo. Lo
// que todavia no tiene modelo se ve como su suplente (inv_stand_in), que si lo tiene.
static void test_armas_gente(void) {
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    for (int role = 0; role < ROLE_COUNT; role++)
        for (int id = 1; id <= 6; id++) {
            SquadArms a = squad_arms((Role)role, false, id), b = squad_arms((Role)role, false, id);
            CHECK(a.weapon && inventory_find(&inv, a.weapon) && a.weapon == b.weapon && a.shield == b.shield); // siempre lo mismo
            CHECK(!a.shield || inventory_find(&inv, a.shield)->hands == INV_HANDS_SHIELD);
            CHECK(a.parry > 0.0f && a.parry < 0.5f);
            bool arms = role == ROLE_SOLDIER || role == ROLE_GUARD || role == ROLE_LIEUTENANT;
            CHECK((a.shield != NULL) == arms); // el escudo, solo el oficio de las armas
            CHECK(weapon_stats(a.weapon).damage > weapon_stats("").damage); // nadie a puño
        }
    SquadArms champ = squad_arms(ROLE_NONE, true, 3), cook = squad_arms(ROLE_COOK, false, 3), soldier = squad_arms(ROLE_SOLDIER, false, 3);
    CHECK(!strcmp(champ.weapon, "arma.larga.guja") && inventory_find(&inv, champ.weapon)->hands == INV_HANDS_TWO && !champ.shield);
    CHECK(champ.parry > soldier.parry && soldier.parry > cook.parry);
    // Los brutos: su arma grande, a dos manos y a x1,6; la base de su tipo, sin arma (test_quemadas_brutos).
    CHECK(fabsf(QUEMADA_BRUTO_ESCALA - 1.6f) < 1e-6f);
    int kinds = 0;
    const char *seen[QUEMADA_BRUTO_MODELOS];
    for (int m = 0; m < QUEMADA_BRUTO_MODELOS; m++) {
        const char *w = quemada_bruto_arma(m);
        const InvItem *it = w ? inventory_find(&inv, w) : NULL;
        CHECK(it != NULL && !strncmp(w, "arma.", 5) && strncmp(w, "arma.distancia.", 15) != 0 && glb_exists(w));
        CHECK(weapon_stats(w).damage >= 20.0f); // de las grandes: la maza, el hacha, la espada larga, la alabarda
        bool fresh = true;
        for (int k = 0; k < kinds; k++) fresh &= strcmp(seen[k], w) != 0;
        if (fresh) seen[kinds++] = w;
    }
    CHECK(kinds == 4 && quemada_bruto_arma(-1) == quemada_bruto_arma(0));
    // Los suplentes: lo que falta, con uno de su clase que tiene modelo.
    static const char *const MISSING[] = { "escudo.mano.mimbre", "escudo.grande.paves", "arma.larga.guja", "arma.corta.daga_anillo",
                                           "arma.corta.sable_acero", "arma.larga.lanza_bronce", "arma.corta.akinakes", "arma.distancia.arco_compuesto" };
    for (size_t i = 0; i < sizeof(MISSING) / sizeof(MISSING[0]); i++) {
        const char *s = inv_stand_in(MISSING[i]);
        CHECK(s && inventory_find(&inv, s) && glb_exists(s) && !strncmp(s, MISSING[i], 5)); // de la misma clase (arma o escudo)
    }
    CHECK(inv_stand_in("arma.corta.sable") == NULL && inv_stand_in("utileria.objeto.vela") == NULL && inv_stand_in(NULL) == NULL);
    inventory_free(&inv);
    free(text);
}

// Las armas largas (src/sim/storage.h): se levantan del suelo con F hasta 5 m (las demas cosas, hasta 1,2 m) y la lanza,
// la guja, la alabarda y el paves van atados a la mochila; la pica (4,5 m) no se guarda: se lleva en brazos.
static void test_armas_largas(void) {
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    const InvItem *lanza = inventory_find(&inv, "arma.larga.lanza"), *pica = inventory_find(&inv, "arma.larga.pica");
    const InvItem *paves = inventory_find(&inv, "escudo.grande.paves"), *troncos = inventory_find(&inv, "utileria.material.troncos");
    const InvItem *hierba = inventory_find(&inv, "mapa.vegetacion.hierba_alta"), *sable = inventory_find(&inv, "arma.corta.sable");
    CHECK(lanza && pica && paves && troncos && hierba && sable);
    if (!lanza || !pica || !paves || !troncos || !hierba || !sable) return;
    CHECK(item_takeable(lanza) && item_takeable(pica) && item_takeable(paves) && item_takeable(sable));
    CHECK(!item_takeable(troncos) && !item_takeable(hierba)); // lo grande que no es un arma, no
    CHECK(item_strapped(lanza) && item_strapped(paves) && !item_strapped(pica) && !item_strapped(troncos));
    Bag pack, pockets;
    bag_init(&pack, BAG_BACKPACK, 0.0f);
    bag_init(&pockets, BAG_POCKETS, 0.0f);
    CHECK(bag_add(&pack, &inv, "arma.larga.lanza", 1, 1.0f) == 1 && bag_add(&pack, &inv, "arma.larga.alabarda", 1, 1.0f) == 1);
    CHECK(bag_add(&pack, &inv, "arma.larga.pica", 1, 1.0f) == 0); // ni atada
    CHECK(bag_add(&pack, &inv, "utileria.material.troncos", 1, 1.0f) == 0); // un tronco sigue sin entrar
    CHECK(bag_add(&pockets, &inv, "arma.larga.lanza", 1, 1.0f) == 0); // en los bolsillos, no
    inventory_free(&inv);
    free(text);
}

// La escena de la entrada a la cueva (src/sim/cave_cine.h): fases en orden, espada y antorcha salen a su tiempo,
// la antorcha prende antes de caminar, el paso va de delante de la boca al umbral y el negro cierra la escena.
static void test_cave_cine_entry(void) {
    CaveCine c;
    cave_cine_start(&c, 0.0f, 0.0f);
    CHECK(c.phase == CAVE_CINE_SETTLE && !c.done);
    CHECK(c.fade > 0.99f); // arranca en negro y se abre
    CHECK(!c.sword_out && !c.torch_out && !c.torch_lit && c.z == CAVE_CINE_START_Z);
    CHECK(cave_cine_clip(&c) && !strcmp(cave_cine_clip(&c), "idle"));
    for (int i = 0; i < 100 && c.phase == CAVE_CINE_SETTLE; i++) cave_cine_advance(&c, 0.01f);
    CHECK(c.phase == CAVE_CINE_SWORD && c.fade == 0.0f && !c.sword_out);
    CHECK(cave_cine_clip(&c) && !strcmp(cave_cine_clip(&c), "desenfundar"));
    cave_cine_advance(&c, 0.2f);
    CHECK(!c.sword_out && !c.torch_out);
    cave_cine_advance(&c, 0.2f);
    CHECK(c.sword_out && !c.torch_out && !c.torch_lit); // la espada sale a la mano; la antorcha sigue guardada
    for (int i = 0; i < 100 && c.phase == CAVE_CINE_SWORD; i++) cave_cine_advance(&c, 0.01f);
    CHECK(c.phase == CAVE_CINE_TORCH && c.sword_out && !c.torch_out && !c.torch_lit);
    CHECK(cave_cine_clip(&c) && !strcmp(cave_cine_clip(&c), "encender"));
    cave_cine_advance(&c, CAVE_CINE_LIGHT_S * CAVE_CINE_TORCH_AT + 0.05f);
    CHECK(c.torch_out && !c.torch_lit);
    cave_cine_advance(&c, CAVE_CINE_LIGHT_S * (CAVE_CINE_LIGHT_AT - CAVE_CINE_TORCH_AT) + 0.05f);
    CHECK(c.torch_out && c.torch_lit && c.sword_out);
    for (int i = 0; i < 200 && c.phase == CAVE_CINE_TORCH; i++) cave_cine_advance(&c, 0.01f);
    CHECK(c.phase == CAVE_CINE_WALK && c.sword_out && c.torch_out && c.torch_lit);
    CHECK(c.z >= CAVE_CINE_START_Z && c.z < CAVE_CINE_START_Z + 0.05f && c.fade < 0.01f);
    CHECK(cave_cine_clip(&c) && !strcmp(cave_cine_clip(&c), "acechar"));
    cave_cine_advance(&c, CAVE_CINE_WALK_S * 0.5f);
    float half = c.z;
    CHECK(half > CAVE_CINE_START_Z && half < CAVE_CINE_END_Z && c.fade < 0.01f);
    cave_cine_advance(&c, CAVE_CINE_WALK_S * 0.30f);
    CHECK(c.z > half && c.fade > 0.0f && c.fade < 1.0f);
    cave_cine_advance(&c, CAVE_CINE_WALK_S);
    CHECK(c.phase == CAVE_CINE_DONE && c.done && c.fade == 1.0f && c.z == CAVE_CINE_END_Z);
    CHECK(c.sword_out && c.torch_out && c.torch_lit);
    float total = c.total;
    cave_cine_advance(&c, 1.0f);
    CHECK(c.phase == CAVE_CINE_DONE && c.total == total); // terminada, no sigue
    // A 60 fps y con duraciones propias: nada retrocede, la antorcha prende antes de caminar y el negro queda en 0..1.
    CaveCine a;
    cave_cine_start(&a, 0.6f, 1.2f);
    bool mono = true, walk_seen = false, walk_lit = false, fade_ok = true;
    bool sw = false, to = false, tl = false;
    float pz = CAVE_CINE_START_Z;
    for (int i = 0; i < 1000 && !a.done; i++) {
        cave_cine_advance(&a, 1.0f / 60.0f);
        if (a.fade < 0.0f || a.fade > 1.0f) fade_ok = false;
        if (a.z < pz - 1e-5f || (sw && !a.sword_out) || (to && !a.torch_out) || (tl && !a.torch_lit)) mono = false;
        pz = a.z, sw = sw || a.sword_out, to = to || a.torch_out, tl = tl || a.torch_lit;
        if (a.phase == CAVE_CINE_WALK && !walk_seen) walk_seen = true, walk_lit = a.sword_out && a.torch_out && a.torch_lit;
    }
    CHECK(a.done && mono && fade_ok && walk_seen && walk_lit);
    CHECK(a.z == CAVE_CINE_END_Z && a.fade == 1.0f);
    float side = 0.0f, back = 0.0f, ahead = 0.0f, h = 0.0f, lh = 0.0f;
    cave_cine_camera(&a, &side, &back, &ahead, &h, &lh);
    CHECK(side > 0.0f && back > 0.0f && ahead > 0.0f && h > lh && lh > 0.0f); // de costado, un poco atras y arriba
    float t0 = a.total;
    cave_cine_advance(&a, 0.0f);
    CHECK(a.total == t0);
}

// Saltar la escena de la entrada (cave_cine_skip): desde cualquier fase pasa al negro del final, con la espada y la
// antorcha encendida ya en las manos, y la escena termina en CAVE_CINE_FADE_S. Saltar cuando el negro ya cae no cambia
// nada. La camara mira entre el jugador y la boca: mas adelante cuanto mas le falta hasta el umbral.
static void test_cave_cine_skip(void) {
    for (int fase = CAVE_CINE_SETTLE; fase <= CAVE_CINE_WALK; fase++) {
        CaveCine c;
        cave_cine_start(&c, 0.0f, 0.0f);
        for (int i = 0; i < 400 && c.phase != (CaveCinePhase)fase; i++) cave_cine_advance(&c, 0.05f);
        cave_cine_advance(&c, 0.01f);
        CHECK(c.phase == (CaveCinePhase)fase);
        cave_cine_skip(&c);
        CHECK(c.phase == CAVE_CINE_WALK && c.sword_out && c.torch_out && c.torch_lit && !c.done);
        float t = 0.0f;
        for (int i = 0; i < 600 && !c.done; i++) cave_cine_advance(&c, 1.0f / 60.0f), t += 1.0f / 60.0f;
        CHECK(c.done && fabsf(t - CAVE_CINE_FADE_S) < 0.05f && c.z == CAVE_CINE_END_Z);
    }
    CaveCine d;
    cave_cine_start(&d, 0.0f, 0.0f);
    cave_cine_skip(&d);
    cave_cine_advance(&d, 0.5f);
    float z = d.z, fade = d.fade, tt = d.t;
    cave_cine_skip(&d);
    CHECK(d.z == z && d.fade == fade && d.t == tt && d.fade > 0.0f);
    CaveCine e;
    cave_cine_start(&e, 0.0f, 0.0f);
    float a0 = 0.0f, a1 = 0.0f, nada = 0.0f;
    cave_cine_camera(&e, &nada, &nada, &a0, &nada, &nada);
    cave_cine_skip(&e);
    for (int i = 0; i < 100 && !e.done; i++) cave_cine_advance(&e, 0.1f);
    cave_cine_camera(&e, &nada, &nada, &a1, &nada, &nada);
    CHECK(e.done && a0 > a1 + 2.0f && fabsf(a1 - CAVE_CINE_CAM_AHEAD) < 1e-4f);
}

// El agua abierta (world_river_open, world_lake_open), por la cadena: el mar y el canal si; el cañon del desierto y el
// borde, no; un lago, segun su desborde; un tramo que sigue o se junta, segun el siguiente. Y los naufragios de cada mundo
// (v0.27.0, docs/MUNDO.md, «Los naufragios»): en seco, donde se llega, en llano y sin nieve; a unos metros de la orilla de
// su agua, que esta hacia (ux, uz) (la de un lago o un rio, abierta); de lado a la orilla; lejos del campamento, de los
// pueblos, de las tribus y de los lugares, y entre si; de las cuatro aguas y de las cuatro piezas; y siempre los mismos.
static void test_naufragios_mundo(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    static const WaterKind AGUA[WRECK_SHORES] = { WATER_SEA, WATER_CANAL, WATER_LAKE, WATER_RIVER };
    static World otro;
    int cadena = 0, abiertos = 0, cerrados = 0, lagos_abiertos = 0, total = 0, pocos = 0, orillas[WRECK_SHORES] = { 0 };
    int piezas[WRECK_KINDS] = { 0 }, rumbo = 0, afuera = 0, mojados = 0, empinados = 0, sin_agua = 0, otra_agua = 0, cerrada = 0;
    int de_lado = 0, juntos = 0, cerca = 0, distinto = 0;
    for (size_t si = 0; si < sizeof(SEEDS) / sizeof(SEEDS[0]); si++) {
        const World *w = world_for_seed(SEEDS[si]);
        for (int i = 0; i < w->river_count; i++) {
            const River *rv = &w->rivers[i];
            bool open = world_river_open(w, i), want = false;
            switch (rv->end) {
            case RIVER_TO_SEA:
            case RIVER_TO_CANAL: want = true; break;
            case RIVER_TO_LAKE: want = world_lake_open(w, rv->into); break;
            case RIVER_TO_RIVER:
            case RIVER_TO_NEXT: want = world_river_open(w, rv->into); break;
            default: want = false; break;
            }
            cadena += open != want;
            abiertos += open, cerrados += !open;
        }
        for (int i = 0; i < w->lake_count; i++) {
            cadena += world_lake_open(w, i) != world_river_open(w, w->lakes[i].outflow);
            lagos_abiertos += world_lake_open(w, i);
        }
        cadena += world_river_open(w, -1) + world_river_open(w, w->river_count) + world_lake_open(w, -1) + world_lake_open(w, w->lake_count);
        CHECK(w->wreck_count >= 0 && w->wreck_count <= WRECKS_MAX);
        pocos += w->wreck_count < 10;
        for (int k = 0; k < w->wreck_count; k++) {
            const Wreck *wr = &w->wrecks[k];
            total++;
            if ((unsigned)wr->shore >= WRECK_SHORES || (unsigned)wr->kind >= WRECK_KINDS) {
                rumbo++;
                continue;
            }
            orillas[wr->shore]++, piezas[wr->kind]++;
            rumbo += fabsf(wr->ux * wr->ux + wr->uz * wr->uz - 1.0f) > 0.01f;
            float cx = wr->x, cz = wr->z;
            afuera += world_clamp(w, &cx, &cz);
            mojados += world_water(w, wr->x, wr->z, WORLD_WRECK_FLOOD, NULL) > world_height(w, wr->x, wr->z) - 0.05f;
            empinados += world_relief(w, wr->x, wr->z, 3.0f) > 1.6f || world_height(w, wr->x, wr->z) > w->camp_height + WORLD_SNOW_FREE;
            // El agua de su orilla, hacia (ux, uz): a WORLD_WRECK_DRY m (o algo mas, donde la orilla no se alcanza).
            float d = 0.25f;
            WaterKind kk = WATER_NONE;
            for (; d <= 18.0f; d += 0.25f) {
                float x = wr->x + wr->ux * d, z = wr->z + wr->uz * d;
                if (world_water(w, x, z, WORLD_WRECK_FLOOD, &kk) > world_height(w, x, z) - 0.05f) break;
            }
            sin_agua += d > 18.0f || d < WORLD_WRECK_DRY - 0.75f;
            otra_agua += d <= 18.0f && kk != AGUA[wr->shore];
            if (d <= 18.0f && (wr->shore == WRECK_LAKE || wr->shore == WRECK_RIVER)) {
                WaterBodies b;
                world_water_bodies(w, wr->x + wr->ux * (d + 0.5f), wr->z + wr->uz * (d + 0.5f), &b);
                bool open = wr->shore == WRECK_LAKE && world_lake_open(w, b.lake);
                for (int r = 0; r < WATER_RIVERS_HERE && wr->shore == WRECK_RIVER; r++) open = open || world_river_open(w, b.river[r]);
                cerrada += !open;
            }
            // De lado a la orilla: su largo (su X: cosf(yaw), -sinf(yaw)), a menos de 25 grados de ella.
            de_lado += fabsf(cosf(wr->yaw) * wr->ux - sinf(wr->yaw) * wr->uz) > 0.43f;
            cerca += hypotf(wr->x, wr->z) < 300.0f;
            for (int o = 0; o < w->settlement_count; o++) cerca += hypotf(w->settlements[o].x - wr->x, w->settlements[o].z - wr->z) < 150.0f;
            for (int o = 0; o < w->tribe_count; o++) cerca += hypotf(w->tribes[o].x - wr->x, w->tribes[o].z - wr->z) < 100.0f;
            for (int o = 0; o < w->site_count; o++) cerca += hypotf(w->sites[o].x - wr->x, w->sites[o].z - wr->z) < 80.0f;
            for (int o = 0; o < w->cave_count; o++) cerca += hypotf(w->caves[o].x - wr->x, w->caves[o].z - wr->z) < 50.0f;
            for (int o = 0; o < w->den_count; o++) cerca += hypotf(w->dens[o].x - wr->x, w->dens[o].z - wr->z) < 50.0f;
            for (int o = 0; o < k; o++) juntos += hypotf(w->wrecks[o].x - wr->x, w->wrecks[o].z - wr->z) < WORLD_WRECK_APART;
        }
        if (si == 0) { // siempre los mismos
            world_generate(&otro, SEEDS[si]);
            distinto += otro.wreck_count != w->wreck_count;
            for (int k = 0; k < w->wreck_count && k < otro.wreck_count; k++) {
                const Wreck *a = &w->wrecks[k], *b = &otro.wrecks[k];
                distinto += a->x != b->x || a->z != b->z || a->yaw != b->yaw || a->kind != b->kind || a->shore != b->shore || a->seed != b->seed;
            }
        }
    }
    CHECK(cadena == 0 && abiertos > 0 && cerrados > 0 && lagos_abiertos > 0);
    CHECK(pocos == 0 && total >= 6 * 12 && rumbo == 0 && afuera == 0 && mojados == 0 && empinados == 0);
    CHECK(sin_agua == 0 && otra_agua == 0 && cerrada == 0 && de_lado == 0 && juntos == 0 && cerca == 0 && distinto == 0);
    for (int k = 0; k < WRECK_SHORES; k++) CHECK(orillas[k] > 0);
    for (int k = 0; k < WRECK_KINDS; k++) CHECK(piezas[k] > 0);
    CHECK(orillas[WRECK_SEA] >= orillas[WRECK_CANAL] && orillas[WRECK_SEA] >= orillas[WRECK_LAKE]); // el mar, el que mas
}

// Lo que hay en cada naufragio: su pieza (del inventario) y, a veces, la pila de anforas (junto al casco y al pecio, en
// seco); sus esqueletos (de 0 a 3), en seco, del lado de la tierra, separados y tendidos del todo (RESTOS_POSTURAS); y su
// botin, de cosas del inventario y sin repetir: la plata primero (mas en el mar), el cobre de los lingotes del pecio, la gema de
// su agua (perlas y coral en el mar; ambar en lo demas), las joyas y lo de bronce de los muertos. Siempre lo mismo.
static void test_naufragios_restos_botin(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    for (int k = 0; k < WRECK_KINDS; k++) {
        const InvItem *it = inventory_find(&inv, naufragio_pieza_id((WreckKind)k));
        CHECK(it != NULL && !strcmp(it->category, "utileria"));
        for (int o = 0; o < k; o++) CHECK(strcmp(naufragio_pieza_id((WreckKind)k), naufragio_pieza_id((WreckKind)o)) != 0);
    }
    CHECK(!strcmp(naufragio_pieza_id(WRECK_KINDS), naufragio_pieza_id(WRECK_CASCO)));
    const InvItem *esqueleto = inventory_find(&inv, ESQUELETO_ID);
    CHECK(esqueleto != NULL && !strcmp(esqueleto->category, "personaje"));
    int naufragios = 0, con[NAUFRAGIO_RESTOS + 1] = { 0 }, restos = 0, malos = 0, posturas[RESTOS_POSTURAS] = { 0 };
    int anforas = 0, anforas_malas = 0, botin_malo = 0, ajenas = 0, sin_plata = 0, plata_mal = 0, pecio_sin_cobre = 0;
    int gema_mal = 0, bronce_sin_muertos = 0, perlas = 0, ambar = 0, oro = 0, bronces = 0, joyas = 0, cambia = 0, corto = 0;
    for (size_t si = 0; si < sizeof(SEEDS) / sizeof(SEEDS[0]); si++) {
        const World *w = world_for_seed(SEEDS[si]);
        for (int i = 0; i < w->wreck_count; i++) {
            const Wreck *wr = &w->wrecks[i];
            naufragios++;
            Resto rs[NAUFRAGIO_RESTOS + 2], otra[NAUFRAGIO_RESTOS + 2];
            int n = naufragio_restos(w, wr, rs, NAUFRAGIO_RESTOS + 2);
            cambia += naufragio_restos(w, wr, otra, NAUFRAGIO_RESTOS + 2) != n || (n > 0 && memcmp(rs, otra, sizeof(Resto) * (size_t)n) != 0);
            corto += naufragio_restos(w, wr, otra, 1) > 1;
            if (n < 0 || n > NAUFRAGIO_RESTOS) {
                malos++;
                continue;
            }
            con[n]++, restos += n;
            for (int k = 0; k < n; k++) {
                float dx = rs[k].x - wr->x, dz = rs[k].z - wr->z, d = hypotf(dx, dz);
                malos += d < 2.9f || d > 5.6f || dx * wr->ux + dz * wr->uz > -1.5f; // pasada la borda, del lado de la tierra
                malos += world_water(w, rs[k].x, rs[k].z, WORLD_WRECK_FLOOD, NULL) > world_height(w, rs[k].x, rs[k].z) - 0.05f;
                if (rs[k].postura < 0 || rs[k].postura >= RESTOS_POSTURAS) malos++; // tendidos del todo
                else posturas[rs[k].postura]++;
                for (int o = 0; o < k; o++) malos += hypotf(rs[o].x - rs[k].x, rs[o].z - rs[k].z) < 1.6f;
            }
            float ax = 0.0f, az = 0.0f, ayaw = 0.0f, bx = 0.0f, bz = 0.0f, byaw = 0.0f;
            bool hay = naufragio_anforas(w, wr, &ax, &az, &ayaw);
            cambia += hay != naufragio_anforas(w, wr, &bx, &bz, &byaw) || (hay && (ax != bx || az != bz || ayaw != byaw));
            if (hay) {
                anforas++;
                anforas_malas += (wr->kind != WRECK_CASCO && wr->kind != WRECK_PECIO) || hypotf(ax - wr->x, az - wr->z) > 5.3f; // a un extremo
                anforas_malas += world_water(w, ax, az, WORLD_WRECK_FLOOD, NULL) > world_height(w, ax, az) - 0.05f;
            }
            CaveLoot b[NAUFRAGIO_BOTIN + 2], b2[NAUFRAGIO_BOTIN + 2];
            int nb = naufragio_botin(w, wr, b, NAUFRAGIO_BOTIN + 2), nb2 = naufragio_botin(w, wr, b2, NAUFRAGIO_BOTIN + 2);
            cambia += nb != nb2;
            for (int k = 0; k < nb && k < nb2; k++) cambia += strcmp(b[k].id, b2[k].id) != 0 || b[k].count != b2[k].count;
            corto += naufragio_botin(w, wr, b2, 2) != (nb < 2 ? nb : 2);
            botin_malo += nb < 1 || nb > NAUFRAGIO_BOTIN;
            if (nb < 1) continue;
            bool mar = wr->shore == WRECK_SEA;
            sin_plata += strcmp(b[0].id, "utileria.material.plata") != 0;
            plata_mal += mar ? b[0].count < 12 || b[0].count > 40 : b[0].count < 6 || b[0].count > 20;
            if (wr->kind == WRECK_PECIO) pecio_sin_cobre += nb < 2 || strcmp(b[1].id, "utileria.material.lingote_cobre") != 0 || b[1].count < 2 || b[1].count > 5;
            for (int k = 0; k < nb; k++) {
                ajenas += inventory_find(&inv, b[k].id) == NULL;
                botin_malo += b[k].count < 1;
                for (int o = 0; o < k; o++) botin_malo += !strcmp(b[o].id, b[k].id);
                bool perla = !strcmp(b[k].id, "utileria.gema.perla") || !strcmp(b[k].id, "utileria.gema.coral");
                bool amb = !strcmp(b[k].id, "utileria.gema.ambar");
                bool bronce = !strcmp(b[k].id, "armadura.casco.bronce") || !strcmp(b[k].id, "arma.corta.sable_bronce");
                gema_mal += (perla && !mar) || (amb && mar);
                bronce_sin_muertos += bronce && n == 0;
                perlas += perla, ambar += amb, bronces += bronce;
                joyas += !strncmp(b[k].id, "accesorio.", 10);
                oro += !strncmp(b[k].id, "accesorio.", 10) && strstr(b[k].id, ".oro") != NULL;
            }
        }
    }
    inventory_free(&inv);
    free(text);
    int np = 0;
    for (int k = 0; k < RESTOS_POSTURAS; k++) np += posturas[k] > 0;
    CHECK(naufragios >= 6 * 12 && malos == 0 && cambia == 0 && corto == 0);
    CHECK(con[0] > 0 && con[1] > 0 && con[2] > 0 && con[3] > 0 && restos >= naufragios && np == RESTOS_POSTURAS);
    CHECK(anforas > 0 && anforas_malas == 0);
    CHECK(botin_malo == 0 && ajenas == 0 && sin_plata == 0 && plata_mal == 0 && pecio_sin_cobre == 0 && gema_mal == 0 && bronce_sin_muertos == 0);
    CHECK(perlas > 0 && ambar > 0 && oro > 0 && bronces > 0 && joyas > naufragios / 4);
}

// Los restos de las ruinas (restos_en_sitio): solo en la fortaleza derruida (de 3 a 6), la ciudad enterrada (2 a 4), el
// kurgan (1 o 2) y el asentamiento antiguo (2 a 4); en seco y separados; afuera del tumulo y de la ciudad; en la
// fortaleza, sin pieza encima (muralla_obstaculos, muralla_adarve); en el asentamiento, lejos de los muros de su planta.
// Siempre los mismos. Y, en las tierras quemadas, uno de cada cuatro caidos es un esqueleto (quemada_cuerpo_esqueleto).
static void test_restos_ruinas(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u, 1984u, 2024u, 31337u };
    static Muralla m;
    static AncientPlan plan;
    int ruinas = 0, restos = 0, pocos = 0, otros = 0, malos = 0, encima = 0, cambia = 0, por_tipo[SITE_KINDS] = { 0 };
    for (size_t si = 0; si < sizeof(SEEDS) / sizeof(SEEDS[0]); si++) {
        const World *w = world_for_seed(SEEDS[si]);
        CHECK(restos_en_sitio(w, -1, NULL, 0) == 0 && restos_en_sitio(w, w->site_count, NULL, 0) == 0);
        for (int i = 0; i < w->site_count; i++) {
            const WorldSite *st = &w->sites[i];
            Resto rs[RESTOS_SITIO + 2], otra[RESTOS_SITIO + 2];
            int n = restos_en_sitio(w, i, rs, RESTOS_SITIO + 2);
            cambia += restos_en_sitio(w, i, otra, RESTOS_SITIO + 2) != n || (n > 0 && memcmp(rs, otra, sizeof(Resto) * (size_t)n) != 0);
            int lo = 0, hi = 0;
            float r0 = 0.0f, r1 = 1e9f;
            switch (st->kind) {
            case SITE_RUINED_FORT: lo = 3, hi = 6, r1 = 23.6f; break;
            case SITE_BURIED_CITY: lo = 2, hi = 4, r0 = 17.4f, r1 = 23.1f; break;
            case SITE_KURGAN: lo = 1, hi = 2, r0 = 11.4f, r1 = 14.6f; break;
            case SITE_ANCIENT_TOWN: lo = 2, hi = 4, r1 = 1.42f * ANC_HALF; break;
            default: otros += n != 0; continue;
            }
            ruinas++, restos += n, por_tipo[st->kind] += n;
            pocos += n < lo - 1 || n > hi; // (alguno puede no caber)
            if (st->kind == SITE_RUINED_FORT) muralla_sitio(w, i, &m);
            if (st->kind == SITE_ANCIENT_TOWN) ancient_plan(&plan, bk_variant_seed(BK_RUIN_TOWN, st->region, bk_site_variant(st->x, st->z)));
            float c = cosf(st->yaw), s = sinf(st->yaw);
            for (int k = 0; k < n; k++) {
                float dx = rs[k].x - st->x, dz = rs[k].z - st->z, d = hypotf(dx, dz);
                malos += d < r0 || d > r1 || rs[k].postura < 0 || rs[k].postura >= RESTOS_POSTURAS;
                malos += world_water(w, rs[k].x, rs[k].z, WORLD_WRECK_FLOOD, NULL) > world_height(w, rs[k].x, rs[k].z) - 0.05f;
                for (int o = 0; o < k; o++) malos += hypotf(rs[o].x - rs[k].x, rs[o].z - rs[k].z) < 1.8f;
                if (st->kind == SITE_RUINED_FORT) {
                    SweepShape sh[4];
                    float y = world_height(w, rs[k].x, rs[k].z);
                    encima += muralla_obstaculos(&m, rs[k].x, rs[k].z, y, 1.0f, sh, 4) > 0 || muralla_adarve(&m, rs[k].x, rs[k].z, y, NULL) > -1e8f;
                }
                if (st->kind == SITE_ANCIENT_TOWN) // de vuelta a la planta: lx a lo largo de (c, -s), lz de (s, c)
                    encima += ancient_wall_at(&plan, dx * c - dz * s, dx * s + dz * c);
            }
        }
    }
    CHECK(ruinas >= 6 * 5 && restos >= ruinas * 2 && pocos == 0 && otros == 0 && malos == 0 && encima == 0 && cambia == 0);
    CHECK(por_tipo[SITE_RUINED_FORT] > 0 && por_tipo[SITE_BURIED_CITY] > 0 && por_tipo[SITE_KURGAN] > 0 && por_tipo[SITE_ANCIENT_TOWN] > 0);
    int esqueletos = 0;
    for (int i = 0; i < 4000; i++) {
        esqueletos += quemada_cuerpo_esqueleto(1206u, i);
        CHECK(quemada_cuerpo_esqueleto(1206u, i) == quemada_cuerpo_esqueleto(1206u, i));
    }
    CHECK(esqueletos > 4000 / 5 && esqueletos < 4000 * 3 / 10);
    int iguales = 0;
    for (int i = 0; i < 200; i++) iguales += quemada_cuerpo_esqueleto(1206u, i) == quemada_cuerpo_esqueleto(7u, i);
    CHECK(iguales < 190); // otra semilla, otros
}

// El lingote de cobre: se funde en el horno de bronce (dos de mineral y uno de carbon), vale mas que lo que lleva y menos
// que el bronce, se compra barato en el altiplano y caro en la estepa y el desierto, y pesa como los demas metales.
static void test_lingote_cobre(void) {
    const char *ID = "utileria.material.lingote_cobre";
    const CraftDef *d = craft_def(CRAFT_SMELT_COPPER);
    CHECK(d != NULL);
    if (!d) return;
    CHECK(!strcmp(d->produces, ID) && !strcmp(d->building, "estructura.campamento.horno_bronce") && d->role == ROLE_SMITH && !d->fails);
    CHECK(!strcmp(d->mats[0].id, "utileria.material.cobre") && d->mats[0].count == 2);
    CHECK(d->mats[1].id && !strcmp(d->mats[1].id, "utileria.material.carbon") && d->mats[1].count == 1 && !d->mats[2].id);
    float v = item_value(ID);
    CHECK(v > 2.0f * item_value("utileria.material.cobre") + item_value("utileria.material.carbon"));
    CHECK(v < item_value("utileria.material.bronce"));
    CHECK(price_factor(ID, REGION_HIGHLAND) < 1.0f && price_factor(ID, REGION_STEPPE) > 1.0f && price_factor(ID, REGION_DESERT) > 1.0f);
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    const InvItem *it = inventory_find(&inv, ID);
    CHECK(it != NULL && fabsf(item_kg(it) - item_kg(inventory_find(&inv, "utileria.material.bronce"))) < 1e-4f);
    inventory_free(&inv);
    free(text);
}

// Los esqueletos de las cuevas. Los del suelo (CDEC_SKELETON): en casi todas las abandonadas, de uno a tres, y en algunas de
// las de fieras, uno; en las habitadas, ninguno. Van al final del decorado (lo de antes no se mueve), tendidos en el suelo de
// su sala sin llegar a su pared y sin tapar el paso; el primero de una abandonada, casi siempre junto a lo que cayo del
// agujero de la boveda, si lo hay. Los presos muertos (cave_cell_remains): solo en celdas vacias, sentados con la espalda a
// CAVE_REMAINS_DEPTH de la celda y mirando a la sala, mas seguido en las abandonadas. Siempre lo mismo.
static void test_cuevas_esqueletos(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u };
    static CaveDecor d[CAVE_DECOR_MAX], d2[CAVE_DECOR_MAX];
    int ruins = 0, ruins_with = 0, lairs = 0, lairs_with = 0, bad = 0, order = 0, others = 0, by_shaft = 0, shafts = 0, changes = 0;
    int cells_ruin = 0, dead_ruin = 0, cells_lived = 0, dead_lived = 0, cell_bad = 0;
    for (size_t si = 0; si < sizeof(SEEDS) / sizeof(SEEDS[0]); si++) {
        const World *w = world_for_seed(SEEDS[si]);
        for (int i = 0; i < w->cave_count; i++) {
            const Cave *c = &w->caves[i];
            int n = cave_decor(c, d, CAVE_DECOR_MAX), sk = 0, first = -1, rubble = -1;
            changes += n != cave_decor(c, d2, CAVE_DECOR_MAX) || memcmp(d, d2, sizeof(CaveDecor) * (size_t)n) != 0;
            for (int k = 0; k < n; k++) {
                if (d[k].kind == CDEC_SHAFT)
                    for (int m = 0; m < n; m++)
                        if (d[m].kind == CDEC_RUBBLE && d[m].room == d[k].room && hypotf(d[m].x - d[k].x, d[m].z - d[k].z) < 1e-3f) rubble = m;
                if (d[k].kind != CDEC_SKELETON && d[k].kind != CDEC_SKELETON_SEATED) {
                    order += sk > 0; // nada despues de un esqueleto
                    continue;
                }
                if (d[k].kind == CDEC_SKELETON_SEATED) continue; // el sentado contra la pared: test_cuevas_esqueleto_sentado
                if (first < 0) first = k;
                sk++;
                const CaveRoom *rm = &c->rooms[d[k].room];
                float dc = hypotf(d[k].x - rm->x, d[k].z - rm->z);
                bad += d[k].blocks || d[k].variant >= 4 || fabsf(d[k].size - 1.7f) > 1e-3f || dc + d[k].size * 0.5f > rm->radius - 0.3f + 1e-3f;
            }
            if (c->kind == CAVE_ABANDONED) {
                ruins++, ruins_with += sk > 0, bad += sk > 3, shafts += rubble >= 0;
                if (first >= 0 && rubble >= 0) {
                    float gap = hypotf(d[first].x - d[rubble].x, d[first].z - d[rubble].z) - d[rubble].radius;
                    by_shaft += d[first].room == d[rubble].room && gap >= 1.2f - 1e-3f && gap <= 1.7f + 1e-3f;
                }
            } else if (c->kind == CAVE_ANIMAL) lairs++, lairs_with += sk > 0, bad += sk > 1;
            else others += sk;
            for (int o = 0; o < c->object_count; o++) {
                float x = 0.0f, z = 0.0f, yaw = 0.0f, x2 = 0.0f, z2 = 0.0f, yaw2 = 0.0f;
                bool dead = cave_cell_remains(c, o, &x, &z, &yaw);
                changes += dead != cave_cell_remains(c, o, &x2, &z2, &yaw2) || x != x2 || z != z2 || yaw != yaw2;
                const CaveObject *ob = &c->objects[o];
                if (ob->kind != COBJ_CELL || ob->prisoner) {
                    cell_bad += dead;
                    continue;
                }
                if (c->kind == CAVE_ABANDONED) cells_ruin++, dead_ruin += dead;
                else cells_lived++, dead_lived += dead;
                if (!dead) continue;
                float ox, oz, a;
                cave_object_at(c, o, &ox, NULL, &oz, &a); // a: hacia la sala
                float dx = x - ox, dz = z - oz;
                cell_bad += fabsf(hypotf(dx, dz) - CAVE_REMAINS_DEPTH) > 1e-3f;
                cell_bad += dx * sinf(a) + dz * cosf(a) < CAVE_REMAINS_DEPTH - 1e-3f;      // hacia la sala
                cell_bad += sinf(yaw) * sinf(a) + cosf(yaw) * cosf(a) < 1.0f - 1e-3f; // mira a la sala
            }
            CHECK(!cave_cell_remains(c, -1, NULL, NULL, NULL) && !cave_cell_remains(c, c->object_count, NULL, NULL, NULL));
        }
    }
    CHECK(bad == 0 && order == 0 && others == 0 && changes == 0 && cell_bad == 0);
    CHECK(ruins > 0 && ruins_with * 10 >= ruins * 9 && shafts > 0 && by_shaft * 4 >= shafts * 3);
    CHECK(lairs > 0 && lairs_with > 0 && lairs_with < lairs);
    CHECK(cells_ruin > 0 && dead_ruin > 0 && dead_ruin < cells_ruin && cells_lived > 0 && dead_lived < cells_lived);
    CHECK(dead_ruin * cells_lived > dead_lived * cells_ruin); // mas seguido en las abandonadas
}

// El esqueleto sentado contra la pared (CDEC_SKELETON_SEATED; la referencia sentado_madero): en cerca de la mitad de las
// abandonadas, uno, lo ultimo del decorado; su medio en el suelo de su sala, la espalda a CAVE_REMAINS_DEPTH de la pared,
// mirando al centro, y los talones en el suelo; sin puertas al lado ni nada de la pared (celdas, vetas, marcos, antorchas,
// tapices). En las demas, ninguno. Siempre lo mismo.
static void test_cuevas_esqueleto_sentado(void) {
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u };
    static CaveDecor d[CAVE_DECOR_MAX], d2[CAVE_DECOR_MAX];
    int ruins = 0, with = 0, bad = 0, others = 0, changes = 0;
    for (size_t si = 0; si < sizeof(SEEDS) / sizeof(SEEDS[0]); si++) {
        const World *w = world_for_seed(SEEDS[si]);
        for (int i = 0; i < w->cave_count; i++) {
            const Cave *c = &w->caves[i];
            int n = cave_decor(c, d, CAVE_DECOR_MAX), seated = 0;
            changes += n != cave_decor(c, d2, CAVE_DECOR_MAX) || memcmp(d, d2, sizeof(CaveDecor) * (size_t)n) != 0;
            for (int k = 0; k < n; k++) {
                if (d[k].kind != CDEC_SKELETON_SEATED) continue;
                seated++;
                const CaveRoom *rm = &c->rooms[d[k].room];
                float half = d[k].size * 0.5f, bx = d[k].x - sinf(d[k].yaw) * half, bz = d[k].z - cosf(d[k].yaw) * half;
                float a = atan2f(bx - rm->x, bz - rm->z), back = hypotf(bx - rm->x, bz - rm->z);
                bad += k != n - 1 || d[k].blocks || d[k].variant != 0 || fabsf(d[k].size - 1.05f) > 1e-3f || fabsf(d[k].radius - half) > 1e-3f;
                bad += fabsf(back - (cave_wall_radius(c, d[k].room, a) - CAVE_REMAINS_DEPTH)) > 1e-3f; // la espalda, contra la roca
                bad += sinf(d[k].yaw) * (rm->x - bx) + cosf(d[k].yaw) * (rm->z - bz) < back * (1.0f - 1e-3f); // mira al centro
                float fy = 0.0f, fx = d[k].x + sinf(d[k].yaw) * half, fz = d[k].z + cosf(d[k].yaw) * half;
                int where = -1;
                bad += !cave_floor(c, d[k].x, d[k].z, &fy, &where) || where != d[k].room || fy != d[k].y; // el medio, en su suelo
                bad += !cave_floor(c, fx, fz, &fy, &where) || where != d[k].room; // y los talones
                for (int s = -2; s <= 2; s++) bad += cave_door_at(c, d[k].room, a + (float)s * 0.6f / rm->radius);
                for (int o = 0; o < c->object_count; o++) {
                    const CaveObject *ob = &c->objects[o];
                    float oa = atan2f(ob->x - rm->x, ob->z - rm->z);
                    bad += ob->room == d[k].room && cave_object_on_wall(ob->kind) && fabsf(remainderf(oa - a, 2.0f * PI_T)) * rm->radius < 2.0f;
                }
                for (int m = 0; m < n; m++)
                    bad += d[m].room == d[k].room && cave_decor_on_wall(d[m].kind) && fabsf(remainderf(d[m].yaw - a, 2.0f * PI_T)) * rm->radius < 2.0f;
            }
            if (c->kind == CAVE_ABANDONED) ruins++, with += seated > 0, bad += seated > 1;
            else others += seated;
        }
    }
    CHECK(bad == 0 && others == 0 && changes == 0);
    CHECK(ruins > 0 && with * 4 >= ruins && with * 4 <= ruins * 3); // en cerca de la mitad
}

// Las posturas de los caidos (v0.27.1; tools/modelos/posturas.py, de las referencias de arte/fuentes/restos): todas son
// clips del cuerpo comun en el indice. Las de los restos, sin repetir: las cuatro primeras (las de las cuevas), de las
// nuevas, y cualquier numero pasa a una de ellas. Las sentadas no son de los soldados (su origen es la espalda, no el
// medio del cuerpo). Y la mayoria de los soldados caidos de las tierras quemadas cae en una de las nuevas, sin dejar las
// de antes.
static void test_posturas_caidos(void) {
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/animaciones.tsv");
    CHECK(text != NULL);
    if (!text) return;
    for (int k = 0; k < QUEMADA_POSTURAS; k++) CHECK(clip_indexed(text, "humanoide", quemada_postura(k)->clip));
    for (int k = 0; k < RESTOS_POSTURAS; k++) {
        const QuemadaPostura *p = restos_postura(k);
        CHECK(clip_indexed(text, "humanoide", p->clip) && p->tiempo > 0.0f && p->sube >= 0.0f);
        CHECK(k >= 4 || !strncmp(p->clip, "yacer_", 6)); // las de las cuevas (CaveDecor.variant 0 a 3): quietas, ya apoyadas
        for (int o = 0; o < k; o++) CHECK(p != restos_postura(o));
    }
    CHECK(restos_postura(-1) == restos_postura(RESTOS_POSTURAS - 1) && restos_postura(RESTOS_POSTURAS) == restos_postura(0));
    for (int s = 0; s < RESTOS_SENTADAS; s++) {
        const QuemadaPostura *p = restos_sentada((RestosSentada)s);
        CHECK(clip_indexed(text, "humanoide", p->clip) && p->tiempo > 0.0f);
        for (int k = 0; k < QUEMADA_POSTURAS; k++) CHECK(strcmp(p->clip, quemada_postura(k)->clip) != 0);
    }
    CHECK(restos_sentada(RESTOS_SENTADAS) == restos_sentada(RESTOS_SENTADO) && restos_sentada(RESTOS_ENCOGIDO) != restos_sentada(RESTOS_SENTADO));
    free(text);
    static const uint32_t SEEDS[] = { 1206u, 7u, 42u };
    static Quemada q;
    int cuerpos = 0, nuevas = 0;
    for (size_t i = 0; i < sizeof(SEEDS) / sizeof(SEEDS[0]); i++) {
        const World *w = world_for_seed(SEEDS[i]);
        for (int k = 0; k < w->site_count; k++) {
            if (!quemada_armar(w, k, &q)) continue;
            for (int c = 0; c < q.cosas; c++)
                if (q.cosa[c].kind == QCOSA_CUERPO) cuerpos++, nuevas += !strncmp(quemada_postura(q.cosa[c].pose)->clip, "yacer_", 6);
        }
    }
    CHECK(cuerpos > 0 && nuevas * 5 >= cuerpos * 3 && nuevas < cuerpos); // de cada cinco, tres o mas
}

// El protagonista por piezas (src/sim/mudas.h): cada pieza, de la muda que va con lo puesto; la armadura antes que la
// ropa, las grebas antes que las botas; un casco rigido, sobre la cabeza de la base sin el moño. Y cada muda, en el
// inventario.
static void test_mudas_por_lo_puesto(void) {
    MudasPuestas mp = mudas_puestas(NULL, NULL);
    for (int k = 0; k < PIEZA_COUNT; k++) CHECK(mp.muda[k] == MUDA_BASE);
    CHECK(mp.mono && mudas_mallas(&mp, MUDA_BASE) == 0x1Fu && mudas_mallas(&mp, MUDA_HIERRO) == 0u);
    // La ropa: el gorro de piel (cuero), el deel (acolchada, torso y piernas) y las botas de fieltro (acolchada).
    Outfit o;
    outfit_clear(&o);
    outfit_wear(&o, garment_find("vestimenta.cabeza.gorro_piel"));
    outfit_wear(&o, garment_find("vestimenta.torso.deel"));
    outfit_wear(&o, garment_find("vestimenta.pies.botas_fieltro"));
    mp = mudas_puestas(NULL, &o);
    CHECK(mp.muda[PIEZA_CABEZA] == MUDA_CUERO && mp.muda[PIEZA_TORSO] == MUDA_ACOLCHADO);
    CHECK(mp.muda[PIEZA_PIERNAS] == MUDA_ACOLCHADO && mp.muda[PIEZA_PIES] == MUDA_ACOLCHADO);
    CHECK(mudas_mallas(&mp, MUDA_BASE) == 0u); // sin la cabeza de la base, tampoco su moño
    CHECK(mudas_mallas(&mp, MUDA_CUERO) == 1u << PIEZA_CABEZA);
    CHECK(mudas_mallas(&mp, MUDA_ACOLCHADO) == ((1u << PIEZA_TORSO) | (1u << PIEZA_PIERNAS) | (1u << PIEZA_PIES)));
    // La armadura, sobre la ropa: la coraza de hierro (solo el torso: las piernas siguen con el deel) y las botas de
    // cuero; las grebas de hierro, sobre las botas, en cualquier orden.
    Armor a;
    memset(&a, 0, sizeof a);
    CHECK(armor_equip(&a, "armadura.torso.escamas_hierro") && armor_equip(&a, "armadura.botas.laminar_cuero"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_HIERRO && mp.muda[PIEZA_PIERNAS] == MUDA_ACOLCHADO && mp.muda[PIEZA_PIES] == MUDA_CUERO);
    CHECK(armor_equip(&a, "armadura.grebas.escamas_hierro"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_PIES] == MUDA_HIERRO);
    // El faldar de fieltro: las piernas, de la acolchada aunque la ropa sea otra.
    Outfit t;
    outfit_clear(&t);
    outfit_wear(&t, garment_find("vestimenta.torso.tunica_lana"));
    mp = mudas_puestas(NULL, &t);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_CUERO && mp.muda[PIEZA_PIERNAS] == MUDA_CUERO);
    memset(&a, 0, sizeof a);
    CHECK(armor_equip(&a, "armadura.faldar.fieltro"));
    mp = mudas_puestas(&a, &t);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_CUERO && mp.muda[PIEZA_PIERNAS] == MUDA_ACOLCHADO);
    // La cabeza: el casco de escamas de hierro es la de la muda de hierro; un casco rigido deja la de la base, sin el moño,
    // aunque haya un gorro.
    memset(&a, 0, sizeof a);
    CHECK(armor_equip(&a, "armadura.casco.escamas_hierro"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_CABEZA] == MUDA_HIERRO && mudas_mallas(&mp, MUDA_HIERRO) == 1u << PIEZA_CABEZA);
    memset(&a, 0, sizeof a);
    CHECK(armor_equip(&a, "armadura.casco.oro_padre"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_CABEZA] == MUDA_BASE && !mp.mono);
    CHECK(mudas_mallas(&mp, MUDA_BASE) == 1u << PIEZA_CABEZA); // la cabeza, sin el moño
    // La coraza del culto va aparte, sobre el torso de la base (no el deel).
    memset(&a, 0, sizeof a);
    CHECK(armor_equip(&a, "armadura.torso.culto"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_BASE && mp.muda[PIEZA_PIERNAS] == MUDA_ACOLCHADO);
    Muda m = MUDA_COUNT;
    CHECK(muda_de_prenda("armadura.torso.culto", &m) == 0u && muda_de_prenda("armadura.casco.malla", &m) == 0u);
    CHECK(muda_de_prenda("armadura.torso.fieltro", &m) == 1u << PIEZA_TORSO && m == MUDA_ACOLCHADO);
    CHECK(muda_de_prenda("arma.corta.sable", &m) == 0u && muda_de_prenda("", &m) == 0u && muda_de_prenda(NULL, &m) == 0u);
    // Cada muda, en el inventario, con su modelo; y cada prenda de la tabla, tambien.
    Inventory inv;
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv");
    CHECK(text != NULL);
    if (!text) return;
    inventory_parse(&inv, text);
    for (int k = 0; k < MUDA_COUNT; k++) {
        const InvItem *it = inventory_find(&inv, muda_id((Muda)k));
        CHECK(it != NULL && fabsf(it->h - 1.75f) < 1e-3f);
    }
    CHECK(muda_id(MUDA_COUNT) == NULL);
    static const char *const PRENDAS[] = { "armadura.casco.escamas_hierro", "armadura.faldar.laminar_cuero",
                                           "armadura.grebas.escamas_hierro", "vestimenta.cabeza.gorro_punta",
                                           "vestimenta.torso.deel_invierno", "vestimenta.pies.botas_piel" };
    for (size_t k = 0; k < sizeof(PRENDAS) / sizeof(PRENDAS[0]); k++) {
        CHECK(inventory_find(&inv, PRENDAS[k]) != NULL && muda_de_prenda(PRENDAS[k], NULL) != 0u);
    }
    inventory_free(&inv);
    free(text);
}

// Quien muere en el suelo (abatido o derribado: rematado con H, o el legendario que prefiere morir) ya cayo: su clip de
// morir empieza en el ultimo cuadro, sin levantarse para volver a caer. Desde otro clip, morir empieza en su primero.
static void test_morir_desde_el_suelo(void) {
    CHECK(anim_on_ground("abatido") && anim_on_ground("derribado"));
    CHECK(!anim_on_ground("idle") && !anim_on_ground("caminar") && !anim_on_ground("morir") && !anim_on_ground(NULL));
    HumanoidState s;
    memset(&s, 0, sizeof(s));
    s.doing = s.building = -1;
    s.grounded = true;
    s.down = true;
    const char *antes = anim_humanoid(&s);
    s.dead = true;
    const char *ahora = anim_humanoid(&s);
    CHECK(!strcmp(antes, "abatido") && !strcmp(ahora, "morir"));
    // El clip de morir del cuerpo comun dura 4,5 s (265 cuadros, a los 1000/17 por segundo de raylib: ANIM_FPS en
    // src/world/props.c): desde el suelo, ya en el ultimo.
    const float fps = 1000.0f / 17.0f;
    float t = 120.0f, start = anim_switch_start(antes, ahora, t);
    int f0, f1;
    float frac;
    pose_frames(265, fps, t - start, false, &f0, &f1, &frac);
    CHECK(start <= t - ANIM_ENDED && f0 == 264 && f1 == 264);
    pose_frames(265, fps, (t + 1.0f) - start, false, &f0, &f1, &frac);
    CHECK(f0 == 264); // y ahi queda
    s.knocked = true, s.down = false, s.dead = false;
    CHECK(!strcmp(anim_humanoid(&s), "derribado") && anim_switch_start(anim_humanoid(&s), "morir", t) <= t - ANIM_ENDED);
    // De pie, en cambio, cae entero: desde su primer cuadro.
    CHECK(anim_switch_start("caminar", "morir", t) == t && anim_switch_start(NULL, "morir", t) == t);
    CHECK(anim_switch_start("abatido", "idle", t) == t && anim_switch_start("abatido", NULL, t) == t); // se levanta
    pose_frames(265, fps, t - anim_switch_start("caminar", "morir", t), false, &f0, &f1, &frac);
    CHECK(f0 == 0);
}

// El piso de adentro de los recintos (src/sim/recinto.h). Las yurtas y la tienda tienen su radio de adentro; las casas,
// con la puerta pintada, no. El piso cubre el circulo entero sin salirse, pegado al suelo como se dibuja (los triangulos
// de la grilla, partidos por la misma diagonal que el terreno): en una ladera, en un suelo de matas que cambia de esquina
// en esquina y en una grilla corrida como la de la loma del titulo, cada esquina y cada centro quedan sobre su triangulo,
// levantados lo pedido, y con la normal hacia arriba.
static bool suelo_ladera(void *ctx, float x, float z, float *y) {
    (void)ctx;
    *y = 2.0f + 0.3f * x - 0.12f * z;
    return true;
}
static bool suelo_matas(void *ctx, float x, float z, float *y) {
    (void)ctx;
    unsigned h = (unsigned)(int)floorf(x * 7.0f + 1000.5f) * 73856093u ^ (unsigned)(int)floorf(z * 7.0f + 1000.5f) * 19349663u;
    *y = 1.0f + (float)(h % 1000u) * 0.0008f; // de 1 a 1,8 m
    return true;
}
// La altura del suelo de la grilla g en (x, z), como la dibuja el terreno (src/world/terrain.c): la del triangulo de su
// celda.
static float suelo_dibujado(const RecintoGrilla *g, float x, float z) {
    float c = g->cell, gx = floorf((x - g->x0) / c), gz = floorf((z - g->z0) / c);
    float fx = (x - g->x0) / c - gx, fz = (z - g->z0) / c - gz, x0 = g->x0 + gx * c, z0 = g->z0 + gz * c, h00, h10, h01, h11;
    g->alto(g->ctx, x0, z0, &h00), g->alto(g->ctx, x0 + c, z0, &h10), g->alto(g->ctx, x0, z0 + c, &h01);
    g->alto(g->ctx, x0 + c, z0 + c, &h11);
    if (fx + fz <= 1.0f) return h00 + fx * (h10 - h00) + fz * (h01 - h00);
    return h11 + (1.0f - fx) * (h01 - h11) + (1.0f - fz) * (h10 - h11);
}
static void test_recinto_piso(void) {
    float yurta = recinto_radio("estructura.vivienda.yurta_comun"), jefe = recinto_radio("estructura.vivienda.yurta_jefe");
    CHECK(yurta > 1.5f && jefe > yurta && recinto_radio("estructura.vivienda.tienda_ligera") > 1.0f);
    CHECK(recinto_radio("estructura.vivienda.casa_piedra_lajas") == 0.0f && recinto_radio(NULL) == 0.0f);
    char *text = read_file(ESTEPA_SOURCE_DIR "/assets/inventario.tsv"); // los de la tabla, en el inventario
    CHECK(text != NULL);
    if (text) {
        Inventory inv;
        inventory_parse(&inv, text);
        CHECK(inventory_find(&inv, "estructura.vivienda.yurta_comun") && inventory_find(&inv, "estructura.vivienda.yurta_jefe"));
        CHECK(inventory_find(&inv, "estructura.vivienda.tienda_ligera") != NULL);
        free(text);
    }
    static float tris[400 * 9];
    const RecintoGrilla grillas[3] = { { suelo_ladera, NULL, 2.0f, 0.0f, 0.0f, 1u },
                                       { suelo_matas, NULL, 2.0f, 0.0f, 0.0f, 1u },
                                       { suelo_matas, NULL, 1.07f, -37.7f, -37.7f, 1u } };
    for (int k = 0; k < 3; k++) {
        const RecintoGrilla *g = &grillas[k];
        float cx = 10.3f, cz = -7.6f, r = jefe, lift = 0.05f;
        int n = recinto_piso(cx, cz, r, g, lift, tris, 400);
        CHECK(n > 0 && n < 400);
        double area = 0.0, err = 0.0, fuera = 0.0;
        int abajo = 0;
        for (int t = 0; t < n; t++) {
            const float *p = &tris[t * 9];
            float up = (p[5] - p[2]) * (p[6] - p[0]) - (p[3] - p[0]) * (p[8] - p[2]); // la y de (p1 - p0) x (p2 - p0)
            if (up <= 0.0f) abajo++;
            area += 0.5 * fabs(up);
            for (int c = 0; c < 3; c++) {
                const float *q = &p[c * 3];
                err = fmax(err, fabs(q[1] - lift - suelo_dibujado(g, q[0], q[2])));
                fuera = fmax(fuera, hypot(q[0] - cx, q[2] - cz) - r);
            }
            float mx = (p[0] + p[3] + p[6]) / 3.0f, my = (p[1] + p[4] + p[7]) / 3.0f, mz = (p[2] + p[5] + p[8]) / 3.0f;
            err = fmax(err, fabs(my - lift - suelo_dibujado(g, mx, mz))); // no corta un pliegue del suelo por el medio
        }
        double poly = 0.5 * RECINTO_LADOS * (double)r * r * sin(2.0 * 3.14159265358979 / RECINTO_LADOS);
        CHECK(abajo == 0);
        CHECK(fabs(area - poly) < 1e-3 * poly); // lo cubre entero, sin huecos ni encimados
        CHECK(err < 2e-4);
        CHECK(fuera < 1e-4);
    }
    const RecintoGrilla sin_suelo = { NULL, NULL, 2.0f, 0.0f, 0.0f, 1u };
    CHECK(recinto_piso(0.0f, 0.0f, yurta, &sin_suelo, 0.0f, tris, 400) == 0);
    CHECK(recinto_piso(0.0f, 0.0f, yurta, &grillas[1], 0.0f, tris, 3) == 3); // no pasa de lo que cabe
}

// Las mudas por combinacion: el torso segun lo que va debajo de la coraza, y los brazales con nada en el torso.
static void test_mudas_combinaciones(void) {
    Armor a;
    Outfit o;
    // La coraza de cuero sin ropa en el torso es la coraza sola (los brazos al aire); sobre la tunica, la de cuero.
    memset(&a, 0, sizeof a);
    outfit_clear(&o);
    CHECK(armor_equip(&a, "armadura.torso.laminar_cuero"));
    MudasPuestas mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_CORAZA && mp.muda[PIEZA_PIERNAS] == MUDA_BASE && mp.muda[PIEZA_PIES] == MUDA_BASE);
    CHECK(mudas_mallas(&mp, MUDA_CORAZA) == 1u << PIEZA_TORSO && mudas_mallas(&mp, MUDA_CUERO) == 0u);
    mp = mudas_puestas(&a, NULL);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_CORAZA);
    outfit_wear(&o, garment_find("vestimenta.torso.tunica_lana"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_CUERO && mp.muda[PIEZA_PIERNAS] == MUDA_CUERO);
    // Con el gorro de piel y el taparrabos: la cabeza de cuero y la coraza sola; las piernas y los pies, de la base.
    outfit_clear(&o);
    outfit_wear(&o, garment_find("vestimenta.cabeza.gorro_piel"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_CABEZA] == MUDA_CUERO && mp.muda[PIEZA_TORSO] == MUDA_CORAZA);
    CHECK(mudas_mallas(&mp, MUDA_BASE) == ((1u << PIEZA_PIERNAS) | (1u << PIEZA_PIES))); // sin la cabeza ni el moño
    // El peto de fieltro sin ropa en el torso es el de bronce sin mangas; sobre el deel, la acolchada.
    memset(&a, 0, sizeof a);
    outfit_clear(&o);
    CHECK(armor_equip(&a, "armadura.torso.fieltro"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_BRONCE && mudas_mallas(&mp, MUDA_ACOLCHADO) == 0u);
    outfit_wear(&o, garment_find("vestimenta.torso.deel"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_ACOLCHADO && mp.muda[PIEZA_PIERNAS] == MUDA_ACOLCHADO);
    // Las escamas de hierro: solas o sobre el deel, la de hierro; sobre el deel de invierno, las laminas sobre el abrigo
    // acolchado (las piernas, las del deel).
    memset(&a, 0, sizeof a);
    outfit_clear(&o);
    CHECK(armor_equip(&a, "armadura.torso.escamas_hierro"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_HIERRO);
    outfit_wear(&o, garment_find("vestimenta.torso.deel_invierno"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_LAMINAS && mp.muda[PIEZA_PIERNAS] == MUDA_ACOLCHADO);
    CHECK(mudas_mallas(&mp, MUDA_LAMINAS) == 1u << PIEZA_TORSO && mudas_mallas(&mp, MUDA_HIERRO) == 0u);
    // Los brazales: con nada en el torso, el torso desnudo con sus brazales (la cabeza, con su moño); bajo la ropa o la
    // armadura del torso, lo de encima.
    memset(&a, 0, sizeof a);
    outfit_clear(&o);
    CHECK(armor_equip(&a, "armadura.brazales.laminar_cuero"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_DESNUDO && mp.muda[PIEZA_CABEZA] == MUDA_BASE && mp.mono);
    CHECK(mudas_mallas(&mp, MUDA_DESNUDO) == 1u << PIEZA_TORSO);
    CHECK(mudas_mallas(&mp, MUDA_BASE) == ((1u << PIEZA_CABEZA) | (1u << PIEZA_PIERNAS) | (1u << PIEZA_PIES) | (1u << PIEZA_MONO)));
    Muda m = MUDA_COUNT;
    CHECK(muda_de_prenda("armadura.brazales.fieltro", &m) == 1u << PIEZA_TORSO && m == MUDA_DESNUDO);
    CHECK(muda_de_prenda("armadura.brazales.malla", &m) == 0u); // sin muda: aparte, como los demas
    outfit_wear(&o, garment_find("vestimenta.torso.tunica_campesina"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_CUERO);
    outfit_clear(&o);
    CHECK(armor_equip(&a, "armadura.torso.escamas_hierro"));
    mp = mudas_puestas(&a, &o);
    CHECK(mp.muda[PIEZA_TORSO] == MUDA_HIERRO);
}

int main(void) {
    RUN(test_recruit_and_roles);
    RUN(test_progress_levels);
    RUN(test_tattoo_tree_is_permanent_and_branches);
    RUN(test_jewelry_crafted_and_enchanted);
    RUN(test_lang_table);
    RUN(test_camps_found_tasks_and_rates);
    RUN(test_backpacks_and_feeding);
    RUN(test_travel_dispatch_and_messengers);
    RUN(test_apparel_and_climate);
    RUN(test_water_spirits_and_drink);
    RUN(test_world_regions_borders_and_sites);
    RUN(test_hand_crafting_and_repairs);
    RUN(test_enemy_loot_and_mounted_momentum);
    RUN(test_banish_removes_from_active);
    RUN(test_execution_hits_morale_by_trait);
    RUN(test_kingdom_reacts_to_its_values);
    RUN(test_release_prisoner);
    RUN(test_desertion_only_when_unhappy);
    RUN(test_rebellion_grows_as_morale_falls);
    RUN(test_process_day_is_deterministic);
    RUN(test_share_loot_lifts_spirits);
    RUN(test_amulets_swap_and_stack);
    RUN(test_tattoos_are_permanent);
    RUN(test_active_buffs_and_skill_tree);
    RUN(test_noise_is_deterministic_and_bounded);
    RUN(test_memmap_starts_dark_and_lights_gradually);
    RUN(test_memmap_frequent_places_are_brighter);
    RUN(test_memmap_forgets_over_days);
    RUN(test_memmap_markers_toggle);
    RUN(test_memmap_covers_whole_world_sparsely);
    RUN(test_champions_are_scarce);
    RUN(test_champion_generation_is_deterministic);
    RUN(test_champion_gifts_shape_stats);
    RUN(test_champion_in_troop);
    RUN(test_champion_desertion_weighs_on_troop);
    RUN(test_hands_grips);
    RUN(test_hands_sheathe_take_throw);
    RUN(test_hands_each_hand);
    RUN(test_action_catalog);
    RUN(test_build_needs_crew_and_skills);
    RUN(test_build_skill_morale_and_champions);
    RUN(test_build_advance);
    RUN(test_stockpile);
    RUN(test_daily_upkeep_food_and_gathering);
    RUN(test_camp_effects);
    RUN(test_crafting);
    RUN(test_build_materials_and_crew_presence);
    RUN(test_animals_classes);
    RUN(test_animals_tallas);
    RUN(test_animals_flee_and_wander);
    RUN(test_animals_birds);
    RUN(test_animals_tame_saddle_ride);
    RUN(test_animals_tame_predator);
    RUN(test_animals_pack_hunt);
    RUN(test_animals_stalk_and_rivals);
    RUN(test_animals_flee_only_critical);
    RUN(test_animals_canid_grapple);
    RUN(test_animals_canid_sleep_escort_howl);
    RUN(test_animals_pack_roam_and_shelter);
    RUN(test_animals_canid_escort_rider_wake);
    RUN(test_animals_livestock);
    RUN(test_animals_body);
    RUN(test_health_venom);
    RUN(test_health_last_breath);
    RUN(test_animals_water_and_venom);
    RUN(test_animals_keep_out_of_lakes);
    RUN(test_animals_swim_and_ice);
    RUN(test_world_tribes_and_sites);
    RUN(test_voxels);
    RUN(test_voxels_merge);
    RUN(test_vox_downsample);
    RUN(test_vox_brick);
    RUN(test_world_river_banks);
    RUN(test_world_water_never_floats);
    RUN(test_caves);
    RUN(test_cave_walker);
    RUN(test_swarms);
    RUN(test_fire_spread_and_rain);
    RUN(test_weather_hazards_random);
    RUN(test_melee_moves);
    RUN(test_hands_swap_and_dual);
    RUN(test_storage_bags);
    RUN(test_amulets);
    RUN(test_inventory_parses_and_maps_paths);
    RUN(test_anim_index_states);
    RUN(test_anim_index_names_exist);
    RUN(test_pose_blend_keeps_bones);
    RUN(test_pose_layer);
    RUN(test_pose_frames_and_fade);
    RUN(test_skin_map_matches_direct);
    RUN(test_sweep_shapes);
    RUN(test_sweep_field);
    RUN(test_particles);
    RUN(test_nav_paths);
    RUN(test_nav_avoid);
    RUN(test_ik_legs);
    RUN(test_spring_tails);
    RUN(test_inventory_repo_file_is_valid);
    RUN(test_clock_seasonal_day_night);
    RUN(test_climate_seasons_and_weather);
    RUN(test_hazards_cold_mud_ice);
    RUN(test_hazards_sinkholes_and_desert);
    RUN(test_hazards_qte);
    RUN(test_health_wounds_bleeding_healing);
    RUN(test_troop_health_daily);
    RUN(test_troop_name_is_woman);
    RUN(test_sonido_ambiente);
    RUN(test_combat_weapons_and_enemies);
    RUN(test_renown);
    RUN(test_body_zones_raycast);
    RUN(test_armor_pieces_materials);
    RUN(test_ballistics_trajectories);
    RUN(test_ballistics_javelin);
    RUN(test_save_blocks_newer_structs);
    RUN(test_save_blocks_same_struct);
    RUN(test_save_blocks_nested_and_frozen);
    RUN(test_save_blocks_reject_damage);
    RUN(test_save_blocks_numbers_change_type);
    RUN(test_keymap_four_buttons);
    RUN(test_keymap_target_keys);
    RUN(test_camera_views);
    RUN(test_target_rules_a3);
    RUN(test_voxfile);
    RUN(test_cover_rules_a4);
    RUN(test_melee_parry_window);
    RUN(test_melee_clash);
    RUN(test_melee_weapon_block_costs_stamina);
    RUN(test_melee_guard_fatigue);
    RUN(test_target_cycle);
    RUN(test_stealth_back_cone);
    RUN(test_stealth_silent_kill_alerts_near_only);
    RUN(test_hostage_blocks_shot);
    RUN(test_downed_wakes_and_lethal);
    RUN(test_finish_downed_costs_morale_by_trait);
    RUN(test_squad_escort_orders);
    RUN(test_squad_guard_patrol_and_intercept);
    RUN(test_squad_villagers_hide);
    RUN(test_tribe_tasks_with_companion);
    RUN(test_tribe_companion_lowers_risk);
    RUN(test_tribe_scouting_reveals_sites);
    RUN(test_tribe_hunting_by_region_and_season);
    RUN(test_tribe_herding_lowers_thirst);
    RUN(test_place_footprint_and_rotation);
    RUN(test_place_site_rules);
    RUN(test_place_wall_two_points);
    RUN(test_trade_values_and_regional_prices);
    RUN(test_trade_markets_and_caravans);
    RUN(test_mercados_del_agua);
    RUN(test_crafts_chains_add_value);
    RUN(test_daily_work_by_trade);
    RUN(test_riding_mount_follow);
    RUN(test_coats);
    RUN(test_hare_hops);
    RUN(test_gente);
    RUN(test_gente_remero);
    RUN(test_gente_leyendas_mundo);
    RUN(test_mounted_archery_and_lance);
    RUN(test_mount_stamina);
    RUN(test_horse_archer_harass);
    RUN(test_breeding_and_foals);
    RUN(test_camp_migration_and_pastures);
    RUN(test_steppe_weapons);
    RUN(test_forge);
    RUN(test_cities);
    RUN(test_army);
    RUN(test_flora);
    RUN(test_decor);
    RUN(test_puentes_largos);
    RUN(test_rios_anchos);
    RUN(test_puentes_arroyo);
    RUN(test_puentes_pilas);
    RUN(test_murallas);
    RUN(test_murallas_fuertes);
    RUN(test_bosque_claros);
    RUN(test_bosque_senderos);
    RUN(test_bosque_agua);
    RUN(test_ciudadelas);
    RUN(test_capital_fiordos_costa);
    RUN(test_murallas_fiordos_terrazas);
    RUN(test_ciudades_casas_caben);
    RUN(test_ciudadelas_en_llano);
    RUN(test_murallas_laderas);
    RUN(test_ancient);
    RUN(test_buildkit);
    RUN(test_ancient_towns_in_world);
    RUN(test_more_forts_in_world);
    RUN(test_quemadas);
    RUN(test_quemadas_cuerpos);
    RUN(test_quemadas_quema);
    RUN(test_quemadas_brutos);
    RUN(test_quemadas_ruinas);
    RUN(test_quemadas_fauna);
    RUN(test_quemadas_borde);
    RUN(test_quemadas_arboles);
    RUN(test_quemadas_pasto);
    RUN(test_quemadas_senderos);
    RUN(test_quemadas_frente);
    RUN(test_world_dry);
    RUN(test_hydro_basics);
    RUN(test_water_flows_down);
    RUN(test_water_seasons);
    RUN(test_river_flow);
    RUN(test_water_current);
    RUN(test_river_film);
    RUN(test_buoyancy_equilibrium);
    RUN(test_waterfall_no_gap);
    RUN(test_borders_and_sequelae);
    RUN(test_sea_level);
    RUN(test_transitions);
    RUN(test_monturas_razas);
    RUN(test_monturas_mercado);
    RUN(test_corrales_cerca);
    RUN(test_corrales_encierro);
    RUN(test_parada_calidad);
    RUN(test_paradas_npc);
    RUN(test_armas_gente);
    RUN(test_armas_largas);
    RUN(test_cave_cine_entry);
    RUN(test_cave_cine_skip);
    RUN(test_naufragios_mundo);
    RUN(test_naufragios_restos_botin);
    RUN(test_restos_ruinas);
    RUN(test_lingote_cobre);
    RUN(test_cuevas_esqueletos);
    RUN(test_cuevas_esqueleto_sentado);
    RUN(test_posturas_caidos);
    RUN(test_mudas_por_lo_puesto);
    RUN(test_morir_desde_el_suelo);
    RUN(test_recinto_piso);
    RUN(test_mudas_combinaciones);
    printf("\n%d comprobaciones, %d fallos\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
