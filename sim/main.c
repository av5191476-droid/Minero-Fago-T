/* Simulador en lazo cerrado.
   ./sonda                     misión nominal, con resumen
   ./sonda --campana           16 escenarios con fallas y criterios de aceptación
   ./sonda --monte 200         misiones con roca, agarre y distancia al azar
   opciones: --tm archivo  --csv archivo  --ordenes archivo  --semilla n               */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fsw.h"
#include "planta.h"
static const char *MOD[N_MODOS] = { "SEGURO", "CRUCERO", "DESCENSO", "AGARRE", "PERFORA", "SALTO", "ABORTO", "COMPLETA" };
static FILE *f_tm; static uint32_t cnt;
static void graba(const uint8_t *b, size_t n) { if (f_tm) { fwrite(b, 1, n, f_tm); } }
static void manda(uint8_t op, const uint8_t *d, size_t n) { uint8_t t[256]; planta_sube_orden(t, tc_arma(t, ++cnt, op, d, n, CLAVE_ENSAYO)); }
static void manda_modo(uint8_t m) { manda(ORD_ARMA, NULL, 0); manda(ORD_MODO, &m, 1); }
typedef struct { bool sin_orden; double recupera_h; double horas; FILE *csv; FILE *ord; } corrida_t;
static void vuela(const falla_t *f, corrida_t c)
{
    planta_inicia(f); planta_radio = graba; cnt = 0; fsw_inicia();
    double t_seg = -1, prox = -1; uint8_t trama[256]; size_t nt = 0;
    if (!c.sin_orden && !c.ord) { manda_modo(M_DESCENSO); }
    for (long k = 0; P.t < 1000 + c.horas * 3600; k++) {
        if (c.ord) {   /* archivo: tiempo u32, longitud u16, trama */
            for (;;) {
                if (prox < 0) { uint8_t h[6]; if (fread(h, 1, 6, c.ord) != 6) { break; } prox = ((uint32_t)h[0] << 24) | ((uint32_t)h[1] << 16) | ((uint32_t)h[2] << 8) | h[3]; nt = (size_t)((h[4] << 8) | h[5]); if (nt > sizeof trama || fread(trama, 1, nt, c.ord) != nt) { break; } }
                if (P.t < prox) { break; } planta_sube_orden(trama, nt); prox = -1; } }
        fsw_ciclo(); planta_paso();
        if (planta_pide_reinicio()) { fsw_inicia(); }
        if (E.modo == M_SEGURO && c.recupera_h > 0) { if (t_seg < 0) { t_seg = P.t; } else if (P.t - t_seg > c.recupera_h * 3600) { planta_repara_broca(); manda(ORD_ARMA, NULL, 0); manda(ORD_RECUPERA, NULL, 0); t_seg = -1; } }
        if (c.csv && k % 100 == 0) { fprintf(c.csv, "%.0f,%s,%d,%.3f,%.4f,%.1f,%.1f,%.3f,%.3f,%.1f,%.3f,%.0f,%.1f,%.1f,%.1f\n", P.t - 1000, MOD[E.modo], (int)E.broca, P.h, P.v[2], E.agarre_N, P.wob, E.a.avance, P.prof, P.kg, P.soc, E.s.genera_W, P.T[2] - 273.15f, P.T[6] - 273.15f, P.T[9] - 273.15f); }
        if (E.modo == M_COMPLETA && E.t_modo > 600) { break; }
    }
    tm_vacia();
}
static int mal;
static void mira(const char *n, bool extra)
{
    bool inv = P.v_toque_max < .12f && P.incl_toque_max < 10 && P.soc_min > .10f && P.bus_min > 5 && P.bus_max < 45 && !P.sobrecarga && P.perro <= 1;
    bool ok = inv && extra; if (!ok) { mal++; }
    printf("%-3s %-46s %-8s %5.0f kg %2d pozos %5.1f h  empuje/agarre %.2f  batería %2.0f%%\n", ok ? "ok" : "MAL", n, MOD[E.modo], P.kg, E.pozos, (P.t - 1000) / 3600, P.rel_max, P.soc_min * 100);
}
static int campana(void)
{
    #define LLENA (E.modo == M_COMPLETA && P.kg >= 300)
    corrida_t c = { false, 0, 200, NULL, NULL }, r = { false, 1, 200, NULL, NULL };
    vuela(&(falla_t){ .semilla = 1 }, c);                                         mira("nominal", LLENA);
    vuela(&(falla_t){ .semilla = 2, .lidar_muertos = 1, .t_lidar = 50 }, c);      mira("un altímetro mudo", LLENA);
    vuela(&(falla_t){ .semilla = 3, .lidar_muertos = 2, .t_lidar = 10 }, (corrida_t){ false, 0, 3, NULL, NULL }); mira("dos altímetros perdidos a 10 m", E.ev[EV_ABORTO] > 0 && E.modo == M_SEGURO && !P.contacto && P.h > 10);
    vuela(&(falla_t){ .semilla = 4, .nav_cae_m = 15, .nav_dura_s = 120 }, c);     mira("sin navegación óptica a 15 m", LLENA && E.ev[EV_ABORTO] == 1);
    vuela(&(falla_t){ .semilla = 5, .sitios_malos = 4 }, c);                      mira("cuatro agarres fallidos seguidos", LLENA && E.ev[EV_AGARRE_MAL] >= 4 && P.saltos >= 6);
    vuela(&(falla_t){ .semilla = 6, .desliza_prof_m = .4f }, c);                  mira("un pie resbala a 0,4 m", LLENA && E.ev[EV_DESLIZA] == 1);
    vuela(&(falla_t){ .semilla = 7, .atascos = 5, .atasco_prof_m = .3f }, c);     mira("cinco atascos de broca", LLENA && E.ev[EV_ATASCO] == 5);
    vuela(&(falla_t){ .semilla = 8, .ucs_MPa = 12 }, (corrida_t){ false, 0, 400, NULL, NULL }); mira("roca de 12 MPa", LLENA && P.rel_max < .60f);
    vuela(&(falla_t){ .semilla = 9, .calef_muerto = 2, .dist_ua = 1.356f }, c);   mira("calefactor del collar averiado, afelio", LLENA && E.ev[EV_CALEF_B] == 1);
    vuela(&(falla_t){ .semilla = 10, .petalos_rotos = 3 }, (corrida_t){ false, 0, 400, NULL, NULL }); mira("tres pétalos solares perdidos", LLENA);
    vuela(&(falla_t){ .semilla = 11, .sensor_broca_prof_m = .5f }, r);            mira("fallan sensores de broca; tierra recupera", LLENA && E.ev[EV_SENSOR] > 0);
    vuela(&(falla_t){ .semilla = 12, .reinicia_prof_m = .6f }, c);                mira("reinicio del computador con broca dentro", LLENA && E.ev[EV_REINICIO] == 1);
    vuela(&(falla_t){ .semilla = 13, .reinicia_alt_m = 8 }, r);                   mira("reinicio a 8 m de altura; tierra recupera", LLENA && E.ev[EV_REINICIO] == 1);
    vuela(&(falla_t){ .semilla = 14, .empuje_rel = .5f }, c);                     mira("propulsores a mitad de empuje", LLENA);
    { /* intruso: ninguna de estas órdenes debe mover la sonda */
        planta_inicia(&(falla_t){ .semilla = 15 }); planta_radio = NULL; cnt = 0; fsw_inicia(); uint8_t t[256], m = M_DESCENSO, k[32] = { 7 }; size_t n;
        manda(ORD_NADA, NULL, 0);
        n = tc_arma(t, 50, ORD_ARMA, NULL, 0, k); planta_sube_orden(t, n);                          /* clave equivocada */
        n = tc_arma(t, 1, ORD_NADA, NULL, 0, CLAVE_ENSAYO); planta_sube_orden(t, n);                /* repetida         */
        n = tc_arma(t, 60, ORD_ARMA, NULL, 0, CLAVE_ENSAYO); t[9] ^= 1; planta_sube_orden(t, n);    /* bit cambiado     */
        n = tc_arma(t, 61, ORD_MODO, &m, 1, CLAVE_ENSAYO); planta_sube_orden(t, n);                 /* sin armar        */
        planta_sube_orden(t, 9);                                                                    /* truncada         */
        for (int i = 0; i < 600; i++) { fsw_ciclo(); planta_paso(); }
        mira("órdenes falsas, repetidas y truncadas", E.modo == M_CRUCERO && E.ord_ok == 1 && E.ord_mal == 5); }
    { uint8_t d[6] = { 0, 0, 0x0B, 0xB8, ORD_MODO, M_DESCENSO };                                     /* a los 3000 s     */
        planta_inicia(&(falla_t){ .semilla = 16 }); cnt = 0; fsw_inicia(); manda(ORD_ARMA, NULL, 0); manda(ORD_DIFERIDA, d, 6); double t0 = 0;
        for (int i = 0; i < 40000; i++) { fsw_ciclo(); planta_paso(); if (t0 <= 0 && E.modo == M_DESCENSO) { t0 = P.t; } }
        mira("orden diferida se cumple a su hora", fabs(t0 - 3000) < 1); }
    printf("%s: %d fallos\n", mal ? "CAMPAÑA NO SUPERADA" : "CAMPAÑA SUPERADA", mal); return mal != 0;
}
static int monte(int n)
{
    int ok = 0, seg = 0, viola = 0; double hs = 0, hz = 0; float peor = 0, bat = 1;
    for (int i = 0; i < n; i++) {
        srand((unsigned)i + 1u); double a = (rand() % 1000) / 1000., b = (rand() % 1000) / 1000.;
        vuela(&(falla_t){ .semilla = 1000u + (unsigned)i, .ucs_MPa = (float)exp(log(3) + .8 * (2 * a - 1)), .dist_ua = (float)(.897 + .459 * b) }, (corrida_t){ false, 0, 400, NULL, NULL });
        if (E.modo == M_COMPLETA) { ok++; hs += (P.t - 1000) / 3600; hz += P.hidracina; } else { seg++; printf("  caso %d termina en %s: roca %.1f MPa, %.0f kg\n", i, MOD[E.modo], exp(log(3) + .8 * (2 * a - 1)), P.kg); }
        if (P.sobrecarga || P.v_toque_max > .12f || P.bus_min < 5 || P.bus_max > 45) { viola++; }
        peor = fmaxf(peor, P.rel_max); bat = fminf(bat, P.soc_min);
    }
    printf("%d misiones: %d completas, %d detenidas, %d con límites violados. Media %.1f h y %.2f kg de hidracina. Peor empuje/agarre %.2f, batería mínima %.0f%%\n", n, ok, seg, viola, hs / (ok ? ok : 1), hz / (ok ? ok : 1), peor, bat * 100);
    return viola != 0;
}
int main(int argc, char **argv)
{
    corrida_t c = { false, 0, 200, NULL, NULL }; falla_t f = { .semilla = 1 };
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--campana")) { return campana(); }
        if (i + 1 < argc) {
            if (!strcmp(argv[i], "--monte")) { return monte(atoi(argv[++i])); }
            else if (!strcmp(argv[i], "--tm")) { f_tm = fopen(argv[++i], "wb"); }
            else if (!strcmp(argv[i], "--csv")) { c.csv = fopen(argv[++i], "w"); if (c.csv) { fprintf(c.csv, "t_s,modo,broca,alt_m,vz_ms,agarre_N,empuje_N,avance,prof_m,mineral_kg,carga,genera_W,bus_C,cola_C,petalos_C\n"); } }
            else if (!strcmp(argv[i], "--ordenes")) { c.ord = fopen(argv[++i], "rb"); if (!c.ord) { perror("ordenes"); return 2; } }
            else if (!strcmp(argv[i], "--semilla")) { f.semilla = (unsigned)atoi(argv[++i]); }
        }
    }
    vuela(&f, c); if (f_tm) { fclose(f_tm); } if (c.csv) { fclose(c.csv); }
    printf("Fin en modo %s: %.0f kg en %d pozos, %.1f h. Toque a %.0f mm/s, hidracina %.2f kg, batería mínima %.0f%%\n", MOD[E.modo], P.kg, E.pozos, (P.t - 1000) / 3600, P.v_toque_max * 1000, P.hidracina, P.soc_min * 100);
    return 0;
}
