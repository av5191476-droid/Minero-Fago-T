/* Lado de tierra en C: arma una trama de orden firmada. Equivale a tierra/estacion.py */
#include <string.h>
#include "fsw.h"
#include "planta.h"
size_t tc_arma(uint8_t *t, uint32_t c, uint8_t op, const uint8_t *d, size_t n, const uint8_t k[32])
{
    uint8_t *p = t + 5, h[32]; size_t np = 11u + n + 16u, N = np + 7u;
    p[0] = 0x19; p[1] = (uint8_t)APID_ORDEN; p[2] = 0xC0; p[3] = (uint8_t)c; p[4] = (uint8_t)((np - 7u) >> 8); p[5] = (uint8_t)(np - 7u);
    for (int i = 0; i < 4; i++) { p[6 + i] = (uint8_t)(c >> (24 - 8 * i)); }
    p[10] = op; if (n > 0u) { memcpy(p + 11, d, n); }
    hmac256(k, p, 11u + n, h); memcpy(p + 11 + n, h, 16);
    t[0] = (uint8_t)(0x20u | (SCID >> 8)); t[1] = (uint8_t)SCID; t[2] = (uint8_t)((N - 1u) >> 8); t[3] = (uint8_t)(N - 1u); t[4] = 0;
    uint16_t x = crc16(t, N - 2u); t[N-2u] = (uint8_t)(x >> 8); t[N-1u] = (uint8_t)x; return N;
}
