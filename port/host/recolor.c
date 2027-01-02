/* The colours of players 5 to 8 (recolor.h).
 *
 * The disc has every hero in yellow, blue, red and green, in all ten looks (a new one every ten levels). Each new colour
 * is made from one of those: teal from green, purple from blue, orange-red from red, white from yellow (pc_base_color,
 * player.c). Only the hero's colour itself is changed, picked out by its hue and strength, so skin, hair, leather, steel
 * and gold trim stay as they were painted. Nearly all the art has a palette, so this is a few hundred colours per hero.
 *
 * What a hero's own attacks show (turbo attacks, combos, magic shots, the glow of the hand, the magical shoulder pets) takes
 * the hero's colour in all eight colours, whatever it was painted in; on the disc most of it is the same for everybody.
 * What an item does keeps the disc's colours. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <dolphin/gx.h>
#include "types.h"
#include "code/mb/mb_model.h"
#include "game/pbwindow.h"
#include "code/mb/pb_model.h"
#include "host.h"
#include "recolor.h"

typedef struct Recipe {
    float h0, h1, h2, h3;      /* the old hue, full from h1 to h2, nothing beyond h0 and h3 */
    float s0, s1;              /* paler than s0 stays, stronger than s1 changes fully */
    float hue, spread;         /* the new hue; how much of the old one's variation is kept */
    float sat, power, value;   /* saturation times sat; brightness to this power, times value */
} Recipe;
static const Recipe s_recipe[NUM_COLORS - 4] = {
    {62, 78, 165, 180, .22f, .42f, 174, .25f, .92f, .80f, 1.05f},   /* teal */
    {172, 186, 262, 280, .22f, .42f, 292, .20f, .84f, .80f, .82f},  /* Tyrian purple */
    {330, 342, 370, 376, .50f, .68f, 15, .35f, 1.0f, .72f, 1.12f},  /* orange-red */
    {38, 44, 72, 84, .35f, .55f, 48, .20f, .10f, .75f, 1.08f},      /* white */
};

static float ramp(float x, float a, float b) {
    float t = (x - a) / (b - a);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return t * t * (3 - 2 * t);
}

void recolor_rgb(int colour, unsigned char* rgb) {
    const Recipe* k;
    float p[3], hi, lo, h, s, w, v;
    int i;
    if (colour < 4 || colour >= NUM_COLORS) return;
    k = &s_recipe[colour - 4];
    for (i = 0; i < 3; i++) p[i] = rgb[i] / 255.0f;
    hi = p[0] > p[1] ? p[0] : p[1];
    if (p[2] > hi) hi = p[2];
    lo = p[0] < p[1] ? p[0] : p[1];
    if (p[2] < lo) lo = p[2];
    if (hi - lo < 1e-4f) return;
    if (hi == p[0]) h = (p[1] - p[2]) / (hi - lo);
    else if (hi == p[1]) h = (p[2] - p[0]) / (hi - lo) + 2;
    else h = (p[0] - p[1]) / (hi - lo) + 4;
    h *= 60;
    if (h < 0) h += 360;
    if (k->h3 > 360 && h < 180) h += 360;
    s = (hi - lo) / hi;
    w = ramp(h, k->h0, k->h1) * (1 - ramp(h, k->h2, k->h3)) * ramp(s, k->s0, k->s1);
    if (w <= 0) return;
    h = fmodf(k->hue + (h - (k->h1 + k->h2) / 2) * k->spread + 360, 360) / 60;
    s *= k->sat;
    v = k->value * powf(hi, k->power);
    if (v > 1) v = 1;
    for (i = 0; i < 3; i++) {
        float n = fmodf((i == 0 ? 5 : i == 1 ? 3 : 1) + h, 6), m = n < 4 - n ? n : 4 - n;
        m = m < 0 ? 0 : m > 1 ? 1 : m;
        rgb[i] = (unsigned char)((p[i] + (v - v * s * m - p[i]) * w) * 255 + 0.5f);
    }
}

/* The glow of a hero's own attack: every hue goes to the hero's, white stays white, and what was near the hero's hue already
 * stays as it is. The steps between two hues (the yellow and red of a flame) become steps of strength. */
