/* SHA-256 (FIPS 180-4) y HMAC (RFC 2104). Mensajes de hasta 400 bytes. */
#include <string.h>
#include "fsw.h"
static const uint32_t K[64] = {
0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u };
static uint32_t rr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
static void bloque(uint32_t H[8], const uint8_t *p)
{
    uint32_t w[64], v[8];
    for (int i = 0; i < 16; i++) { w[i] = ((uint32_t)p[4*i] << 24) | ((uint32_t)p[4*i+1] << 16) | ((uint32_t)p[4*i+2] << 8) | p[4*i+3]; }
    for (int i = 16; i < 64; i++) { w[i] = w[i-16] + (rr(w[i-15],7) ^ rr(w[i-15],18) ^ (w[i-15] >> 3)) + w[i-7] + (rr(w[i-2],17) ^ rr(w[i-2],19) ^ (w[i-2] >> 10)); }
    memcpy(v, H, sizeof v);
    for (int i = 0; i < 64; i++) {
        uint32_t a = v[7] + (rr(v[4],6) ^ rr(v[4],11) ^ rr(v[4],25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
        uint32_t b = (rr(v[0],2) ^ rr(v[0],13) ^ rr(v[0],22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        for (int j = 7; j > 0; j--) { v[j] = v[j-1]; }
        v[4] += a; v[0] = a + b;
    }
    for (int i = 0; i < 8; i++) { H[i] += v[i]; }
}
void sha256(const uint8_t *d, size_t n, uint8_t h[32])
{
    uint32_t H[8] = { 0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u };
    uint8_t f[128] = { 0 }; size_t i = 0u;
    for (; i + 64u <= n; i += 64u) { bloque(H, d + i); }
    size_t r = n - i, L = (r < 56u) ? 64u : 128u; uint64_t bits = (uint64_t)n * 8u;
    if (r > 0u) { memcpy(f, d + i, r); }
    f[r] = 0x80u; for (size_t k = 0u; k < 8u; k++) { f[L - 1u - k] = (uint8_t)(bits >> (8u * k)); }
    bloque(H, f); if (L == 128u) { bloque(H, f + 64); }
    for (int k = 0; k < 8; k++) { for (int j = 0; j < 4; j++) { h[4*k+j] = (uint8_t)(H[k] >> (24 - 8*j)); } }
}
void hmac256(const uint8_t k[32], const uint8_t *d, size_t n, uint8_t h[32])
{
    uint8_t b[64 + 400] = { 0 }, o[96];
    if (n > 400u) { memset(h, 0, 32); return; }
    for (size_t i = 0u; i < 64u; i++) { uint8_t c = (i < 32u) ? k[i] : 0u; b[i] = c ^ 0x36u; o[i] = c ^ 0x5cu; }
    memcpy(b + 64, d, n); sha256(b, 64u + n, o + 64); sha256(o, 96u, h);
}
