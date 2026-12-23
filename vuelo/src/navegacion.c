/* Actitud: realimentación de cuaternión. Traslación: perfil de frenado y control lateral. */
#include <math.h>
#include "fsw.h"
#define F_MAX 4.0f                       /* cuatro toberas de 1 N por eje */
#define PAR_LIM 1.8f
static const float J[3] = { 1250.f, 420.f, 1250.f };   /* kg m2, eje Y = cola */
static float lim(float v, float m) { return fmaxf(-m, fminf(m, v)); }
static void actitud(void)
{
    const float wn = 0.05f, z = 0.9f, s = (E.s.q[0] < 0.0f) ? -1.0f : 1.0f;
    for (int i = 0; i < 3; i++) {
        float u = -J[i] * (2.0f * wn * wn * s * E.s.q[i + 1] + 2.0f * z * wn * E.s.w[i]);
        if (fabsf(u) < 0.01f) { u = 0.0f; }             /* banda muerta: ahorra hidracina */
        E.a.par_Nm[i] = lim(u, PAR_LIM);
    }
}
static void traslada(float vz, bool lateral)
{
    for (int i = 0; i < 2; i++) {
        float vr = lateral ? lim(-0.02f * E.s.pos_m[i], 0.08f) : 0.0f;
        E.a.fuerza_N[i] = E.s.nav_ok ? lim(MASA_KG * 0.08f * (vr - E.s.vel_ms[i]), F_MAX) : 0.0f;
    }
    float f = MASA_KG * 0.15f * (vz - E.s.vel_ms[2]);
    E.a.fuerza_N[2] = (fabsf(f) < 0.05f) ? 0.0f : lim(f, F_MAX);
}
void nav_paso(nav_t o)
{
    for (int i = 0; i < 3; i++) { E.a.par_Nm[i] = 0.0f; E.a.fuerza_N[i] = 0.0f; }
    switch (o) {
    case NAV_MANTIENE:  actitud(); traslada(0.0f, false); break;
    case NAV_SUBE:      actitud(); traslada(0.20f, false); break;
    case NAV_TRASLADA:  actitud(); traslada(lim(0.1f * (param(P_SALTO_M) - E.alt_m), 0.1f), true); break;
    case NAV_DESCIENDE: {
        /* velocidad de la que todavía se puede frenar con la mitad del empuje */
        float v = sqrtf(2.0f * 0.5f * F_MAX / MASA_KG * fmaxf(E.alt_m - 0.5f, 0.0f));
        v = fmaxf(param(P_VEL_CONTACTO), fminf(v, param(P_VEL_DESC)));
        actitud(); traslada(-v, E.alt_m > 0.3f); break; }
    case NAV_PRESIONA:  E.a.fuerza_N[2] = -2.0f; break; /* pega la sonda al suelo mientras agarran los pies */
    case NAV_QUIETO: default: break;
    }
}
