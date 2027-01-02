/* Shapes and paint for the pictures the port draws itself: the modifiers' symbols (modpaint.h), the medals (achieveart.h), the stars (prestige.c).
 * The numbers here are the modifiers', trials.h's TR_ numbers in their order. Plain C without the game's headers.
 * A picture is MODART_SIZE square; within it everything is measured from 0 to 100, y downwards. */
#ifndef PORT_MODART_H
#define PORT_MODART_H
#include <math.h>
#include <string.h>
#define MODART_SIZE 128
#define MODARTS 32                   /* as many as trials.h has TR_ numbers */
enum { MODART_TRAPS = 21, MODART_PICKPOCKETS, MODART_BARRELS, MODART_GENERALS, MODART_LAST_BREATH, MODART_CURSED, MODART_METEORS,
       MODART_SUPER_GEN, MODART_POTATO, MODART_CLOSE, MODART_DARK, MODART_TOKEN, MODART_ALL };   /* TOKEN: a blank modifier token */

#define MA_FN static __attribute__((unused))   /* no file needs all of them */
typedef struct { float c[3], a; } ModPx;   /* the pixel being made */
MA_FN float ma_min(float a, float b) { return a < b ? a : b; }
MA_FN float ma_max(float a, float b) { return a > b ? a : b; }
MA_FN float ma_unit(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
MA_FN float ma_len(float x, float y) { return __builtin_sqrtf(x * x + y * y); }
/* distances, negative inside */
MA_FN float ma_disc(float x, float y, float cx, float cy, float r) { return ma_len(x - cx, y - cy) - r; }
MA_FN float ma_oval(float x, float y, float cx, float cy, float a, float b) {
    float X = (x - cx) / a, Y = (y - cy) / b, q = ma_len(X, Y);
    return q < 0.01f ? -ma_min(a, b) : q * (q - 1) / ma_len(X / a, Y / b);
}
MA_FN float ma_line(float x, float y, float x0, float y0, float x1, float y1, float thick) {
    float ex = x1 - x0, ey = y1 - y0, t = ma_unit(((x - x0) * ex + (y - y0) * ey) / (ex * ex + ey * ey));
    return ma_len(x - x0 - ex * t, y - y0 - ey * t) - thick / 2;
}
MA_FN float ma_box(float x, float y, float x0, float y0, float x1, float y1, float r) {
    float dx = fabsf(x - (x0 + x1) / 2) - (x1 - x0) / 2 + r, dy = fabsf(y - (y0 + y1) / 2) - (y1 - y0) / 2 + r;
    return ma_len(ma_max(dx, 0), ma_max(dy, 0)) + ma_min(ma_max(dx, dy), 0) - r;
}
MA_FN float ma_poly(float x, float y, const float (*p)[2], int n) {
    float d = 1000;
    int i, j, in = 0;
    for (i = 0, j = n - 1; i < n; j = i++) {
        d = ma_min(d, ma_line(x, y, p[j][0], p[j][1], p[i][0], p[i][1], 0));
        if ((p[i][1] > y) != (p[j][1] > y) && x < (p[j][0] - p[i][0]) * (y - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) in = !in;
    }
    return in ? -d : d;
}
MA_FN float ma_heart(float x, float y, float cx, float cy, float s) {
    float X = fabsf(x - cx) / s, Y = (cy - y) / s + 0.55f, m, a, b;
    if (X + Y > 1) return (ma_len(X - 0.25f, Y - 0.75f) - 0.35355f) * s;
    m = 0.5f * ma_max(X + Y, 0);
    a = ma_len(X, Y - 1);
    b = ma_len(X - m, Y - m);
    return ma_min(a, b) * (X > Y ? s : -s);
}
MA_FN void ma_ink(ModPx* p, float d, unsigned rgb) {   /* one shape of one color over what is there */
    float on = ma_unit(0.5f - d * MODART_SIZE / 100.0f);
    int k;
    for (k = 0; k < 3; k++) p->c[k] += ((rgb >> (16 - 8 * k) & 255) - p->c[k]) * on;
}

/* the painted look (modpaint.h), as far as the crown needs it: one crown for everything that has one */
typedef struct { float c[3], h, shine, glow; } GdPx;   /* color, height, how much it shines, how much it lights itself */
MA_FN float gd_hash(int x, int y) { unsigned n = (unsigned)x * 374761393u + (unsigned)y * 668265263u; n = (n ^ n >> 13) * 1274126177u; return ((n ^ n >> 16) & 0xFFFF) / 65535.0f; }
MA_FN float gd_noise(float x, float y) {
    int X = (int)floorf(x), Y = (int)floorf(y);
    float u = x - X, v = y - Y;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    return (gd_hash(X, Y) * (1 - u) + gd_hash(X + 1, Y) * u) * (1 - v) + (gd_hash(X, Y + 1) * (1 - u) + gd_hash(X + 1, Y + 1) * u) * v;
}
MA_FN float gd_cloud(float x, float y) { return gd_noise(x, y) * 0.55f + gd_noise(x * 2.1f + 7, y * 2.1f) * 0.3f + gd_noise(x * 4.3f, y * 4.3f + 9) * 0.15f; }
MA_FN float gd_soft(float d, float w) { float t = ma_unit(0.5f - d / w); return t * t * (3 - 2 * t); }
MA_FN void gd_mix(GdPx* p, unsigned rgb, float on) { int k; for (k = 0; k < 3; k++) p->c[k] += ((rgb >> (16 - 8 * k) & 255) - p->c[k]) * on; }
/* a solid shape: rounded over `bend` from its edge up to `high`, worn by `wear`; it throws a shadow on what is there */
MA_FN void gd_solid(GdPx* p, float x, float y, float d, unsigned rgb, float bend, float high, float shine, float wear) {
    float on = ma_unit(0.5f - d * 1.28f), t = ma_unit(1 + d / bend), n = gd_cloud(x * 0.16f + high, y * 0.16f) - 0.5f, f = gd_noise(x * 0.9f, y * 0.9f) - 0.5f, k;
    int i;
    k = 1 - 0.8f * gd_soft(d - 1.2f, 4.5f);   /* the dark line around everything the game paints */
    for (i = 0; i < 3; i++) p->c[i] *= k;
    p->glow *= k;
    if (on <= 0) return;
    gd_mix(p, rgb, on);
    k = 1 + on * wear * (1.5f * n + 0.6f * f);
    for (i = 0; i < 3; i++) p->c[i] *= k;
    p->h += (high * __builtin_sqrtf(ma_max(0, 1 - t * t)) + wear * (2.2f * n + 0.5f * f) - p->h) * on;
    p->shine += (shine - p->shine) * on;
    p->glow += (0 - p->glow) * on;
}
MA_FN void gd_dent(GdPx* p, float d, float w, float deep, float dark) {   /* a groove (deep < 0: a swelling) */
    float s = gd_soft(d, w), k = 1 - dark * s;
    p->h -= deep * s;
    p->c[0] *= k; p->c[1] *= k; p->c[2] *= k;
}
MA_FN void gd_crown(GdPx* p, float x, float y, float cx, float cy, float s) {
    static const float c[7][2] = {{-23, -10}, {-11, 2}, {0, -15}, {11, 2}, {23, -10}, {19, 14}, {-19, 14}};
    float X = (x - cx) / s, Y = (y - cy) / s, b = Y - 0.012f * (361 - X * X);   /* its band is round */
    gd_solid(p, x, y, ma_poly(X, b, c, 7) * s, 0xE8AC1C, 5, 7, 1, 0.35f);
    gd_dent(p, ma_max(fabsf(b - 4.5f) - 0.3f, ma_poly(X, b, c, 7)) * s, 2.2f, 1.6f, 0.45f);   /* not beyond its edge */
    gd_solid(p, x, y, ma_min(ma_disc(X, b, 0, -15, 3.2f), ma_disc(fabsf(X), b, 23, -10, 3)) * s, 0xFFD040, 3, 5, 1, 0.1f);
    gd_solid(p, x, y, ma_disc(X, b, 0, 9, 3.3f) * s, 0xD01020, 3, 6, 1.3f, 0);
    gd_solid(p, x, y, ma_disc(fabsf(X), b, 11, 9, 2.4f) * s, 0x20A040, 2.5f, 5, 1.3f, 0);
}
/* that crown by itself, from the light it is painted in (modart_rows): what it adds to the color, and how much of what is behind still shows */
MA_FN float ma_crown_lit(float x, float y, float step, float* add) {   /* measured in crowns: its middle is 0, 0 */
    GdPx p[3], q;
    int k;
    for (k = 0; k < 3; k++) {
        memset(&p[k], 0, sizeof p[k]);
        gd_crown(&p[k], x + (k == 1) * step, y + (k == 2) * step, 0, 0, 0.88f);
    }
    memset(&q, 0, sizeof q);
    q.c[0] = q.c[1] = q.c[2] = 255;
    gd_crown(&q, x, y, 0, 0, 0.88f);
    {
        float nx = ma_max(-2.5f, ma_min(2.5f, (p[0].h - p[1].h) / step)), ny = ma_max(-2.5f, ma_min(2.5f, (p[0].h - p[2].h) / step));
        float z = 1 / __builtin_sqrtf(nx * nx + ny * ny + 1), l = ma_max(0, (-0.5f * nx - 0.62f * ny + 0.6f) * z), s = ma_max(0, (-0.3f * nx - 0.38f * ny + 0.87f) * z);
        s = s * s; s = s * s; s = s * s; s = s * s; s = s * s;
        for (k = 0; k < 3; k++) add[k] = ma_min(255, p[0].c[k] * (0.42f + 1.4f * l + (k == 2 ? 0.07f : 0)) + p[0].shine * 190 * s * s);
    }
    return ma_unit((q.c[0] - p[0].c[0]) / 255);
}
/* over a flat picture; its lower edge is at cy + 14 s */
MA_FN void ma_crown_at(ModPx* p, float x, float y, float cx, float cy, float s) {
    const float to = 0.88f / s, step = 50.0f / MODART_SIZE * to;   /* twice as fine as the picture */
    float sum[3] = {0, 0, 0}, through = 0, add[3];
    int i, k;
    if (fabsf(x - cx) > 36 * s || fabsf(y - cy) > 30 * s) return;
    for (i = 0; i < 4; i++) {
        through += ma_crown_lit((x - cx) * to + ((i & 1) - 0.5f) * step, (y - cy) * to + ((i >> 1) - 0.5f) * step, step, add) / 4;
        for (k = 0; k < 3; k++) sum[k] += add[k] / 4;
    }
    for (k = 0; k < 3; k++) p->c[k] = ma_min(255, p->c[k] * through + sum[k]);
    p->a = p->a * through + 1 - through;
}

static const float around[10][2] = {{1, 0}, {0.951f, 0.309f}, {0.809f, 0.588f}, {0.588f, 0.809f}, {0.309f, 0.951f}, {0, 1}, {-0.309f, 0.951f}, {-0.588f, 0.809f}, {-0.809f, 0.588f}, {-0.951f, 0.309f}};
#endif
