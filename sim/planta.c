/* Modelo de la sonda y del asteroide. Sustituye al hardware en los ensayos. */
#include <math.h>
#include <string.h>
#include "planta.h"
#define DT 0.1f
#define G_AST 6.15e-5f
#define PERIODO (4.296 * 3600.0)
#define PI_F 3.14159265f
planta_t P; void (*planta_radio)(const uint8_t *, size_t);
/* Clave pública de ensayo. En vuelo la entrega el almacén seguro y nunca está en el código. */
const uint8_t CLAVE_ENSAYO[32] = "CLAVE-DE-ENSAYO-NO-USAR-EN-VUELO";
static falla_t F; static hal_actuadores_t A; static pie_t pie[N_PIES]; static float cap[N_PIES], bus_dis, falta_wob;
static uint8_t nv[64]; static bool nv_ok; static uint8_t cola[32][256]; static size_t lon[32]; static int c_in, c_out;
static double t_cierra, nav_hasta; static bool nav_hecho, rei_hecho, rei_pide, sen_mal, sen_hecho, desl_hecho, desl; static int atas; static unsigned rs;
static float rnd(void) { rs = rs * 1664525u + 1013904223u; return (float)(rs >> 8) / 16777216.0f; }
static float gau(void) { return sqrtf(-2.0f * logf(rnd() + 1e-9f)) * cosf(2.0f * PI_F * rnd()); }

/* --- HAL --- */
uint32_t hal_tiempo_s(void) { return (uint32_t)P.t; }
bool hal_nvram_lee(void *d, size_t n) { if (nv_ok) { memcpy(d, nv, n); } return nv_ok; }
void hal_nvram_escribe(const void *s, size_t n) { memcpy(nv, s, n); nv_ok = true; }
void hal_clave_ordenes(uint8_t k[32]) { memcpy(k, CLAVE_ENSAYO, 32); }
void hal_perro_guardian(void) { P.perro = 0; }
void hal_radio_envia(const uint8_t *b, size_t n) { if (planta_radio) { planta_radio(b, n); } }
size_t hal_radio_recibe(uint8_t *b, size_t m) { if (c_in == c_out) { return 0; } size_t n = lon[c_out]; if (n > m) { n = m; } memcpy(b, cola[c_out], n); c_out = (c_out + 1) % 32; return n; }
void planta_sube_orden(const uint8_t *t, size_t n) { memcpy(cola[c_in], t, n); lon[c_in] = n; c_in = (c_in + 1) % 32; }
void hal_escribe(const hal_actuadores_t *a) { A = *a; }
void hal_lee(hal_sensores_t *s)
{
    memset(s, 0, sizeof *s);
    memcpy(s->q, P.q, sizeof s->q); for (int i = 1; i < 4; i++) { s->q[i] += 2e-4f * gau(); } for (int i = 0; i < 3; i++) { s->w[i] = P.w[i] + 2e-5f * gau(); }
    for (int i = 0; i < 3; i++) { s->alt_m[i] = P.h + (0.01f + 0.002f * P.h) * gau(); s->vel_ms[i] = P.v[i] + 0.002f * gau(); }
    if (P.h < F.t_lidar) { for (int i = 0; i < F.lidar_muertos; i++) { s->alt_m[i] = i == 0 ? NAN : 77.0f; } }   /* uno mudo y otro trabado */
    s->pos_m[0] = P.pos[0] + 0.02f * gau(); s->pos_m[1] = P.pos[1] + 0.02f * gau(); s->nav_ok = P.t >= nav_hasta;
    s->carga = P.soc; s->genera_W = bus_dis; for (int i = 0; i < N_NODOS; i++) { s->temp_C[i] = P.T[i] - 273.15f + 0.2f * gau(); }
    memcpy(s->pie, pie, sizeof pie);
    s->empuje_N = P.wob * (1.0f + 0.03f * gau()); s->par_Nm = P.par * (1.0f + 0.03f * gau()); s->prof_m = P.prof;
    s->broca_C = P.T[NODO_COLA] - 273.15f + 0.12f * P.wob; s->broca_ok = !sen_mal; s->mineral_kg = P.kg;
}
bool planta_pide_reinicio(void) { bool r = rei_pide; rei_pide = false; return r; }
void planta_repara_broca(void) { sen_mal = false; }

