/* The achievements' medals (achieve.c), one for each AC_ number, painted like the modifiers' symbols (modpaint.h), from 0 to 100, y downwards.
 * The frame's metal says how much it pays: bronze, silver, gold, and violet for the hardest. Plain C without the game's headers.
 * A crown is always drawn last: it sits on top of what it crowns. */
#ifndef PORT_ACHIEVEART_H
#define PORT_ACHIEVEART_H
#include "achieve.h"
#include "modpaint.h"

#define AA_GREEN 0x86C03C, 0x568A30
#define AA_IN(cx, cy, s) 50 + (x - (cx)) / (s), 50 + (y - (cy)) / (s)   /* something that is made for the whole picture, small and elsewhere */
static float aa_star(float x, float y, float cx, float cy, float s) {
    static const float p[10][2] = {{0, -10}, {2.6f, -3.6f}, {9.5f, -3.1f}, {4.2f, 1.4f}, {5.9f, 8.1f}, {0, 4.4f}, {-5.9f, 8.1f}, {-4.2f, 1.4f}, {-9.5f, -3.1f}, {-2.6f, -3.6f}};
    return ma_poly((x - cx) / s, (y - cy) / s, p, 10) * s;
}
static void aa_knight(GdPx* p, float x, float y, float cx, float cy, float s, unsigned rgb) { gd_hero(p, 50 + (x - cx) / s, 48 + (y - cy) / s, 50, rgb); }
static void aa_sword(GdPx* p, float x, float y, float cx, float cy, float s, int left) {   /* its tip up, to the right or the left */
    float X = (left ? cx - x : x - cx) / s, Y = (y - cy) / s, u = (X - Y) * 0.7071f, v = (X + Y) * 0.7071f;
    gd_solid(p, x, y, ma_max(ma_max(fabsf(v) - 5.5f + ma_max(u - 24, 0) * 0.5f, u - 35), -14 - u) * s, 0xB8C4CC, 5.5f, 7, 1.3f, 0.25f);
    gd_dent(p, ma_line(u, v, -12, 0, 22, 0, 0.8f) * s, 2, 1.8f, 0.4f);
    gd_wood(p, x, y, ma_box(u, v, -29, -3.2f, -15, 3.2f, 2) * s, 3, 4);
    gd_gold(p, x, y, ma_min(ma_box(u, v, -18, -14, -12, 14, 2.5f), ma_disc(u, v, -31, 0, 5)) * s, 3, 6);
}
static void aa_coin(GdPx* p, float x, float y, float cx, float cy, float s) {   /* it lies there */
    gd_solid(p, x, y, ma_min(ma_oval(x, y, cx, cy + 5 * s, 17 * s, 8 * s), ma_box(x, y, cx - 17 * s, cy, cx + 17 * s, cy + 5 * s, 0)), 0xA47410, 3, 3, 0.8f, 0.4f);
    gd_gold(p, x, y, ma_oval(x, y, cx, cy, 17 * s, 8 * s), 2, 4);
    gd_dent(p, fabsf(ma_oval(x, y, cx, cy, 12 * s, 5 * s)) - 0.4f, 1.8f, 1.4f, 0.4f);
}
static void aa_ten(GdPx* p, float x, float y, float cx, float cy, float s, unsigned rgb) {   /* the highest difficulty: 10, on an iron plate */
    float X = (x - cx) / s, Y = (y - cy) / s;
    gd_steel(p, x, y, ma_box(X, Y, -24, -18, 24, 18, 5) * s, 3, 12);
    gd_dent(p, ma_box(X, Y, -20, -14, 20, 14, 3) * s, 2, 3, 0.85f);
    gd_light(p, ma_min(ma_min(ma_line(X, Y, -11, -9, -11, 9, 6), ma_line(X, Y, -11, -9, -15, -5, 5)), fabsf(ma_oval(X, Y, 6, 0, 7.5f, 9)) - 2.9f) * s, 2, rgb, 1);
}
static void aa_portal(GdPx* p, float x, float y, float cx, float cy, float s) {
    float X = (x - cx) / s, Y = (y - cy) / s, r = ma_len(X, Y * 0.88f), t = __builtin_atan2f(Y, X), n = gd_cloud(X * 0.12f, Y * 0.12f) - 0.5f;
    gd_light(p, (r - 34) * s, 16, 0x6828E0, 0.9f);
    gd_light(p, (r - 30 + 8 * n) * s, 4, 0x4418B0, 1);
    gd_light(p, ma_max(r - 28, 3.4f * __builtin_sinf(t * 2 + r * 0.3f + 2 * n) + 0.6f) * s, 4, 0xB478FF, 1);
    gd_light(p, ma_max(r - 26, 3.4f * __builtin_sinf(t * 2 + r * 0.3f + 2 * n) + 2.6f) * s, 2, 0xECD8FF, 0.9f);
    gd_light(p, (r - 8) * s, 9, 0xFFFFFF, 1);
}
static void aa_gems(GdPx* p, float x, float y, float cy, float r) {   /* five of them in a row, one for each modifier */
    static const unsigned c[5] = {0xE82018, 0xF0A010, 0x30B830, 0x2878F0, 0xB040F0};
    int i;
    for (i = 0; i < 5; i++) {
        float cx = 50 + (i - 2) * 3.1f * r;
        gd_gold(p, x, y, ma_disc(x, y, cx, cy, r + 1.8f), 2, 4);
        gd_solid(p, x, y, ma_disc(x, y, cx, cy, r), c[i], r, 7, 1.5f, 0.1f);
    }
}
static void aa_flame(GdPx* p, float x, float y, float cx, float low, float high, float w) {
    float n = 7 * (gd_cloud(x * 0.16f + cx, y * 0.12f) - 0.5f), t = ma_unit((low - y) / (low - high)), d = ma_max(fabsf(x - cx) - w * (1 - t * t), ma_max(high - y, y - low)) + n;
    gd_light(p, d - 1, 5, 0xE84008, 1);
    gd_light(p, d + 3, 5, 0xFFA818, 1);
    gd_light(p, d + 6.5f, 4, 0xFFF0A0, 1);
}
static void aa_z(GdPx* p, float x, float y, float cx, float cy, float s) {   /* asleep */
    float X = x - cx, Y = y - cy;
    gd_dent(p, ma_disc(x, y, cx, cy, 5 * s), 14, 0, 0.6f);
    gd_light(p, ma_min(ma_line(X, Y, -6 * s, -7 * s, 6 * s, -7 * s, 3.2f), ma_min(ma_line(X, Y, 6 * s, -7 * s, -6 * s, 7 * s, 3.2f), ma_line(X, Y, -6 * s, 7 * s, 6 * s, 7 * s, 3.2f))), 1.8f, 0xF4F0FF, 1);
}
static void aa_nine(GdPx* p, float x, float y, float cx) {
    gd_gold(p, x, y, ma_min(fabsf(ma_oval(x, y, cx, 40, 9.5f, 10.5f)) - 4.2f, ma_line(x, y, cx + 9.5f, 42, cx + 1, 71, 8.4f)), 4.2f, 7);
}
static void aa_glass(GdPx* p, float x, float y) {   /* an hourglass */
    static const float glass[7][2] = {{-40, 24}, {17, 24}, {15, 37}, {3, 50}, {15, 63}, {17, 76}, {-40, 76}};
    float a = fabsf(x - 50), d = ma_poly(a, y, glass, 7) - 2, k;
    gd_wood(p, x, y, ma_line(a, y, 23, 24, 23, 76, 6), 3, 5);
    gd_solid(p, x, y, d, 0x9CC4D0, 14, 13, 1.5f, 0.1f);
    k = ma_min(ma_max(d + 3, 40 - y), ma_max(d + 3, 60 + a * 0.35f - y));
    gd_solid(p, x, y, k, 0xF4B018, 6, 15, 0.3f, 0.5f);
    gd_light(p, ma_line(x, y, 50, 47, 50, 70, 2), 1.6f, 0xFFD040, 0.9f);
    gd_light(p, ma_line(x, y, 39, 29, 41, 36, 2), 2, 0xFFFFFF, 0.8f);
    gd_wood(p, x, y, ma_min(ma_box(x, y, 23, 13, 77, 24, 4), ma_box(x, y, 23, 76, 77, 87, 4)), 5, 7);
}

