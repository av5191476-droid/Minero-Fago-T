/* Secuencia de la misión: descender, agarrar, perforar, saltar, repetir. */
#include "fsw.h"
#define SEG(x) ((uint32_t)((x) * 10u))
static bool vuelve;           /* la extracción en curso viene de una falla: hay que volver a agarrar */
static uint32_t t_cont;
static float prof_pozo;
void mision_modo(modo_t m)
{
    if (m == E.modo) { return; }
    E.modo = m; E.t_modo = 0u; t_cont = 0u; evento(EV_MODO, (int32_t)m);
    if (m == M_PERFORA) { prof_pozo = 0.0f; }
}
void mision_inicia(void) { E.modo = M_CRUCERO; E.t_modo = 0u; vuelve = false; t_cont = 0u; prof_pozo = 0.0f; }
bool mision_orden(modo_t p)
{
    bool vale = (p == M_SEGURO) || (p == M_DESCENSO && E.modo == M_CRUCERO) || (p == M_SALTO && E.modo == M_COMPLETA)
             || (p == M_CRUCERO && (E.modo == M_DESCENSO || E.modo == M_ABORTO) && E.alt_m > 20.0f);
    if (vale) { E.abortos = 0u; mision_modo(p); }
    return vale;
}
bool mision_recupera(void)
{
    if (E.modo != M_SEGURO) { return false; }
    E.abortos = 0u; E.intentos = 0u; broca_reinicia();
    if (E.s.prof_m > 0.0f)     { mision_modo(M_PERFORA); broca_ordena_extraer(); vuelve = true; }
    else if (E.contactos >= 4u){ mision_modo(M_AGARRE); }
    else                       { mision_modo(E.alt_m < 150.0f ? M_DESCENSO : M_CRUCERO); }
    return true;
}
static void aborta(int32_t causa)
{
    evento(EV_ABORTO, causa); E.abortos++; mision_modo(M_ABORTO);
}
static void otro_sitio(void) { E.intentos = 0u; mision_modo(M_SALTO); }

void mision_paso(void)
{
    nav_t nav = NAV_QUIETO; bool inicia = false; E.t_modo++;
    switch (E.modo) {
    case M_CRUCERO: E.a.patas = PATAS_ABIERTAS; nav = NAV_MANTIENE; break;
    case M_DESCENSO: {
        float vl2 = E.s.vel_ms[0] * E.s.vel_ms[0] + E.s.vel_ms[1] * E.s.vel_ms[1], vm = param(P_VLAT_MAX);
        E.a.patas = PATAS_ABIERTAS; nav = NAV_DESCIENDE;
        if (E.contactos >= 4u) { nav = NAV_PRESIONA; if (++t_cont > SEG(2)) { mision_modo(M_AGARRE); } break; }
        t_cont = 0u;
        if (E.contactos > 0u) { nav = NAV_PRESIONA; break; }
        if (!E.alt_ok)                                   { aborta(1); }
        else if (!E.s.nav_ok && E.alt_m < 20.0f)         { aborta(2); }
        else if (E.inclina_rad > param(P_INCLINA_MAX) && E.alt_m < 20.0f) { aborta(3); }
        else if (vl2 > vm * vm && E.alt_m < 1.0f)        { aborta(4); }
        break; }
    case M_AGARRE:
        E.a.patas = PATAS_CIERRAN; nav = NAV_PRESIONA;
        if (E.t_modo > SEG(60)) {
            if (E.agarre_N >= param(P_AGARRE_MIN)) { evento(EV_AGARRE_OK, (int32_t)E.agarre_N); E.intentos = 0u; E.abortos = 0u; vuelve = false; mision_modo(M_PERFORA); inicia = true; }
            else { evento(EV_AGARRE_MAL, (int32_t)E.agarre_N); E.intentos++; if (E.intentos >= 3u) { otro_sitio(); } else { E.a.patas = PATAS_SUELTAN; E.t_modo = 0u; } }
        } break;
    case M_PERFORA:
        E.a.patas = PATAS_CIERRAN;
        inicia = E.t_modo == 1u && !vuelve;
        if (E.s.prof_m > prof_pozo) { prof_pozo = E.s.prof_m; }
        if (E.broca == B_SEGURO) { mision_modo(M_SEGURO); break; }
        if (E.t_modo > 5u && E.broca == B_ESPERA) {
            if (prof_pozo > 0.05f) { E.pozos++; evento(EV_POZO, (int32_t)(prof_pozo * 1000.0f)); }
            if (E.s.mineral_kg >= param(P_META_KG)) { evento(EV_LLENA, (int32_t)E.s.mineral_kg); mision_modo(M_COMPLETA); }
            else { otro_sitio(); }
        } break;
    case M_SALTO:
        E.a.patas = PATAS_SUELTAN; nav = NAV_TRASLADA;
        if (E.contactos == 0u && E.alt_m > 0.8f * param(P_SALTO_M) && E.t_modo > SEG(60)
            && E.s.pos_m[0] * E.s.pos_m[0] + E.s.pos_m[1] * E.s.pos_m[1] < 0.25f) { mision_modo(M_DESCENSO); }
        if (!E.alt_ok) { aborta(1); }
        break;
    case M_ABORTO:
        E.a.patas = PATAS_ABIERTAS; nav = NAV_SUBE;
        /* sin altímetro la subida se termina por tiempo */
        if ((E.alt_ok && E.alt_m > 30.0f) || E.t_modo > SEG(200)) {
            if (E.abortos >= 3u || !E.alt_ok) { mision_modo(M_SEGURO); }
            else if (E.s.nav_ok && E.inclina_rad < 0.05f) { mision_modo(M_DESCENSO); }
            else { nav = NAV_MANTIENE; if (E.t_modo > SEG(900)) { mision_modo(M_SEGURO); } }
        } break;
    case M_COMPLETA: E.a.patas = PATAS_CIERRAN; break;
    case M_SEGURO: default:
        /* agarrada: no se suelta. En vuelo: se aleja y espera órdenes */
        if (E.contactos == 0u) { E.a.patas = PATAS_ABIERTAS; nav = (E.alt_ok && E.alt_m < 20.0f) ? NAV_SUBE : NAV_MANTIENE; }
        break;
    }
    nav_paso(nav);
    if (E.modo == M_PERFORA) { broca_paso(inicia, E.pausa_energia); }
    else { E.a.avance = 0.0f; E.a.gira_broca = false; }
}
