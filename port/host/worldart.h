/* What Hot Potato and Stay Close show in the world (trialshow.c), painted here: a potato, the same one glowing red, and the links of an iron chain. Plain C without the game's headers. A picture is WORLDART_SIZE square; within it everything
 * is measured from 0 to 100, y downwards. */
#ifndef PORT_WORLDART_H
#define PORT_WORLDART_H
#define WORLDART_SIZE 128
/* the links: one seen from its face and one from its side, both lying along x and from 6 to 94 long; iron, gold and red-hot */
enum { WORLDART_POTATO, WORLDART_POTATO_HOT, WORLDART_LINK, WORLDART_GLOW = WORLDART_LINK + 6, WORLDARTS };   /* the last: a piece of a thin line of light along x, as long as the picture */

#ifndef WORLDART_NAMES              /* trialmods.c only says which one */
#include "trialart.h"
typedef struct { float c[3], a; } WaPx;   /* times its opacity */
static float wa_root(float v) { return v > 0 ? __builtin_sqrtf(v) : 0; }
static void wa_over(WaPx* p, float k, float r, float g, float b) {
    k = art_unit(k);
    p->c[0] = p->c[0] * (1 - k) + art_unit(r) * k;
    p->c[1] = p->c[1] * (1 - k) + art_unit(g) * k;
    p->c[2] = p->c[2] * (1 - k) + art_unit(b) * k;
    p->a = p->a * (1 - k) + k;
}
static float wa_cloud(float x, float y, int seed) { return 0.55f * art_noise(x, y, seed) + 0.3f * art_noise(2.1f * x, 2.1f * y, seed + 1) + 0.15f * art_noise(4.3f * x, 4.3f * y, seed + 2); }

