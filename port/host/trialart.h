/* The pictures of trialshow.c, drawn here: ten rune stones, dark and lit, with five signs between them, and the wax seal. Plain C without the game's
 * headers; rows y0 to y1 of a square picture, ART_SIZE wide. A stone has room for its glow around it. */
#ifndef PORT_TRIALART_H
#define PORT_TRIALART_H
#include <math.h>
#define ART_SIZE 192
#define ART_SIGNS 5
#define ART_LIT ART_SIGNS            /* + sign: the same stone, lit */
#define ART_SEAL (2 * ART_SIGNS)
#define ARTS (ART_SEAL + 1)
#define ART_ROOM 1.7f                /* how much wider a stone's picture is than the stone */

static float art_unit(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float art_line(float x, float y, const float* a, const float* b) {
    float ex = b[0] - a[0], ey = b[1] - a[1], t = art_unit(((x - a[0]) * ex + (y - a[1]) * ey) / (ex * ex + ey * ey));
    return __builtin_sqrtf((x - a[0] - ex * t) * (x - a[0] - ex * t) + (y - a[1] - ey * t) * (y - a[1] - ey * t));
}
static float art_dot(int x, int y, int seed) {   /* 0 to 1, always the same for a place */
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)seed * 2246822519u;
    h = (h ^ h >> 13) * 1274126177u;
    return ((h ^ h >> 16) & 0xFFFF) / 65535.0f;
}
static float art_noise(float x, float y, int seed) {
    int i = (int)__builtin_floorf(x), j = (int)__builtin_floorf(y);
    float u = x - i, v = y - j;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    return (art_dot(i, j, seed) * (1 - u) + art_dot(i + 1, j, seed) * u) * (1 - v) + (art_dot(i, j + 1, seed) * (1 - u) + art_dot(i + 1, j + 1, seed) * u) * v;
}
/* the stone's edge, negative inside; its corners are a little different for each sign */
static float art_stone(float x, float y, int sign) {
    static const float at[6][2] = {{0.17f, 0.16f}, {0.83f, 0.14f}, {0.89f, 0.46f}, {0.77f, 0.88f}, {0.24f, 0.89f}, {0.11f, 0.5f}};
    float p[6][2], d = 100;
    int i, j, in = 0;
    for (i = 0; i < 6; i++) {
        p[i][0] = at[i][0] + 0.05f * (art_dot(i, 1, sign + 9) - 0.5f);
        p[i][1] = at[i][1] + 0.05f * (art_dot(i, 2, sign + 9) - 0.5f);
    }
    for (i = 0, j = 5; i < 6; j = i++) {
        float far = art_line(x, y, p[i], p[j]);
        d = far < d ? far : d;
        if ((p[i][1] > y) != (p[j][1] > y) && x < (p[j][0] - p[i][0]) * (y - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) in = !in;
    }
    return (in ? -d : d) - 0.035f;
}
static float art_sign(float x, float y, int sign) {   /* how far from its strokes */
    static const float at[ART_SIGNS][6][2] = {
        {{0.35f, 0.75f}, {0.5f, 0.25f}, {0.66f, 0.75f}, {9, 9}, {0.32f, 0.55f}, {0.7f, 0.5f}},   /* 9: the next stroke begins anew */
        {{0.32f, 0.3f}, {0.68f, 0.3f}, {0.4f, 0.74f}, {0.7f, 0.74f}, {9, 9}, {9, 9}},
        {{0.36f, 0.25f}, {0.36f, 0.76f}, {0.68f, 0.5f}, {0.36f, 0.42f}, {9, 9}, {9, 9}},
        {{0.3f, 0.6f}, {0.5f, 0.28f}, {0.7f, 0.6f}, {0.5f, 0.78f}, {0.5f, 0.28f}, {9, 9}},
        {{0.34f, 0.27f}, {0.66f, 0.42f}, {0.36f, 0.58f}, {0.66f, 0.76f}, {9, 9}, {9, 9}}};
    float d = 100;
    int i;
    for (i = 0; i < 5; i++)
        if (at[sign][i][0] < 9 && at[sign][i + 1][0] < 9) {
            float far = art_line(x, y, at[sign][i], at[sign][i + 1]);
            d = far < d ? far : d;
        }
    return d;
}
static void art_put(unsigned char* o, const float* c, float a) {
    int k;
    for (k = 0; k < 3; k++) o[k] = (unsigned char)(255 * art_unit(c[k] / 255));
    o[3] = (unsigned char)(255 * art_unit(a) + 0.5f);
}
static void art_stone_at(float x, float y, int sign, int lit, unsigned char* o) {
    static const float grey[3] = {112, 116, 100}, glow[3] = {170, 50, 255}, bright[3] = {236, 184, 255}, dark[3] = {24, 24, 22}, halo[3] = {150, 40, 255};
    float d = art_stone(x, y, sign), e = 0.01f, on = art_unit(0.5f - d * ART_SIZE / ART_ROOM), c[3], bevel, nx, ny, shade, s, near, out;
    int k;
    nx = (art_stone(x + e, y, sign) - d) / e;
    ny = (art_stone(x, y + e, sign) - d) / e;
    bevel = art_unit(1 + d / 0.13f);
    shade = (0.62f + 0.3f * art_noise(x * 8, y * 8, sign) + 0.22f * art_noise(x * 24, y * 24, sign + 20) + 0.14f * art_noise(x * 60, y * 60, sign + 40)) *
            (1 - 0.5f * bevel * (0.45f * nx + 0.8f * ny)) * (1 - 0.35f * bevel * bevel);
    d = d > 0 ? d : 0;
    s = art_sign(x, y, sign);
    near = __builtin_expf(-(s / 0.11f) * (s / 0.11f));
    s = art_unit((0.052f - s) * 45 + 0.5f);
    for (k = 0; k < 3; k++) {
        c[k] = grey[k] * shade;
        c[k] = lit ? c[k] * (1 - 0.6f * near) + glow[k] * near : c[k] * 0.66f;
        c[k] += ((lit ? bright[k] : dark[k]) - c[k]) * s;
    }
    if (lit) {   /* its glow behind it, gone at the picture's edge */
        float mx = fabsf(x - 0.5f), my = fabsf(y - 0.5f), rim = art_unit((ART_ROOM / 2 - (mx > my ? mx : my)) / 0.12f);
        out = 0.8f * __builtin_expf(-(d / 0.14f) * (d / 0.14f)) * rim;
    } else {     /* a dark rim, so that it can be seen over anything */
        out = 0.75f * art_unit(1 - d / 0.05f);
    }
    for (k = 0; k < 3; k++) c[k] = (c[k] * on + (lit ? halo[k] : 0) * out * (1 - on)) / (on + out * (1 - on) + 0.0001f);
    art_put(o, c, on + out * (1 - on));
}
/* the wax: x and y from -1 to 1 */
static float art_rune(float x, float y) {
    static const float p[6][2] = {{-0.24f, 0.44f}, {0, -0.46f}, {0.26f, 0.44f}, {-0.34f, 0.04f}, {0.16f, -0.08f}, {0.38f, 0.12f}};
    float a = art_line(x, y, p[0], p[1]), b = art_line(x, y, p[1], p[2]), c = art_line(x, y, p[3], p[4]), d = art_line(x, y, p[4], p[5]);
    a = a < b ? a : b;
    c = c < d ? c : d;
    return art_unit((0.066f - (a < c ? a : c)) * 24 + 0.5f);
}
static float art_edge(float x, float y) {
    float a = __builtin_atan2f(y, x);
    return 0.9f + 0.035f * __builtin_sinf(5 * a + 1.5f) + 0.03f * __builtin_sinf(8 * a + 0.6f) + 0.02f * __builtin_sinf(13 * a + 2.5f);
}
static float art_wax(float x, float y) {   /* its height */
    float r = __builtin_sqrtf(x * x + y * y), in = art_edge(x, y) - r, ring = 1 - fabsf(r - 0.68f) / 0.06f, bowl = 0.64f - r;
    return 0.35f * __builtin_sqrtf(art_unit(in / 0.14f)) - 0.1f * art_unit(ring) - 1.4f * (bowl < 0 ? 0 : bowl > 0.06f ? 0.06f : bowl) - 0.13f * art_rune(x, y);
}
static void art_seal_at(float x, float y, unsigned char* o) {
    static const float wax[3] = {176, 26, 30}, gold[3] = {250, 205, 95};
    float e = 0.018f, l, g = art_rune(x, y), c[3], in = (art_edge(x, y) - __builtin_sqrtf(x * x + y * y)) * ART_SIZE / 2;
    int k;
    l = 0.62f - 0.16f * (0.55f * (art_wax(x + e, y) - art_wax(x - e, y)) + 0.75f * (art_wax(x, y + e) - art_wax(x, y - e))) / (2 * e) * -1.0f;
    l = l < 0.12f ? 0.12f : l > 1.6f ? 1.6f : l;
    for (k = 0; k < 3; k++) {
        float w = wax[k] * (l + 0.15f) + 300 * (l > 1.05f ? l - 1.05f : 0), m = l + 0.35f;
        c[k] = w + (gold[k] * (m < 0.5f ? 0.5f : m > 1.3f ? 1.3f : m) - w) * g * 0.92f;
    }
    art_put(o, c, art_unit(in + 0.5f));
}
static void art_rows(int which, int y0, int y1, unsigned char* px) {
    int x, y;
    for (y = y0; y < y1; y++)
        for (x = 0; x < ART_SIZE; x++) {
            float u = (x + 0.5f) / ART_SIZE - 0.5f, v = (y + 0.5f) / ART_SIZE - 0.5f;
            unsigned char* o = px + 4 * (y * ART_SIZE + x);
            if (which == ART_SEAL) art_seal_at(2 * u, 2 * v, o);
            else art_stone_at(0.5f + u * ART_ROOM, 0.5f + v * ART_ROOM, which % ART_SIGNS, which >= ART_LIT, o);
        }
}
#endif
