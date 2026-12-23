/* Supervisor de perforación: sube el avance solo mientras el agarre doble al empuje. */
#include "fsw.h"
#define ATASCOS_MAX  3u
#define CICLOS_RETRO 50u
static uint8_t atascos; static uint16_t retro; static float avance;
void broca_inicia(void)   { E.broca = B_ESPERA; atascos = 0u; retro = 0u; avance = 0.0f; }
void broca_reinicia(void) { if (E.broca == B_SEGURO) { broca_inicia(); } }
void broca_ordena_extraer(void) { if (E.broca != B_SEGURO) { E.broca = B_EXTRAE; } }
void broca_paso(bool iniciar, bool pausa)
{
    const hal_sensores_t *s = &E.s;
    if (!s->broca_ok) { if (E.broca != B_SEGURO) { evento(EV_SENSOR, 2); } E.broca = B_SEGURO; }
    else if (E.desliz_mm > param(P_DESLIZ_MAX) && (E.broca == B_PERFORA || E.broca == B_RETROCEDE)) {
        evento(EV_DESLIZA, (int32_t)E.desliz_mm); E.broca = B_EXTRAE;
    }
    switch (E.broca) {
    case B_ESPERA:
        avance = 0.0f;
        if (iniciar && E.agarre_N >= param(P_AGARRE_MIN)) { E.broca = B_PERFORA; avance = 0.05f; atascos = 0u; }
        break;
    case B_PERFORA:
        if (s->prof_m >= param(P_PROF_FIN) || s->broca_C > param(P_BROCA_MAX_C)) { E.broca = B_EXTRAE; avance = -1.0f; break; }
        if (s->par_Nm > param(P_PAR_MAX)) {
            atascos++; retro = CICLOS_RETRO; avance = -0.5f; evento(EV_ATASCO, atascos);
            E.broca = (atascos >= ATASCOS_MAX) ? B_EXTRAE : B_RETROCEDE; break;
        }
        if (pausa) { avance = 0.0f; break; }
        if (s->empuje_N * param(P_MARGEN_AGARRE) > E.agarre_N) { avance *= 0.80f; }
        else if (avance < 1.0f) { avance += 0.005f; }
        if (avance > 1.0f) { avance = 1.0f; }
        break;
    case B_RETROCEDE:
        avance = -0.5f;
        if (retro > 0u) { retro--; } else { E.broca = B_PERFORA; avance = 0.05f; }
        break;
    case B_EXTRAE:
        avance = -1.0f;
        if (s->prof_m <= 0.0f) { E.broca = B_ESPERA; avance = 0.0f; }
        break;
    case B_SEGURO: default: E.broca = B_SEGURO; avance = 0.0f; break;   /* solo tierra lo reinicia */
    }
    E.a.avance = avance;
    E.a.gira_broca = (E.broca == B_PERFORA && !pausa) || E.broca == B_RETROCEDE || E.broca == B_EXTRAE;
}