#define GLOW RECOLOR_GLOW   /* added to a colour: by this rule */
int recolor_node;
static void glow_rgb(int colour, unsigned char* rgb) {
    static const float hue[NUM_COLORS] = {52, 225, 0, 120, 174, 285, 15, 48};
    float p[3], hi, lo, h, s, d, a, w, rel, v, near = colour == 2 || colour == 6 ? 8 : 12;   /* red and orange are neighbours */
    int i;
    for (i = 0; i < 3; i++) p[i] = rgb[i] / 255.0f;
    hi = p[0] > p[1] ? p[0] : p[1];
    if (p[2] > hi) hi = p[2];
    lo = p[0] < p[1] ? p[0] : p[1];
    if (p[2] < lo) lo = p[2];
    if (hi - lo < 1e-4f) return;
    if (hi == p[0]) h = (p[1] - p[2]) / (hi - lo);
    else if (hi == p[1]) h = (p[2] - p[0]) / (hi - lo) + 2;
    else h = (p[0] - p[1]) / (hi - lo) + 4;
    s = (hi - lo) / hi;
    d = fmodf(h * 60 - hue[colour] + 900, 360) - 180;   /* how far off the hero's hue, -180 to 180 */
    a = fabsf(d);
    w = colour == 7 ? 1 : ramp(a, near / 2, near * 2.5f);   /* 0: as painted */
    if (a > near) d = (d < 0 ? -1 : 1) * (a < 90 ? near - (near - 4) * (a - near) / (90 - near) : 4);
    rel = (.30f * p[0] + .59f * p[1] + .11f * p[2]) / hi;
    v = hi * (1 - w * .3f * (1 - ramp(rel, 0, .6f)));
    {
        float strong = colour == 7 ? s * .1f : powf(s, .7f) * (1.1f - .45f * rel);
        if (strong > 1) strong = 1;
        s += (strong - s) * w * (colour == 7 ? 1 : ramp(s, .08f, .25f));
    }
    h = fmodf(hue[colour] + d + 360, 360) / 60;
    for (i = 0; i < 3; i++) {
        float n = fmodf((i == 0 ? 5 : i == 1 ? 3 : 1) + h, 6), m = n < 4 - n ? n : 4 - n;
        m = m < 0 ? 0 : m > 1 ? 1 : m;
        rgb[i] = (unsigned char)((v - v * s * m) * 255 + 0.5f);
    }
}

/* n colours in the GameCube's RGB5A3, high byte first; what does not change keeps its exact bits */
static void recolor_5a3(int colour, unsigned char* at, int n) {
    unsigned last = 0x10000, made = 0;
    for (; n > 0; n--, at += 2) {
        unsigned c = at[0] << 8 | at[1];
        if (c != last) {
            unsigned char rgb[3], old[3];
            last = made = c;
            if (c & 0x8000) {
                rgb[0] = (c >> 10 & 31) * 255 / 31; rgb[1] = (c >> 5 & 31) * 255 / 31; rgb[2] = (c & 31) * 255 / 31;
            } else {
                rgb[0] = (c >> 8 & 15) * 17; rgb[1] = (c >> 4 & 15) * 17; rgb[2] = (c & 15) * 17;
            }
            memcpy(old, rgb, 3);
            if (colour >= GLOW) glow_rgb(colour - GLOW, rgb);
            else recolor_rgb(colour, rgb);
            if (memcmp(old, rgb, 3) != 0) {
                if (c & 0x8000) made = 0x8000 | (rgb[0] * 31 + 127) / 255 << 10 | (rgb[1] * 31 + 127) / 255 << 5 | (rgb[2] * 31 + 127) / 255;
                else made = (c & 0x7000) | (rgb[0] * 15 + 127) / 255 << 8 | (rgb[1] * 15 + 127) / 255 << 4 | (rgb[2] * 15 + 127) / 255;
            }
        }
        at[0] = made >> 8;
        at[1] = made;
    }
}