static float wa_skin(float u, float v) {   /* how high the skin is: lumps, grain and a few eyes */
    static const float eye[6][2] = {{-20, -6}, {2, -14}, {19, 2}, {-6, 9}, {-25, 10}, {10, 17}};
    float h = 5.0f * wa_cloud(u * 0.07f + 9, v * 0.07f + 9, 31) + 1.1f * art_noise(u * 0.45f + 50, v * 0.45f + 50, 34);
    int i;
    for (i = 0; i < 6; i++) {
        float x = (u - eye[i][0]) / 4.2f, y = (v - eye[i][1]) / 2.2f, d = x * x + y * y;
        h -= 2.6f * __builtin_expf(-d);
        h += 1.3f * __builtin_expf(-(d - 2.2f) * (d - 2.2f)) * (y < 0 ? 1.0f : 0.2f);
    }
    return h;
}
static void wa_potato(WaPx* p, float x, float y, int hot) {
    float X = x - 50, Y = y - 54, u = 0.93f * X + 0.37f * Y, v = 0.93f * Y - 0.37f * X, a, b, q, edge;
    a = 37 + 3.0f * art_noise(v * 0.06f + 20, 3.5f, 41);
    b = 27 + 2.5f * art_noise(u * 0.05f + 20, 7.5f, 42) + 0.07f * u;   /* thicker at one end */
    q = __builtin_sqrtf(u * u / (a * a) + v * v / (b * b));
    edge = (q - 1) * b;
    if (hot) {   /* its light around it */
        float g = art_unit(1 - edge / 17);
        wa_over(p, 0.85f * g * g, 1.0f, 0.10f, 0.04f);
    }
    wa_over(p, 0.5f - (edge - 3.0f) / 1.2f, 0.09f, 0.045f, 0.02f);
    if (edge < 1) {
        float nx = u / (a * a) * b, ny = v / (b * b) * b, nz = wa_root(1 - q * q), h = wa_skin(u, v), len, light, rim, shine, tone, crack, r, g, k;
        nx -= 0.30f * (wa_skin(u + 0.8f, v) - h);
        ny -= 0.30f * (wa_skin(u, v + 0.8f) - h);
        len = __builtin_sqrtf(nx * nx + ny * ny + nz * nz) + 0.0001f;
        nx /= len, ny /= len, nz /= len;
        light = art_unit(-0.62f * nx - 0.60f * ny + 0.50f * nz);      /* the game's own pictures are lit from above on the left */
        shine = art_unit(-0.42f * nx - 0.45f * ny + 0.79f * nz);
        shine = shine * shine * shine * shine;
        shine = shine * shine * shine;
        rim = art_unit(0.75f * nx + 0.55f * ny - 0.10f) * (1 - nz);
        tone = wa_cloud(u * 0.05f + 70, v * 0.09f + 70, 51);
        r = 0.62f + 0.28f * tone, g = 0.40f + 0.25f * tone, k = 0.18f + 0.14f * tone;
        light = 0.20f + 1.02f * light;
        crack = __builtin_fabsf(wa_cloud(u * 0.055f + 30, v * 0.055f + 30, 61) - 0.5f);   /* where the noise crosses its middle */
        crack = art_unit(1 - crack / (hot ? 0.050f : 0.018f)) * (0.5f + 0.5f * nz);
        r = r * light + 0.22f * shine + 0.45f * rim, g = g * light + 0.18f * shine + 0.17f * rim, k = k * light + 0.10f * shine + 0.03f * rim;
        if (hot) {
            float core = crack * crack;
            r = r * 0.85f + 0.34f + 0.8f * crack, g = g * 0.26f + 0.01f + 0.42f * crack + 0.45f * core * core, k = k * 0.5f + 0.32f * core * core * core;
        } else {
            r *= 1 - 0.45f * crack, g *= 1 - 0.5f * crack, k *= 1 - 0.5f * crack;
        }
        wa_over(p, 0.5f - edge / 1.2f, r, g, k);
    }
}
static void wa_link(WaPx* p, float x, float y, int side, int heat) {
    static const float metal[3][3] = {{0.40f, 0.42f, 0.47f}, {0.80f, 0.56f, 0.17f}, {0.50f, 0.13f, 0.07f}};
    static const float glow[3][4] = {{0.25f, 0.95f, 0.45f, 0.30f}, {1.0f, 0.72f, 0.15f, 0.50f}, {1.0f, 0.22f, 0.04f, 0.85f}};
    const float tube = side ? 8.5f : 7.5f;
    float X = __builtin_fabsf(x - 50), Y = y - 50, dx, dy, far, off, s, nx, ny, nz, g, light, shine, wear, r, e, b;
    if (side) {   /* a rod, a little thicker where it bends */
        dx = X > 35.5f ? X - 35.5f : 0, dy = Y;
        far = __builtin_sqrtf(dx * dx + dy * dy);
        s = far / tube;
        nx = far > 0 ? dx / far : 0, ny = far > 0 ? dy / far : 0;
        off = far - tube;
    } else {      /* a ring drawn long: the middle of its wire */
        dx = X > 20 ? X - 20 : 0, dy = Y;
        far = __builtin_sqrtf(dx * dx + dy * dy);
        nx = far > 0 ? dx / far : 0, ny = far > 0 ? dy / far : 1;
        s = (far - 16.5f) / tube;
        if (s < 0) nx = -nx, ny = -ny, s = -s;
        off = s * tube - tube;
    }
    if (x < 50) nx = -nx;
    g = art_unit(1 - off / 11);
    wa_over(p, glow[heat][3] * g * g, glow[heat][0], glow[heat][1], glow[heat][2]);
    wa_over(p, 0.5f - (off - 2.6f) / 1.2f, 0.05f, 0.035f, 0.03f);
    if (off > 1) return;
    s = art_unit(s);
    nz = wa_root(1 - s * s), nx *= s, ny *= s;
    wear = wa_cloud(x * 0.11f + 4, y * 0.11f + 4, 81 + side);
    light = 0.22f + 0.95f * art_unit(-0.20f * nx - 0.72f * ny + 0.62f * nz);
    shine = art_unit(-0.10f * nx - 0.52f * ny + 0.85f * nz);
    shine = shine * shine * shine * shine;
    shine = shine * shine * shine * (0.35f + 0.65f * wear);
    light *= 0.70f + 0.60f * wear;
    r = metal[heat][0] * light + 0.75f * shine, e = metal[heat][1] * light + 0.70f * shine, b = metal[heat][2] * light + (heat == 1 ? 0.35f : 0.65f) * shine;
    if (heat == 2) {   /* glowing from inside */
        float in = nz * (0.45f + 0.75f * wear);
        r = metal[2][0] * light + 0.95f * in + 0.2f * shine, e = metal[2][1] * light + 0.55f * in * in + 0.2f * shine, b = metal[2][2] * light + 0.20f * in * in * in;
    }
    wa_over(p, 0.5f - off / 1.2f, r, e, b);
}
static void worldart(int which, unsigned char* rgba) {   /* WORLDART_SIZE square, the top line first */
    int x, y, c, i;
    for (y = 0; y < WORLDART_SIZE; y++)
        for (x = 0; x < WORLDART_SIZE; x++, rgba += 4) {
            WaPx p = {{0, 0, 0}, 0};
            float X = (x + 0.5f) * 100 / WORLDART_SIZE, Y = (y + 0.5f) * 100 / WORLDART_SIZE;
            if (which < WORLDART_LINK) wa_potato(&p, X, Y, which == WORLDART_POTATO_HOT);
            else if (which == WORLDART_GLOW) {
                float d = __builtin_fabsf(Y - 50) / 50, core = art_unit(1 - d / 0.22f), halo = art_unit(1 - d);
                wa_over(&p, 0.45f * halo * halo + 0.55f * core * core, 1.0f, 0.74f + 0.16f * core, 0.30f + 0.35f * core);
            } else i = which - WORLDART_LINK, wa_link(&p, X, Y, i % 2, i / 2);
            for (c = 0; c < 3; c++) rgba[c] = (unsigned char)(255 * art_unit(p.a > 0.002f ? p.c[c] / p.a : 0) + 0.5f);
            rgba[3] = (unsigned char)(255 * art_unit(p.a) + 0.5f);
        }
}
#endif
#endif