/* --- térmica: misma red de diez nodos del diseño --- */
static const float Cn[10] = {24000,24000,190000,32000,30000,26000,22000,27000,38000,21000}, Ar[10] = {5.6f,5.6f,1.1f,0,.75f,2.6f,.25f,1.4f,4.4f,14.5f},
 ep[10] = {.88f,.88f,.80f,0,.35f,.35f,.30f,.50f,.80f,.85f}, al[10] = {.25f,.25f,.10f,0,.30f,.30f,.30f,.35f,.35f,.62f}, Ap[10] = {3.1f,0,.05f,0,.18f,.62f,.04f,.15f,1.1f,7.1f}, Fg[10] = {.12f,.12f,.05f,0,.2f,.45f,.6f,.48f,.35f,.3f};
static const struct { int a, b; float g; } Gc[] = {{0,1,2.5f},{0,4,.15f},{1,4,.15f},{2,4,.25f},{2,3,.4f},{4,3,.15f},{4,5,.12f},{4,6,.25f},{5,7,.10f},{7,6,.05f},{7,8,.20f},{4,9,.08f}},
 Gr[] = {{0,2,.09f},{1,2,.09f},{0,3,.042f},{1,3,.042f},{5,6,.275f}};
static const int Hn[N_CALEF] = {2,4,6,5,7}; static const float Hw[N_CALEF] = {220,70,60,120,90};
static float sol, p_cal;
static float p4(float x) { return x * x * x * x; }
static void termica(float dt)
{
    const float SB = 5.670374e-8f; float q[10], ph = 2.0f * PI_F * (float)fmod(P.t / PERIODO + 0.2, 1.0), s = fmaxf(0.0f, sinf(ph));
    float S = 1361.0f / F.dist_ua / F.dist_ua, fs = fminf(1.0f, 3.0f * s), Tg = 200.0f + 180.0f / sqrtf(F.dist_ua / 1.13f) * powf(fmaxf(0.0f, sinf(ph - .45f)), .6f);
    sol = S * fs; p_cal = 0.0f;
    for (int i = 0; i < 10; i++) { float lv = 1.0f; if (i == 2) { float c = P.T[2] - 273.15f; lv = c < 18 ? .08f : c > 30 ? 1.0f : .08f + .92f * (c - 18) / 12; } q[i] = sol * al[i] * Ap[i] * lv + ep[i] * Ar[i] * lv * SB * (Fg[i] * p4(Tg) + (1 - Fg[i]) * p4(2.7f) - p4(P.T[i])); }
    for (size_t k = 0; k < sizeof Gc / sizeof Gc[0]; k++) { float w = Gc[k].g * (P.T[Gc[k].a] - P.T[Gc[k].b]); q[Gc[k].a] -= w; q[Gc[k].b] += w; }
    for (size_t k = 0; k < sizeof Gr / sizeof Gr[0]; k++) { float w = Gr[k].g * SB * (p4(P.T[Gr[k].a]) - p4(P.T[Gr[k].b])); q[Gr[k].a] -= w; q[Gr[k].b] += w; }
    q[2] += A.cargas_no_esenciales ? 150.0f : 100.0f;
    for (int i = 0; i < N_CALEF; i++) { bool a = (A.calef_A >> i) & 1, b = (A.calef_B >> i) & 1; if ((a && F.calef_muerto != i + 1) || b) { q[Hn[i]] += Hw[i]; p_cal += Hw[i]; } }
    for (int i = 0; i < 10; i++) { P.T[i] += dt * q[i] / Cn[i]; }
}
void planta_inicia(const falla_t *f)
{
    memset(&P, 0, sizeof P); F = *f; if (F.empuje_rel <= 0) { F.empuje_rel = 1; } if (F.dist_ua <= 0) { F.dist_ua = 1.13f; } if (F.ucs_MPa <= 0) { F.ucs_MPa = 3; }
    rs = F.semilla * 7919u + 17u; for (int i = 0; i < 20; i++) { (void)rnd(); }
    P.t = 1000; P.h = 200; P.pos[0] = 4 * gau(); P.pos[1] = 4 * gau(); P.soc = .95f; P.soc_min = 1; P.bus_min = 99; P.bus_max = -99; P.ucs = F.ucs_MPa;
    static const float T0[10] = {-49,-90,20,-5,-20,-15,-15,-30,-40,20}; for (int i = 0; i < 10; i++) { P.T[i] = T0[i] + 273.15f; }
    float e = .15f * (rnd() - .5f), g = .15f * (rnd() - .5f); P.q[1] = e; P.q[3] = g; P.q[0] = sqrtf(1 - e * e - g * g);
    memset(&A, 0, sizeof A); memset(pie, 0, sizeof pie); nv_ok = false; c_in = c_out = 0; t_cierra = -1; nav_hasta = 0; atas = F.atascos;
    nav_hecho = rei_hecho = rei_pide = sen_mal = sen_hecho = desl_hecho = desl = false; falta_wob = 0;
}
static void agarre(void)
{
    if (P.contacto && A.patas == PATAS_CIERRAN) {
        if (t_cierra < 0) { t_cierra = P.t; bool malo = F.sitios_malos > 0; if (malo) { F.sitios_malos--; }
            for (int i = 0; i < N_PIES; i++) { cap[i] = (malo ? .15f : rnd() < .9f ? 1.0f : 0.0f) * 106.0f * expf(.35f * gau() - .061f); } }
        for (int i = 0; i < N_PIES; i++) { pie[i].agarre_N = P.t - t_cierra > 20 ? cap[i] : 0; }     /* tirón de prueba con los cables */
        P.cap_real = 0; for (int i = 0; i < N_PIES; i++) { P.cap_real += cap[i]; }
    } else { t_cierra = -1; P.cap_real = 0; desl = false; for (int i = 0; i < N_PIES; i++) { pie[i].agarre_N = 0; pie[i].deslizo_mm = 0; } }
    for (int i = 0; i < N_PIES; i++) { pie[i].contacto = P.contacto; }
}
static void vuelo(void)
{
    static const float J[3] = {1290, 400, 1230}; const float m = 743 + 180 + P.kg;     /* inercias distintas a las que supone el control */
    for (int i = 0; i < 3; i++) { P.v[i] += DT * (A.fuerza_N[i] * F.empuje_rel + .02f * gau()) / m; }
    P.v[2] -= DT * G_AST; P.hidracina += DT * (fabsf(A.fuerza_N[0]) + fabsf(A.fuerza_N[1]) + fabsf(A.fuerza_N[2]) + (fabsf(A.par_Nm[0]) + fabsf(A.par_Nm[1]) + fabsf(A.par_Nm[2])) / .95) / (220 * 9.81);
    bool libre = A.patas != PATAS_CIERRAN;
    if (P.contacto) { if (!(libre && A.fuerza_N[2] > .1f)) { P.v[0] = P.v[1] = P.v[2] = 0; P.w[0] = P.w[1] = P.w[2] = 0; return; } P.contacto = false; P.saltos++; P.pos[0] = 3.0f + gau() * .3f; P.pos[1] = gau(); P.prof = P.prof_max = 0; }
    P.h += DT * P.v[2]; P.pos[0] += DT * P.v[0]; P.pos[1] += DT * P.v[1];
    for (int i = 0; i < 3; i++) { P.w[i] += DT * (A.par_Nm[i] * F.empuje_rel + .01f * gau()) / J[i]; }
    float *q = P.q, *w = P.w, d[4] = { -q[1]*w[0]-q[2]*w[1]-q[3]*w[2], q[0]*w[0]+q[2]*w[2]-q[3]*w[1], q[0]*w[1]-q[1]*w[2]+q[3]*w[0], q[0]*w[2]+q[1]*w[1]-q[2]*w[0] }, n = 0;
    for (int i = 0; i < 4; i++) { q[i] += .5f * DT * d[i]; n += q[i] * q[i]; } n = sqrtf(n); for (int i = 0; i < 4; i++) { q[i] /= n; }
    if (P.h <= 0) { float inc = acosf(fminf(1, 1 - 2 * (q[1]*q[1] + q[3]*q[3]))) * 57.3f; P.v_toque_max = fmaxf(P.v_toque_max, -P.v[2]); P.incl_toque_max = fmaxf(P.incl_toque_max, inc);
        P.h = 0; P.contacto = true; P.prof = P.prof_max = 0; P.v[0] = P.v[1] = P.v[2] = 0; }
}
static void broca(void)
{
    if (!P.contacto) { P.wob = P.par = 0; return; }
    /* la dureza varía con la profundidad y de un pozo a otro */
    P.ucs = F.ucs_MPa * (1 + .35f * sinf(9 * P.prof + 2.1f * (float)P.saltos) + .15f * sinf(31 * P.prof));
    if (A.avance > 0 && A.gira_broca) { float v = A.avance * .005f / 60; P.prof += v * DT; P.wob = 345 * P.ucs / 3 * A.avance; P.par = 10.6f * P.ucs / 3 * A.avance;
        if (P.prof > P.prof_max) { P.kg += (P.prof - P.prof_max) * .02659f * 1700; P.prof_max = P.prof; }
        if (atas > 0 && P.prof > F.atasco_prof_m) { P.par = 80; }
    } else { P.wob = 0; if (P.par > 60 && A.avance < 0) { atas--; } P.par = A.gira_broca ? 1 : 0; if (A.avance < 0) { P.prof = fmaxf(0, P.prof + A.avance * .005f * DT); } }
    if (P.cap_real > 0) { P.rel_max = fmaxf(P.rel_max, P.wob / P.cap_real); if (P.wob > P.cap_real) { P.sobrecarga = true; for (int i = 0; i < N_PIES; i++) { pie[i].deslizo_mm += .1f; } } }
    if (!desl_hecho && F.desliza_prof_m > 0 && P.prof > F.desliza_prof_m) { desl_hecho = desl = true; }
    if (desl && pie[2].deslizo_mm < 9) { pie[2].deslizo_mm += .2f; }
    if (!sen_hecho && F.sensor_broca_prof_m > 0 && P.prof > F.sensor_broca_prof_m) { sen_hecho = sen_mal = true; }
    if (!rei_hecho && F.reinicia_prof_m > 0 && P.prof > F.reinicia_prof_m) { rei_hecho = rei_pide = true; }
}
void planta_paso(void)
{
    static int k; P.t += DT; P.perro++;
    agarre(); vuelo(); broca();
    if (!nav_hecho && F.nav_cae_m > 0 && P.h < F.nav_cae_m) { nav_hecho = true; nav_hasta = P.t + F.nav_dura_s; }
    if (!rei_hecho && F.reinicia_alt_m > 0 && P.h < F.reinicia_alt_m && !P.contacto) { rei_hecho = rei_pide = true; }
    if (++k % 50 == 0) { termica(5.0f); }
    bus_dis = sol * 7.26f * .9f * .30f * .80f * .85f * (float)(6 - F.petalos_rotos) / 6 * (A.petalos_abiertos ? 1 : 0);
    float usa = 100 + (A.cargas_no_esenciales ? 60 : 0) + p_cal + (A.gira_broca ? 30 + 70 * fabsf(A.avance) : 0);
    P.soc = fminf(1, P.soc + (bus_dis * .92f - usa / .92f) * DT / 3600 / 1850); if (P.soc < 0) { P.soc = 0; }
    float b = P.T[2] - 273.15f; P.soc_min = fminf(P.soc_min, P.soc); P.bus_min = fminf(P.bus_min, b); P.bus_max = fmaxf(P.bus_max, b);
}