/* pb_texture.c pbSetupTextures: what a texture's format holds. 0: not one of ours */
static int layout(const MBRomTexture* t, int* colours, int* palette_bytes, int* bits) {
    static const int bytes[5] = {0, 0x20, 0x40, 0x200, 0x400};
    int type = t->format >> 4;
    if (t->data == NULL || (t->flags & 0x100) || type > 4) return 0;
    *palette_bytes = bytes[type];
    *colours = type == 0 ? t->width * t->height : type < 3 ? 16 : 256;
    *bits = type == 0 ? 16 : type < 3 ? 4 : 8;
    return 1;
}

/* The magic an amulet puts on a weapon has the element's own colour, the same in all four colours of the disc: acid is
 * green, fire red, electricity blue. Its particle pictures lie in the hero's effects file (players/.../sfxgre), so they
 * are left out by name. */
static int is_element(const MODELHEADER* m, int tex) {
    static const char* const names[] = {"GREENSMOKE3", "POOLFIRE", "FBALLX", "ELEC_SPARK", "ELEC_BALLX"};
    unsigned i, k;
    for (i = 0; i < m->texdef_cnt; i++) {
        if (m->texdefs[i].Index != tex) continue;
        for (k = 0; k < sizeof names / sizeof names[0]; k++)
            if (strcmp(m->texdefs[i].Name, names[k]) == 0) return 1;
    }
    return 0;
}

/* wood, leather, skin, rock and black iron, which a hero throws or puts up: solid, and brown or nearly without colour */
static int is_material(const MBRomTexture* t, int colours, int palette_bytes, int bits) {
    const unsigned char* pixels = (const unsigned char*)t->data + palette_bytes;
    static int count[256];
    float sum[3] = {0, 0, 0}, all = 0, half = 0, hi, lo, h, s;
    int n = t->width * t->height, i;
    memset(count, 0, sizeof count);
    if (bits == 4) for (i = 0; i < n / 2; i++) count[pixels[i] >> 4]++, count[pixels[i] & 15]++;
    if (bits == 8) for (i = 0; i < n; i++) count[pixels[i]]++;
    for (i = 0; i < colours; i++) {
        const unsigned char* at = (const unsigned char*)t->data + i * 2;
        unsigned c = at[0] << 8 | at[1], alpha = c & 0x8000 ? 7 : c >> 12;
        float k = (bits == 16 ? 1 : count[i]) * (alpha / 7.0f);
        if (alpha > 0 && alpha < 7) half += bits == 16 ? 1 : count[i];
        all += k;
        sum[0] += k * (c & 0x8000 ? (c >> 10 & 31) / 31.0f : (c >> 8 & 15) / 15.0f);
        sum[1] += k * (c & 0x8000 ? (c >> 5 & 31) / 31.0f : (c >> 4 & 15) / 15.0f);
        sum[2] += k * (c & 0x8000 ? (c & 31) / 31.0f : (c & 15) / 15.0f);
    }
    if (all <= 0 || half > .05f * n) return 0;
    for (i = 0; i < 3; i++) sum[i] /= all;
    hi = sum[0] > sum[1] ? sum[0] : sum[1];
    if (sum[2] > hi) hi = sum[2];
    lo = sum[0] < sum[1] ? sum[0] : sum[1];
    if (sum[2] < lo) lo = sum[2];
    s = hi > 0 ? (hi - lo) / hi : 0;
    if (s < .3f && hi < .2f) return 1;
    if (hi != sum[0] || sum[1] < sum[2] || hi > (s < .6f ? .85f : .6f) || s > .95f) return 0;
    h = 60 * (sum[1] - sum[2]) / (hi - lo);
    return h >= 12 && h < (s < .5f ? 58 : 47);
}

/* Pictures everybody shares (they lie in the file WEAPONS) that a hero's own model or effects show: they cannot be changed
 * in place, so recolor_hero_bind draws a copy in the hero's colour */
static struct Shared {
    const MODELHEADER* m;
    int model, colour, count;
    unsigned char glow[256 / 8];
} s_shared[2 * MAX_PLAYERS + 2];
static int s_next;

