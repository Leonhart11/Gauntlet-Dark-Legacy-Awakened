/* The rune stones and the scroll of a random level (trialshow.h). Sizes are the 512 x 384 screen's. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/btext.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_model.h"
#include "gfx.h"
#include "items_pc.h"
#include "trials.h"
#include "trialshow.h"
#include "trialart.h"
#include "modpaint.h"
#include "worldart.h"
#include "chat.h"
#include <stdio.h>
#include <string.h>

#define FONT 6
#define INK 0x461606
#define RED 0x961810
#define FLASH 0.5f                   /* seconds a stone is larger after it was lit */

static int s_made, s_row;            /* pictures done, and rows of the next one */
static int s_lit = -1;
static f32 s_flash;

static unsigned char s_mod_made[MODART_ALL], s_mod_px[MODART_SIZE * MODART_SIZE * 4];
static int s_mod, s_mod_row;         /* the modifier's symbol being painted, and its next row */
static void mod_rows(int mod, int rows) {
    if (mod != s_mod) s_mod_row = 0;
    s_mod = mod;
    if (rows > MODART_SIZE - s_mod_row) rows = MODART_SIZE - s_mod_row;
    modart_rows(mod, s_mod_row, s_mod_row + rows, s_mod_px);
    if ((s_mod_row += rows) < MODART_SIZE) return;
    gfx_icon_picture_size(ICON_MODS + mod, MODART_SIZE, MODART_SIZE, s_mod_px);
    s_mod_made[mod] = 1;
    s_mod_row = 0;
}
static void mods_make(void) {        /* a few rows each frame, before they are needed */
    int i;
    for (i = 0; i < MODART_ALL && s_mod_made[i]; i++) {}
    if (i < MODART_ALL) mod_rows(i, 8);
}
void trialshow_make(void) {
    static unsigned char px[ART_SIZE * ART_SIZE * 4];
    if (s_made >= ARTS) {
        mods_make();
        return;
    }
    art_rows(s_made, s_row, s_row + 16, px);   /* a millisecond's work */
    if ((s_row += 16) < ART_SIZE) return;
    gfx_icon_picture_size(ICON_TRIALS + s_made, ART_SIZE, ART_SIZE, px);
    s_made++;
    s_row = 0;
}
void trialshow_begin(void) {
    s_lit = -1;
    s_flash = 0;
}

static void picture(int which, f32 cx, f32 cy, f32 size, f32 seen) {   /* its middle; seen: 0 to 1 */
    s32 w = (s32)(size + 0.5f);
    MBBlit* b;
    if (which >= s_made || w < 1 || seen <= 0 || NumTempBlits > 0x240 - 80) return;   /* mb_blit.c MAX_TEMP_BLITS: the game stops when they run out */
    b = MBNewTempBlit((s32)MBOX_FindTexture("KEY_ICON", 0), (s32)floorf(cx - size / 2 + 0.5f), (s32)floorf(cy - size / 2 + 0.5f), w, w);
    b->prompt_player = ICON_BASE + ICON_TRIALS + which;
    MBBlitSetColor(b, 0xFFFFFF);
    MBBlitSetAlpha(b, (u32)(255 - 255 * art_unit(seen)));
}
/* the row, its middle at y; gather 0 to 1: how far they have flown to (tx, ty) */
static void stones(int lit, f32 y, f32 size, f32 gather, f32 tx, f32 ty) {
    f32 step = size + 2, left = 256 - step * (TRIAL_STONES - 1) / 2;
    int i, pass;
    for (pass = 0; pass < 2; pass++)   /* the lit ones' glow lies over the dark ones */
        for (i = 0; i < TRIAL_STONES; i++) {
            int on = i < lit;
            f32 x = left + i * step, at = y, k = size * ART_ROOM, seen = 1;
            if (on != pass) continue;
            if (on && i == lit - 1 && s_flash > 0) k *= 1 + 0.5f * s_flash / FLASH;
            if (gather > 0) {
                f32 g = art_unit(gather * 1.5f - 0.05f * i);   /* one after the other */
                g = g * g;
                x += (tx - x) * g;
                at += (ty - at) * g;
                k *= 1 - 0.4f * g;
                seen = on ? (g >= 1 ? 0 : 1) : 1 - art_unit(gather * 3);   /* the dark ones only fade */
            }
            picture((on ? ART_LIT : 0) + i % ART_SIGNS, x, at, k, seen);
        }
}
void trialshow_stones(int lit) {
    if (s_lit >= 0 && lit > s_lit) s_flash = FLASH;
    s_lit = lit;
    stones(lit, 12, 16, 0, 0, 0);
    s_flash = s_flash > SPF ? s_flash - SPF : 0;
}