static void aa_mark(GdPx* p, int which, float x, float y) {
    static const float wing[9][2] = {{0, 72}, {6, 38}, {22, 24}, {40, 12}, {39, 34}, {34, 48}, {28, 44}, {22, 60}, {14, 56}};
    static const float gem[6][2] = {{0, -34}, {12, -20}, {10, 26}, {0, 34}, {-10, 26}, {-12, -20}};
    static const float stone[7][2] = {{30, 84}, {25, 42}, {36, 21}, {56, 16}, {72, 30}, {76, 62}, {69, 84}};
    static const float up[7][2] = {{50, 12}, {76, 42}, {61, 42}, {61, 62}, {39, 62}, {39, 42}, {24, 42}};
    static const float shield[5][2] = {{-40, 17}, {0, 17}, {28, 22}, {25, 56}, {0, 88}};
    static const float leaf[4][2] = {{56, 26}, {62, 16}, {76, 14}, {70, 26}};
    static const float flag[5][2] = {{66, 18}, {88, 22}, {82, 30}, {88, 40}, {66, 38}};
    static const float co3[3] = {1, 0.5f, -0.5f}, si3[3] = {0, 0.866f, 0.866f};
    float a = fabsf(x - 50), d, r, k, n;
    int i;
    switch (which) {
    case AC_LICH:
        gd_light(p, ma_disc(x, y, 50, 60, 22), 38, 0x18A060, 0.65f);
        gd_skull(p, x, y, 60, 1.62f, 0xE0D8B8, 0x30FF80);
        gd_crown(p, x, y, 50, 28, 0.98f);
        break;
    case AC_DRAGON:   /* wings and a long head */
        gd_light(p, ma_disc(x, y, 50, 56, 22), 38, 0xD04808, 0.7f);
        gd_solid(p, x, y, ma_poly(a, y, wing, 9), 0x9C2010, 6, 5, 0.4f, 0.5f);
        gd_dent(p, ma_min(ma_line(a, y, 8, 42, 39, 14, 0.6f), ma_min(ma_line(a, y, 12, 46, 33, 46, 0.6f), ma_line(a, y, 12, 50, 21, 58, 0.6f))), 2.4f, -2.5f, -0.3f);
        gd_solid(p, x, y, ma_min(ma_line(a, y, 9, 34, 15, 22, 6), ma_line(a, y, 15, 22, 13, 12, 3.5f)), 0xE4D8B0, 3, 6, 0.8f, 0.4f);
        d = gd_melt(ma_oval(a, y, 0, 42, 17, 13), ma_oval(a, y, 0, 68, 11, 17), 10);
        gd_solid(p, x, y, d, 0xE03818, 13, 14, 0.7f, 0.6f);
        gd_dent(p, ma_max(d + 2, ma_max(fabsf(a) - 4, fabsf(y - 54 - 5 * floorf((y - 54) / 5 + 0.5f)) - 0.3f)), 1.8f, 1.6f, 0.4f);
        gd_dent(p, ma_line(a, y, 4, 40, 15, 34, 3), 4, -4, 0);
        gd_dent(p, ma_oval(a, y, 9, 43, 5, 4), 2, 3, 0.9f);
        gd_light(p, ma_oval(a, y, 9, 43, 3.8f, 2.8f), 1.6f, 0xFFE020, 1);
        gd_dent(p, ma_line(a, y, 9, 41, 9, 45, 0.8f), 1.2f, 0, 0.95f);
        gd_dent(p, ma_disc(a, y, 4.5f, 76, 1.6f), 2, 3, 0.9f);
        break;
    case AC_CHIMERA:   /* three heads */
        gd_light(p, ma_disc(x, y, 50, 54, 24), 38, 0xC07810, 0.55f);
        gd_enemy(p, x, y, 27, 62, 0.72f, 0xC87830, 0x905020);
        gd_enemy(p, x, y, 73, 62, 0.72f, AA_GREEN);
        gd_enemy(p, x, y, 50, 48, 0.98f, 0xF0B030, 0xB07818);
        break;
    case AC_PLAGUE:   /* a green cloud that drips */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 40, 0x50A008, 0.75f);
        n = 7 * (gd_cloud(x * 0.13f, y * 0.13f) - 0.5f);
        d = gd_melt(gd_melt(ma_disc(x, y, 31, 48, 15), ma_disc(x, y, 70, 49, 15), 6), gd_melt(ma_disc(x, y, 50, 36, 21), ma_box(x, y, 25, 46, 76, 63, 8), 6), 6) + n;
        for (i = 0; i < 3; i++) d = gd_melt(d, ma_line(x, y, 33 + 17 * i, 60, 33 + 17 * i, i == 1 ? 84 : 76 - 2 * i, 8), 5);
        gd_solid(p, x, y, d, 0x84C028, 13, 13, 1.1f, 0.4f);
        gd_dent(p, ma_oval(a, y, 10, 43, 6.5f, 7.5f), 2.4f, 5, 0.95f);
        gd_light(p, ma_disc(a, y, 9.5f, 44, 1.8f), 4, 0xFFE020, 1);
        gd_dent(p, ma_oval(x, y, 50, 58, 7, 3.4f), 2.4f, 4, 0.92f);
        gd_dent(p, ma_min(ma_disc(x, y, 30, 38, 2), ma_min(ma_disc(x, y, 72, 40, 2.4f), ma_disc(x, y, 58, 23, 2))), 5, -5, -0.6f);
        break;
    case AC_SPIDER:
        gd_light(p, ma_disc(x, y, 50, 54, 22), 40, 0x9038E0, 0.7f);
        for (i = 0; i < 4; i++) {
            float yy = 44 + i * 6, mid = yy + (i - 1.8f) * 10, end = 20 + i * 20;
            gd_solid(p, x, y, ma_min(ma_line(a, y, 6, yy, 24, mid, 5), ma_line(a, y, 24, mid, 36 - (i == 0 || i == 3 ? 5 : 0), end, 3.6f)), 0x7C58A8, 2.5f, 5, 1.1f, 0.3f);
        }
        gd_solid(p, x, y, ma_oval(x, y, 50, 66, 17, 19), 0x6C3CA0, 17, 16, 1.3f, 0.35f);
        gd_solid(p, x, y, ma_disc(x, y, 50, 41, 12), 0x8C5CC0, 12, 12, 1.2f, 0.35f);
        gd_light(p, ma_max(ma_max(a - 1.5f - fabsf(y - 67) * 0.8f, fabsf(y - 67) - 9), 0) - 0.4f, 2, 0xFF2818, 1);
        gd_light(p, ma_min(ma_disc(a, y, 4.5f, 38, 2.4f), ma_disc(a, y, 9, 42, 1.4f)), 1.8f, 0xFF3020, 1);
        gd_solid(p, x, y, ma_line(a, y, 3, 49, 2, 55, 2.6f), 0xF0E4B8, 1.5f, 13, 0.8f, 0);
        break;
    case AC_GENIE:   /* the lamp and what comes out of it */
        gd_light(p, ma_disc(x, y, 46, 46, 24), 40, 0x2070F0, 0.75f);
        n = 9 * (gd_cloud(x * 0.13f, y * 0.13f) - 0.5f);
        d = gd_melt(gd_melt(ma_disc(x, y, 50, 24, 13), ma_disc(x, y, 33, 31, 9), 6), gd_melt(ma_disc(x, y, 23, 41, 6), ma_line(x, y, 23, 41, 21, 52, 5), 6), 6) + 0.6f * n;
        gd_light(p, d - 1, 7, 0x3890FF, 1);
        gd_light(p, d + 5 + n, 7, 0xC8F0FF, 0.9f);
        gd_gold(p, x, y, fabsf(ma_oval(x, y, 79, 60, 9, 8)) - 2.4f, 2.4f, 5);
        gd_gold(p, x, y, ma_box(x, y, 40, 76, 70, 85, 3), 4, 5);
        gd_gold(p, x, y, gd_melt(ma_oval(x, y, 55, 66, 26, 13), ma_line(x, y, 34, 63, 20, 54, 7), 6), 12, 12);
        gd_gold(p, x, y, ma_min(ma_oval(x, y, 55, 54, 13, 5), ma_disc(x, y, 55, 47, 4)), 4, 9);
        gd_solid(p, x, y, ma_disc(x, y, 55, 67, 4), 0xD01020, 4, 17, 1.4f, 0);
        break;
    case AC_YETI:   /* a snowflake of ice */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 42, 0x3890E0, 0.8f);
        d = 1000;
        for (i = 0; i < 3; i++) {
            float u = fabsf((y - 50) * co3[i] + (x - 50) * si3[i]), v = fabsf((x - 50) * co3[i] - (y - 50) * si3[i]);
            d = ma_min(d, ma_min(ma_line(v, u, 0, 0, 0, 36, 7), ma_min(ma_line(v, u, 0, 17, 11, 28, 5.5f), ma_line(v, u, 0, 9, 7, 15, 4.5f))));
        }
        gd_solid(p, x, y, d, 0xB4E4FF, 3.5f, 6, 1.6f, 0.15f);
        gd_light(p, d + 2.6f, 2, 0xFFFFFF, 0.8f);
        break;
    case AC_WRAITH:   /* a ghost's sheet */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 42, 0x20B0A0, 0.75f);
        d = gd_melt(ma_oval(x, y, 50, 38, 21, 25), ma_max(ma_oval(x, y, 50, 82, 33, 44), y - 76 - 9 * __builtin_sinf(x * 0.42f)), 10);
        gd_solid(p, x, y, d, 0xA8DCD0, 17, 15, 0.5f, 0.35f);
        k = ma_unit((y - 56) / 14) * ma_unit(-d / 4);
        p->h += 3 * k * __builtin_sinf((x - 50) * 0.6f);
        gd_dent(p, ma_oval(a, y, 9, 40, 6, 8.5f), 3, 7, 0.96f);
        gd_light(p, ma_disc(a, y, 9, 42, 1.6f), 5, 0x60FFF0, 1);
        gd_dent(p, ma_oval(x, y, 50, 57, 5.5f, 8), 3, 7, 0.96f);
        break;
    case AC_SKORNE:
        gd_light(p, ma_disc(x, y, 50, 54, 22), 40, 0xE02008, 0.7f);
        gd_enemy(p, x, y, 50, 56, 1.22f, 0xE83420, 0x982014);
        break;
    case AC_SKORNE2:   /* ... among flames */
        gd_light(p, ma_disc(x, y, 50, 60, 24), 44, 0xD03008, 0.9f);
        for (i = 0; i < 6; i++) aa_flame(p, x, y, 15 + i * 14, 92, i & 1 ? 12 : 28, 11);
        gd_enemy(p, x, y, 50, 60, 1.08f, 0xB81C14, 0x781410);
        break;
    case AC_FINISH:   /* the game is won */
        gd_light(p, ma_disc(x, y, 50, 44, 24), 42, 0xD8A010, 0.8f);
        gd_gold(p, x, y, fabsf(ma_oval(a, y, 20, 38, 13, 12)) - 2.8f, 2.8f, 4);
        gd_gold(p, x, y, ma_min(ma_box(x, y, 45, 58, 55, 76, 0), ma_oval(x, y, 50, 66, 8, 4)), 5, 6);
        gd_wood(p, x, y, ma_box(x, y, 31, 75, 69, 87, 3), 4, 6);
        gd_gold(p, x, y, ma_max(ma_oval(x, y, 50, 20, 25, 43), 20 - y), 20, 18);
        gd_gold(p, x, y, ma_box(x, y, 23, 15, 77, 22, 3), 3.5f, 9);
        gd_solid(p, x, y, aa_star(x, y, 50, 40, 1.15f), 0xF8F4E8, 5, 22, 1.2f, 0.1f);
        break;
    case AC_CRYSTALS: {   /* of every color */
        static const unsigned c[3] = {0xE02820, 0x30C838, 0x28A8F8};
        static const float at[3][4] = {{29, 58, 0.93f, -0.36f}, {71, 58, 0.93f, 0.36f}, {50, 50, 1, 0}};
        gd_light(p, ma_disc(x, y, 50, 54, 24), 42, 0x3080E0, 0.7f);
        for (i = 0; i < 3; i++) {
            float s = i == 2 ? 1.08f : 0.8f, X = ((x - at[i][0]) * at[i][2] + (y - at[i][1]) * at[i][3]) / s, Y = ((y - at[i][1]) * at[i][2] - (x - at[i][0]) * at[i][3]) / s;
            d = ma_poly(X, Y, gem, 6) * s;
            gd_solid(p, x, y, d, c[i], 9, 11, 1.7f, 0.12f);
            gd_dent(p, ma_max(d, ma_min(fabsf(X - 2) - 0.2f, ma_line(fabsf(X), Y, 2, -20, 12, -20, 0.4f)) * s), 1.6f, -1, -0.7f);
            gd_light(p, ma_max(d + 2.5f, ma_line(X, Y, -6, -16, -5, 18, 2) * s), 2.4f, 0xFFFFFF, 0.75f);
        }
        break;
    }
    case AC_GOLDEN:   /* a claw and a feather */
        gd_light(p, ma_disc(x, y, 50, 52, 24), 42, 0xC89010, 0.75f);
        gd_gold(p, x, y, ma_max(ma_max(ma_disc(x, y, 8, 52, 41), -ma_disc(x, y, -10, 66, 43)), 19 - x), 9, 11);
        gd_solid(p, x, y, ma_line(x, y, 18, 15, 25, 32, 9), 0x9C5C28, 4, 9, 0.4f, 0.5f);   /* bound with leather */
        d = (x - 68) * 0.94f + (y - 50) * 0.34f;
        r = (y - 50) * 0.94f - (x - 68) * 0.34f;
        k = ma_oval(d, r, 0, -4, 10.5f, 29);
        gd_gold(p, x, y, k, 9, 7);
        k = ma_max(k, fabsf(r + fabsf(d) * 0.9f - 5 * floorf((r + fabsf(d) * 0.9f) / 5 + 0.5f)) - 0.3f);
        gd_dent(p, k, 1.8f, 1.6f, 0.45f);
        gd_gold(p, x, y, ma_line(d, r, 0, -28, 0, 36, 2.6f), 1.3f, 9);
        break;
    case AC_RUNES:
        gd_light(p, ma_disc(x, y, 50, 52, 24), 42, 0x2080F0, 0.7f);
        n = gd_cloud(x * 0.13f, y * 0.13f + 4) - 0.5f;
        gd_solid(p, x, y, ma_poly(x, y, stone, 7) + 4 * n, 0x8C8E84, 8, 11, 0.35f, 0.95f);
        d = ma_min(ma_line(x, y, 43, 32, 43, 72, 4), ma_min(ma_line(x, y, 43, 34, 61, 45, 4), ma_line(x, y, 43, 50, 61, 61, 4)));
        gd_dent(p, d - 1.5f, 3, 4, 0.7f);
        gd_light(p, d - 1, 8, 0x1860F0, 0.6f);
        gd_light(p, d, 2, 0x70E8FF, 1);
        break;
    case AC_LEVEL:   /* 99 */
        gd_light(p, ma_disc(x, y, 50, 52, 24), 42, 0xD09010, 0.8f);
        aa_nine(p, x, y, 32);
        aa_nine(p, x, y, 66);
        break;
    case AC_LEVELS:   /* everybody, under a crown */
        gd_light(p, ma_disc(x, y, 50, 56, 24), 42, 0xC89010, 0.6f);
        aa_knight(p, x, y, 24, 58, 0.72f, 0x9050E0);
        aa_knight(p, x, y, 76, 58, 0.72f, 0x30A838);
        aa_knight(p, x, y, 50, 62, 1.04f, 0xE0A818);
        gd_crown(p, x, y, 50, 28, 0.78f);
        break;
    case AC_HEALTH:
        gd_light(p, ma_disc(x, y, 50, 52, 24), 42, 0xD01020, 0.65f);
        gd_solid(p, x, y, ma_heart(x, y, 50, 52, 62), 0xE81420, 22, 20, 1.4f, 0.12f);
        gd_solid(p, x, y, ma_min(ma_box(x, y, 34, 47, 66, 57, 2), ma_box(x, y, 45, 36, 55, 68, 2)), 0xF4EEDC, 3, 22, 1, 0.2f);
        break;
    case AC_STAT:
        gd_light(p, ma_disc(x, y, 50, 50, 24), 42, 0x3070E0, 0.7f);
        aa_sword(p, x, y, 48, 53, 1.22f, 0);
        break;
    case AC_STATS:   /* four stars */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 42, 0xC89010, 0.65f);
        gd_gold(p, x, y, ma_min(ma_min(aa_star(x, y, 50, 27, 1.75f), aa_star(x, y, 50, 74, 1.75f)), aa_star(50 + a, y, 75, 50, 1.75f)), 7, 9);
        break;
    case AC_UNLOCKED:   /* an open lock */
        gd_light(p, ma_disc(x, y, 50, 54, 24), 42, 0xC89010, 0.6f);
        gd_steel(p, x, y, ma_max(fabsf(ma_oval(x, y, 62, 36, 15, 19)) - 4, y - 50), 4, 6);
        gd_gold(p, x, y, ma_box(x, y, 22, 45, 68, 84, 6), 6, 9);
        gd_dent(p, fabsf(ma_box(x, y, 27, 50, 63, 79, 3)) - 0.4f, 2, 1.6f, 0.4f);
        gd_dent(p, ma_min(ma_disc(x, y, 45, 61, 5), ma_line(x, y, 45, 62, 45, 72, 4.5f)), 2, 7, 0.96f);
        break;
    case AC_BEYOND:   /* through the ceiling */
        gd_light(p, ma_disc(x, y, 50, 46, 24), 42, 0x28B020, 0.75f);
        n = 6 * (gd_noise(x * 0.3f, y * 0.3f) - 0.5f);
        gd_solid(p, x, y, ma_max(ma_box(x, y, 6, 50, 94, 65, 1), 19 - a + n), 0x949890, 4, 7, 0.4f, 0.9f);
        gd_solid(p, x, y, ma_min(ma_box(a, y, 18, 70, 24, 76, 1), ma_min(ma_box(a, y, 26, 38, 32, 44, 1), ma_box(a, y, 30, 76, 34, 80, 1))) + 0.4f * n, 0x949890, 3, 5, 0.4f, 0.8f);
        d = ma_min(ma_poly(x, y, up, 7), ma_box(x, y, 39, 60, 61, 88, 0));
        gd_solid(p, x, y, d - 1, 0x40D838, 6, 9, 1.2f, 0.2f);
        gd_light(p, d + 5, 6, 0xD0FFB0, 0.7f);
        break;
    case AC_NO_FALL:   /* a shield without a scratch */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 42, 0x3070E0, 0.6f);
        d = ma_poly(a, y, shield, 5);
        gd_steel(p, x, y, d - 2, 4, 6);
        gd_solid(p, x, y, d + 4.5f, 0x2468E0, 16, 12, 1.2f, 0.25f);
        gd_dent(p, ma_disc(a, fabsf(y - 36), 25.5f, 11, 1), 2.2f, -2, -0.4f);
        gd_gold(p, x, y, ma_min(ma_line(x, y, 37, 48, 47, 60, 8), ma_line(x, y, 47, 60, 64, 34, 8)), 4, 18);
        break;
    case AC_FAST:   /* an hourglass in a hurry */
        gd_light(p, ma_disc(x, y, 54, 50, 24), 42, 0x3888E0, 0.65f);
        for (i = 0; i < 4; i++) gd_light(p, ma_line(x, y, 9 + 4 * (i & 1), 29 + 14 * i, 42, 29 + 14 * i, 0) - 2.8f * ma_unit((x - 6) / 24), 2.4f, 0xE0F4FF, 1);
        aa_glass(p, AA_IN(59, 50, 0.92f));
        break;
    case AC_REWARD:   /* a purse */
        gd_light(p, ma_disc(x, y, 50, 58, 24), 42, 0xC89010, 0.6f);
        gd_solid(p, x, y, ma_max(ma_line(a, y, 0, 38, 15, 16, 14), 17 - y + 3 * __builtin_sinf(x * 0.7f)), 0x9C5C28, 6, 6, 0.3f, 0.6f);
        gd_solid(p, x, y, gd_melt(ma_oval(x, y, 50, 63, 29, 24), ma_disc(x, y, 50, 42, 9), 12), 0xB46C30, 22, 19, 0.4f, 0.6f);
        gd_dent(p, ma_min(ma_line(a, y, 6, 42, 16, 56, 0.6f), ma_line(a, y, 2, 44, 4, 52, 0.6f)), 3, 2.5f, 0.45f);
        gd_gold(p, x, y, ma_line(a, y, -12, 36, 12, 36, 5), 2.5f, 13);
        gd_gold(p, x, y, ma_disc(x, y, 50, 65, 13), 3, 22);
        gd_dent(p, fabsf(ma_disc(x, y, 50, 65, 9)) - 0.4f, 2, 1.6f, 0.45f);
        break;
    case AC_REWARDS:   /* a pile of coins */
        gd_light(p, ma_disc(x, y, 50, 54, 24), 42, 0xD09010, 0.75f);
        for (i = 0; i < 4; i++) aa_coin(p, x, y, 27, 74 - 9 * i, 1.05f);
        for (i = 0; i < 3; i++) aa_coin(p, x, y, 73, 74 - 9 * i, 1.05f);
        for (i = 0; i < 6; i++) aa_coin(p, x, y, 50, 80 - 10 * i, 1.2f);
        break;
    case AC_RUSH:
    case AC_RUSH_10:
        gd_light(p, ma_disc(x, y, 50, 46, 24), 42, 0xC01810, 0.7f);
        aa_sword(p, x, y, 50, 52, 1.36f, 0);
        aa_sword(p, x, y, 50, 52, 1.36f, 1);
        gd_skull(p, x, y, 45, 1.12f, 0xE0D8B8, 0xFF3010);
        if (which == AC_RUSH_10) aa_ten(p, x, y, 50, 77, 0.82f, 0xFF5838);
        break;
    case AC_RANDOM:
        aa_portal(p, x, y, 50, 50, 1.2f);
        break;
    case AC_RANDOM_5:
        aa_portal(p, x, y, 50, 40, 0.98f);
        aa_gems(p, x, y, 79, 4.8f);
        break;
    case AC_RANDOM_10:
        aa_portal(p, x, y, 50, 40, 0.98f);
        aa_ten(p, x, y, 50, 76, 0.86f, 0xFFC840);
        break;
    case AC_RANDOM_BOTH:
        aa_portal(p, x, y, 50, 33, 0.72f);
        aa_gems(p, x, y, 60, 4.4f);
        aa_ten(p, x, y, 50, 80, 0.62f, 0xFF5838);
        break;
    case AC_TWO_DEATHS:
    case AC_SUPER_DEATH:
        gd_death(p, AA_IN(70, 58, 0.74f), 0, 0x403840, 0xA060FF, 0xCCC8D8);
        gd_death(p, AA_IN(31, 58, 0.74f), 0, 0xB41410, 0xFF5030, 0xDCD0B0);
        if (which == AC_SUPER_DEATH) gd_crown(p, x, y, 50, 22, 0.9f);
        break;
    case AC_POTATO:
        gd_mark(p, MODART_POTATO, x, y);
        break;
    case AC_FOUR:
    case AC_EIGHT: {
        static const unsigned c[8] = {0x2C78F0, 0xE82C20, 0xF0B818, 0x38B838, 0x18B8B8, 0xA048F0, 0xF07818, 0xC8D0D0};
        gd_light(p, ma_disc(x, y, 50, 52, 24), 42, 0xC89010, 0.5f);
        if (which == AC_FOUR) for (i = 0; i < 4; i++) aa_knight(p, x, y, i & 1 ? 72 : 28, i < 2 ? 32 : 68, 0.68f, c[i]);
        else {
            for (i = 0; i < 3; i++) aa_knight(p, x, y, 21 + 29 * i, 26, 0.5f, c[i]);
            for (i = 0; i < 2; i++) aa_knight(p, x, y, 35 + 30 * i, 49, 0.5f, c[3 + i]);
            for (i = 0; i < 3; i++) aa_knight(p, x, y, 21 + 29 * i, 74, 0.5f, c[5 + i]);
        }
        break;
    }
    case AC_COMBOS:   /* two heroes' attacks meet */
        gd_light(p, ma_disc(x, y, 50, 42, 24), 42, 0xE0A010, 0.7f);
        for (i = 0; i < 2; i++) {
            float X = i ? 100 - x : x;
            n = 5 * (gd_cloud(x * 0.15f, y * 0.15f) - 0.5f);
            d = ma_line(X, y, 8, 90, 46, 46, 13) + n;
            gd_light(p, d - 2, 6, i ? 0xE02010 : 0x2068F0, 1);
            gd_light(p, d + 3.5f, 5, i ? 0xFFB080 : 0xA8E0FF, 1);
        }
        gd_light(p, ma_disc(x, y, 50, 42, 16), 26, 0xFFF0A0, 0.9f);
        gd_gold(p, x, y, aa_star(x, y, 50, 41, 3), 11, 14);
        break;
    case AC_REVIVES:   /* a heart in two hands */
        gd_light(p, ma_disc(x, y, 50, 42, 24), 42, 0xD02040, 0.65f);
        gd_solid(p, x, y, ma_heart(x, y, 50, 36, 42), 0xE81420, 15, 15, 1.4f, 0.12f);
        gd_steel(p, x, y, ma_line(a, y, 36, 88, 30, 74, 17), 8, 9);
        d = gd_melt(ma_line(a, y, 28, 72, 14, 66, 12), ma_line(a, y, 14, 66, 3, 68, 8), 4);
        d = gd_melt(d, ma_line(a, y, 28, 68, 25, 50, 8), 4);
        gd_solid(p, x, y, d, 0xD89868, 6, 9, 0.4f, 0.3f);
        gd_dent(p, ma_min(ma_line(a, y, 4, 69, 15, 67, 0.4f), ma_line(a, y, 5, 73, 16, 71, 0.4f)), 1.8f, 1.6f, 0.45f);
        break;
    case AC_TOGETHER:   /* a hill with a flag, and two who go there */
        gd_light(p, ma_disc(x, y, 60, 36, 24), 46, 0xE09820, 0.6f);
        gd_solid(p, x, y, ma_oval(x, y, 70, 98, 60, 32) + 3 * (gd_noise(x * 0.2f, 1) - 0.5f), 0x5C8030, 9, 8, 0.1f, 0.9f);
        gd_wood(p, x, y, ma_line(x, y, 66, 17, 66, 68, 4), 2, 5);
        gd_solid(p, x, y, ma_poly(x, y, flag, 5), 0xF0B818, 4, 5, 0.6f, 0.3f);
        p->h += ma_poly(x, y, flag, 5) < 0 ? 1.5f * __builtin_sinf(x * 0.6f) : 0;
        aa_knight(p, x, y, 47, 60, 0.62f, 0xE82C20);
        aa_knight(p, x, y, 23, 66, 0.62f, 0x2C78F0);
        break;
    case AC_JUNK:   /* a fish's bones */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 42, 0x708020, 0.6f);
        k = fabsf(y - 50);
        for (i = 0; i < 4; i++) gd_solid(p, x, y, ma_line(x, k, 46 + 8.5f * i, 0, 42 + 8.5f * i, 18 - 3 * i, 4), 0xDCD4B4, 2, 4, 0.6f, 0.5f);
        gd_solid(p, x, y, ma_line(x, k, 78, 0, 90, 16, 6), 0xDCD4B4, 3, 4, 0.6f, 0.5f);
        gd_solid(p, x, y, ma_line(x, y, 34, 50, 80, 50, 5), 0xDCD4B4, 2.5f, 6, 0.6f, 0.5f);
        gd_solid(p, x, y, gd_melt(ma_oval(x, y, 27, 50, 15, 15), ma_disc(x, y, 15, 50, 6), 4), 0xDCD4B4, 12, 10, 0.6f, 0.5f);
        gd_dent(p, ma_disc(x, y, 25, 45, 3.6f), 2, 5, 0.95f);
        gd_dent(p, ma_line(x, y, 9, 53, 20, 55, 1), 1.8f, 2, 0.8f);
        break;
    case AC_FOOD:   /* what was an apple */
        gd_light(p, ma_disc(x, y, 50, 56, 24), 42, 0x788010, 0.6f);
        gd_wood(p, x, y, ma_line(x, y, 50, 36, 55, 18, 5), 3, 4);
        gd_solid(p, x, y, ma_poly(x, y, leaf, 4), 0x7A5C20, 4, 4, 0.2f, 0.6f);
        n = gd_cloud(x * 0.09f, y * 0.09f + 2);
        gd_solid(p, x, y, gd_melt(ma_oval(a, y, 11, 54, 21, 22), ma_oval(a, y, 7, 65, 17, 20), 4), 0xA8A828, 19, 16, 0.5f, 0.7f);
        gd_dent(p, 40 * (0.46f - n), 8, 3, 0.55f);
        gd_dent(p, ma_disc(x, y, 50, 34, 4), 12, 6, 0.45f);
        gd_dent(p, ma_min(ma_disc(x, y, 38, 50, 5), ma_disc(x, y, 60, 66, 6.5f)), 2.4f, 6, 0.93f);
        gd_solid(p, x, y, ma_min(ma_line(x, y, 60, 65, 69, 60, 6), ma_line(x, y, 69, 60, 74, 51, 6)), 0xE8B0A0, 3, 18, 0.9f, 0.2f);   /* who lives there */
        gd_dent(p, ma_disc(x, y, 74.5f, 50, 0.9f), 1.4f, 1, 0.95f);
        break;
    case AC_TREASURE:   /* a coin in two */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 42, 0xC89010, 0.6f);
        r = x - 50 + 5 * __builtin_sinf(y * 0.32f) + 3 * __builtin_sinf(y * 0.9f);
        d = ma_disc(x + (r < 0 ? 3 : -3), y + (r < 0 ? -2 : 3), 50, 50, 31);
        k = ma_max(d, 3.4f - fabsf(r));
        gd_gold(p, x, y, k, 4, 6);
        gd_dent(p, ma_max(fabsf(d + 7) - 0.5f, k), 2.4f, 2, 0.45f);
        gd_dent(p, ma_max(fabsf(d + 19) - 0.5f, k), 2.4f, 2, 0.35f);
        break;
    case AC_RED:
    case AC_BLACK:   /* a Death with nothing left to do */
        if (which == AC_RED) gd_death(p, AA_IN(46, 53, 1), 0, 0xB41410, 0xFF5030, 0xDCD0B0);
        else gd_death(p, AA_IN(46, 53, 1), 0, 0x403840, 0xA060FF, 0xCCC8D8);
        aa_z(p, x, y, 74, 35, 1);
        aa_z(p, x, y, 84, 18, 0.72f);
        break;
    case AC_WHIFF:   /* a wide swing at nothing */
        gd_light(p, ma_disc(x, y, 54, 44, 24), 42, 0x2880E0, 0.65f);
        k = ma_unit((x - 8) / 70);
        d = ma_max(fabsf(ma_disc(x, y, 44, 60, 40)) - 8 * k, ma_max(y - 58, 6 - x));
        gd_light(p, d - 1, 5, 0x2890F0, 1);
        gd_light(p, d + 3, 4, 0xE0F8FF, 1);
        aa_sword(p, x, y, 42, 62, 0.98f, 0);
        break;
    case AC_FELL:   /* a gravestone */
        gd_light(p, ma_disc(x, y, 50, 54, 24), 42, 0x5070A0, 0.6f);
        n = gd_cloud(x * 0.13f, y * 0.13f + 4) - 0.5f;
        gd_solid(p, x, y, ma_min(ma_disc(x, y, 50, 41, 25), ma_box(x, y, 25, 40, 75, 83, 1)) + 2.5f * n, 0xA0A698, 6, 10, 0.35f, 0.9f);
        gd_dent(p, ma_min(ma_line(x, y, 50, 30, 50, 66, 5), ma_line(x, y, 38, 42, 62, 42, 5)), 2.4f, 4, 0.75f);
        gd_solid(p, x, y, ma_oval(x, y, 50, 87, 40, 9) + 4 * (gd_noise(x * 0.5f, 2) - 0.5f), 0x5C8030, 7, 9, 0.1f, 1);
        break;
    case AC_WATCHED:   /* an eye */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 42, 0x3070D0, 0.7f);
        d = ma_max(ma_disc(x, y, 50, 76, 46), ma_disc(x, y, 50, 24, 46));
        gd_solid(p, x, y, d - 5, 0xB07050, 6, 8, 0.4f, 0.5f);
        gd_dent(p, d - 0.5f, 2, 4, 0.8f);
        gd_solid(p, x, y, d, 0xF0E8DC, 16, 12, 1.4f, 0.1f);
        r = ma_disc(x, y, 50, 50, 0);
        gd_light(p, ma_max(r - 14.5f, d + 1), 1.6f, 0x183870, 1);
        gd_light(p, ma_max(r - 12.5f, d + 1), 2, 0x3090F0, 1);
        gd_light(p, ma_max(r - 10, d + 1), 7, 0x90E0FF, 0.6f);
        gd_dent(p, ma_max(r - 6, d + 1), 1.6f, 0, 0.97f);
        gd_light(p, ma_disc(x, y, 55, 45, 2.6f), 1.8f, 0xFFFFFF, 1);
        break;
    case AC_WINDOWS:   /* as in badges.c: panes, here of colored glass in lead, */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 44, 0x4080C0, 0.6f);
        gd_steel(p, x, y, ma_box(x, y, 17, 17, 83, 83, 3), 3, 5);
        d = ma_box(a, fabsf(y - 50), 3, 3, 28, 28, 1);
        gd_dent(p, d - 1, 2, 3, 0.8f);
        gd_solid(p, x, y, d, x < 50 ? (y < 50 ? 0xE85028 : 0x3088E8) : (y < 50 ? 0x70B830 : 0xF0B820), 4, 5, 1.5f, 0.35f);
        gd_light(p, ma_max(d + 3, fabsf(x + y - 100 - (x < 50 ? -30 : 30) - (y < 50 ? -26 : 26)) - 2), 3, 0xFFFFFF, 0.35f);
        break;
    case AC_MAC:   /* the loops of a key, */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 42, 0x8090B0, 0.6f);
        r = fabsf(y - 50);
        gd_steel(p, x, y, ma_min(ma_min(ma_line(a, r, 11, 0, 11, 22, 8), ma_line(a, r, 0, 11, 22, 11, 8)), a > 21 || r > 21 || (a > 11 && r > 11) ? fabsf(ma_disc(a, r, 21, 21, 10)) - 4 : 1000), 4, 7);
        break;
    case AC_LINUX:   /* and a penguin */
        gd_light(p, ma_disc(x, y, 50, 54, 24), 44, 0x4090D0, 0.75f);
        gd_solid(p, x, y, ma_oval(a, y, 14, 85, 13, 6), 0xF0A020, 4, 5, 0.6f, 0.3f);
        gd_solid(p, x, y, ma_line(a, y, 20, 48, 31, 68, 9), 0x303848, 4, 7, 0.9f, 0.2f);
        gd_solid(p, x, y, gd_melt(ma_oval(a, y, 0, 61, 26, 25), ma_oval(a, y, 0, 32, 17, 19), 8), 0x303848, 18, 15, 1.1f, 0.2f);
        gd_solid(p, x, y, ma_oval(a, y, 0, 64, 18, 20), 0xF0E8DC, 14, 17, 0.5f, 0.2f);
        gd_solid(p, x, y, ma_oval(a, y, 6.5f, 29, 6, 7.5f), 0xF8F4EC, 4, 17, 1, 0);
        gd_dent(p, ma_disc(a, y, 5.2f, 30, 2.6f), 1.4f, 0, 0.96f);
        gd_solid(p, x, y, ma_oval(a, y, 0, 41, 10, 5.5f), 0xF0A020, 5, 20, 0.8f, 0.2f);
        gd_dent(p, ma_line(a, y, -9, 42, 8, 41, 0.5f), 1.4f, 1.5f, 0.5f);
        break;
    case AC_PRESTIGE:   /* a purple star */
        gd_light(p, ma_disc(x, y, 50, 52, 24), 46, 0xA030F0, 0.85f);
        d = aa_star(x, y, 50, 52, 4.1f);
        gd_gold(p, x, y, d - 2.5f, 3, 4);
        gd_solid(p, x, y, d + 1, 0xA83CF8, 13, 15, 1.6f, 0.15f);
        gd_light(p, aa_star(x, y, 50, 51, 1.1f), 9, 0xF8E0FF, 0.8f);
        break;
    case AC_PRESTIGE_ALL: {   /* a constellation */
        static const float at[5][3] = {{19, 68, 1.35f}, {34, 32, 1.6f}, {53, 57, 2.0f}, {76, 26, 1.5f}, {80, 76, 1.35f}};
        gd_mix(p, 0x080418, 0.75f);
        gd_light(p, 42 * (0.52f - gd_cloud(x * 0.05f, y * 0.05f)), 30, 0x5828C0, 0.6f);
        for (i = 0; i < 9; i++) gd_light(p, ma_disc(x, y, 10 + 80 * gd_hash(i, 3), 10 + 80 * gd_hash(i, 8), 0.5f), 1.8f, 0xFFFFFF, 0.8f);
        for (i = 0; i < 4; i++) gd_light(p, ma_line(x, y, at[i][0], at[i][1], at[i + 1][0], at[i + 1][1], 1.6f), 2, 0xC0A0FF, 0.9f);
        for (i = 0; i < 5; i++) {
            gd_light(p, ma_disc(x, y, at[i][0], at[i][1], 6 * at[i][2]), 14, 0x9030F0, 0.7f);
            gd_solid(p, x, y, aa_star(x, y, at[i][0], at[i][1], at[i][2]), 0xC468FF, 6, 9, 1.6f, 0.1f);
        }
        break;
    }
    default: {   /* Infected: a germ */
        static const float co[8] = {1, 0.7071f, 0, -0.7071f, -1, -0.7071f, 0, 0.7071f}, si[8] = {0, 0.7071f, 1, 0.7071f, 0, -0.7071f, -1, -0.7071f};
        gd_light(p, ma_disc(x, y, 50, 50, 24), 42, 0x30A010, 0.8f);
        d = ma_disc(x, y, 50, 50, 24) + 3 * (gd_cloud(x * 0.13f, y * 0.13f) - 0.5f);
        for (i = 0; i < 8; i++) d = gd_melt(d, ma_line(x, y, 50, 50, 50 + 34 * co[i], 50 + 34 * si[i], 5), 5);
        for (i = 0; i < 8; i++) d = gd_melt(d, ma_disc(x, y, 50 + 35 * co[i], 50 + 35 * si[i], 5.5f), 2);
        gd_solid(p, x, y, d, 0x68CC30, 16, 15, 1.2f, 0.4f);
        gd_dent(p, ma_min(ma_disc(x, y, 41, 42, 6), ma_min(ma_disc(x, y, 60, 49, 5.5f), ma_disc(x, y, 46, 61, 4.5f))), 3, 6, 0.7f);
        break;
    }
    }
}
static unsigned s_aa_rim;            /* the metal of the medal being painted */
static void aa_at(GdPx* p, int which, float x, float y) {
    float r = ma_box(x, y, 1, 1, 99, 99, 9), n = gd_cloud(x * 0.06f, y * 0.06f), X = fabsf(x - 50), Y = fabsf(y - 50), k, on, d;
    int i;
    p->h = p->shine = p->glow = 0;
    k = (0.35f + 2.08f * n * n) * (1.15f - ma_len(X, Y) / 66);
    p->c[0] = 92 * k; p->c[1] = 14 * k; p->c[2] = 88 * k;
    aa_mark(p, which, x, y);
    on = gd_soft(r + 9, 5);              /* the frame's shadow */
    for (i = 0; i < 3; i++) p->c[i] *= 0.25f + 0.75f * on;
    d = fabsf(r + 4) - 3.2f;
    d = ma_min(d, ma_max(X + Y - 100, 78 - X - Y) + (ma_max(X, Y) > 48 ? 9 : 0));   /* its corners are filled, with a stud on each */
    gd_solid(p, x, y, d, s_aa_rim, 3.2f, 5, 1.1f, 0.5f);
    gd_solid(p, x, y, ma_disc(X, Y, 41.5f, 41.5f, 3.2f), s_aa_rim, 3.2f, 8, 1.2f, 0.2f);
}
static void achieveart_rows(int which, int seals, int from, int to, unsigned char* px) {   /* as gd_rows */
    s_aa_rim = seals >= 250 ? 0xA048F0 : seals >= 100 ? 0xF0B018 : seals >= 25 ? 0xB4C0C8 : 0xB46830;
    gd_rows(aa_at, 1, which, from, to, px);
}
/* the dark plate behind the pop-up: AA_PLATE_W x AA_PLATE_H */
#define AA_PLATE_W 512
#define AA_PLATE_H 88
static void achieveart_plate(unsigned char* px) {
    int i, j, k;
    for (j = 0; j < AA_PLATE_H; j++)
        for (i = 0; i < AA_PLATE_W; i++, px += 4) {
            float d = ma_box(i + 0.5f, j + 0.5f, 2, 2, AA_PLATE_W - 2, AA_PLATE_H - 2, 18), in = ma_unit(0.5f - (d + 4)), on = ma_unit(0.5f - d);
            static const unsigned edge = 0xB08A48, ground = 0x17110F;
            for (k = 0; k < 3; k++) px[k] = (unsigned char)((edge >> (16 - 8 * k) & 255) * (1 - in) + (ground >> (16 - 8 * k) & 255) * in);
            px[3] = (unsigned char)(255 * on * (1 - 0.18f * in));
        }
}
#endif
