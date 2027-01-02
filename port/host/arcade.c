/* The arcade mode's look at the game (see arcade.h): who plays, which hero, how they are and what they press. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/controls.h"
#include "code/game/player.h"
#include "host.h"
#include "settings.h"
#include "arcade.h"
#include "perf.h"
#include "coop.h"
#include "menu_pc.h"
#include "net_game.h"
#include "online.h"
/* the system's own, not the game's (pc_prelude.h) */
#undef sinf
#undef cosf
#undef atan2f
#undef tanhf
#define sinf __builtin_sinf
#define cosf __builtin_cosf
#define atan2f __builtin_atan2f
#define tanhf __builtin_tanhf

extern u32 active_players;
extern s32 game_wave;
extern s32 quit_level;
int pc_hero_pad(int num);          /* controls.c */
int pc_pad_keyboard_player(void);  /* pad.c */
#define FALLEN 0xB
#define DYING_HERO 8

/* What two heroes have done together, seen from their states alone, so it works for other PCs' heroes too:
 * a team combo that has ended, and a fallen hero who is back in the same level with a teammate at their side. */
static void together(void) {
    static s32 combo[8], was_down[8], wave;
    static u8 meter[8];
    static f32 where[8][3];
    s32 i, k;
    if (wave != game_wave) {
        wave = game_wave;
        memset(combo, 0, sizeof combo);
        memset(meter, 0, sizeof meter);
        memset(was_down, 0, sizeof was_down);
    }
    for (i = 0; i < 8 && i < MAX_PLAYERS; i++) {
        const Player* p = &players[i];
        s32 down, n;
        if (!(active_players & (1u << i))) { combo[i] = meter[i] = was_down[i] = 0; continue; }
        if (p->state == 1 && p->action >= P_COMBO_WAR1 && p->action <= P_COMBO_JES && p->grab_partner != NULL) combo[i] = p->grab_partner->index + 1;
        else if (combo[i] && !(p->action >= P_COMBO_ACTIVE1 && p->action <= P_COMBO_ACTIVE3) && !(p->action >= P_COMBO_WAR1 && p->action <= P_COMBO_JES)) {
            if (p->state == 1 && p->health > 0) arcade_five(i, combo[i] - 1);
            combo[i] = 0;
        }
        down = p->state == FALLEN;
        n = net_remote(i) ? net_revive(i) : coop_revive_sent(i);
        if (down) {
            if (n > 0) meter[i] = (u8)(n > 255 ? 255 : n);
            memcpy(where[i], p->pos, sizeof where[i]);
        } else if (was_down[i] && p->state == 1 && p->health > 0 && meter[i] > 180) {
            f32 best = 1e9f;
            s32 who = -1;
            for (k = 0; k < 8 && k < MAX_PLAYERS; k++) {
                const Player* q = &players[k];
                f32 dx = q->pos[0] - where[i][0], dz = q->pos[2] - where[i][2], d = dx * dx + dz * dz;
                if (k != i && (active_players & (1u << k)) && q->state == 1 && q->health > 0 && d < best) best = d, who = k;
            }
            if (who >= 0) arcade_five(i, who);
        }
        if (!down) meter[i] = 0;
        was_down[i] = down;
    }
}

/* A new level, seen from the number alone: a small step up while the hero plays on in the same place. Loading a hero, or
 * another PC's hero coming in with its own number, is not one. */
static void levels(void) {
    static s32 was[8], who[8], wave;
    s32 i, fresh = wave != game_wave;
    wave = game_wave;
    for (i = 0; i < 8 && i < MAX_PLAYERS; i++) {
        const Player* p = &players[i];
        s32 now = p->level;
        if (!(active_players & (1u << i)) || p->state != 1) { was[i] = 0; continue; }
        if (!fresh && was[i] > 0 && who[i] == p->character && now > was[i] && now - was[i] <= 9) arcade_cheer(i, now / 10 > was[i] / 10);
        was[i] = now;
        who[i] = p->character;
    }
}

/* Has this hero died? Being out of the level is not enough: Quit Level puts everybody there, and so does watching. What counts is
 * how they got there. Another PC's hero can go from alive to out without the moment between. */
static int fell(s32 i) {
    static s32 was[8];
    static u8 dead[8];
    const Player* p = &players[i];
    s32 before = was[i];
    was[i] = p->state;
    if (quit_level) return dead[i] = 0;
    if (p->state == DYING_HERO || (p->state == 1 && p->health <= 0)) dead[i] = 1;
    else if (p->state != FALLEN) dead[i] = 0;
    else if (before == 1 && (p->motion_state == 1 || net_remote(i))) dead[i] = 1;
    return dead[i];
}

/* Another PC's hero is taken out of the game here between two levels, on the results screen, in the shop and at the hero choice.
 * Their player has gone nowhere: they stay in their place, hands still, until their PC leaves the match (or the match ends).
 * now->here: their hero is in the game at this moment. A player still has to come in with a hero once. */
static void stays(s32 i, ArcHero* now) {
    static ArcHero last[8];        /* here: they have a place */
    static int frame[8];
    int f = host_frame_number(), seen = f - frame[i] >= 0 && f - frame[i] < 60;   /* else the scene was off meanwhile */
    frame[i] = f;
    if (!now->here && seen && last[i].here && net_remote(i) && online_here(i)) *now = last[i];
    last[i] = *now;
    last[i].x = last[i].y = last[i].low = 0;
    last[i].held = 0;
    last[i].down = 0;
}

void arcade_show(unsigned target, int win_w, int win_h) {
    ArcHero h[8];
    s32 i, menu = pc_menu_mouse_owned();
    memset(h, 0, sizeof h);
    for (i = 0; i < 8 && i < MAX_PLAYERS; i++) {
        const Player* p = &players[i];
        const PLAYERCONTROL* c = &PlayerControl[i];
        u32 b = c->levels;
        f32 mag = c->joymag < 0 ? 0 : c->joymag > 1 ? 1 : c->joymag;
        if (!(active_players & (1u << i)) || p->state == 0) { stays(i, &h[i]); continue; }
        h[i].here = 1;
        h[i].cls = p->character;
        h[i].colour = p->class_id;
        h[i].down = fell(i);
        if (!h[i].down && (p->state == 1 || p->state == 4)) h[i].low = p->health < 60 ? 1 : p->health > 250 ? 0 : (250 - p->health) / 190;
        h[i].x = -sinf(c->joyang) * mag;   /* the game counts its stick angle from "down", and round to the left */
        h[i].y = -cosf(c->joyang) * mag;
        stays(i, &h[i]);
        if (menu) {   /* choosing, going back, a click: the only button a cabinet has for that is Start */
            if ((b & (0x0F000000 | 0x40000)) || (pc_mouse()->ldown && pc_hero_pad(i) >= 0 && pc_hero_pad(i) == pc_pad_keyboard_player())) h[i].held = 1u << ARC_START;
            continue;
        }
        h[i].held = (b & 0x100 ? 1u << ARC_MAGIC : 0) | ((b & (0x200 | 0x400)) ? 1u << ARC_FIGHT : 0) |
                    (b & (0x800 | 0x1000 | 0x2000 | (c->firemag > 0 ? 0 : 0x4000)) ? 1u << ARC_TURBO : 0) | (b & 0x40000 ? 1u << ARC_START : 0);   /* block, charge and strafe are Turbo's on the cabinet */
    }
    together();
    levels();
    i = perf_in(PERF_ROOM);
    arcade_draw(target, win_w, win_h, arcade_picture_texture(), h, host_seconds());
    perf_in(i);
}
