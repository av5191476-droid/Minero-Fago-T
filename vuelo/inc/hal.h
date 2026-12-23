/* Frontera con el hardware. El software de vuelo solo toca la sonda por aquí:
   en el simulador la implementa sim/planta.c; en vuelo, los controladores reales. */
#ifndef HAL_H
#define HAL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define N_PIES   6
#define N_NODOS  10     /* mismos nodos que la red térmica de diseño */
#define N_CALEF  5

enum { NODO_SOL, NODO_SOMBRA, NODO_BUS, NODO_BODEGA, NODO_COLLAR,
       NODO_FUNDA, NODO_COLA, NODO_PLACA, NODO_PATAS, NODO_PETALOS };

typedef struct { bool contacto; float agarre_N; float deslizo_mm; } pie_t;

typedef struct {
    float q[4];            /* actitud, escalar primero, respecto al objetivo      */
    float w[3];            /* rad/s                                               */
    float alt_m[3];        /* dos lidar y cámara; NAN si no hay medida            */
    float pos_m[2];        /* desvío lateral respecto al punto de aterrizaje      */
    float vel_ms[3];       /* x, y, vertical (positiva hacia arriba)              */
    bool  nav_ok;          /* navegación óptica con solución                      */
    float carga;           /* batería, 0 a 1                                      */
    float genera_W;
    float temp_C[N_NODOS];
    pie_t pie[N_PIES];
    float empuje_N, par_Nm, prof_m, broca_C;
    bool  broca_ok;        /* sensores de broca coherentes                        */
    float mineral_kg;
} hal_sensores_t;

typedef enum { PATAS_ABIERTAS, PATAS_CIERRAN, PATAS_SUELTAN } patas_t;

typedef struct {
    float   par_Nm[3];     /* control de actitud                                  */
    float   fuerza_N[3];   /* propulsores, ejes de superficie                     */
    patas_t patas;
    float   avance;        /* cables: -1 sube, 0 quieto, 1 baja a 5 mm/min        */
    bool    gira_broca;
    uint8_t calef_A, calef_B;  /* un bit por calefactor, ramal principal y reserva */
    bool    cargas_no_esenciales;
    bool    petalos_abiertos;
} hal_actuadores_t;

uint32_t hal_tiempo_s(void);                                  /* reloj de misión      */
void     hal_lee(hal_sensores_t *s);
void     hal_escribe(const hal_actuadores_t *a);
size_t   hal_radio_recibe(uint8_t *buf, size_t max);          /* 0 si no hay trama    */
void     hal_radio_envia(const uint8_t *buf, size_t n);
bool     hal_nvram_lee(void *dst, size_t n);
void     hal_nvram_escribe(const void *src, size_t n);
void     hal_clave_ordenes(uint8_t clave[32]);                /* almacén seguro       */
void     hal_perro_guardian(void);                            /* hay que llamarlo a 10 Hz */
#endif