void recolor_glow(int model, int colour) {
    const MODELHEADER* m = pbg->model_p->info[model].header;
    struct Shared* k = NULL;
    unsigned i;
    int n;
    for (n = 0; n < (int)(sizeof s_shared / sizeof s_shared[0]) && k == NULL; n++)
        if (s_shared[n].m != NULL && s_shared[n].model == model) k = &s_shared[n];
    if (k == NULL) {
        k = &s_shared[s_next];
        s_next = (s_next + 1) % (int)(sizeof s_shared / sizeof s_shared[0]);
    }
    memset(k, 0, sizeof *k);
    if (colour < 0 || colour >= NUM_COLORS || pbg->model_p->info[model].unready != 0) return;
    k->m = m;
    k->model = model;
    k->colour = colour;
    k->count = m->romtex_cnt;
    for (i = 0; i < m->texdef_cnt; i++) {
        const char* name = m->texdefs[i].Name;
        int tex = m->texdefs[i].Index;
        if (tex < 0 || tex >= 256 || tex >= (int)m->romtex_cnt || !(m->romtexs[tex].flags & 0x100)) continue;
        if (strncmp(name, "PIXIE_", 6) == 0 || strncmp(name, "WIZ_HEAD_", 9) == 0 || (strlen(name) > 3 && strncmp(name + 3, "_HANDGLOW", 9) == 0))
            k->glow[tex / 8] |= 1 << (tex & 7);
    }
}

/* the hero's effects file: its own attacks, but also the magic of the amulets (WEAP_) */
void recolor_effects(int model, int colour) {
    enum { MAGIC, PET, THROWN, KEEP };
    static unsigned char kind[1024];
    MODELHEADER* m = pbg->model_p->info[model].header;
    int i, k, colours, palette_bytes, bits;
    recolor_glow(model, colour);
    if (colour < 0 || colour >= NUM_COLORS || pbg->model_p->info[model].unready != 0) return;
    memset(kind, MAGIC, sizeof kind);
    for (i = 0; i < (int)m->objdef_cnt; i++) {
        const char* n = m->objdefs[i].name;
        const ROMOBJECT* o;
        int is = MAGIC;
        if (strncmp(n, "WEAP_", 5) == 0 || strncmp(n, "ARC_TA3_BOW", 11) == 0) is = KEEP;   /* (the Archer's wooden ballista) */
        /* the shoulder pets that are animals (falcon, eagle, bats and so on: FLCN_RDY2F02, KNI_00F01). The dragonflies,
           dragons and fairies are magical ones */
        else if (strncmp(n, "FEAGL_", 6) == 0 || strncmp(n, "FLCN_", 5) == 0 || (n[3] == '_' && n[4] == '0' && n[5] >= '0' && n[5] <= '9' && n[6] == 'F')) is = KEEP;
        else if (strncmp(n, "FAMILIAR", 8) == 0 || strncmp(n, "FDRGN_", 6) == 0) is = PET;
        else if (strncmp(n + 3, "_THROW", 6) == 0) is = THROWN;
        if (is == MAGIC || m->objdefs[i].index < 0 || m->objdefs[i].index >= (int)m->romobj_cnt) continue;
        o = &m->romobjs[m->objdefs[i].index];
        for (k = 0; k < o->SubObjCnt; k++) {
            int tex = k == 0 ? o->SubObj0_TexIdx : o->SubObjPtr[k - 1].TexIdx;
            if (tex < (int)sizeof kind && kind[tex] < is) kind[tex] = is;
        }
    }
    for (i = 0; i < (int)m->romtex_cnt && i < (int)sizeof kind; i++) {
        MBRomTexture* t = &m->romtexs[i];
        if (t->index != i || kind[i] == KEEP || !layout(t, &colours, &palette_bytes, &bits) || is_element(m, i)) continue;
        if (kind[i] == THROWN) recolor_5a3(colour, (unsigned char*)t->data, colours);
        else if (kind[i] == PET || !is_material(t, colours, palette_bytes, bits)) recolor_5a3(colour + GLOW, (unsigned char*)t->data, colours);
    }
}

