/* Termostatos con ramal de reserva: si el principal no calienta en 20 minutos, entra el segundo. */
#include <math.h>
#include "fsw.h"
static const struct { uint8_t nodo; float on, off; } C[N_CALEF] = {
    { NODO_BUS, 16.f, 20.f }, { NODO_COLLAR, -30.f, -25.f }, { NODO_COLA, -105.f, -100.f },
    { NODO_FUNDA, -90.f, -85.f }, { NODO_PLACA, -90.f, -85.f } };
static const float LIM[N_NODOS][2] = { { -155, 110 }, { -155, 110 }, { 5, 45 }, { -100, 90 }, { -45, 75 },
                                       { -110, 110 }, { -130, 180 }, { -110, 110 }, { -120, 110 }, { -190, 120 } };
static bool enc[N_CALEF], reserva[N_CALEF], alarma[N_NODOS]; static uint32_t t_on[N_CALEF]; static float T0[N_CALEF];
void termico_inicia(void) { for (int i = 0; i < N_CALEF; i++) { enc[i] = false; reserva[i] = false; } for (int i = 0; i < N_NODOS; i++) { alarma[i] = false; } }
void termico_paso(void)
{
    uint8_t A = 0u, B = 0u;
    for (int i = 0; i < N_CALEF; i++) {
        float T = E.s.temp_C[C[i].nodo];
        if (!isfinite(T)) { enc[i] = (E.ciclo / 3000u) % 2u == 0u; }      /* sin sensor: mitad del tiempo */
        else if (!enc[i] && T < C[i].on)  { enc[i] = true; t_on[i] = E.ciclo; T0[i] = T; }
        else if (enc[i] && T > C[i].off)  { enc[i] = false; }
        if (enc[i] && isfinite(T) && !reserva[i] && E.ciclo - t_on[i] > 12000u && T < T0[i]) { reserva[i] = true; evento(EV_CALEF_B, i); }
        if (enc[i]) { if (reserva[i]) { B |= (uint8_t)(1u << i); } else { A |= (uint8_t)(1u << i); } }
    }
    E.a.calef_A = A; E.a.calef_B = B;
    for (int i = 0; i < N_NODOS; i++) {
        bool f = E.s.temp_C[i] < LIM[i][0] || E.s.temp_C[i] > LIM[i][1];
        if (f && !alarma[i]) { evento(EV_TEMP, i); if (i == NODO_BUS) { mision_modo(M_SEGURO); } }
        alarma[i] = f;
    }
}
