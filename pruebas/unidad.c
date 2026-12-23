/* Pruebas unitarias de las piezas que no se ven en una misión completa. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "fsw.h"
#include "planta.h"
static int n, mal;
static void ok(const char *q, bool c) { n++; if (!c) { mal++; } printf("%-3s %s\n", c ? "ok" : "MAL", q); }
static bool hex(const uint8_t *h, const char *s) { char b[65]; for (int i = 0; i < 32; i++) { sprintf(b + 2 * i, "%02x", h[i]); } return strcmp(b, s) == 0; }
static size_t emitidas, malas; static void cuenta(const uint8_t *b, size_t k) { emitidas++; if (k != TRAMA_TM || crc16(b, k) != 0) { malas++; } }
int main(void)
{
    uint8_t h[32], k[32]; bool b; uint8_t t[256];
    ok("CRC-16 de \"123456789\" = 29B1", crc16((const uint8_t *)"123456789", 9) == 0x29B1);
    sha256((const uint8_t *)"abc", 3, h); ok("SHA-256 de \"abc\" (FIPS 180-4)", hex(h, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    sha256((const uint8_t *)"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, h); ok("SHA-256 de dos bloques", hex(h, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
    memset(k, 0, 32); memset(k, 0x0b, 20); hmac256(k, (const uint8_t *)"Hi There", 8, h); ok("HMAC-SHA-256 (RFC 4231, caso 1)", hex(h, "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"));
    ok("voto: mediana descarta un valor loco", fabsf(voto3((float[]){ 10, 900, 10.2f }, &b) - 10.2f) < .01f && b);
    ok("voto: dos que coinciden bastan", (voto3((float[]){ 10, NAN, 10.2f }, &b), b));
    ok("voto: dos que discrepan no valen", (voto3((float[]){ 10, NAN, 40 }, &b), !b));
    ok("voto: uno solo no vale", (voto3((float[]){ NAN, NAN, 10 }, &b), !b));
    param_inicia();
    ok("parámetro fuera de rango rechazado", !param_fija(P_META_KG, 5000) && fabsf(param(P_META_KG) - 300) < .1f);
    ok("parámetro NAN e índice inválido rechazados", !param_fija(P_META_KG, NAN) && !param_fija(99, 1) && !param_fija(-1, 1));
    ok("parámetro válido aceptado", param_fija(P_META_KG, 120) && fabsf(param(P_META_KG) - 120) < .1f);
    /* telemetría: toda trama mide 256 bytes y cierra su CRC */
    planta_inicia(&(falla_t){ .semilla = 1 }); planta_radio = cuenta; fsw_inicia(); for (int i = 0; i < 36000; i++) { fsw_ciclo(); planta_paso(); }
    ok("una hora de tramas con CRC correcto", emitidas > 50 && malas == 0);
    /* órdenes al azar: ninguna trama corrupta entra ni rompe nada */
    { unsigned r = 5; uint16_t antes = E.ord_ok; for (int i = 0; i < 200000; i++) { size_t L = (r = r * 1103515245u + 12345u) >> 24; for (size_t j = 0; j < L; j++) { t[j] = (uint8_t)((r = r * 1103515245u + 12345u) >> 16); } (void)ordenes_trama(t, L); }
      ok("200.000 tramas al azar rechazadas", E.ord_ok == antes); }
    { int entra = 0; for (int bit = 0; bit < 34 * 8; bit++) { size_t L = tc_arma(t, 900, ORD_NADA, NULL, 0, CLAVE_ENSAYO); t[bit / 8] ^= (uint8_t)(1 << (bit % 8)); if (ordenes_trama(t, L)) { entra++; } } ok("cualquier bit cambiado invalida la orden", entra == 0); }
    { /* aunque el CRC se recalcule, la firma protege el contenido */
      size_t L = tc_arma(t, 901, ORD_NADA, NULL, 0, CLAVE_ENSAYO); t[15] = ORD_ARMA; uint16_t c = crc16(t, L - 2); t[L-2] = (uint8_t)(c >> 8); t[L-1] = (uint8_t)c; ok("orden alterada con CRC válido rechazada", !ordenes_trama(t, L)); }
    { size_t L = tc_arma(t, 902, ORD_NADA, NULL, 0, CLAVE_ENSAYO); bool a = ordenes_trama(t, L), c = ordenes_trama(t, L); ok("orden legítima entra una sola vez", a && !c); }
    { uint8_t m = M_DESCENSO; size_t L; planta_inicia(&(falla_t){ .semilla = 1 }); fsw_inicia(); L = tc_arma(t, 1, ORD_ARMA, NULL, 0, CLAVE_ENSAYO); (void)ordenes_trama(t, L); P.t += 61; L = tc_arma(t, 2, ORD_MODO, &m, 1, CLAVE_ENSAYO); ok("el armado caduca a los 60 s", !ordenes_trama(t, L)); }
    printf("%d pruebas, %d fallos\n", n, mal); return mal != 0;
}