void recolor_model(int model, int colour) {
    MODELHEADER* m = pbg->model_p->info[model].header;
    int i, colours, palette_bytes, bits;
    if (colour < 4 || colour >= NUM_COLORS || pbg->model_p->info[model].unready != 0) return;
    for (i = 0; i < (int)m->romtex_cnt; i++) {
        MBRomTexture* t = &m->romtexs[i];
        if (t->index == i && layout(t, &colours, &palette_bytes, &bits)) recolor_5a3(colour, (unsigned char*)t->data, colours);
    }   /* (another index: it shares the data of an earlier one) */
}

/* ---- copies of shared 2D art ---- */
#define COPIES 48
#define CHECK 512
typedef struct Copy {
    const void* from;
    int colour, w, h, format, size, check;
    unsigned used;
    unsigned char* data;       /* the copy, then the first `check` bytes of the original: another file may load there */
    GXTexObj tex;
    GXTlutObj tlut;
} Copy;
static Copy s_copy[COPIES];
static unsigned s_clock;

int recolor_bind(int texidx, int colour, int stage) {
    MODELHEADER* m = pbg->model_p->info[texidx >> 16].header;
    const MBRomTexture* t = &m->romtexs[texidx & 0xFFFF];
    int i, colours, palette_bytes, bits;
    Copy* c = NULL;
    if ((colour < 4 || colour >= NUM_COLORS) && (colour < GLOW || colour >= GLOW + NUM_COLORS)) return 0;
    if (!layout(t, &colours, &palette_bytes, &bits)) return 0;
    for (i = 0; i < COPIES && c == NULL; i++)
        if (s_copy[i].data != NULL && s_copy[i].from == t->data && s_copy[i].colour == colour) c = &s_copy[i];
    if (c == NULL || c->w != t->width || c->h != t->height || c->format != t->format || memcmp(c->data + c->size, t->data, c->check) != 0) {
        if (c == NULL) {
            c = &s_copy[0];
            for (i = 1; i < COPIES; i++)
                if (s_copy[i].used < c->used) c = &s_copy[i];
        }
        host_free(c->data);
        c->from = t->data;
        c->colour = colour;
        c->w = t->width;
        c->h = t->height;
        c->format = t->format;
        c->size = palette_bytes + c->w * c->h * bits / 8;
        c->check = c->size < CHECK ? c->size : CHECK;
        c->data = (unsigned char*)host_alloc(c->size + c->check);   /* the texture objects point at it */
        if (c->data == NULL) return 0;
        memcpy(c->data, t->data, c->size);
        memcpy(c->data + c->size, t->data, c->check);
        recolor_5a3(colour, c->data, colours);
        if (palette_bytes) {
            int name = 960 + (int)(c - s_copy);   /* the game uses the first hundred or so */
            GXInitTlutObj(&c->tlut, c->data, GX_TL_RGB5A3, colours);
            GXInitTexObjCI(&c->tex, c->data + palette_bytes, c->w, c->h, bits == 4 ? GX_TF_C4 : GX_TF_C8, GX_REPEAT, GX_REPEAT, 0, name);
        } else {
            GXInitTexObj(&c->tex, c->data, c->w, c->h, GX_TF_RGB5A3, GX_REPEAT, GX_REPEAT, 0);
        }
    }
    c->used = ++s_clock;
    if (palette_bytes) GXLoadTlut(&c->tlut, 960 + (int)(c - s_copy));
    GXLoadTexObj(&c->tex, (GXTexMapID)stage);
    return 1;
}

int recolor_hero_bind(int texidx, int stage) {
    int model = texidx >> 16, tex = texidx & 0xFFFF, i;
    if (tex >= 256) return 0;
    for (i = 0; i < (int)(sizeof s_shared / sizeof s_shared[0]); i++) {
        const struct Shared* k = &s_shared[i];
        if (k->m == NULL || k->model != model) continue;
        if (!(k->glow[tex / 8] >> (tex & 7) & 1) || k->m != pbg->model_p->info[model].header || k->count != (int)k->m->romtex_cnt) return 0;
        return recolor_bind(texidx, k->colour + GLOW, stage);
    }
    return 0;
}