_Static_assert(SPRITES - SPRITE_WORLD == WORLDARTS, "every picture of worldart.h has its place");
_Static_assert(MODARTS == TRIALS && ICON_MODS + MODART_ALL == ICON_SPRITES && ICON_SPRITES + SPRITES == ICON_ACHIEVE, "every modifier has a symbol");
void trialshow_mod(int mod, float cx, float cy, float size, float seen) {
    s32 w = (s32)(size + 0.5f);
    MBBlit* b;
    if (mod < 0 || mod >= MODART_ALL || seen <= 0 || NumTempBlits > 0x240 - 80) return;
    if (!s_mod_made[mod]) mod_rows(mod, MODART_SIZE);   /* wanted before its turn: ten milliseconds */
    b = MBNewTempBlit((s32)MBOX_FindTexture("KEY_ICON", 0), (s32)floorf(cx - size / 2 + 0.5f), (s32)floorf(cy - size / 2 + 0.5f), w, w);
    b->prompt_player = ICON_BASE + ICON_MODS + mod;
    MBBlitSetColor(b, 0xFFFFFF);
    MBBlitSetAlpha(b, (u32)(255 - 255 * art_unit(seen)));
}
/* a crown and the digits */
static float sp_over(ModPx* p, float d, float r, float g, float b) {   /* paints where d is below 0 */
    float k = ma_unit(0.5f - d);
    p->c[0] += (r - p->c[0]) * k, p->c[1] += (g - p->c[1]) * k, p->c[2] += (b - p->c[2]) * k;
    p->a += (1 - p->a) * k;
    return k;
}
static void sprite_px(int which, float x, float y, ModPx* p) {
    if (which == SPRITE_CROWN) {
        int k;
        ma_crown_at(p, x, y, 50, 47, 1.68f);   /* the one of the symbols and medals */
        for (k = 0; k < 3; k++) p->c[k] /= 255 * ma_max(p->a, 0.004f);
    } else if (which == SPRITE_PLUS) {
        float d = ma_min(ma_line(x, y, 34, 52, 66, 52, 13), ma_line(x, y, 50, 36, 50, 68, 13));
        sp_over(p, d - 7, 0.05f, 0.03f, 0.02f);
        sp_over(p, d, 1.0f, 0.95f, 0.80f);
    } else {   /* seven strokes: top, right above and below, bottom, left below and above, middle */
        static const float stroke[7][4] = {{34, 14, 66, 14}, {66, 14, 66, 50}, {66, 50, 66, 86}, {34, 86, 66, 86}, {34, 50, 34, 86}, {34, 14, 34, 50}, {34, 50, 66, 50}};
        static const unsigned char parts[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
        float d = 1000;
        int k;
        for (k = 0; k < 7; k++)
            if (parts[which - SPRITE_DIGIT] >> k & 1) d = ma_min(d, ma_line(x, y, stroke[k][0], stroke[k][1], stroke[k][2], stroke[k][3], 13));
        sp_over(p, d - 7, 0.05f, 0.03f, 0.02f);
        sp_over(p, d, 1.0f, 0.95f, 0.80f);
    }
}
static void sprite_make(int which) {
    static unsigned char made[SPRITE_WORLD], px[MODART_SIZE * MODART_SIZE * 4];
    if (!made[which]) {
        int x, y, c;
        for (y = 0; y < MODART_SIZE; y++)
            for (x = 0; x < MODART_SIZE; x++) {
                ModPx p = {{0, 0, 0}, 0};
                unsigned char* to = px + 4 * (y * MODART_SIZE + x);
                sprite_px(which, (x + 0.5f) * 100 / MODART_SIZE, (y + 0.5f) * 100 / MODART_SIZE, &p);
                for (c = 0; c < 3; c++) to[c] = (unsigned char)(255 * art_unit(p.c[c]) + 0.5f);
                to[3] = (unsigned char)(255 * art_unit(p.a) + 0.5f);
            }
        gfx_icon_picture_size(ICON_SPRITES + which, MODART_SIZE, MODART_SIZE, px);
        made[which] = 1;
    }
}
void trialshow_world_make(int first, int n) {
    static unsigned char made[WORLDARTS], px[WORLDART_SIZE * WORLDART_SIZE * 4];
    int i;
    for (i = first; i < first + n; i++)
        if (!made[i]) {
            worldart(i, px);
            gfx_icon_picture_size(ICON_SPRITES + SPRITE_WORLD + i, WORLDART_SIZE, WORLDART_SIZE, px);
            made[i] = 1;
            return;
        }
}
void trialshow_window(int which, float x, float y, float high) {
    if (which < 0 || which >= SPRITE_WORLD) return;
    sprite_make(which);
    gfx_picture(ICON_SPRITES + which, x, y, high);
}
void trialshow_sprite(int which, float cx, float cy, float size, float seen) {
    s32 w = (s32)(size + 0.5f);
    MBBlit* b;
    if (which < 0 || which >= SPRITE_WORLD || w < 1 || seen <= 0 || NumTempBlits > 0x240 - 120) return;
    sprite_make(which);
    b = MBNewTempBlit((s32)MBOX_FindTexture("KEY_ICON", 0), (s32)floorf(cx - size / 2 + 0.5f), (s32)floorf(cy - size / 2 + 0.5f), w, w);
    b->prompt_player = ICON_BASE + ICON_SPRITES + which;
    MBBlitSetColor(b, 0xFFFFFF);
    MBBlitSetAlpha(b, (u32)(255 - 255 * art_unit(seen)));
}
void trialshow_mods(TrialMods mods, int counts, int secs, int adds, int seals) {   /* the stones end at 351 with their glow; the frame rate is in the corner */
    const f32 size = 16, step = 17, first = 364;
    const f32 digit = 11, wide = 5.5f;   /* a digit's picture has room on both sides */
    char sum[8];
    f32 seen, x = first, more;
    int i, k, n = 0;
    snprintf(sum, sizeof sum, "%d", seals);
    more = adds >= 0 && (mods >> adds & 1) && seals > 0 ? wide * (1 + strlen(sum)) + 2 : 0;
    for (i = 0; i < MODARTS; i++) n += (int)(mods >> i & 1);
    seen = 0.85f * (1 - chat_over(first - size / 2, 12 - size / 2, first + (n - 1) * step + more + size / 2, 12 + size / 2));   /* the chat was moved there */
    for (i = 0; i < MODARTS; i++)
        if (mods >> i & 1) {
            trialshow_mod(i, x, 12, size, seen);
            if (i == counts && secs > 0) trialshow_sprite(SPRITE_DIGIT + secs % 10, x + 6, 17, 9, seen);   /* at its lower corner: the symbol stays whole */
            if (i == adds && more > 0) {
                trialshow_sprite(SPRITE_PLUS, x + size / 2 + 3, 12, digit, seen);
                for (k = 0; sum[k]; k++) trialshow_sprite(SPRITE_DIGIT + sum[k] - '0', x + size / 2 + 3 + wide * (k + 1), 12, digit, seen);
                x += more;
            }
            x += step;
        }
}

static f32 ease(f32 t) {
    t = art_unit(t);
    return t * t * (3 - 2 * t);
}
static void words(s32 x, s32 y, f32 scale, u32 rgb, f32 seen, const char* t) {
    MBTextMsg* m;
    if (seen <= 0) return;
    m = DrawTextScaled(x, y, FONT, rgb, scale, (char*)t);
    if (m != NULL) MBFontMsgSetAlpha(m, 255 - (s32)(255 * art_unit(seen)));
}
/* under the scroll of the end, as wide as it takes: the tokens it brought */
void trialshow_tokens(float at, TrialMods mods, int heroes) {
    f32 full = 176 + (heroes > 1 ? (heroes - 1) * (heroes > 4 ? 12 : 16) : 0), seen = art_unit((at - 2.3f) / 0.3f);
    int i, k, n = 0;
    s32 y = (s32)(22 + full) + 4;
    for (i = 0; i < MODARTS; i++) n += (int)(mods >> i & 1);
    if (n == 0 || seen <= 0) return;
    for (i = k = 0; i < MODARTS; i++)
        if (mods >> i & 1) trialshow_mod(i, 256 + 34 * (k++ - 0.5f * (n - 1)), (f32)(y + 16), 30, seen);
    words(-256, y + 34, 0.42f, 0xF0E2BE, seen, n == 1 ? "Modifier token earned" : "Modifier tokens earned");
}
void trialshow_end(float at, int lit, int seals, const char have[][32], int heroes) {
    const f32 seal_y = 108, line = heroes > 4 ? 12 : 16, small = heroes > 4 ? 0.36f : heroes > 1 ? 0.42f : 0.5f;
    f32 full = 176 + (heroes > 1 ? (heroes - 1) * line : 0), open = ease((at - 1.3f) / 0.5f), seen = art_unit((at - 1.7f) / 0.3f), pop = art_unit((at - 1.6f) / 0.25f);
    f32 count = art_unit((at - 1.9f) / 0.6f), num, total;
    char text[16], last[16];
    int i;
    s_flash = 0;
    if (open > 0) {   /* it unrolls from its middle */
        s32 h = (s32)(full * open + 0.5f);
        MBBlit* b;
        if (h < 8) h = 8;
        b = MBNewTempBlit((s32)MBOX_FindTexture("SCROLL_A", 0), 131, (s32)(22 + (full - h) / 2), 250, h);
        b->prompt_player = PC_BLIT_UNDER_TEXT;
    }
    if (lit >= 0 && at < 1.9f) {
        f32 down = ease(at / 0.6f);
        stones(lit, 12 + (100 - 12) * down, 16 + 10 * down, (at - 1.0f) / 0.8f, 222, seal_y);
    }
    snprintf(last, sizeof last, "%d", seals);
    snprintf(text, sizeof text, "%d", (int)(seals * count + 0.5f));   /* it counts up */
    num = (f32)FontStringWidth(last, FONT, 1.2f);
    total = 48 + 10 + num;   /* the seal and the number, in the middle together */
    picture(ART_SEAL, 256 - total / 2 + 24, seal_y, 48 * (1.5f - 0.5f * pop), pop);
    if (seen <= 0) return;
    words(-256, 53, 0.76f, INK, seen, "Level Complete");
    words((s32)(256 - total / 2 + 58), 90, 1.2f, RED, seen, text);
    words(-256, 137, 0.6f, INK, seen, seals == 1 ? SEALS_ONE : SEALS_NAME);
    for (i = 0; i < heroes; i++) words(-256, 158 + (s32)(i * line), small, 0x5C2A0C, seen * art_unit((at - 2.3f) / 0.3f), have[i]);
}
