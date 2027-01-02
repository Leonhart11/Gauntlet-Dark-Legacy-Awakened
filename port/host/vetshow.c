/* Coop Scaling's numbers on the screen (vetshow.h). Bare text and small pictures, faded out like the chat's lines. The pictures
 * are drawn here: an angry horned face with a small sword or heart in its corner (the enemies' damage and health) and a pile of coins, each with a
 * dark edge so that it can be seen over anything. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/boss.h"
#include "code/game/clock.h"
#include "code/game/gamemain.h"
#include "code/game/options.h"
#include "code/game/btext.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_model.h"
#include "game/gamemode.h"
#include "vetshow.h"
#include "chat.h"
#include "coop.h"
#include "gfx.h"
#include "host.h"
#include "items_pc.h"
#include "party.h"
#include "trials.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

f32 pc_plain_width(s32 font, s32 c, f32 scale);   /* mb_font.c */
extern int pc_text_plain;
extern s32 full_screen_inventory_up, messagebox_state;   /* message.c */
extern s32 PlayerWindowsHidden;                   /* player.c */
extern s32 view_mode;
s32 pc_cutscene(void);                            /* bosscam.c */

enum { V_DAMAGE, V_HEALTH, V_GOLD, PICTURES };

/* ---- the pictures ---- (128 x 128, y downwards; distances are negative inside) */
static f32 low(f32 a, f32 b) { return a < b ? a : b; }
static f32 high(f32 a, f32 b) { return a > b ? a : b; }
static f32 unit(f32 v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static f32 len(f32 x, f32 y) { return __builtin_sqrtf(x * x + y * y); }
static f32 oval(f32 x, f32 y, f32 cx, f32 cy, f32 a, f32 b) {
    f32 X = (x - cx) / a, Y = (y - cy) / b, q = len(X, Y);
    return q < 0.01f ? -low(a, b) : q * (q - 1) / len(X / a, Y / b);
}
static f32 box(f32 x, f32 y, f32 x0, f32 y0, f32 x1, f32 y1, f32 r) {   /* rounded by r */
    f32 dx = fabsf(x - (x0 + x1) / 2) - (x1 - x0) / 2 + r, dy = fabsf(y - (y0 + y1) / 2) - (y1 - y0) / 2 + r;
    return len(high(dx, 0), high(dy, 0)) + low(high(dx, dy), 0) - r;
}
static f32 heart(f32 x, f32 y) {
    f32 X = fabsf(x - 64) / 94, Y = (114 - y) / 94, m, a, b;
    if (X + Y > 1) return (len(X - 0.25f, Y - 0.75f) - 0.35355f) * 94;
    m = 0.5f * high(X + Y, 0);
    a = len(X, Y - 1);
    b = len(X - m, Y - m);
    return low(a, b) * (X > Y ? 94 : -94);
}

typedef struct { f32 d, d2, c[3]; } Part;   /* its distance here and a little to the upper left; its color */
typedef f32 (*Shape)(int part, f32 x, f32 y);

static f32 line(f32 x, f32 y, f32 x0, f32 y0, f32 x1, f32 y1, f32 thick) {
    f32 ex = x1 - x0, ey = y1 - y0, t = unit(((x - x0) * ex + (y - y0) * ey) / (ex * ex + ey * ey));
    return len(x - x0 - ex * t, y - y0 - ey * t) - thick / 2;
}
static f32 horns(int part, f32 x, f32 y) {   /* behind the face */
    f32 a = fabsf(x - 64), t = unit(((a - 27) * 17 + (y - 28) * -30) / 1189);
    return len(a - 27 - 17 * t - 5 * t * (1 - t) * 4, y - 28 + 30 * t) - 10 * (1 - t) - 1;
}
static f32 face(int part, f32 x, f32 y) {
    f32 a = fabsf(x - 64), brow = (y - 34 - (30 - a) * 0.55f) * 0.876f;   /* above the slanted line of the brows: negative */
    switch (part) {
    case 0: return oval(a, y, 0, 66, 50, 50);
    case 1: return high(oval(a, y, 22, 54, 15, 13), -brow);               /* the eyes, cut off by the brows */
    case 2: return high(oval(a, y, 17, 56, 5.5f, 6.5f), -brow);
    case 3: return line(a, y, 7, 48, 33, 33, 9.5f);                         /* the brows */
    case 4: return low(line(a, y, 0, 84, 22, 88, 17), line(a, y, 20, 88, 29, 96, 11));   /* the mouth, its corners down */
    default: return high(high(oval(a, y, 0, 86, 27, 8), 1.4f - fabsf(a - 9)), low(1.4f - fabsf(y - 86), 1000));   /* bared teeth */
    }
}
static f32 sword(int part, f32 x, f32 y) {   /* u from the grip to the tip, v across */
    f32 u = (x - y) * 0.7071f, v = (x + y - 128) * 0.7071f, w = 10 - high(u - 52, 0) * 0.55f;
    switch (part) {
    case 0: return high(high(fabsf(v) - w, u - 69), -26 - u);
    case 1: return high(high(high(fabsf(v) - w, u - 69), -26 - u), 0.5f - v);   /* the blade's side away from the light */
    case 2: return box(u, v, -58, -5, -26, 5, 3);
    case 3: return low(box(u, v, -36, -27, -25, 27, 5), oval(u, v, -62, 0, 9, 9));
    }
    return 1000;
}
static const f32 s_coin[][2] = {{64, 40}, {46, 56}, {82, 56}, {64, 64}, {30, 78}, {98, 78}, {50, 84}, {80, 84}, {64, 100}, {32, 98}, {96, 98}};
#define COINS (int)(sizeof s_coin / sizeof s_coin[0])
static f32 gold(int part, f32 x, f32 y) {   /* of each coin the edge, the face and what is stamped in it */
    const f32* c = s_coin[part / 3];
    if (part % 3 == 0) return low(low(oval(x, y, c[0], c[1], 26, 12), oval(x, y, c[0], c[1] + 11, 26, 12)), box(x, y, c[0] - 26, c[1], c[0] + 26, c[1] + 11, 0));
    if (part % 3 == 1) return oval(x, y, c[0], c[1], 26, 12);
    return fabsf(oval(x, y, c[0], c[1], 17, 7)) - 1.2f;
}
static f32 one_heart(int part, f32 x, f32 y) { return part == 0 ? heart(x, y) : oval(x + 0.55f * (y - 44), y, 40, 44, 9, 13); }

/* one thing over what is there already: `size` of the picture, its middle at (cx, cy) */
enum { S_FACE, S_SWORD, S_HEART, S_GOLD, S_HORNS };
static void paint_over(int thing, f32 cx, f32 cy, f32 size, f32 edge, unsigned char* px) {
    static const f32 skin[6][3] = {{0.42f, 0.66f, 0.20f}, {1.00f, 0.94f, 0.55f}, {0.12f, 0.02f, 0.02f}, {0.20f, 0.05f, 0.02f}, {0.17f, 0.03f, 0.03f}, {0.97f, 0.94f, 0.84f}};
    static const f32 steel[4][3] = {{0.90f, 0.94f, 1.00f}, {0.58f, 0.64f, 0.74f}, {0.45f, 0.24f, 0.12f}, {0.95f, 0.72f, 0.22f}};
    static const f32 red[2][3] = {{0.90f, 0.08f, 0.14f}, {1.00f, 0.62f, 0.58f}};
    static const f32 coin[3][3] = {{0.74f, 0.47f, 0.08f}, {1.00f, 0.80f, 0.24f}, {0.80f, 0.54f, 0.10f}};
    static const Shape shapes[] = {face, sword, one_heart, gold, horns};
    static const int parts[] = {6, 4, 2, 3 * COINS, 1};
    int x, y, k, i;
    for (y = 0; y < ICON_SIZE; y++)
        for (x = 0; x < ICON_SIZE; x++) {
            f32 X = 64 + (x + 0.5f - cx) / size, Y = 64 + (y + 0.5f - cy) / size, c[3] = {0.03f, 0.02f, 0.02f}, whole = 1000, a, under, out;
            unsigned char* o = px + (y * ICON_SIZE + x) * 4;
            for (i = 0; i < parts[thing]; i++) {
                f32 d = shapes[thing](i, X, Y), d2 = shapes[thing](i, X - 5, Y - 5);
                f32 lit = 0.80f + 0.22f * (1 - Y / ICON_SIZE) + 0.18f * unit((d2 - d) / 5) * unit(1 + d / 9), on = unit(0.5f - d * size);
                const f32* rgb = thing == S_FACE ? skin[i] : thing == S_SWORD ? steel[i] : thing == S_HEART ? red[i] : thing == S_HORNS ? skin[5] : coin[i % 3];
                if (thing == S_GOLD && i % 3 == 0) {   /* a dark line round each coin, or the pile is one lump */
                    f32 round = unit(2.5f - d);
                    for (k = 0; k < 3; k++) c[k] += (0.25f * coin[0][k] - c[k]) * round;
                }
                whole = low(whole, d);
                for (k = 0; k < 3; k++) c[k] += (unit(rgb[k] * lit) - c[k]) * on;
            }
            a = unit((edge - whole * size) / 1.4f);
            under = o[3] / 255.0f;
            out = a + under * (1 - a);
            for (k = 0; k < 3 && out > 0; k++) o[k] = (unsigned char)(255 * unit((c[k] * a + o[k] / 255.0f * under * (1 - a)) / out));
            o[3] = (unsigned char)(255 * unit(out));
        }
}
static void paint(int which, unsigned char* px) {
    memset(px, 0, ICON_SIZE * ICON_SIZE * 4);
    if (which == V_GOLD) {
        paint_over(S_GOLD, 64, 64, 0.89f, 6, px);
        return;
    }
    paint_over(S_HORNS, 57, 63, 0.80f, 5.5f, px);
    paint_over(S_FACE, 57, 63, 0.80f, 5.5f, px);
    if (which == V_DAMAGE) paint_over(S_SWORD, 91, 91, 0.60f, 5.5f, px);
    else paint_over(S_HEART, 95, 95, 0.50f, 5.5f, px);
}

/* ---- when ---- */
#define SHOWN 7.0          /* seconds, the fading among them */
#define FADE_IN 0.4
#define FADE_OUT 1.0
static int s_heroes = 1;   /* the last ones shown for */
static double s_left;

static void show(int heroes) {
    s_left = SHOWN;
    host_log("coop scaling: shows for %d heroes: damage x%.2f health x%.2f gold x%.2f xp x%.2f\n", heroes, coop_enemy_damage(), coop_enemy_health(), coop_rewards(), coop_xp_rewards());
}
void vetshow_count(int heroes) {
    if (heroes == s_heroes) return;
    if (heroes > 1 || (heroes == 1 && s_heroes > 1)) show(heroes);   /* down to one: they are all x1.00 again */
    else s_left = 0;
    s_heroes = heroes;
}
void vetshow_level(int heroes, int tower) {
    s_left = 0;            /* of the level before */
    if ((heroes > 1 || trials_tier() > 1) && !tower) {   /* no enemies in the tower: there only when the number changes */
        show(heroes);
        s_heroes = heroes;
    }
}

/* ---- on the screen ---- */
#define FONT 6             /* the menus' letters, as the chat's */
#define TOP 88             /* below the frame rate, above an open item grid */
static void letters(int x, int y, f32 z, u32 rgb, f32 scale, int clear, const char* t) {
    MBTextMsg* m = DrawTextScaled(1, y, FONT, rgb, scale, (char*)t);
    if (m == NULL) return;
    m->x = (s16)x;         /* also right of the 4:3 part */
    m->z = z;
    MBFontMsgSetAlpha(m, clear);
}
static void words(int x, int y, u32 rgb, f32 scale, f32 alpha, const char* t) {
    int clear = 255 - (int)(255 * alpha);
    letters(x - 1, y - 1, 0.21875f, 0, scale, clear, t);
    letters(x + 1, y + 1, 0.21875f, 0, scale, clear, t);
    letters(x, y, 0.1875f, rgb, scale, clear, t);
}
static f32 width(const char* t, f32 scale) {
    f32 w = 0;
    for (; *t; t++) w += pc_plain_width(FONT, *t, scale);
    return w;
}
static void picture(int which, f32 x, f32 y, f32 size, f32 alpha) {
    static unsigned char made[PICTURES];
    s32 px = (s32)(size + 0.5f);
    MBBlit* b;
    if (!made[which]) {
        static unsigned char rgba[ICON_SIZE * ICON_SIZE * 4];
        paint(which, rgba);
        gfx_icon_picture(ICON_VETERAN + which, rgba);
        made[which] = 1;
    }
    if (NumTempBlits > 0x240 - 80) return;   /* mb_blit.c MAX_TEMP_BLITS: the game stops when they run out */
    b = MBNewTempBlit((s32)MBOX_FindTexture("KEY_ICON", 0), (s32)floorf(x + 0.5f), (s32)(y + 0.5f), px, px);
    b->prompt_player = ICON_BASE + ICON_VETERAN + which;
    MBBlitSetColor(b, 0xFFFFFF);
    MBBlitSetAlpha(b, (u32)(255 - 255 * unit(alpha)));
}

void vetshow_frame(void) {
    static double before;
    double now = host_seconds(), dt = now - before;
    f32 k, row, icon, scale, right, at, wide, alpha, value[4];
    char text[4][16];
    int i;
    before = now;
    if (!(game_mode & MODE_GROUP_GAME)) {   /* the title: the next game begins anew */
        s_left = 0;
        s_heroes = 1;
        return;
    }
    if (s_left <= 0) return;
    /* it waits, and keeps the time it has left */
    if (game_mode != MG_PLAY || start_of_stage != 0 || end_of_stage != 0 || cam_wait != 0 || optmenu_active != 0 || (paused | help) != 0 ||
        messagebox_state != 0 || full_screen_inventory_up || PlayerWindowsHidden != 0 || view_mode != 0 || pc_cutscene()) return;
    k = gfx_panel_scale();
    k = k < 0.8f ? 0.8f : k > 1.4f ? 1.4f : k;
    row = 21 * k;
    icon = 20 * k;
    scale = 0.42f * k;
    value[0] = coop_enemy_damage();
    value[1] = BossType >= 0 ? coop_boss_health() : coop_enemy_health();
    value[2] = coop_rewards();
    value[3] = coop_xp_rewards();
    wide = 0;
    for (i = 0; i < 4; i++) {
        int part = (int)(value[i] * 100 + 0.5f);
        snprintf(text[i], sizeof text[i], "x%d.%02d", part / 100, part % 100);
        wide = high(wide, width(text[i], scale));
    }
    right = 256 + 256 * gfx_corner_factor() - 10;
    right = party_clear_right(right, TOP, TOP + 4 * row, wide + icon + 5);   /* beside a window of Party Cameras */
    at = right - wide;
    if (chat_over(at - icon - 5, TOP, right, TOP + 4 * row) > 0) return;   /* the chat was moved there and shows something */
    s_left -= dt > 0.1 ? 0.1 : dt;
    alpha = unit((f32)((SHOWN - s_left) / FADE_IN)) * unit((f32)(s_left / FADE_OUT));
    if (alpha <= 0.02f) return;
    pc_text_plain = 1;
    for (i = 0; i < 4; i++) {
        f32 y = TOP + i * row;
        int line = (int)(y + (icon - 32 * scale) / 2 + 0.5f);
        words((int)at, line, 0xFFFFFF, scale, alpha, text[i]);
        if (i < 3) {
            picture(V_DAMAGE + i, at - 4 - icon, y, icon, alpha);
        } else {
            words((int)(at - 5 - width("XP", scale)), line, 0xF4DA5C, scale, alpha, "XP");
        }
    }
    pc_text_plain = 0;
}
