#include <math.h>
#include "fsw.h"
typedef struct { float def, min, max; } fila_t;
static const fila_t T[N_PARAM] = {
    [P_VEL_DESC]      = { 0.30f, 0.05f, 0.50f }, [P_VEL_CONTACTO]  = { 0.06f, 0.03f, 0.12f },
    [P_AGARRE_MIN]    = { 250.f, 100.f, 900.f }, [P_MARGEN_AGARRE] = { 2.0f,  1.5f,  5.0f  },
    [P_PAR_MAX]       = { 42.0f, 10.0f, 60.0f }, [P_PROF_FIN]      = { 1.11f, 0.05f, 1.11f },
    [P_DESLIZ_MAX]    = { 5.0f,  1.0f,  10.0f }, [P_BROCA_MAX_C]   = { 170.f, 60.f,  170.f },
    [P_CARGA_PAUSA]   = { 0.35f, 0.25f, 0.80f }, [P_CARGA_REANUDA] = { 0.50f, 0.30f, 0.95f },
    [P_CARGA_SEGURO]  = { 0.20f, 0.10f, 0.40f }, [P_META_KG]       = { 300.f, 10.f,  300.f },
    [P_SALTO_M]       = { 5.0f,  3.0f,  20.0f }, [P_INCLINA_MAX]   = { 0.17f, 0.05f, 0.35f },
    [P_VLAT_MAX]      = { 0.05f, 0.02f, 0.10f } };
static float V[N_PARAM];
void param_inicia(void) { for (int i = 0; i < N_PARAM; i++) { V[i] = T[i].def; } }
float param(int id) { return (id >= 0 && id < N_PARAM) ? V[id] : 0.0f; }
bool param_fija(int id, float v)
{
    if (id < 0 || id >= N_PARAM || !isfinite(v) || v < T[id].min || v > T[id].max) { return false; }
    V[id] = v; return true;
}
