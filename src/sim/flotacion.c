#include "flotacion.h"

#include <math.h>
#include <string.h>

static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

// Las cuatro marcas: las esquinas de la planta, en el marco del cuerpo (x hacia la proa, z hacia estribor).
static const float MX[FLOTA_MARCAS] = { 1.0f, 1.0f, -1.0f, -1.0f };
static const float MZ[FLOTA_MARCAS] = { 1.0f, -1.0f, 1.0f, -1.0f };

void flota_init(Flota *f, float x, float z, float y, float yaw, float largo, float manga, float alto, float masa) {
    if (!f) return;
    memset(f, 0, sizeof(*f));
    f->x = x, f->z = z, f->y = y, f->yaw = yaw;
    f->largo = largo > 0.1f ? largo : 0.1f;
    f->manga = manga > 0.1f ? manga : 0.1f;
    f->alto = alto > 0.1f ? alto : 0.1f;
    f->masa = masa > 1.0f ? masa : 1.0f;
    f->calado = f->masa / (FLOTA_RHO * f->largo * f->manga);
    f->y_agua = -1e9f;
}

float flota_altura(const Flota *f, float lx, float lz) {
    if (!f) return 0.0f;
    // La misma postura con la que se dibuja: cabeceo (proa arriba) sobre su Z, escora (estribor abajo) sobre su X.
    return f->y + lx * sinf(f->cabeceo) - lz * sinf(f->escora) * cosf(f->cabeceo);
}

void flota_despertar(Flota *f) {
    if (!f) return;
    f->dormido = false;
    f->reposo = 0.0f;
}

float flota_ola(float x, float z, float time, float amp) {
    // Dos trenes de ondas suaves que cruzan (como el vaiven del shader): uno hacia el este-noreste y otro cruzado.
    return amp * (0.6f * sinf(time * 1.15f + x * 0.262f + z * 0.131f) + 0.4f * sinf(time * 0.63f - x * 0.131f + z * 0.262f));
}

bool flota_paso(Flota *f, FlotaAguaFn agua, const void *ud, float vx, float vz, float dt) {
    if (!f || !agua) return false;
    if (!(dt > 0.0f)) dt = FLOTA_PASO;
    if (dt > 0.25f) dt = 0.25f;
    const float sx = sinf(f->yaw), sz = cosf(f->yaw); // la proa
    const float cx = -sz, cz = sx;                    // estribor (la derecha de quien mira a la proa)
    const float agua0 = agua(ud, f->x, f->z);
    if (f->dormido) { // dormida: solo despierta si la superficie cambio lo suficiente
        if (fabsf(agua0 - f->y_agua) <= FLOTA_DESPIERTO) return false;
        flota_despertar(f);
    }
    f->y_agua = agua0;
    // Las marcas: el area de cada una es la cuarta parte de la planta.
    const float area = f->largo * f->manga / (float)FLOTA_MARCAS;
    const float area_total = f->largo * f->manga;
    const float peso = f->masa * FLOTA_G;
    // La amortiguacion de cada marca sale de la critica vertical del cuerpo entero.
    const float cd = FLOTA_AMORTIGUACION * 2.0f * sqrtf(FLOTA_RHO * FLOTA_G * area_total * f->masa) / area_total;
    float marcas[FLOTA_MARCAS];
    float inmerso = 0.0f;
    for (int m = 0; m < FLOTA_MARCAS; m++) {
        float lx = MX[m] * 0.5f * f->largo, lz = MZ[m] * 0.5f * f->manga;
        float wx = f->x + sx * lx + cx * lz, wz = f->z + sz * lx + cz * lz;
        float wm = agua(ud, wx, wz);
        float ym = flota_altura(f, lx, lz);
        marcas[m] = clampf(wm - ym, 0.0f, f->alto); // lo que se hunde (nunca negativo, nunca mas que su alto)
        inmerso += marcas[m];
    }
    float inmersion = clampf(inmerso * area / (area_total * f->calado), 0.0f, 1.0f); // 1 en su calado
    int pasos = (int)ceilf(dt / FLOTA_PASO);
    if (pasos < 1) pasos = 1;
    float h = dt / (float)pasos;
    float Icab = f->masa * (f->largo * f->largo + f->alto * f->alto) / 12.0f;
    float Iesc = f->masa * (f->manga * f->manga + f->alto * f->alto) / 12.0f;
    bool movido = false;
    for (int p = 0; p < pasos; p++) {
        float f_total = 0.0f, t_cab = 0.0f, t_esc = 0.0f;
        for (int m = 0; m < FLOTA_MARCAS; m++) {
            float lx = MX[m] * 0.5f * f->largo, lz = MZ[m] * 0.5f * f->manga;
            float vy_m = f->vy + lx * f->vcab - lz * f->vesc; // velocidad vertical de la marca
            float fm = (FLOTA_RHO * FLOTA_G * marcas[m] - cd * vy_m) * area;
            f_total += fm;
            t_cab += lx * fm;  // una marca de proa empuja la proa arriba (cabeceo positivo)
            t_esc -= lz * fm;  // una de estribor empuja estribor arriba (escora negativa)
        }
        // Cabeceo y escora: la gravedad tira del centro, sin par.
        f->vy += (f_total - peso) / f->masa * h;
        f->vcab += t_cab / Icab * h;
        f->vesc += t_esc / Iesc * h;
        f->y += f->vy * h;
        f->cabeceo += f->vcab * h;
        f->escora += f->vesc * h;
        f->x += vx * inmersion * h;
        f->z += vz * inmersion * h;
        // La postura cambia lo que se hunde: se vuelve a medir para el paso siguiente (tambien cuanto la arrastra la
        // corriente: en el aire, nada).
        inmerso = 0.0f;
        for (int m = 0; m < FLOTA_MARCAS; m++) {
            float lx = MX[m] * 0.5f * f->largo, lz = MZ[m] * 0.5f * f->manga;
            float wx = f->x + sx * lx + cx * lz, wz = f->z + sz * lx + cz * lz;
            marcas[m] = clampf(agua(ud, wx, wz) - flota_altura(f, lx, lz), 0.0f, f->alto);
            inmerso += marcas[m];
        }
        inmersion = clampf(inmerso * area / (area_total * f->calado), 0.0f, 1.0f);
    }
    movido = fabsf(f->vy) > 1e-6f || fabsf(f->vcab) > 1e-6f || fabsf(f->vesc) > 1e-6f || fabsf(vx) + fabsf(vz) > 0.0f;
    // Quieta: sin velocidad y con el empuje igual al peso; tras FLOTA_REPOSO s seguidos, a dormir.
    float empuje = 0.0f;
    for (int m = 0; m < FLOTA_MARCAS; m++) empuje += FLOTA_RHO * FLOTA_G * marcas[m] * area;
    bool quieta = fabsf(f->vy) < FLOTA_VEL_QUIETO && fabsf(f->vcab) < FLOTA_ANG_QUIETO && fabsf(f->vesc) < FLOTA_ANG_QUIETO &&
                  fabsf(vx) + fabsf(vz) < 1e-4f && fabsf(empuje - peso) < 0.02f * peso;
    if (quieta) {
        f->reposo += dt;
        if (f->reposo >= FLOTA_REPOSO) {
            f->dormido = true;
            f->vy = f->vcab = f->vesc = 0.0f;
        }
    } else {
        f->reposo = 0.0f;
    }
    return movido;
}
