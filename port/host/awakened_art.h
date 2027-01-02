/* The word "Awakened" under the original logo: white letters with the violet glow of the menus' chosen line. Drawn here, at any size,
 * for the game's title screen (awakened.c) and the launcher (launcher/src/ui.c), which both include this file: plain C, no other needs. */
#ifndef PORT_AWAKENED_ART_H
#define PORT_AWAKENED_ART_H
#include <stdlib.h>
#include <string.h>
#include "awakened_letters.inc"

#define AWK_VIOLET_R 130   /* titlemenu_rgb_hi, options.c */
#define AWK_VIOLET_G 0
#define AWK_VIOLET_B 234

/* one of three passes that together are close to a Gaussian blur; lines of n values, `step` apart */
static void awk_box(float* p, int n, int step, int r, float* t) {
    float sum = 0, k = 1.0f / (2 * r + 1);
    int i;
    if (r < 1) return;
    for (i = 0; i < n; i++) t[i] = p[i * step];
    for (i = 0; i <= r && i < n; i++) sum += t[i];
    for (i = 0; i < n; i++) {
        p[i * step] = sum * k;
        if (i + r + 1 < n) sum += t[i + r + 1];
        if (i - r >= 0) sum -= t[i - r];
    }
}
static void awk_blur(float* p, int w, int h, float sigma, float* t) {
    int i, pass, size = (int)(sigma * 1.88f + 0.5f), r;
    for (pass = 0; pass < 3; pass++) {
        r = (size + pass) / 2;     /* the three widths differ by at most two, which hides the rounding at small sizes */
        for (i = 0; i < h; i++) awk_box(p + i * w, w, 1, r, t);
        for (i = 0; i < w; i++) awk_box(p + i, h, w, r, t);
    }
}
static void awk_widen(float* p, int n, int step, int r, float* t) {
    int i, j;
    for (i = 0; i < n; i++) t[i] = p[i * step];
    for (i = 0; i < n; i++) {
        float m = 0;
        for (j = i - r < 0 ? 0 : i - r; j <= i + r && j < n; j++)
            if (t[j] > m) m = t[j];
        p[i * step] = m;
    }
}
static float awk_unit(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* How strong the glow is after so many 60ths of a second, 0.5 to 1: as the game's own "Press Start" does it (btext.c, pulse_time, DrawGlowText) */
static float awakened_pulse(unsigned t) {
    t %= 85;
    return 0.5f + (t > 80 ? 0 : t > 40 ? 80 - t : t) / 80.0f;
}

/* Into two pictures of w x h pixels of RGBA (top line first, not premultiplied): the violet glow, which is drawn first and as strong as
 * awakened_pulse says, and the white letters on it. The letters are `cap` high, the word `wide`, its top left corner at x, y.
 * The glow reaches about 0.8 cap further. 0: no memory, nothing is drawn. */
static int awakened_draw(int w, int h, float x, float y, float cap, float wide, unsigned char* violet, unsigned char* letters) {
    static const unsigned char word[8] = {0, 1, 0, 2, 3, 4, 3, 5};
    float k = cap / AWK_CAP, glow = cap / 110, gap = wide, *aw, *far_, *near_, *t;   /* 110: the letters' height on the title card, whose glow this is */
    int i, px, py, a, b, n = w * h;
    aw = (float*)calloc((size_t)n * 3 + (w > h ? w : h), sizeof *aw);
    if (!aw) return 0;
    far_ = aw + n;
    near_ = far_ + n;
    t = near_ + n;
    for (i = 0; i < 8; i++) gap -= awk_letter[word[i]].advance * k;
    gap /= 7;
    for (i = 0; i < 8; i++) {
        int lw = awk_letter[word[i]].w, lh = AWK_CAP + 2 * AWK_PAD, at, x0, x1, y0, y1;
        const unsigned char* d = awk_letter[word[i]].data;
        unsigned char* m = (unsigned char*)malloc((size_t)lw * lh);
        if (!m) { free(aw); return 0; }
        for (at = 0; at < lw * lh; d++)
            for (a = 0; a <= (*d & 15) && at < lw * lh; a++) m[at++] = *d >> 4;
        x0 = (int)(x - AWK_PAD * k) - 1; x1 = (int)(x + (lw - AWK_PAD) * k) + 2;
        y0 = (int)(y - AWK_PAD * k) - 1; y1 = (int)(y + (lh - AWK_PAD) * k) + 2;
        for (py = y0 < 0 ? 0 : y0; py < y1 && py < h; py++)
            for (px = x0 < 0 ? 0 : x0; px < x1 && px < w; px++) {
                float sum = 0;
                for (b = 0; b < 4; b++)
                    for (a = 0; a < 4; a++) {
                        float sx = (px + (a + 0.5f) / 4 - x) / k + AWK_PAD - 0.5f, sy = (py + (b + 0.5f) / 4 - y) / k + AWK_PAD - 0.5f;
                        int ix = (int)sx, iy = (int)sy;
                        if (sx < 0 || sy < 0 || ix + 1 >= lw || iy + 1 >= lh) continue;
                        sx -= ix; sy -= iy;
                        sum += (m[iy * lw + ix] * (1 - sx) + m[iy * lw + ix + 1] * sx) * (1 - sy) +
                               (m[(iy + 1) * lw + ix] * (1 - sx) + m[(iy + 1) * lw + ix + 1] * sx) * sy;
                    }
                aw[py * w + px] = awk_unit(aw[py * w + px] + sum / (16 * 15));
            }
        free(m);
        x += awk_letter[word[i]].advance * k + gap;
    }
    memcpy(far_, aw, (size_t)n * sizeof *aw);
    memcpy(near_, aw, (size_t)n * sizeof *aw);
    awk_blur(far_, w, h, 30 * glow, t);
    a = (int)(7 * glow + 0.5f);
    for (i = 0; i < h; i++) awk_widen(near_ + i * w, w, 1, a, t);
    for (i = 0; i < w; i++) awk_widen(near_ + i, h, w, a, t);
    awk_blur(near_, w, h, 7 * glow, t);
    for (i = 0; i < n; i++) {
        float g = 1 - (1 - awk_unit(far_[i])) * (1 - awk_unit(near_[i] * 1.15f));
        violet[i * 4] = AWK_VIOLET_R;
        violet[i * 4 + 1] = AWK_VIOLET_G;
        violet[i * 4 + 2] = AWK_VIOLET_B;
        violet[i * 4 + 3] = (unsigned char)(g * 255 + 0.5f);
        letters[i * 4] = letters[i * 4 + 1] = letters[i * 4 + 2] = 255;
        letters[i * 4 + 3] = (unsigned char)(aw[i] * 255 + 0.5f);
    }
    free(aw);
    return 1;
}
#endif
