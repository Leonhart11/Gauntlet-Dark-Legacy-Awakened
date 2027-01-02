/* The symbols for a player's system and input device (badges.h). They are drawn here, in the style of the button pictures
 * (pale, bevelled, engraved signs, but no dark edge): a waving window of four colored panes for Windows, a handheld for the Steam Deck, a penguin
 * for other Linux PCs, the looped square of its keyboards for a Mac; a mouse for keyboard and mouse, and a controller. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_model.h"
#include "game/mbobject.h"
#include "badges.h"
#include "cols.h"
#include "items_pc.h"
#include "net_game.h"
#include "online.h"
#include "prestige.h"
#include "code/game/gamemain.h"
#include "code/game/player.h"
#include "game/gamemode.h"
#include <math.h>

extern s32 full_screen_inventory_up;   /* message.c */
extern s32 PlayerWindowsHidden;        /* player.c */
extern u16 box_lx[];
s32 pc_cutscene(void);                 /* bosscam.c */

enum { B_WINDOWS, B_DECK, B_LINUX, B_MAC, B_KEYS, B_PAD, BADGES };   /* their pictures: ICON_BADGE and on */

/* ---- the pictures ---- (128 x 128, y downwards; distances are negative inside) */
static f32 low(f32 a, f32 b) { return a < b ? a : b; }
static f32 high(f32 a, f32 b) { return a > b ? a : b; }
static f32 unit(f32 v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static f32 len(f32 x, f32 y) { return __builtin_sqrtf(x * x + y * y); }
static f32 disc(f32 x, f32 y, f32 cx, f32 cy, f32 r) { return len(x - cx, y - cy) - r; }
static f32 box(f32 x, f32 y, f32 x0, f32 y0, f32 x1, f32 y1, f32 r) {   /* rounded by r */
    f32 dx = fabsf(x - (x0 + x1) / 2) - (x1 - x0) / 2 + r, dy = fabsf(y - (y0 + y1) / 2) - (y1 - y0) / 2 + r;
    return len(high(dx, 0), high(dy, 0)) + low(high(dx, dy), 0) - r;
}
static f32 line(f32 x, f32 y, f32 x0, f32 y0, f32 x1, f32 y1, f32 thick) {
    f32 ex = x1 - x0, ey = y1 - y0, t = unit(((x - x0) * ex + (y - y0) * ey) / (ex * ex + ey * ey));
    return len(x - x0 - ex * t, y - y0 - ey * t) - thick / 2;
}
/* the waving flag laid flat: where this spot of the picture is on it */
static void flat(f32* x, f32* y) {
    f32 X = 64 + (*x - 64) * 1.08f, Y = 64 + (*y - 64) * 1.08f;
    *x = X + 0.17f * (Y - 64);
    *y = Y + 7.5f * __builtin_sinf((*x - 14) * 0.062832f);
}
/* body: the pale shape; cut: what is engraved in it */
static void shape(int which, f32 x, f32 y, f32* body, f32* cut) {
    f32 b = 1000, c = 1000, ax, ay;
    switch (which) {
    case B_WINDOWS:   /* four panes, waving (pane_color has their colors) */
        flat(&x, &y);
        b = 0.86f * high(box(x, y, 15, 20, 111, 108, 3), high(4.2f - fabsf(x - 63), 4.2f - fabsf(y - 64)));
        break;
    case B_DECK:
        b = box(x, y, 6, 32, 122, 96, 22);
        c = box(x, y, 38, 42, 90, 86, 3);
        c = low(c, low(disc(x, y, 23, 52, 8), disc(x, y, 105, 52, 8)));
        c = low(c, low(disc(x, y, 23, 76, 5), disc(x, y, 105, 76, 5)));
        break;
    case B_MAC:
        ax = fabsf(x - 64);
        ay = fabsf(y - 64);
        b = low(line(ax, ay, 14, 0, 14, 28, 11), line(ax, ay, 0, 14, 28, 14, 11));
        if (ax > 28 || ay > 28) b = low(b, fabsf(disc(ax, ay, 28, 28, 14)) - 5.5f);
        break;
    case B_KEYS:   /* a mouse: a keyboard is too fine at this size */
        ax = fabsf(x - 64);
        b = box(x, y, 31, 14, 97, 114, 33);
        c = line(x, y, 64, 34, 64, 50, 11);                          /* the wheel, and the lines between the buttons */
        c = low(c, high(fabsf(y - 62) - 3, ax - 34));
        c = low(c, high(ax - 3, high(y - 62, 14 - y)));
        break;
    case B_PAD:
        x = 64 + (x - 64) * 1.06f;
        ax = fabsf(x - 64);
        b = low(box(ax, y, -40, 34, 40, 74, 18), line(ax, y, 40, 54, 48, 88, 27));
        c = low(box(x, y, 24, 50, 48, 58, 1), box(x, y, 32, 42, 40, 66, 1));
        c = low(c, low(disc(x, y, 84, 60, 5.5f), disc(x, y, 97, 48, 5.5f)));
        break;
    }
    *body = b;
    *cut = c;
}
/* the flag's muted red, green, blue and yellow; pale: how light the stone would be there */
static f32 pane_color(f32 x, f32 y, int k, f32 pale) {
    static const f32 rgb[4][3] = {{0.93f, 0.33f, 0.16f}, {0.50f, 0.78f, 0.18f}, {0.22f, 0.55f, 0.93f}, {0.99f, 0.78f, 0.16f}};
    const f32* c;
    f32 gray;
    flat(&x, &y);
    c = rgb[(x > 63) + 2 * (y > 64)];
    gray = (c[0] + c[1] + c[2]) / 3;
    return (gray + (c[k] - gray) * 0.62f) * (0.45f + 0.72f * (pale - 0.4f)) + 0.05f;
}
/* the penguin, in parts from back to front: body, belly, eyes, pupils, beak, feet */
enum { PARTS = 6 };
static f32 oval(f32 x, f32 y, f32 cx, f32 cy, f32 a, f32 b) {
    f32 X = (x - cx) / a, Y = (y - cy) / b, q = len(X, Y);
    return q < 0.01f ? -low(a, b) : q * (q - 1) / len(X / a, Y / b);
}
static void penguin_parts(f32 x, f32 y, f32* d) {
    f32 a = fabsf(x - 64);
    d[0] = low(low(oval(a, y, 0, 82, 38, 38), oval(a, y, 0, 36, 25, 28)), low(oval(a, y, 0, 58, 29, 34), line(a, y, 30, 64, 46, 90, 13)));
    d[1] = oval(a, y, 0, 86, 26, 30);
    d[2] = oval(a, y, 10, 32, 8.5f, 11);
    d[3] = oval(a, y, 8, 34, 4, 5.5f);
    d[4] = oval(a, y, 0, 49, 14, 8);
    d[5] = oval(a, y, 24, 115, 21, 9);
}
static void paint_penguin(unsigned char* px) {
    static const f32 rgb[PARTS][3] = {{0.20f, 0.21f, 0.23f}, {0.84f, 0.82f, 0.78f}, {0.84f, 0.82f, 0.78f},
                                      {0.06f, 0.06f, 0.06f}, {0.82f, 0.58f, 0.22f}, {0.82f, 0.58f, 0.22f}};
    int x, y, k, i;
    for (y = 0; y < ICON_SIZE; y++)
        for (x = 0; x < ICON_SIZE; x++) {
            f32 d[PARTS], d2[PARTS], c[3] = {0, 0, 0}, X = x + 0.5f, Y = y + 0.5f, whole = 1000;
            unsigned char* o = px + (y * ICON_SIZE + x) * 4;
            penguin_parts(X, Y, d);
            penguin_parts(X - 4, Y - 4, d2);
            for (i = 0; i < PARTS; i++) {
                f32 lit = 0.86f + 0.2f * (1 - Y / ICON_SIZE) + 0.2f * unit((d2[i] - d[i]) / 4) * unit(1 + d[i] / 8);
                whole = low(whole, d[i]);
                for (k = 0; k < 3; k++) c[k] += (unit(rgb[i][k] * lit) - c[k]) * (i == 0 ? 1 : unit(0.5f - d[i]));
            }
            for (k = 0; k < 3; k++) o[k] = (unsigned char)(255 * unit(c[k]));
            o[3] = (unsigned char)(255 * unit(0.5f - whole));
        }
}
static void paint(int which, unsigned char* px) {
    int x, y, k;
    if (which == B_LINUX) {
        paint_penguin(px);
        return;
    }
    for (y = 0; y < ICON_SIZE; y++)
        for (x = 0; x < ICON_SIZE; x++) {
            f32 b, c, b2, c2, pale, in, X = x + 0.5f, Y = y + 0.5f, up = 1 - Y / ICON_SIZE;
            unsigned char* o = px + (y * ICON_SIZE + x) * 4;
            shape(which, X, Y, &b, &c);
            shape(which, X - 4, Y - 4, &b2, &c2);
            in = unit(0.5f + c);                                 /* the pale face; what is engraved is dark */
            pale = 0.56f + 0.26f * up + 0.16f * unit((b2 - b) / 4) * unit(1 + b / 8);   /* lit from the top left */
            for (k = 0; k < 3; k++)
                o[k] = (unsigned char)(255 * unit(0.05f + in * ((which == B_WINDOWS ? pane_color(X, Y, k, pale) : pale - 0.02f * k) - 0.05f)));
            o[3] = (unsigned char)(255 * unit(0.5f - b));        /* no dark edge around it */
        }
}

/* ---- on the screen ---- */
static MBBlit* picture(int which, f32 x, f32 y, f32 size, f32 alpha) {
    static unsigned char made[BADGES];
    s32 px = (s32)(size + 0.5f);
    MBBlit* b;
    if (!made[which]) {
        static unsigned char rgba[ICON_SIZE * ICON_SIZE * 4];
        paint(which, rgba);
        gfx_icon_picture(ICON_BADGE + which, rgba);
        made[which] = 1;
    }
    b = MBNewTempBlit((s32)MBOX_FindTexture("KEY_ICON", 0), (s32)(x + 0.5f), (s32)(y + 0.5f), px, px);
    b->prompt_player = ICON_BASE + ICON_BADGE + which;
    MBBlitSetZ(b, 64000.0f);          /* before the status panel, as its keys and potions */
    MBBlitSetColor(b, 0xFFFFFF);
    MBBlitSetAlpha(b, (u32)(255 - 255 * unit(alpha)));
    return b;
}

int badges_width(float size) { return (int)(size * 2 + 1.5f); }

void badges_draw(int slot, float x, float y, float size, float alpha) {
    int gear = online_gear(slot), system = gear >> 2, input = gear & 3;
    if (alpha <= 0.02f) return;
    if (system >= GEAR_WINDOWS && system <= GEAR_MAC) picture(B_WINDOWS + system - GEAR_WINDOWS, x, y, size, alpha);
    if (input == GEAR_KEYS || input == GEAR_PAD) picture(input == GEAR_KEYS ? B_KEYS : B_PAD, x + size + 1, y, size, alpha);
}

/* Below gold and health: the system at the panel's left side, the device at its right side, and the stars of the character's
 * prestige in the middle, where the panel's frame is open (all in one row was too wide with five stars). Nothing
 * else ever stands there: the coin ends at line 373, the numbers at 375. */
typedef struct { f32 y, size, wide; } PanelSpot;   /* wide: the part of the picture's width that is seen */
static void panel_picture(int which, const PanelSpot* at, f32 left) {
    MBBlit* b = picture(which, 0, 0, 16, 0.9f);
    f32 kx = b->width / 16.0f, ky = b->height / 16.0f;   /* blits count in parts of a unit; whole units would be up to half a one off */
    b->x = (s16)((left - at->size * (1 - at->wide) / 2) * kx + 0.5f);
    b->y = (s16)(at->y * ky + 0.5f);
    b->width = (u16)(at->size * kx + 0.5f);
    b->height = (u16)(at->size * ky + 0.5f);
}
static void side_picture(int which, const PanelSpot* spots, f32 mid) { panel_picture(which, &spots[which], mid - spots[which].size * spots[which].wide / 2); }
#define STAR 8.5f
void badges_panels(void) {
    static const PanelSpot spots[BADGES] = {{374.8f, 9, 0.80f}, {374.3f, 10, 0.91f}, {374.8f, 9, 0.82f}, {374.8f, 9, 0.74f}, {374.8f, 9, 0.52f}, {374.3f, 10, 0.91f}};
    int i, compact = pc_cols_compact();
    PC_COLS(compact ? PC_COLS_COMPACT : PC_COLS_PANEL);
    if (!(game_mode & MODE_GROUP_GAME) || PlayerWindowsHidden != 0 || full_screen_inventory_up || pc_cutscene()) return;
    for (i = 0; i < ONLINE_PLAYERS; i++) {
        int gear, system, input;
        const f32 wide = compact ? PC_PANEL_W : 128, side = compact ? 12.5f : 14;   /* the middle of a symbol, from the panel's edge */
        const Player* p = &players[i];
        int stars = (active_players & (1 << i)) && p->state != 0 && p->display_mode != 0 && !(p->character == 2 && p->hidden_code == player_sumner_desc) ? prestige_stars(i, p->character) : 0;
        gear = net_on() && online_here(i) ? online_gear(i) : 0;
        system = gear >> 2;
        input = gear & 3;
        if (stars > 0) prestige_draw(stars, box_lx[i] + wide / 2, 379.5f, STAR, 64000.0f);
        if (system >= GEAR_WINDOWS && system <= GEAR_MAC) side_picture(B_WINDOWS + system - GEAR_WINDOWS, spots, box_lx[i] + side);
        if (input == GEAR_KEYS || input == GEAR_PAD) side_picture(input == GEAR_KEYS ? B_KEYS : B_PAD, spots, box_lx[i] + wide - side);
    }
}
