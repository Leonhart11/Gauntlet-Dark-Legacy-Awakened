/* The small round symbols of a random level's modifiers and their tokens (trialshow.c), one for each of trials.h's TR_ numbers in their order.
 * Painted like the game's own pick-up pictures: light from the upper left on round shapes, worn surfaces,
 * purple cloth behind, the grey-green steel of its frames around. All of it drawn here, with the shapes of modart.h; 0 to 100, y downwards. */
#ifndef PORT_MODPAINT_H
#define PORT_MODPAINT_H
#include "modart.h"
static void gd_light(GdPx* p, float d, float w, unsigned rgb, float much) {   /* something that glows */
    float s = gd_soft(d, w) * much;
    gd_mix(p, rgb, s);
    p->glow += (1 - p->glow) * s;
}
static float gd_melt(float a, float b, float k) { float h = ma_max(0, k - fabsf(a - b)); return ma_min(a, b) - h * h / (4 * k); }   /* two shapes that flow into one */
static void gd_enemy(GdPx* p, float x, float y, float cx, float cy, float s, unsigned skin, unsigned ears) {   /* a horned grunt */
    static const float horn[7][2] = {{9, -13}, {16, -20}, {21, -28}, {22, -37}, {30, -26}, {29, -14}, {20, -5}};
    static const float ear[3][2] = {{17, -4}, {34, -8}, {19, 8}};
    static const float eye[4][2] = {{4, 1}, {10, -3}, {16, -5}, {13, 3}}, tusk[5][2] = {{4.2f, 20}, {9.4f, 19}, {9.8f, 13}, {8.8f, 7.5f}, {5.8f, 13}};
    float X = (x - cx) / s, a = fabsf(X), h = (y - cy) / s, m;
    gd_solid(p, x, y, ma_poly(a, h, ear, 3) * s, ears, 6, 5, 0.3f, 0.5f);
    gd_solid(p, x, y, (ma_poly(a, h, horn, 7) - 0.5f) * s, 0xCDBE94, 5, 8, 0.6f, 0.6f);
    m = a * 0.35f + h;
    gd_dent(p, ma_max(ma_poly(a, h, horn, 7), fabsf(m + 13 - 5 * floorf((m + 13) / 5 + 0.5f)) - 0.4f) * s, 1.5f, 0.8f, 0.45f);
    gd_solid(p, x, y, gd_melt(ma_oval(a, h, 0, -5, 21.5f, 16), ma_oval(a, h, 0, 12, 14.5f, 14.5f), 8) * s, skin, 15, 15, 0.45f, 0.55f);
    gd_dent(p, ma_line(a, h, 3, -4, 17, -11, 4) * s, 5, -4, 0);          /* brows, */
    gd_dent(p, ma_line(a, h, 14, 7, 17, 5, 3) * s, 7, -3, 0);            /* cheeks, */
    gd_dent(p, ma_line(a, h, 0, -2, 0, 8, 3) * s, 5, -4, 0);             /* nose */
    gd_dent(p, ma_line(a, h, 0, -14, 0, -7, 0.5f) * s, 3, 1.5f, 0.4f);
    gd_dent(p, ma_disc(a, h, 2.8f, 9.5f, 1) * s, 2, 1.5f, 0.8f);
    gd_dent(p, (ma_poly(a, h, eye, 4) - 1.5f) * s, 4, 3, 0.9f);
    gd_light(p, ma_poly(a, h, eye, 4) * s, 1.4f, 0xFFD818, 1);
    gd_light(p, ma_disc(a, h, 10, -0.5f, 1) * s, 2, 0xE02000, 1);
    gd_dent(p, ma_line(a, h, 0, 16.5f, 11, 14, 5) * s, 2, 2.5f, 0.93f);   /* the mouth, */
    gd_solid(p, x, y, (ma_poly(a, h, tusk, 5) - 0.4f) * s, 0xF0E4B8, 2.2f, 4, 0.8f, 0.2f);   /* the tusks that stand in it, */
    gd_solid(p, x, y, ma_line(a, h, 0, 20.5f, 10, 18.2f, 3.2f) * s, skin, 2, 2, 0.3f, 0.4f);   /* and the lip before their roots */
}
static void gd_no(GdPx* p, float x, float y) { gd_solid(p, x, y, ma_line(x, y, 23, 23, 77, 77, 10), 0xFF2010, 5, 6, 1, 0.25f); }   /* struck out in red iron */
static void gd_steel(GdPx* p, float x, float y, float d, float bend, float high) { gd_solid(p, x, y, d, 0xA2B0B4, bend, high, 1.1f, 0.45f); }
static void gd_wood(GdPx* p, float x, float y, float d, float bend, float high) { gd_solid(p, x, y, d, 0xA8682C, bend, high, 0.35f, 0.7f); }
static void gd_gold(GdPx* p, float x, float y, float d, float bend, float high) { gd_solid(p, x, y, d, 0xECB01C, bend, high, 1.1f, 0.4f); }
static void gd_blast(GdPx* p, float x, float y) {   /* an explosion, as long as the picture is wide */
    static const unsigned hot[3] = {0xD82008, 0xFF8410, 0xFFE850};
    float blast[20][2], n = 7 * (gd_cloud(x * 0.13f, y * 0.13f) - 0.5f);
    int i, j;
    gd_light(p, ma_disc(x, y, 50, 50, 26), 40, 0xC02808, 0.8f);
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 20; j++) {
            float far = (j & 1 ? 24 : 38 + 6 * ((j * 7 + 3) % 5) / 4.0f) * (1 - 0.2f * i) * (j < 10 ? 1 : -1);
            blast[j][0] = 50 + far * around[j % 10][0];
            blast[j][1] = 50 + far * around[j % 10][1];
        }
        gd_light(p, ma_poly(x, y, blast, 20) + n, i ? 7 : 3, hot[i], 1);
    }
}
static void gd_skull(GdPx* p, float x, float y, float cy, float s, unsigned bone, unsigned eyes) {
    float a = fabsf(x - 50) / s, h = (y - cy) / s;
    gd_solid(p, x, y, gd_melt(ma_oval(a, h, 0, -5, 15.5f, 14.5f), ma_box(a, h, -9, 0, 9, 18, 4), 4) * s, bone, 12 * s, 13 * s, 0.4f, 0.5f);
    gd_dent(p, ma_line(a, h, 12, 4, 7, 12, 2) * s, 5, 3, 0.4f);
    gd_dent(p, ma_line(a, h, 2, -10, 11, -12, 2) * s, 4, -2.5f, 0);
    gd_dent(p, ma_oval(a, h, 6.6f, -3, 5, 5.2f) * s, 2, 6, 0.96f);
    gd_light(p, ma_disc(a, h, 6.4f, -2.5f, 1.4f) * s, 4, eyes, 1);
    gd_dent(p, ma_line(a, h, 0, 3, 1.6f, 6.5f, 1.8f) * s, 1.6f, 3, 0.95f);
    gd_dent(p, ma_min(ma_line(a, h, 0, 12.5f, 8, 11.5f, 0.7f), ma_min(ma_line(a, h, 0, 10, 0, 16, 0.5f), ma_min(ma_line(a, h, 3, 10, 3, 16, 0.5f), ma_line(a, h, 6, 10, 6, 15, 0.5f)))) * s, 1.6f, 1.5f, 0.85f);
}
/* Death: a pointed hood that falls in folds over its shoulders; the Red one in red cloth, the Black one in black with a violet edge */
static void gd_death(GdPx* p, float x, float y, int crown, unsigned cloth, unsigned edge, unsigned bone) {
    float s = crown ? 0.86f : 1, X = (x - 50) / s, h = (y - (crown ? 60 : 50)) / s + 50, a = fabsf(X), d, in, k, v, w;
    d = gd_melt(ma_oval(X, h, 1, 27, 13, 21), ma_oval(a, h, 0, 47, 25, 28), 12);
    d = gd_melt(d, ma_oval(a, h, 0, 100, 47, 42), 14);
    in = gd_melt(ma_oval(a, h, 0, 57, 16, 19), ma_oval(a, h, 0, 38, 9, 15), 10);
    gd_light(p, d * s - 2, 17, edge, 0.85f);
    gd_solid(p, x, y, d * s, cloth, 20, 18, 0.5f, 0.15f);
    k = X / (h * 0.45f + 8);                                      /* the folds run down and apart from the peak, */
    v = __builtin_sinf(k * 24 + 2 * gd_noise(X * 0.07f + 3, h * 0.05f));
    w = ma_unit((h - 74) / 8) * ma_unit(1.6f - a / 17);           /* and hang in bows under the chin */
    v += (__builtin_sinf(in * 0.85f - 1) - v) * w;
    k = ma_unit((in - 6) / 6) * ma_unit(-d / 3);
    p->h += 2.4f * v * k;
    v = 1 - 0.55f * k * (0.5f - 0.5f * v);
    p->c[0] *= v; p->c[1] *= v; p->c[2] *= v;
    gd_dent(p, (fabsf(in - 7) - 0.4f) * s, 3, 2.2f, 0.45f);       /* the hem lies round the face, thick and rolled */
    gd_dent(p, (fabsf(in - 3.2f) - 1) * s, 5, -4.5f, -0.75f);
    gd_dent(p, in * s, 2.5f, 13, 0.97f);
    gd_skull(p, x, y, (52 - 50) * s + (crown ? 60 : 50), 0.93f * s, bone, edge);
    gd_dent(p, ma_max(in, h - 36 + 0.02f * X * X) * s, 9, 0, 0.75f);          /* and throws its shadow on the brow */
    gd_light(p, (fabsf(d + 0.3f) - 1.5f) * s, 1.8f, edge, 1);
    if (crown) gd_crown(p, x, y, 50, 19, 0.74f);
}
static void gd_heart(GdPx* p, float x, float y, float cx, float cy) {   /* broken */
    gd_solid(p, x, y, ma_heart(x, y, cx, cy, 28), 0xE01418, 10, 9, 1.3f, 0.1f);
    gd_dent(p, ma_min(ma_line(x, y, cx, cy - 11, cx - 3, cy - 3, 2), ma_min(ma_line(x, y, cx - 3, cy - 3, cx + 3, cy + 3, 2), ma_line(x, y, cx + 3, cy + 3, cx, cy + 13, 2))), 2, 5, 0.95f);
}
static void gd_hero(GdPx* p, float x, float y, float cx, unsigned rgb) {   /* a knight: shoulders, and a helmet with its slits */
    float a = fabsf(x - cx), d;
    gd_solid(p, x, y, ma_max(ma_oval(a, y, 0, 70, 18, 23), y - 82), rgb, 9, 8, 0.8f, 0.35f);
    gd_solid(p, x, y, ma_oval(a, y, 13, 57, 8, 8), rgb, 6, 10, 0.9f, 0.3f);
    d = gd_melt(ma_oval(a, y, 0, 35, 12.5f, 13), ma_box(a, y, -10, 35, 10, 53, 4), 4);
    gd_solid(p, x, y, d, 0xB4C0C8, 11, 13, 1.1f, 0.35f);
    gd_solid(p, x, y, ma_max(d - 1.5f, ma_line(a, y, 0, 14, 0, 33, 5)), rgb, 2.5f, 16, 0.8f, 0.3f);   /* its crest */
    gd_dent(p, ma_min(ma_line(a, y, -6, 38, 7.5f, 38, 2.8f), ma_line(a, y, 0, 38, 0, 50, 1.8f)), 1.8f, 5, 0.96f);
}
static void gd_mark(GdPx* p, int mod, float x, float y) {
    static const float bolt[6][2] = {{60, 14}, {29, 55}, {47, 55}, {39, 87}, {72, 43}, {54, 43}};
    static const float up[7][2] = {{77, 22}, {93, 44}, {83, 44}, {83, 74}, {71, 74}, {71, 44}, {61, 44}};
    static const float fang[4][2] = {{8, 40}, {21, 40}, {18, 56}, {14, 69}};
    static const float spark[6][2] = {{58, 20}, {38, 36}, {49, 36}, {42, 49}, {63, 31}, {51, 31}};
    static const float barrel[4][2] = {{-23, -13}, {30, -9}, {30, 9}, {-23, 13}};
    static const float glass[7][2] = {{-40, 24}, {18, 24}, {16, 37}, {3, 50}, {16, 63}, {18, 76}, {-40, 76}};
    static const float leaf[4][2] = {{53, 26}, {62, 15}, {78, 15}, {68, 26}};
    static const float tail[7][2] = {{20, 46}, {50, 26}, {49, 35}, {88, 12}, {67, 48}, {76, 46}, {54, 80}};
    static const float tail2[3][2] = {{28, 42}, {76, 24}, {59, 71}};
    static const float rock[8][2] = {{20, 58}, {26, 46}, {39, 42}, {52, 48}, {58, 61}, {51, 76}, {37, 81}, {24, 73}};
    static const float flame[7][2] = {{38, 44}, {40, 32}, {46, 26}, {51, 10}, {56, 25}, {62, 34}, {61, 46}};
    float a = fabsf(x - 50), d, r, k, n;
    int i;
    switch (mod) {
    case 0:   /* Double Enemies */
        gd_light(p, ma_disc(x, y, 50, 52, 22), 36, 0x508C10, 0.5f);
        gd_enemy(p, x, y, 66, 41, 0.76f, 0x4E8428, 0x3C6420);
        gd_enemy(p, x, y, 38, 60, 0.88f, 0x86C03C, 0x568A30);
        break;
    case 1:   /* Fast Enemies: the wind behind it */
        gd_light(p, ma_disc(x, y, 58, 52, 22), 36, 0x508C10, 0.5f);
        for (i = 0; i < 4; i++) gd_light(p, ma_line(x, y, 11 + 5 * (i & 1), 33 + 13 * i, 44, 33 + 13 * i, 0) - 2.8f * ma_unit((x - 8) / 26), 2.6f, 0xD8F0FF, 1);
        gd_enemy(p, x, y, 60, 53, 0.98f, 0x86C03C, 0x568A30);
        break;
    case 2:   /* Bad Food: a poisonous apple */
        gd_light(p, ma_disc(x, y, 50, 58, 22), 38, 0x40A010, 0.75f);
        gd_wood(p, x, y, ma_line(x, y, 50, 36, 55, 17, 5), 3, 4);
        gd_solid(p, x, y, ma_poly(x, y, leaf, 4), 0x3C8420, 4, 4, 0.6f, 0.3f);
        gd_solid(p, x, y, gd_melt(ma_oval(a, y, 11, 53, 21, 23), ma_oval(a, y, 7, 65, 17, 21), 4), 0x8CD028, 19, 17, 1, 0.35f);
        gd_dent(p, ma_disc(x, y, 50, 33, 4), 12, 6, 0.45f);
        gd_dent(p, ma_min(ma_line(a, y, 9, 46, 20, 57, 3.6f), ma_line(a, y, 20, 46, 9, 57, 3.6f)), 2.2f, 4, 0.93f);
        gd_dent(p, ma_line(a, y, 0, 69, 11, 73, 3.4f), 2.2f, 4, 0.93f);
        break;
    case 3:   /* Shared Damage: two broken hearts, level on a scale */
        gd_light(p, ma_disc(x, y, 50, 52, 24), 36, 0xA01020, 0.5f);
        gd_dent(p, ma_min(ma_line(a, y, 26, 30, 13, 62, 1), ma_line(a, y, 26, 30, 39, 62, 1)), 2, 0, -1.5f);
        gd_light(p, ma_min(ma_line(a, y, 26, 30, 13, 62, 1), ma_line(a, y, 26, 30, 39, 62, 1)), 1.4f, 0xE0B040, 0.9f);
        gd_gold(p, x, y, ma_line(x, y, 50, 24, 50, 78, 6), 3, 4);
        gd_gold(p, x, y, ma_box(a, y, -40, 76, 16, 84, 3), 4, 5);
        gd_gold(p, x, y, ma_line(a, y, -20, 29, 28, 29, 6), 3, 5);
        gd_gold(p, x, y, ma_disc(x, y, 50, 22, 6), 6, 8);
        gd_gold(p, x, y, ma_max(ma_oval(a, y, 26, 61, 16, 11), 61 - y), 4, 5);
        gd_heart(p, x, y, 24, 48);
        gd_heart(p, x, y, 76, 48);
        break;
    case 4: gd_death(p, x, y, 0, 0xB41410, 0xFF5030, 0xDCD0B0); break;   /* Red Death */
    case 5: gd_death(p, x, y, 1, 0xB41410, 0xFF5030, 0xDCD0B0); break;
    case 6: gd_death(p, x, y, 0, 0x403840, 0xA060FF, 0xCCC8D8); break;   /* Black Death */
    case 7: gd_death(p, x, y, 1, 0x403840, 0xA060FF, 0xCCC8D8); break;
    case 8:   /* Only Junk: no gold */
        gd_light(p, ma_disc(x, y, 50, 50, 22), 36, 0xC89808, 0.55f);
        d = ma_disc(x, y, 50, 50, 31);
        gd_gold(p, x, y, d, 4, 5);
        gd_dent(p, fabsf(d + 6) - 0.5f, 2.4f, 2, 0.45f);
        gd_crown(p, x, y, 50, 51, 0.72f);
        gd_no(p, x, y);
        break;
    case 9:   /* Random Items: a die of bone */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 36, 0xA050D0, 0.6f);
        gd_solid(p, x, y, ma_box(x, y, 22, 22, 78, 78, 10), 0xE4D8B4, 9, 9, 0.7f, 0.4f);
        d = ma_min(ma_disc(x, y, 50, 50, 5), ma_disc(a, fabsf(y - 50), 15.5f, 15.5f, 5));
        gd_dent(p, d - 1.4f, 2.4f, 4, 0.6f);
        gd_light(p, d, 2, 0xA80C10, 0.9f);
        break;
    case 10:   /* Super Bomb */
        gd_light(p, ma_disc(x, y, 50, 58, 22), 38, 0xC04808, 0.65f);
        gd_solid(p, x, y, ma_line(x, y, 64, 44, 76, 35, 6), 0xC8A468, 3, 4, 0.2f, 0.8f);
        gd_solid(p, x, y, ma_disc(x, y, 46, 61, 27), 0x4A5870, 27, 25, 1.5f, 0.3f);
        gd_steel(p, x, y, ma_line(x, y, 61, 39, 69, 48, 7), 3, 7);
        n = 5 * (gd_cloud(x * 0.3f, y * 0.3f) - 0.5f);
        gd_light(p, ma_disc(x, y, 80, 30, 7) + n, 8, 0xFF7010, 1);
        gd_light(p, ma_disc(x, y, 80, 30, 4) + n, 5, 0xFFF4A0, 1);
        gd_crown(p, x, y, 46, 25, 0.88f);
        break;
    case 11:   /* Super Enemy: it grows */
        gd_light(p, ma_disc(x, y, 46, 54, 22), 38, 0xC02008, 0.6f);
        gd_enemy(p, x, y, 40, 55, 0.98f, 0xE04828, 0xA03018);
        gd_gold(p, x, y, ma_poly(x, y, up, 7) - 1, 4, 6);
        break;
    case 12:   /* No Magic */
        gd_light(p, ma_disc(x, y, 50, 61, 20), 26, 0x3868FF, 0.8f);
        gd_solid(p, x, y, ma_box(x, y, 43, 28, 57, 46, 2), 0x2438B8, 7, 8, 1.2f, 0.2f);
        gd_solid(p, x, y, ma_disc(x, y, 50, 60, 23), 0x1C34C0, 23, 20, 1.4f, 0.25f);
        r = gd_cloud(x * 0.11f + 3, y * 0.13f);
        k = ma_len(x - 50, y - 62);
        gd_light(p, k - 19 + 22 * fabsf(r - 0.5f) * 3, 10, 0xA8D8FF, 0.75f);
        gd_light(p, ma_max(fabsf(r - 0.5f) * 60 - 1, k - 20), 2.4f, 0xF4FCFF, 0.9f);
        gd_solid(p, x, y, ma_box(x, y, 40, 26, 60, 31, 2), 0x5A74D8, 3, 5, 1.2f, 0.2f);
        gd_solid(p, x, y, ma_box(x, y, 44, 14, 56, 27, 2), 0x9A6C34, 6, 6, 0.2f, 0.8f);
        gd_light(p, ma_oval(x, y, 39, 51, 3, 5), 3, 0xFFFFFF, 0.9f);
        gd_no(p, x, y);
        break;
    case 13:   /* No Turbo */
        gd_light(p, ma_poly(x, y, bolt, 6) - 3, 22, 0xE0A008, 0.8f);
        gd_solid(p, x, y, ma_poly(x, y, bolt, 6) - 2, 0xFFD81C, 5, 7, 1, 0.15f);
        gd_light(p, ma_poly(x, y, bolt, 6) + 3.5f, 5, 0xFFFFB0, 0.7f);
        gd_no(p, x, y);
        break;
    case 14:   /* No Items: the Thunder Hammer */
        gd_light(p, ma_disc(x, y, 50, 40, 22), 38, 0x3060FF, 0.7f);
        gd_wood(p, x, y, ma_box(x, y, 45, 40, 55, 88, 3), 5, 6);
        gd_dent(p, ma_max(a - 5.5f, fabsf(y - 58 - 6 * floorf((y - 58) / 6 + 0.5f)) - 0.4f), 1.6f, 1, 0.5f);
        gd_steel(p, x, y, ma_box(x, y, 20, 18, 80, 50, 4), 7, 9);
        gd_gold(p, x, y, ma_box(a, y, 20, 16, 31, 52, 3), 4, 11);
        gd_dent(p, ma_poly(x, y, spark, 6) - 2, 2, 2.5f, 0.6f);
        gd_light(p, ma_poly(x, y, spark, 6) - 0.5f, 2.5f, 0x60B0FF, 1);
        gd_no(p, x, y);
        break;
    case 15:   /* Glass Heroes: a glass cannon */
        gd_light(p, ma_disc(x, y, 50, 52, 24), 38, 0x1890D0, 0.7f);
        d = (x - 48) * 0.883f - (y - 48) * 0.469f;   /* along the barrel, up to the right, and across it */
        r = (x - 48) * 0.469f + (y - 48) * 0.883f;
        k = ma_min(ma_poly(d, r, barrel, 4) - 2, ma_disc(d, r, -23, 0, 15));
        gd_solid(p, x, y, k, 0x58C0EC, 13, 12, 1.6f, 0.12f);
        gd_light(p, fabsf(k + 1.4f) - 0.5f, 2, 0xE0FAFF, 0.9f);
        gd_solid(p, x, y, ma_box(d, r, 27, -15, 35, 15, 3), 0x90DCF8, 4, 8, 1.6f, 0.1f);
        gd_light(p, ma_line(d, r, -26, -6, 20, -4.5f, 2.5f), 3, 0xFFFFFF, 0.9f);
        k = ma_min(ma_line(d, r, 4, -11, 10, -2, 1.5f), ma_min(ma_line(d, r, 10, -2, 4, 4, 1.5f), ma_line(d, r, 4, 4, 9, 11, 1.5f)));
        gd_dent(p, ma_min(k, ma_min(ma_line(d, r, 10, -2, 17, 2, 1), ma_line(d, r, 4, 4, -4, 6, 1))), 1.8f, 4, 0.92f);
        k = ma_disc(x, y, 42, 69, 17);
        gd_solid(p, x, y, ma_max(k, -ma_disc(x, y, 42, 69, 12)), 0x90DCF8, 2.6f, 9, 1.6f, 0.1f);
        gd_solid(p, x, y, ma_max(ma_min(ma_line(x, y, 42, 55, 42, 83, 4), ma_line(x, y, 28, 69, 56, 69, 4)), k + 4), 0x90DCF8, 2, 8, 1.6f, 0.1f);
        gd_solid(p, x, y, ma_disc(x, y, 42, 69, 5), 0xC8F0FF, 5, 12, 1.6f, 0.1f);
        break;
    case 16:   /* Exploding Enemies */
        gd_blast(p, x, y);
        gd_enemy(p, x, y, 50, 53, 0.78f, 0x86C03C, 0x568A30);
        break;
    case 17:   /* Elites */
        gd_light(p, ma_disc(x, y, 50, 58, 20), 34, 0xC09010, 0.65f);
        gd_enemy(p, x, y, 50, 59, 1.08f, 0x86C03C, 0x568A30);
        gd_crown(p, x, y, 50, 27, 0.82f);
        break;
    case 18:   /* Vampires: teeth */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 38, 0xC00818, 0.6f);
        gd_solid(p, x, y, ma_oval(x, y, 50, 46, 36, 24), 0xC0142C, 9, 10, 1, 0.35f);
        d = ma_oval(x, y, 50, 48, 28, 15);
        gd_dent(p, d, 3, 9, 0.95f);
        gd_solid(p, x, y, ma_max(d, y - 43 + 0.006f * a * a), 0xEEE6CC, 4, 6, 1, 0.2f);
        gd_dent(p, ma_max(ma_max(d, y - 43), fabsf(a - 7 * floorf(a / 7 + 0.5f)) - 0.3f), 1.5f, 1.5f, 0.6f);
        gd_solid(p, x, y, ma_poly(a, y, fang, 4) - 1.5f, 0xF6EED4, 5, 9, 1.2f, 0.15f);
        gd_solid(p, x, y, ma_min(ma_disc(x, y, 65, 80, 5), ma_line(x, y, 65, 68, 65, 78, 4.5f)), 0xF01020, 4, 6, 1.5f, 0);
        break;
    case 19:   /* Time Limit: an hourglass */
        gd_light(p, ma_disc(x, y, 50, 50, 24), 38, 0xC89010, 0.65f);
        gd_wood(p, x, y, ma_line(a, y, 25, 24, 25, 76, 6), 3, 5);
        d = ma_poly(a, y, glass, 7) - 2;
        gd_solid(p, x, y, d, 0x9CC4D0, 14, 13, 1.5f, 0.1f);
        k = ma_min(ma_max(d + 3, 37 - y), ma_max(d + 3, 63 + a * 0.35f - y));
        gd_solid(p, x, y, k, 0xF4B018, 6, 15, 0.3f, 0.5f);
        gd_light(p, ma_line(x, y, 50, 47, 50, 70, 2), 1.6f, 0xFFD040, 0.9f);
        gd_light(p, ma_line(x, y, 38, 29, 40, 36, 2), 2, 0xFFFFFF, 0.8f);
        gd_wood(p, x, y, ma_min(ma_box(x, y, 21, 13, 79, 25, 4), ma_box(x, y, 21, 75, 79, 87, 4)), 5, 7);
        gd_dent(p, ma_max(a - 28, fabsf(fabsf(y - 50) - 31) - 0.5f), 1.8f, 1.5f, 0.5f);
        break;
    case MODART_TRAPS:   /* spikes, each higher than the one before */
        gd_light(p, ma_disc(x, y, 56, 56, 22), 38, 0xA01010, 0.6f);
        for (i = 0; i < 4; i++) {
            float at = 24 + 17.5f * i, top = 56 - 13 * i, spike[3][2] = {{at - 9, 78}, {at, top}, {at + 9, 78}}, e;
            e = ma_poly(x, y, spike, 3) - 0.5f;
            gd_steel(p, x, y, e, 9, 9);
            n = 7 * (gd_noise(x * 0.35f, 3) - 0.5f);
            gd_light(p, ma_max(e + 0.5f, y - top - 9 - 6 * i - n), 1.8f, 0xC80C0C, 0.5f);
            gd_solid(p, x, y, ma_max(e, y - top - 7 - 5 * i - n), 0xD81010, 7, 9, 1.3f, 0.1f);
        }
        gd_wood(p, x, y, ma_box(x, y, 12, 74, 88, 85, 2), 4, 6);
        gd_dent(p, ma_disc(fabsf(a - 25), y, 0, 79.5f, 1.5f), 2, 2, 0.7f);
        break;
    case MODART_PICKPOCKETS: {
        static const float nail1[5][2] = {{26, 51}, {34, 51}, {31, 63}, {20, 72}, {26, 61}}, nail2[5][2] = {{6, 44}, {13, 44}, {12, 52}, {5, 60}, {7.5f, 51}};
        gd_light(p, ma_disc(x, y, 50, 68, 18), 34, 0xC89808, 0.6f);
        gd_solid(p, x, y, ma_min(ma_oval(x, y, 54, 68, 23, 21), ma_oval(x, y, 50, 68, 23, 21)), 0x8C6E08, 4, 4, 0.9f, 0.4f);
        d = ma_oval(x, y, 47, 68, 22, 21);
        gd_solid(p, x, y, d, 0xE4B818, 4, 5, 1.1f, 0.5f);
        gd_dent(p, fabsf(d + 5) - 0.4f, 2, 1.8f, 0.45f);
        gd_dent(p, ma_oval(x, y, 47, 70, 8, 9), 5, 4, 0.35f);
        gd_solid(p, x, y, ma_poly(a, y, nail1, 5), 0xD8CDA0, 3, 5, 0.9f, 0.4f);
        gd_solid(p, x, y, ma_poly(a, y, nail2, 5), 0xD8CDA0, 3, 5, 0.9f, 0.4f);
        d = ma_min(ma_line(a, y, 13, 29, 28, 38, 9.5f), ma_line(a, y, 28, 38, 30, 52, 8));
        d = ma_min(d, ma_min(ma_line(a, y, 5, 31, 9.5f, 38, 9), ma_line(a, y, 9.5f, 38, 9.5f, 45, 7.5f)));
        d = ma_min(d, ma_min(ma_oval(x, y, 50, 27, 20, 10), ma_box(x, y, 40, 7, 60, 30, 3)));
        gd_solid(p, x, y, d, 0x84C040, 5.5f, 8, 0.45f, 0.6f);
        gd_dent(p, ma_min(ma_line(a, y, 28, 38, 28.5f, 39, 4), ma_line(a, y, 9.5f, 37, 9.5f, 38, 4)), 5, -3, 0);
        gd_dent(p, ma_min(ma_line(a, y, 25, 41, 32, 43, 0.4f), ma_line(a, y, 6, 41.5f, 13, 41.5f, 0.4f)), 2, 1.5f, 0.5f);
        gd_dent(p, ma_min(ma_line(x, y, 50, 14, 50, 32, 0.6f), ma_line(a, y, 8, 18, 13, 28, 0.6f)), 3, 2, 0.4f);
        break; }
    case MODART_BARRELS:
        gd_light(p, ma_disc(x, y, 50, 62, 20), 36, 0xB02008, 0.6f);
        r = y + 5 * (a / 24) * (a / 24);
        d = ma_max(ma_oval(x, y, 50, 61, 27, 50), ma_max(r - 88, 38 - y));
        gd_solid(p, x, y, ma_min(d, ma_oval(x, y, 50, 38, 24.5f, 6)), 0xE0180C, 24, 22, 0.5f, 0.75f);
        k = (x - 50) / ma_max(8, 27 * __builtin_sqrtf(ma_max(0.02f, 1 - (y - 61) * (y - 61) / 2500)));   /* staves get narrow to the sides */
        k = ma_max(-1, ma_min(1, k));
        k *= 3.2f + 1.8f * k * k * k * k;
        gd_dent(p, ma_max(d, (fabsf(k - floorf(k + 0.5f)) - 0.05f) * 8), 1.6f, 1.5f, 0.7f);
        d = ma_max(ma_oval(x, y, 50, 61, 28, 51), ma_min(fabsf(r - 49) - 3, ma_min(fabsf(r - 67) - 3, fabsf(r - 84) - 3)));
        gd_solid(p, x, y, d, 0x94A49A, 3, 23, 1, 0.8f);
        p->h += d < 0 ? 20 * (__builtin_sqrtf(ma_max(0, 1 - a * a / 850)) - 1) : 0;   /* they go around it */
        gd_solid(p, x, y, ma_oval(x, y, 50, 38, 23.5f, 5.5f), 0x7C0C08, 2, 3, 0.4f, 0.6f);
        gd_dent(p, ma_oval(x, y, 50, 39, 20, 3.8f), 2, 3, 0.45f);
        gd_crown(p, x, y, 50, 23, 0.88f);
        break;
    case MODART_GENERALS:   /* a helmet with a crown, and what goes out from it */
        gd_light(p, ma_disc(x, y, 50, 56, 20), 40, 0xC08008, 0.6f);
        for (i = 0; i < 2; i++) gd_light(p, ma_max(fabsf(ma_disc(x, y, 50, 57, 30 + 8 * i)) - 1.8f, fabsf(y - 57) - a * 0.6f), 2.6f, i ? 0xF09818 : 0xFFDC50, 1);
        gd_steel(p, x, y, gd_melt(ma_oval(x, y, 50, 52, 23, 23), ma_box(x, y, 28, 54, 72, 84, 7), 4), 14, 15);
        gd_dent(p, ma_line(x, y, 50, 34, 50, 86, 3), 3, -4, 0);
        d = ma_min(ma_box(x, y, 33, 53, 67, 61, 2.5f), ma_box(x, y, 46.5f, 55, 53.5f, 85, 1));
        gd_gold(p, x, y, d - 2.8f, 2.5f, 17);
        gd_dent(p, d, 1.8f, 12, 0.97f);
        gd_light(p, ma_oval(a, y, 10, 57, 3.6f, 2.4f), 2.4f, 0xFF3818, 1);
        gd_dent(p, ma_disc(a, fabsf(y - 74), 15, 5, 1), 2, 2, 0.8f);
        gd_crown(p, x, y, 50, 25, 0.88f);
        break;
    case MODART_LAST_BREATH:   /* furious, with little health left */
        gd_light(p, ma_disc(x, y, 50, 46, 22), 38, 0xD02008, 0.75f);
        gd_enemy(p, x, y, 50, 46, 0.96f, 0xF04424, 0xA83018);
        gd_gold(p, x, y, ma_box(x, y, 18, 74, 82, 87, 3), 2.5f, 12);
        gd_dent(p, ma_box(x, y, 22, 77.5f, 78, 83.5f, 1), 1.6f, 4, 0.93f);
        gd_light(p, ma_box(x, y, 22, 77.5f, 38, 83.5f, 1), 1.6f, 0xFF2810, 1);
        break;
    case MODART_CURSED:   /* a cloud of poison over the ground */
        gd_light(p, ma_disc(x, y, 50, 54, 24), 40, 0x289008, 0.8f);
        gd_solid(p, x, y, ma_oval(x, y, 50, 82, 34, 6) + 5 * (gd_noise(x * 0.25f, 5) - 0.5f), 0x6A5430, 5, 6, 0.1f, 1);
        n = 9 * (gd_cloud(x * 0.13f, y * 0.13f) - 0.5f);
        d = gd_melt(gd_melt(ma_disc(x, y, 31, 57, 16), ma_disc(x, y, 69, 58, 15), 6), gd_melt(ma_disc(x, y, 41, 38, 17), gd_melt(ma_disc(x, y, 62, 38, 14), ma_box(x, y, 26, 50, 74, 76, 9), 6), 6), 6) + n;
        gd_solid(p, x, y, d, 0x58B020, 15, 13, 0.1f, 0.5f);
        gd_light(p, d + 9, 14, 0xB4F040, 0.5f);
        gd_skull(p, x, y, 55, 1.12f, 0xD0E890, 0x40FF20);
        gd_light(p, ma_min(ma_disc(x, y, 21, 32, 4), ma_disc(x, y, 81, 33, 3.4f)), 3, 0x9CE838, 0.9f);
        break;
    case MODART_METEORS:   /* a burning rock from the upper right */
        n = 8 * (gd_cloud(x * 0.14f + y * 0.05f, y * 0.14f) - 0.5f);
        gd_light(p, ma_disc(x, y, 46, 56, 26), 40, 0xB02808, 0.8f);
        gd_light(p, ma_poly(x, y, tail, 7) - 2 + n, 5, 0xE83008, 1);
        gd_light(p, ma_min(ma_disc(x, y, 38, 62, 24), ma_poly(x, y, tail2, 3)) + n, 8, 0xFFA018, 1);
        gd_light(p, ma_disc(x, y, 39, 61, 22) + n, 7, 0xFFF090, 0.9f);
        gd_solid(p, x, y, ma_poly(x, y, rock, 8) + 0.4f * n, 0x8A6450, 13, 13, 0.4f, 0.9f);
        gd_dent(p, ma_min(ma_disc(x, y, 31, 58, 3.5f), ma_min(ma_disc(x, y, 44, 67, 4.5f), ma_disc(x, y, 43, 52, 2.5f))), 3, 5, 0.6f);
        gd_light(p, ma_min(ma_line(x, y, 34, 70, 39, 76, 0.6f), ma_min(ma_line(x, y, 34, 70, 37, 63, 0.6f), ma_line(x, y, 37, 63, 34, 48, 0.6f))), 2, 0xFF7010, 1);
        break;
    case MODART_SUPER_GEN:
        gd_light(p, ma_disc(x, y, 50, 66, 22), 36, 0x28C010, 0.75f);
        r = gd_cloud(x * 0.13f, y * 0.13f + 4);
        gd_solid(p, x, y, ma_oval(x, y, 50, 82, 33, 7) + 4 * (r - 0.5f), 0x4A3A20, 6, 6, 0.1f, 1);
        d = ma_min(ma_disc(x, y, 50, 53, 21), ma_box(x, y, 29, 52, 71, 81, 1)) + 2.5f * (r - 0.5f);
        gd_solid(p, x, y, d, 0xA8AE9E, 5, 9, 0.35f, 0.9f);
        gd_dent(p, fabsf(d + 5.5f) - 0.4f, 2, 1.6f, 0.4f);
        d = ma_min(ma_line(x, y, 65, 46, 59, 53, 0.7f), ma_min(ma_line(x, y, 59, 53, 62, 59, 0.7f), ma_line(x, y, 62, 59, 57, 66, 0.7f)));
        gd_dent(p, d, 1.6f, 2, 0.85f);
        r = gd_cloud(x * 0.15f, y * 0.1f);   /* green fire at its foot, as in the generators */
        gd_light(p, 77 - y + (r - 0.5f) * 44 + a * 0.28f, 9, 0x2CC818, y < 90 ? 0.8f : 0);
        gd_light(p, 83 - y + (r - 0.5f) * 44 + a * 0.35f, 6, 0xC0FF60, y < 90 ? 0.8f : 0);
        gd_crown(p, x, y, 50, 23, 0.88f);
        break;
    case MODART_POTATO:   /* a potato in an explosion */
        gd_blast(p, x, y);
        d = (x - 50) * 0.9f - (y - 50) * 0.436f;
        r = (x - 50) * 0.436f + (y - 50) * 0.9f;
        gd_solid(p, x, y, gd_melt(ma_oval(d, r, -5, 0, 24, 17), ma_disc(d, r, 9, 1, 18), 6), 0xC48A44, 17, 16, 0.4f, 0.6f);
        gd_dent(p, ma_min(ma_min(ma_oval(d, r, -16, 1, 3, 1.5f), ma_oval(d, r, -6, -8, 3, 1.5f)), ma_min(ma_oval(d, r, 1, 6, 3, 1.5f), ma_min(ma_oval(d, r, 10, -6, 3, 1.5f), ma_oval(d, r, 17, 6, 2.6f, 1.4f)))), 2.4f, 3, 0.75f);
        break;
    case MODART_CLOSE:   /* two heroes on one chain */
        gd_light(p, ma_disc(x, y, 50, 56, 18), 36, 0x9050C0, 0.6f);
        gd_hero(p, x, y, 28, 0x2C78F0);
        gd_hero(p, x, y, 72, 0xE82C20);
        for (i = 0; i < 3; i++) {   /* links seen from the front... */
            float cx = 28 + 22 * i, cy = i == 1 ? 69 : 64;
            gd_solid(p, x, y, fabsf(ma_box(x, y, cx - 8, cy - 5.5f, cx + 8, cy + 5.5f, 5.5f)) - 2.6f, 0xB4C0C8, 2.6f, 10, 1.3f, 0.2f);
        }
        for (i = 0; i < 2; i++)   /* ...and from the side, through them */
            gd_solid(p, x, y, i ? ma_line(x, y, 55, 68.5f, 67, 65, 5.4f) : ma_line(x, y, 33, 65, 45, 68.5f, 5.4f), 0xB4C0C8, 2.7f, 12, 1.3f, 0.2f);
        break;
    case MODART_DARK:   /* a torch in the dark */
        n = 6 * (gd_cloud(x * 0.16f, y * 0.12f) - 0.5f);
        gd_mix(p, 0x040308, 0.93f);
        gd_light(p, ma_disc(x, y, 50, 38, 22), 44, 0x9C4808, 0.85f);
        gd_wood(p, x, y, ma_poly(a, y, (const float[4][2]){{-9, 52}, {5.5f, 52}, {3.5f, 89}, {-9, 89}}, 4), 5, 7);
        gd_steel(p, x, y, ma_poly(a, y, (const float[4][2]){{-20, 46}, {11, 46}, {7, 59}, {-20, 59}}, 4) - 1, 4, 9);
        d = gd_melt(ma_disc(x, y, 50, 38, 12), ma_poly(x, y, flame, 7), 5) + n;
        gd_light(p, d - 1, 5, 0xF05008, 1);
        gd_light(p, d + 4, 6, 0xFFB020, 1);
        gd_light(p, ma_oval(x, y, 50, 40, 6, 9) + 0.5f * n, 6, 0xFFFAC0, 1);
        break;
    case MODART_TOKEN:   /* nothing on it yet: gold, with a rim of dots */
        gd_gold(p, x, y, ma_disc(x, y, 50, 50, 44), 3, 4);
        d = ma_disc(x, y, 50, 50, 29);
        gd_dent(p, d, 3, 2.5f, 0.14f);
        gd_dent(p, fabsf(d) - 0.5f, 2.4f, 1.5f, 0.5f);
        for (i = 0; i < 20; i++) {
            k = i < 10 ? 35.8f : -35.8f;
            r = ma_disc(x, y, 50 + k * around[i % 10][0], 50 + k * around[i % 10][1], 1.6f);
            if (r < 4) gd_dent(p, r, 2.6f, -2.6f, -0.12f);
        }
        break;
    default:   /* Golden Thief */
        gd_light(p, ma_disc(x, y, 50, 54, 22), 38, 0xC08808, 0.7f);
        gd_enemy(p, x, y, 50, 56, 1.14f, 0xF4B81C, 0xC08410);
        d = gd_melt(ma_oval(a, y, 12, 55, 13, 8), ma_box(a, y, -20, 51, 26, 58, 3), 3);
        gd_solid(p, x, y, d, 0x34202C, 5, 18, 0.5f, 0.4f);
        gd_light(p, ma_oval(a, y, 11.5f, 55, 6, 3.4f), 1.8f, 0xFFF4D0, 1);
        gd_dent(p, ma_disc(a, y, 10.5f, 55, 1.6f), 1.6f, 0, 0.95f);
        break;
    }
}
static void gd_at(GdPx* p, int mod, float x, float y) {
    float r = ma_len(x - 50, y - 50), n = gd_cloud(x * 0.06f, y * 0.06f), on, X = fabsf(x - 50), Y = fabsf(y - 50), d, k;
    int i;
    p->h = p->shine = p->glow = 0;
    k = (0.35f + 1.3f * n * n * 1.6f) * (1.15f - r / 55);
    p->c[0] = 92 * k; p->c[1] = 14 * k; p->c[2] = 88 * k;   /* the purple cloth of its pictures */
    gd_mark(p, mod, 50 + (x - 50) / 1.07f, 50 + (y - 50) / 1.07f);   /* large in its frame */
    on = gd_soft(r - 41, 5);   /* the frame's shadow */
    for (i = 0; i < 3; i++) p->c[i] *= 0.25f + 0.75f * on;
    d = fabsf(r - 45.9f) - 2.9f;
    d = ma_min(d, ma_max(ma_line(X, Y, 33, 33, 27.5f, 27.5f, 0) - ma_max(0, (ma_len(X, Y) - 38) * 0.45f), 38 - ma_len(X, Y)));   /* four beaks inwards */
    gd_solid(p, x, y, d, 0x8C9A90, 3, 4.5f, 1, 0.6f);
}
/* rows of one picture (at: what it is made of; square: a medal, else round), from the first on without a gap (8 take less than a millisecond). Twice as fine as it is stored, then made smaller */
#define GD_FINE (2 * MODART_SIZE)
static void gd_rows(void (*at)(GdPx*, int, float, float), int square, int which, int from, int to, unsigned char* px) {
    static GdPx row[2][GD_FINE + 1];
    static float sum[MODART_SIZE][3];
    const float step = 100.0f / GD_FINE;
    int i, j, k;
    px += from * MODART_SIZE * 4;
    if (from == 0) for (i = 0; i <= GD_FINE; i++) at(&row[0][i], which, i * step, 0);
    for (j = 2 * from; j < 2 * to; j++) {
        GdPx *p = row[j & 1], *q = row[~j & 1];
        for (i = 0; i <= GD_FINE; i++) at(&q[i], which, i * step, (j + 1) * step);
        for (i = 0; i < GD_FINE; i++) {
            float nx = ma_max(-2.5f, ma_min(2.5f, (p[i].h - p[i + 1].h) / step)), ny = ma_max(-2.5f, ma_min(2.5f, (p[i].h - q[i].h) / step));
            float z = 1 / __builtin_sqrtf(nx * nx + ny * ny + 1), l = ma_max(0, (-0.5f * nx - 0.62f * ny + 0.6f) * z), s = ma_max(0, (-0.3f * nx - 0.38f * ny + 0.87f) * z);
            s = s * s; s = s * s; s = s * s; s = s * s; s = s * s;   /* highlights */
            for (k = 0; k < 3; k++) {
                float lit = p[i].c[k] * (0.42f + 1.4f * l + (k == 2 ? 0.07f : 0)) + p[i].shine * 190 * s * s;
                sum[i / 2][k] += ma_min(255, lit + (p[i].c[k] * 1.08f - lit) * p[i].glow) / 4;
            }
        }
        if (!(j & 1)) continue;
        for (i = 0; i < MODART_SIZE; i++, px += 4) {
            for (k = 0; k < 3; k++) {
                px[k] = (unsigned char)(sum[i][k] + 0.5f);
                sum[i][k] = 0;
            }
            {
                float x = (i + 0.5f) * 2 * step, y = j * step;
                px[3] = (unsigned char)(255 * ma_unit((square ? 0.3f - ma_box(x, y, 1, 1, 99, 99, 9) : 49.3f - ma_len(x - 50, y - 50)) * MODART_SIZE / 100.0f + 0.5f));
            }
        }
    }
}
static inline void modart_rows(int mod, int from, int to, unsigned char* px) { gd_rows(gd_at, 0, mod, from, to, px); }
#endif
