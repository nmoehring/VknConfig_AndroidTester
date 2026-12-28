/* The coder for cmupack.py: every channel foretold from its own last steps, and what is left written with odds that learn as they go.
   motions.js reads it back, with the same whole numbers. cc -O2 -shared -fPIC */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define PAST 8
#define SIZES 24
typedef struct { uint8_t *out; size_t n; uint64_t low; uint32_t range; uint8_t cache; uint64_t wait; } Coder;
static void shift(Coder *c)
{
    if ((uint32_t)c->low < 0xFF000000u || (c->low >> 32))
    {
        uint8_t b = c->cache;
        do { c->out[c->n++] = (uint8_t)(b + (uint8_t)(c->low >> 32)); b = 0xFF; } while (--c->wait);
        c->cache = (uint8_t)(c->low >> 24);
    }
    c->wait++;
    c->low = (c->low & 0x00FFFFFF) << 8;
}
static void bit(Coder *c, uint16_t *p, int b, int slow)
{
    uint32_t at = (c->range >> 12) * *p;
    if (!b) c->range = at, *p += (4096 - *p) >> slow; else c->low += at, c->range -= at, *p -= *p >> slow;
    while (c->range < (1u << 24)) c->range <<= 8, shift(c);
}
static void even(Coder *c, int b) { c->range >>= 1; if (b) c->low += c->range; while (c->range < (1u << 24)) c->range <<= 8, shift(c); }
/* q: many channels of n whole numbers each. Gives how many bytes. out must have room. */
size_t encode(const int32_t *q, int many, int n, uint8_t *out)
{
    Coder c = {out, 0, 0, 0xFFFFFFFFu, 0, 1};
    for (int k = 0; k < many; ++k, q += n)
    {
        uint16_t zero[16], sign[3], size[16][SIZES], first[SIZES];
        for (int i = 0; i < 16; ++i) { zero[i] = 2048; for (int j = 0; j < SIZES; ++j) size[i][j] = 2048; }
        for (int j = 0; j < SIZES; ++j) first[j] = 2048;
        sign[0] = sign[1] = sign[2] = 2048;
        int same = 1;
        for (int f = 1; f < n; ++f) same &= q[f] == q[0];
        even(&c, same);
        for (int b = 17; b >= 0; --b) even(&c, ((q[0] + 131072) >> b) & 1);
        if (same) continue;
        int32_t w[PAST] = {0}, d[PAST] = {0}, last = q[0];
        w[0] = 32768;
        int loud = 0, before = 0;
        for (int f = 1; f < n; ++f)
        {
            int64_t sum = 0;
            for (int i = 0; i < PAST; ++i) sum += (int64_t)w[i] * d[i];
            int32_t guess = (int32_t)((sum + 32768) >> 16), step = q[f] - last, e = step - guess;
            int m = 0;
            for (int l = loud; l && m < 15; l >>= 1) ++m;
            uint32_t a = (uint32_t)(e < 0 ? -e : e);
            bit(&c, &zero[m], a != 0, 5);
            if (a)
            {
                bit(&c, &sign[before], e < 0, 5);
                /* how many bits it has, and then them */
                int bits = 0;
                while ((a >> bits) > 1) ++bits;
                for (int i = 0; i < bits; ++i) bit(&c, &size[m][i], 1, 5);
                if (bits < SIZES - 1) bit(&c, &size[m][bits], 0, 5);
                for (int i = bits - 1; i >= 0; --i) if (i == bits - 1) bit(&c, &first[bits], (a >> i) & 1, 5); else even(&c, (a >> i) & 1);
            }
            before = e ? e < 0 ? 1 : 2 : 0;
            loud += (((int)(a > 4000 ? 4000 : a) << 6) - loud) / 8;
            if (e) for (int i = 0; i < PAST; ++i) if (d[i]) w[i] += ((d[i] > 0) == (e > 0) ? 1 : -1) * 300;
            for (int i = PAST - 1; i; --i) d[i] = d[i - 1];
            d[0] = step, last = q[f];
        }
    }
    for (int i = 0; i < 5; ++i) shift(&c);
    return c.n;
}
