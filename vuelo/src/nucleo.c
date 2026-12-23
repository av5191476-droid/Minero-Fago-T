/* Ejecutivo cíclico: un solo hilo, orden fijo, 10 Hz. Guarda lo esencial en memoria no volátil. */
#include <string.h>
#include "fsw.h"
estado_t E;
static modo_t modo_guardado; static uint32_t contador_guardado;
typedef struct { uint32_t firma; uint8_t modo, pozos, abortos, libre; uint32_t contador; uint32_t crc; } guardado_t;
#define FIRMA_NV 0x46543031u
static void guarda(void)
{
    guardado_t g; memset(&g, 0, sizeof g);
    g.firma = FIRMA_NV; g.modo = (uint8_t)E.modo; g.pozos = E.pozos; g.abortos = E.abortos; g.contador = ordenes_contador();
    g.crc = crc16((const uint8_t *)&g, offsetof(guardado_t, crc)); hal_nvram_escribe(&g, sizeof g);
}
void fsw_inicia(void)
{
    guardado_t g; memset(&E, 0, sizeof E); E.s.q[0] = 1.0f;
    modo_guardado = N_MODOS; contador_guardado = 0xFFFFFFFFu;
    param_inicia(); tm_inicia(); termico_inicia(); broca_inicia(); mision_inicia();
    bool ok = hal_nvram_lee(&g, sizeof g) && g.firma == FIRMA_NV && g.crc == crc16((const uint8_t *)&g, offsetof(guardado_t, crc));
    ordenes_inicia(ok ? g.contador : 0u); sensores_paso();
    if (!ok) { evento(EV_ARRANQUE, 0); return; }
    evento(EV_REINICIO, g.modo); E.pozos = g.pozos; E.abortos = g.abortos;
    /* Tras un reinicio inesperado: con la broca dentro, sacarla; apoyada, volver a agarrar; en vuelo, alejarse */
    E.modo = M_SEGURO;
    if (g.modo == M_COMPLETA) { E.modo = M_COMPLETA; }
    else if (g.modo == M_CRUCERO) { E.modo = M_CRUCERO; }
    else if (g.modo != M_SEGURO && E.contactos >= 4u) { (void)mision_recupera(); }
}
void fsw_ciclo(void)
{
    E.ciclo++;
    sensores_paso(); ordenes_paso(); energia_paso(); termico_paso(); mision_paso();
    hal_escribe(&E.a);
    if (E.modo != modo_guardado || ordenes_contador() != contador_guardado) { guarda(); modo_guardado = E.modo; contador_guardado = ordenes_contador(); }
    if (E.ciclo % 100u == 0u)  { tm_estado(); }          /* cada 10 s  */
    if (E.ciclo % 1200u == 0u) { tm_vacia(); }           /* cada 2 min */
    hal_perro_guardian();
}
