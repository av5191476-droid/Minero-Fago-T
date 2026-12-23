#ifndef PLANTA_H
#define PLANTA_H
#include "hal.h"
typedef struct {
    unsigned semilla;
    float ucs_MPa;              /* resistencia media de la roca            */
    float dist_ua;
    int   lidar_muertos;  float t_lidar;      /* por altitud: fallan al bajar de t_lidar m */
    float nav_cae_m, nav_dura_s;              /* pierde navegación óptica bajo esa altura  */
    int   sitios_malos;                       /* cuántos agarres iniciales no prenden      */
    float desliza_prof_m;                     /* un pie resbala al llegar a esta profundidad */
    int   atascos;        float atasco_prof_m;
    int   calef_muerto;                       /* índice + 1 del ramal A averiado           */
    int   petalos_rotos;
    float sensor_broca_prof_m;                /* los sensores de broca fallan              */
    float reinicia_prof_m, reinicia_alt_m;    /* reinicio del computador                   */
    float empuje_rel;                         /* 1 = propulsores sanos                     */
} falla_t;
typedef struct {
    double t; float h, v[3], pos[2], q[4], w[3], soc, T[N_NODOS], prof, prof_max, kg, wob, par, cap_real, ucs;
    /* registro de lo peor visto */
    float v_toque_max, incl_toque_max, soc_min, bus_min, bus_max, rel_max; int saltos, perro; bool contacto, sobrecarga;
    double hidracina;
} planta_t;
extern planta_t P;
void planta_inicia(const falla_t *f);
void planta_paso(void);
bool planta_pide_reinicio(void);
void planta_repara_broca(void);
void planta_sube_orden(const uint8_t *t, size_t n);
extern void (*planta_radio)(const uint8_t *b, size_t n);
size_t tc_arma(uint8_t *out, uint32_t contador, uint8_t op, const uint8_t *d, size_t n, const uint8_t clave[32]);
extern const uint8_t CLAVE_ENSAYO[32];
#endif
