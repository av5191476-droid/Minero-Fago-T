/* Telemetría: paquetes espaciales (CCSDS 133.0) dentro de tramas TM (132.0) de 256 bytes con CRC. */
#include <math.h>
#include <string.h>
#include "fsw.h"
#define DATOS (TRAMA_TM - 8u)            /* 6 de cabecera, 2 de CRC */
static uint8_t T[TRAMA_TM]; static size_t pos; static uint16_t fhp; static uint8_t cuadro; static uint16_t sec[2];
void tm_inicia(void) { pos = 0u; fhp = 0x7FFu; cuadro = 0u; sec[0] = 0u; sec[1] = 0u; }
static void emite(void)
{
    T[0] = (uint8_t)(SCID >> 4); T[1] = (uint8_t)((SCID & 0xFu) << 4); T[2] = cuadro; T[3] = cuadro; cuadro++;
    uint16_t st = (uint16_t)(0x1800u | fhp); T[4] = (uint8_t)(st >> 8); T[5] = (uint8_t)st;
    uint16_t c = crc16(T, TRAMA_TM - 2u); T[TRAMA_TM-2u] = (uint8_t)(c >> 8); T[TRAMA_TM-1u] = (uint8_t)c;
    hal_radio_envia(T, TRAMA_TM); pos = 0u; fhp = 0x7FFu;
}
static void abre(void) { if (fhp == 0x7FFu) { fhp = (uint16_t)pos; } }
static void mete(const uint8_t *d, size_t n)
{
    while (n > 0u) { size_t k = DATOS - pos; if (k > n) { k = n; } memcpy(T + 6u + pos, d, k); pos += k; d += k; n -= k; if (pos == DATOS) { emite(); } }
}
void tm_paquete(uint16_t apid, const uint8_t *d, size_t n)
{
    uint8_t b[6 + 96]; if (n == 0u || n > 96u) { return; }
    uint16_t *s = &sec[apid == APID_EVENTO ? 1 : 0], q = (uint16_t)(0xC000u | (*s & 0x3FFFu)); (*s)++;
    b[0] = (uint8_t)(apid >> 8); b[1] = (uint8_t)apid; b[2] = (uint8_t)(q >> 8); b[3] = (uint8_t)q; b[4] = (uint8_t)((n - 1u) >> 8); b[5] = (uint8_t)(n - 1u);
    memcpy(b + 6, d, n); abre(); mete(b, n + 6u);
}
void tm_vacia(void)
{
    static const uint8_t cero[DATOS] = { 0 }; if (pos == 0u) { return; }
    size_t r = DATOS - pos; if (r < 7u) { r += DATOS; }                 /* un paquete de relleno mide al menos 7 */
    uint8_t c[6] = { 0x07u, 0xFFu, 0xC0u, 0u, (uint8_t)((r - 7u) >> 8), (uint8_t)(r - 7u) };
    abre(); mete(c, 6u); r -= 6u;
    while (r > 0u) { size_t k = (r > DATOS) ? DATOS : r; mete(cero, k); r -= k; }
}
static uint8_t *p16(uint8_t *p, float v, float lo, float hi) { int32_t i = isfinite(v) ? (int32_t)lroundf(fmaxf(lo, fminf(hi, v))) : (int32_t)lo; p[0] = (uint8_t)((uint32_t)i >> 8); p[1] = (uint8_t)i; return p + 2; }
static uint8_t *p32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) { p[i] = (uint8_t)(v >> (24 - 8*i)); } return p + 4; }
void tm_estado(void)
{
    uint8_t b[64], *p = b;
    p = p32(p, hal_tiempo_s()); *p++ = (uint8_t)E.modo; *p++ = (uint8_t)E.broca; *p++ = E.pozos; *p++ = E.abortos;
    p = p32(p, (uint32_t)(int32_t)lroundf(E.alt_m * 1000.f));
    p = p16(p, E.s.vel_ms[2] * 1000.f, -32768, 32767); p = p16(p, E.inclina_rad * 5729.6f, 0, 65535);
    p = p16(p, E.s.carga * 1000.f, 0, 1000); p = p16(p, E.s.genera_W, 0, 65535);
    p = p16(p, E.agarre_N * 10.f, 0, 65535); p = p16(p, E.s.empuje_N * 10.f, 0, 65535); p = p16(p, E.s.par_Nm * 100.f, 0, 65535);
    p = p16(p, E.s.prof_m * 1000.f, 0, 65535); p = p16(p, E.a.avance * 1000.f, -32768, 32767); p = p16(p, E.s.mineral_kg * 10.f, 0, 65535);
    p = p16(p, (float)E.ord_ok, 0, 65535); p = p16(p, (float)E.ord_mal, 0, 65535);
    *p++ = E.a.calef_A; *p++ = E.a.calef_B;
    for (int i = 0; i < N_NODOS; i++) { p = p16(p, E.s.temp_C[i] * 10.f, -32768, 32767); }
    tm_paquete(APID_ESTADO, b, (size_t)(p - b));
}
void evento(evento_t id, int32_t dato)
{
    if (id < N_EVENTOS) { E.ev[id]++; }
    uint8_t b[9]; (void)p32(p32(b, hal_tiempo_s()), (uint32_t)dato); b[8] = (uint8_t)id; tm_paquete(APID_EVENTO, b, 9u);
}
