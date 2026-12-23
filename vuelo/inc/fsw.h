#ifndef FSW_H
#define FSW_H
#include "hal.h"
#define DT_S 0.1f                        /* ciclo de 10 Hz */
#define MASA_KG 923.0f

/* ---- parámetros ajustables desde tierra ---- */
enum { P_VEL_DESC, P_VEL_CONTACTO, P_AGARRE_MIN, P_MARGEN_AGARRE, P_PAR_MAX, P_PROF_FIN,
       P_DESLIZ_MAX, P_BROCA_MAX_C, P_CARGA_PAUSA, P_CARGA_REANUDA, P_CARGA_SEGURO,
       P_META_KG, P_SALTO_M, P_INCLINA_MAX, P_VLAT_MAX, N_PARAM };
void  param_inicia(void);
float param(int id);
bool  param_fija(int id, float v);       /* rechaza valores fuera de rango */

/* ---- modos ---- */
typedef enum { M_SEGURO, M_CRUCERO, M_DESCENSO, M_AGARRE, M_PERFORA, M_SALTO, M_ABORTO, M_COMPLETA, N_MODOS } modo_t;
typedef enum { B_ESPERA, B_PERFORA, B_RETROCEDE, B_EXTRAE, B_SEGURO } broca_t;

/* ---- eventos ---- */
typedef enum { EV_ARRANQUE = 1, EV_REINICIO, EV_MODO, EV_ORDEN_OK, EV_ORDEN_MAL, EV_SENSOR, EV_ABORTO,
               EV_AGARRE_OK, EV_AGARRE_MAL, EV_POZO, EV_ATASCO, EV_DESLIZA, EV_ENERGIA, EV_CALEF_B,
               EV_TEMP, EV_LLENA, N_EVENTOS } evento_t;
void evento(evento_t id, int32_t dato);

/* ---- estado visible para todos los módulos ---- */
typedef struct {
    hal_sensores_t   s;                  /* última lectura                      */
    hal_actuadores_t a;                  /* lo que se va a mandar               */
    float   alt_m;  bool alt_ok, sin_altimetro; /* altitud votada               */
    float   agarre_N, desliz_mm; uint8_t contactos;
    float   inclina_rad;
    modo_t  modo;   uint32_t t_modo;     /* ciclos en el modo                   */
    broca_t broca;
    uint8_t pozos, abortos, intentos;
    bool    pausa_energia, ahorro;
    uint16_t ord_ok, ord_mal;
    uint32_t ciclo;
    uint16_t ev[N_EVENTOS];              /* cuántas veces ocurrió cada evento   */
} estado_t;
extern estado_t E;

/* ---- módulos ---- */
void  sensores_paso(void);
float voto3(const float v[3], bool *ok);

typedef enum { NAV_QUIETO, NAV_MANTIENE, NAV_DESCIENDE, NAV_SUBE, NAV_TRASLADA, NAV_PRESIONA } nav_t;
void  nav_paso(nav_t orden);

void  broca_inicia(void);
void  broca_paso(bool iniciar, bool pausa);
void  broca_ordena_extraer(void);
void  broca_reinicia(void);

void  energia_paso(void);
void  termico_inicia(void);
void  termico_paso(void);

void  mision_inicia(void);
void  mision_paso(void);
void  mision_modo(modo_t m);
bool  mision_orden(modo_t pedido);       /* transición pedida por tierra */
bool  mision_recupera(void);

/* ---- comunicaciones ---- */
#define SCID        0x1F4u               /* identificador de ejemplo, sin asignar */
#define TRAMA_TM    256u
#define APID_ESTADO 0x101u
#define APID_EVENTO 0x102u
#define APID_ORDEN  0x181u
enum { ORD_NADA = 1, ORD_MODO, ORD_PARAM, ORD_ARMA, ORD_RECUPERA, ORD_ABORTA, ORD_DIFERIDA };
uint16_t crc16(const uint8_t *d, size_t n);
void     sha256(const uint8_t *d, size_t n, uint8_t h[32]);
void     hmac256(const uint8_t k[32], const uint8_t *d, size_t n, uint8_t h[32]);
void     ordenes_inicia(uint32_t ultimo_contador);
uint32_t ordenes_contador(void);
void     ordenes_paso(void);
bool     ordenes_trama(const uint8_t *t, size_t n);
void     tm_inicia(void);
void     tm_paquete(uint16_t apid, const uint8_t *d, size_t n);
void     tm_vacia(void);                 /* completa y emite la trama abierta */
void     tm_estado(void);

void fsw_inicia(void);
void fsw_ciclo(void);
#endif
