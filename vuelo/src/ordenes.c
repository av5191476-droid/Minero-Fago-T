/* Órdenes de tierra. Trama TC (CCSDS 232.0) > paquete espacial (133.0) > orden firmada.
   Se rechaza todo lo que falle en CRC, destino, longitud, firma o contador. */
#include <string.h>
#include "fsw.h"
#define N_DIF 16
#define FIRMA 16u
static uint32_t ultimo, t_arma; static bool armado;
static struct { bool usada; uint32_t t; uint8_t op, n, d[8]; } dif[N_DIF];
static uint32_t u32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
uint16_t crc16(const uint8_t *d, size_t n)
{
    uint16_t c = 0xFFFFu;
    for (size_t i = 0u; i < n; i++) { c ^= (uint16_t)(d[i] << 8); for (int b = 0; b < 8; b++) { c = (c & 0x8000u) ? (uint16_t)((c << 1) ^ 0x1021u) : (uint16_t)(c << 1); } }
    return c;
}
void ordenes_inicia(uint32_t c) { ultimo = c; armado = false; memset(dif, 0, sizeof dif); }
uint32_t ordenes_contador(void) { return ultimo; }
static bool arma_vale(void) { bool v = armado && hal_tiempo_s() - t_arma <= 60u; armado = false; return v; }
static bool ejecuta(uint8_t op, const uint8_t *d, size_t n, bool diferida)
{
    switch (op) {
    case ORD_NADA:     return true;
    case ORD_ARMA:     armado = true; t_arma = hal_tiempo_s(); return true;
    case ORD_ABORTA:   if (E.modo == M_DESCENSO || E.modo == M_SALTO) { mision_modo(M_ABORTO); return true; } return false;
    /* las órdenes que mueven la sonda exigen armar antes; ir a seguro, no */
    case ORD_MODO:     return n == 1u && d[0] < N_MODOS && (d[0] == M_SEGURO || diferida || arma_vale()) && mision_orden((modo_t)d[0]);
    case ORD_RECUPERA: return arma_vale() && mision_recupera();
    case ORD_PARAM: {  if (n != 5u) { return false; }
                       uint32_t u = u32(d + 1); float v; memcpy(&v, &u, 4); return param_fija(d[0], v); }
    case ORD_DIFERIDA: /* tiempo u32, operación, datos. Diferir algo que mueve la sonda también exige armar */
        if (diferida || n < 5u || n > 13u || u32(d) <= hal_tiempo_s()) { return false; }
        if (d[4] != ORD_NADA && d[4] != ORD_PARAM && d[4] != ORD_MODO) { return false; }
        if (d[4] == ORD_MODO && !arma_vale()) { return false; }
        for (int i = 0; i < N_DIF; i++) { if (!dif[i].usada) { dif[i].usada = true; dif[i].t = u32(d); dif[i].op = d[4]; dif[i].n = (uint8_t)(n - 5u); memcpy(dif[i].d, d + 5, n - 5u); return true; } }
        return false;
    default: return false;
    }
}
static void cuenta(bool ok, int32_t dato) { if (ok) { E.ord_ok++; } else { E.ord_mal++; } evento(ok ? EV_ORDEN_OK : EV_ORDEN_MAL, dato); }
bool ordenes_trama(const uint8_t *t, size_t n)
{
    uint8_t k[32], h[32]; uint8_t dif_firma = 0u;
    /* 5 cabecera TC + 6 cabecera de paquete + 5 (contador, operación) + firma + 2 CRC */
    if (n < 18u + FIRMA || n > 256u)                                           { cuenta(false, 1); return false; }
    if (crc16(t, n - 2u) != (uint16_t)((t[n-2u] << 8) | t[n-1u]))               { cuenta(false, 2); return false; }
    if ((((t[0] & 3u) << 8) | t[1]) != SCID || (size_t)((((t[2] & 3u) << 8) | t[3]) + 1u) != n) { cuenta(false, 3); return false; }
    const uint8_t *p = t + 5; size_t np = n - 7u;
    if ((((p[0] & 7u) << 8) | p[1]) != APID_ORDEN || (size_t)(((p[4] << 8) | p[5]) + 7) != np) { cuenta(false, 4); return false; }
    hal_clave_ordenes(k); hmac256(k, p, np - FIRMA, h); memset(k, 0, sizeof k);
    for (size_t i = 0u; i < FIRMA; i++) { dif_firma |= (uint8_t)(h[i] ^ p[np - FIRMA + i]); }   /* tiempo constante */
    if (dif_firma != 0u)                                                       { cuenta(false, 5); return false; }
    uint32_t c = u32(p + 6); if (c <= ultimo)                                  { cuenta(false, 6); return false; }
    ultimo = c;
    bool ok = ejecuta(p[10], p + 11, np - 11u - FIRMA, false);
    cuenta(ok, ok ? p[10] : 100 + p[10]); return ok;
}
void ordenes_paso(void)
{
    uint8_t b[256]; size_t n = hal_radio_recibe(b, sizeof b);
    if (n > 0u) { (void)ordenes_trama(b, n); }
    for (int i = 0; i < N_DIF; i++) { if (dif[i].usada && hal_tiempo_s() >= dif[i].t) { dif[i].usada = false; bool ok = ejecuta(dif[i].op, dif[i].d, dif[i].n, true); cuenta(ok, dif[i].op); } }
}
