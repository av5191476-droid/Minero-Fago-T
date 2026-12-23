#include <math.h>
#include "fsw.h"
/* Voto de tres. Con tres medidas da la mediana; con dos exige que coincidan. */
float voto3(const float v[3], bool *ok)
{
    float b[3] = { 0 }; int n = 0;
    for (int i = 0; i < 3; i++) { if (isfinite(v[i]) && v[i] > -1.0f && v[i] < 1.0e5f) { b[n++] = v[i]; } }
    *ok = false;
    if (n == 3) { *ok = true; return fmaxf(fminf(b[0], b[1]), fminf(fmaxf(b[0], b[1]), b[2])); }
    if (n == 2) { *ok = fabsf(b[0] - b[1]) < 0.5f + 0.05f * fabsf(b[0]); return 0.5f * (b[0] + b[1]); }
    return b[0];
}
void sensores_paso(void)
{
    bool ok;
    hal_lee(&E.s);
    float h = voto3(E.s.alt_m, &ok); if (ok) { E.alt_m = h; }
    E.alt_ok = ok;
    if (ok == E.sin_altimetro) { evento(EV_SENSOR, ok ? 1 : 0); E.sin_altimetro = !ok; }
    E.agarre_N = 0.0f; E.desliz_mm = 0.0f; E.contactos = 0u;
    for (int i = 0; i < N_PIES; i++) {
        const pie_t *p = &E.s.pie[i];
        if (isfinite(p->agarre_N) && p->agarre_N > 0.0f) { E.agarre_N += p->agarre_N; E.desliz_mm = fmaxf(E.desliz_mm, p->deslizo_mm); }
        if (p->contacto) { E.contactos++; }
    }
    /* ángulo del eje de la cola con la vertical */
    float c = 1.0f - 2.0f * (E.s.q[1] * E.s.q[1] + E.s.q[3] * E.s.q[3]);
    E.inclina_rad = acosf(fmaxf(-1.0f, fminf(1.0f, c)));
}
