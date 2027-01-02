/* Cuts the ring of fur off two animals' wrists (arcade_trim.h). Works on the packed 4x4 blocks: 8 bytes of alpha, 8 of color. */
#include <stdlib.h>
#include <string.h>
#include "arcade_trim.h"

enum { JACKAL = '4', TIGRESS = '5', HYENA = '9' };   /* hand_kind, arcade_gl.c */
#define BLOCK 16
#define SOLID 235            /* the shadow under a hand is never darker than 217 */
#define SHADE 24             /* a block whose brightest color is below this is shadow */
#define FUZZ 1.0f            /* pixels from the outline where the fur is whole */
#define REACH 8              /* ... and where the last of it has faded out */
#define SLEEVE 64            /* below it, the second picture's alpha says cloth */

/* "h<place><kind>_..." on the cabinet, "p<kind>_..." on a controller, "g<kind>_..." raised */
int arcade_trim_like(const char* name, char out[9]) {
    int at = name[0] == 'h' ? 2 : name[0] == 'g' || name[0] == 'p' ? 1 : 0;
    if (!at || strlen(name) < 5 || strlen(name) > 8 || name[at + 1] != '_') return 0;
    if (name[at] != TIGRESS && name[at] != HYENA) return 0;
    strcpy(out, name);
    out[at] = JACKAL;
    return 1;
}

static void alpha_steps(int a0, int a1, int step[8]) {
    int i;
    step[0] = a0;
    step[1] = a1;
    for (i = 2; i < 8; i++)
        step[i] = a0 > a1 ? ((8 - i) * a0 + (i - 1) * a1) / 7 : i < 6 ? ((6 - i) * a0 + (i - 1) * a1) / 5 : i == 6 ? 0 : 255;
}
static void alpha_read(const unsigned char* block, int alpha[16]) {
    unsigned long long bits = 0;
    int i, step[8];
    alpha_steps(block[0], block[1], step);
    for (i = 0; i < 6; i++) bits |= (unsigned long long)block[2 + i] << (8 * i);
    for (i = 0; i < 16; i++) alpha[i] = step[bits >> (3 * i) & 7];
}
static void alpha_write(unsigned char* block, const int alpha[16]) {
    unsigned long long bits = 0;
    int i, k, step[8], hi = 0, lo = 255;
    for (i = 0; i < 16; i++) {
        if (alpha[i] > hi) hi = alpha[i];
        if (alpha[i] < lo) lo = alpha[i];
    }
    alpha_steps(hi, lo, step);
    for (i = 0; i < 16; i++) {
        int best = 0;
        for (k = 1; k < 8 && hi > lo; k++)
            if (abs(step[k] - alpha[i]) < abs(step[best] - alpha[i])) best = k;
        bits |= (unsigned long long)best << (3 * i);
    }
    block[0] = (unsigned char)hi;
    block[1] = (unsigned char)lo;
    for (i = 0; i < 6; i++) block[2 + i] = (unsigned char)(bits >> (8 * i));
}
static int is_shadow(const unsigned char* color) {
    int i, top = 0;
    for (i = 0; i < 2; i++) {
        int c = color[2 * i] | color[2 * i + 1] << 8, r = (c >> 11) * 255 / 31, g = (c >> 5 & 63) * 255 / 63, b = (c & 31) * 255 / 31;
        if (r > top) top = r;
        if (g > top) top = g;
        if (b > top) top = b;
    }
    return top < SHADE;
}

/* how much the outline leaves of the pixel at x, y: 255 all of it, less and less the farther outside it is */
static int leaves(const unsigned char* outline, int w, int h, int x, int y) {
    int i, k, best = REACH * REACH, x0 = x > REACH ? x - REACH : 0, y0 = y > REACH ? y - REACH : 0;
    int x1 = x + REACH < w ? x + REACH : w - 1, y1 = y + REACH < h ? y + REACH : h - 1;
    float in;
    if (outline[y * w + x] >= SOLID) return 255;
    for (k = y0; k <= y1; k++)
        for (i = x0; i <= x1; i++) {
            int apart = (i - x) * (i - x) + (k - y) * (k - y);
            if (apart < best && outline[k * w + i] >= SOLID) best = apart;
        }
    in = (REACH - __builtin_sqrtf((float)best)) / (REACH - FUZZ);
    return in >= 1 ? 255 : (int)(in * in * 255);
}

/* one block of both pictures, its first pixel at x, y of the outline */
static void trim_block(unsigned char* room, unsigned char* tube, const unsigned char* outline, int w, int h, int x, int y) {
    int i, cut = 0, left = 0, sleeve = 0, alpha[16], cloth[16];
    alpha_read(room, alpha);
    alpha_read(tube, cloth);
    for (i = 0; i < 16; i++) sleeve += cloth[i] < SLEEVE;
    if (sleeve >= 8 || is_shadow(room + 8)) return;   /* a few pixels of cloth in the fur are only flaws of the picture */
    for (i = 0; i < 16; i++) {
        int most = alpha[i] ? leaves(outline, w, h, x + i % 4, y + i / 4) : 255;
        if (most < 255) {
            alpha[i] = alpha[i] * most / 255;
            cut = 1;
        }
        left |= alpha[i];
    }
    if (!cut) return;
    if (!left) {                 /* nothing of the hand is left here: what the fur hid is the shadow */
        memset(room + 8, 0, 8);
        memset(tube + 8, 0, 8);
        for (i = 0; i < 16; i++) {
            int shade = outline[(y + i / 4) * w + x + i % 4];
            alpha[i] = shade < SOLID ? shade : 0;
        }
    }
    alpha_write(room, alpha);
}

void arcade_trim(const TrimPic* p, const TrimPic* like) {
    int w = p->w, h = p->h, dx = like->x - p->x, dy = like->y - p->y, x, y, i, alpha[16];
    unsigned char* outline = calloc(w, h);    /* the other picture's alpha, at this one's place */
    if (!outline) return;
    for (y = 0; y < like->h; y += 4)
        for (x = 0; x < like->w; x += 4) {
            alpha_read(like->data + (y / 4 * (like->w / 4) + x / 4) * BLOCK, alpha);
            for (i = 0; i < 16; i++) {
                int px = x + i % 4 + dx, py = y + i / 4 + dy;
                if (px >= 0 && px < w && py >= 0 && py < h) outline[py * w + px] = (unsigned char)alpha[i];
            }
        }
    for (y = 0; y < h; y += 4)
        for (x = 0; x < w; x += 4) {
            unsigned char* room = p->data + (y / 4 * (w / 4) + x / 4) * BLOCK;
            trim_block(room, room + w * h, outline, w, h, x, y);
        }
    free(outline);
}
