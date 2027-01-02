/* prestige.h. The stars are drawn here: one picture of the star and one of the light around it, which comes and goes. */
#include "common.h"
#include "code/game/clock.h"
#include "code/game/gamedefs.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/player.h"
#include "code/game/sfx.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_model.h"
#include "game/gamemode.h"
#include "gfx.h"
#include "host.h"
#include "items_pc.h"
#include "modart.h"
#include "net_game.h"
#include "prestige.h"
#include "prices.h"
#include "trials.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

int pc_hero_file_of(int num);        /* player.c */
void pc_autosave(s32 pidx);
s32 ModifyExp(u8* pp, s32 xp);
void PlayerUpdateAtts(Player* pp, s32 alttype, PlayerSaveAttributes* atts);
void WritePlayerInfo(s32 num);
#define NPLAYERS 8
#define WORLD_TOWER 13
#define HERO(num) ((num) >= 0 && (num) < NPLAYERS)

static u8 s_stars[NPLAYERS][PRESTIGE_CHARACTERS];

static int secret(const Player* p) { return p->character == 2 && p->hidden_code == player_sumner_desc; }
int prestige_stars(int num, int character) { return HERO(num) && character >= 0 && character < PRESTIGE_CHARACTERS ? s_stars[num][character] : 0; }
int prestige_all(int num) {
    int i, n = 0;
    for (i = 0; i < PRESTIGE_CHARACTERS; i++) n += prestige_stars(num, i);
    return n;
}
int prestige_percent(int num) { return prestige_all(num) * PRESTIGE_PAY; }
int prestige_pay(int num, int seals) { return seals <= 0 ? seals : (seals * (100 + prestige_percent(num)) + 50) / 100; }

int prestige_can(int num) {
    const Player* p;
    if (!HERO(num) || net_remote(num) || game_mode != MG_PLAY || CurWorld != WORLD_TOWER) return PRESTIGE_NOT;
    p = &players[num];
    if (p->state != 1 || secret(p) || p->character < 0 || p->character >= PRESTIGE_CHARACTERS || trials_shut(num)) return PRESTIGE_NOT;
    if (s_stars[num][p->character] >= PRESTIGE_MOST) return PRESTIGE_FULL;
    return p->level >= 99 ? PRESTIGE_CAN : PRESTIGE_LOW;
}
int prestige_do(int num) {
    Player* p;
    PlayerSaveAttributes* a;
    int file, c;
    if (prestige_can(num) != PRESTIGE_CAN) return 0;
    p = &players[num];
    c = p->character;
    a = &p->save.atts[c];
    s_stars[num][c]++;
    file = pc_hero_file_of(num);
    if (file >= 0) trials_hero_save(num, file);   /* the star first: if the PC goes off between the two, nothing is lost */
    ModifyExp((u8*)p, -p->exp);
    p->exp = 0;
    p->level = 1;
    a->fight_add = a->armor_add = a->magic_add = a->speed_add = 0.0f;
    PlayerUpdateAtts(p, c, NULL);
    p->health = 500.0f;
    a->exp = 0;
    a->health = p->health;
    pc_autosave(num);
    p->save_backup.atts[c] = *a;
    WritePlayerInfo(num);
    if (p->node != NULL) SfxSetParent(StartLevelUpFX(0, p->class_id), p->node);
    host_log("prestige: player %d, character %d has %d stars, %d%% more\n", num + 1, c, s_stars[num][c], prestige_percent(num));
    return 1;
}

/* ---- the stars ---- */
/* a cut five-pointed star about 0, 0, its points 10 s away: how far its edge is, and cut: 1 in the middle to 0 at the edge, along ten flat faces */
static float star(float x, float y, float s, float* cut) {
    const float in = 5.0f, fifth = 1.2566371f;   /* the inner corners */
    float a = __builtin_atan2f(x, -y), r = ma_len(x, y) / s, X, Y, nx = 10 - in * 0.809017f, ny = in * 0.587785f, d;
    a = fabsf(a - fifth * floorf(a / fifth + 0.5f));
    X = r * __builtin_sinf(a);
    Y = r * __builtin_cosf(a);
    d = (X * nx + (Y - 10) * ny) / ma_len(nx, ny);   /* from the line between a point and the inner corner beside it */
    if (cut) *cut = ma_unit(-d * ma_len(nx, ny) / (10 * ny));
    if (d > 0 && Y > 10) d = ma_len(X, Y - 10);
    return d * s;
}
/* a gold star like the crown (modart.h), with a cut purple gem in it (in the game's own painted look) */
static void gem_star(GdPx* p, float x, float y) {
    static const float pale[3] = {0xF0, 0xC0, 0xFF};
    float c, d;
    int k;
    gd_solid(p, x, y, star(x, y, 3.75f, NULL), 0xE8AC1C, 5, 7, 1, 0.35f);
    d = star(x, y, 2.45f, &c);
    gd_solid(p, x, y, d, 0x9A3CF0, 2, 4, 1.5f, 0.12f);
    d = ma_unit(0.5f - d * 1.28f);
    p->h += d * c * 15;
    for (k = 0; k < 3; k++) p->c[k] += (pale[k] - p->c[k]) * d * c * c * 0.55f;
    p->glow += d * 0.25f;
}
/* lit from the top left, as ma_crown_lit: what it adds; returns how much of what is behind still shows */
static float gem_star_lit(float x, float y, float step, float* add) {
    GdPx p[3], q;
    float nx, ny, z, l, s;
    int k;
    for (k = 0; k < 3; k++) {
        memset(&p[k], 0, sizeof p[k]);
        gem_star(&p[k], x + (k == 1) * step, y + (k == 2) * step);
    }
    memset(&q, 0, sizeof q);
    q.c[0] = 255;
    gem_star(&q, x, y);
    nx = ma_max(-2.5f, ma_min(2.5f, (p[0].h - p[1].h) / step));
    ny = ma_max(-2.5f, ma_min(2.5f, (p[0].h - p[2].h) / step));
    z = 1 / __builtin_sqrtf(nx * nx + ny * ny + 1);
    l = ma_max(0, (-0.5f * nx - 0.62f * ny + 0.6f) * z);
    s = ma_max(0, (-0.3f * nx - 0.38f * ny + 0.87f) * z);
    for (k = 0; k < 5; k++) s = s * s;
    for (k = 0; k < 3; k++) add[k] = ma_min(255, p[0].c[k] * (0.42f + 1.4f * l + p[0].glow + (k == 2 ? 0.07f : 0)) + p[0].shine * 190 * s * s);
    return ma_unit((q.c[0] - p[0].c[0]) / 255);
}
static void paint(int light, unsigned char* px) {
    int i, j, k, m;
    for (j = 0; j < MODART_SIZE; j++)
        for (i = 0; i < MODART_SIZE; i++, px += 4) {
            float x = (i + 0.5f) * 100 / MODART_SIZE - 50, y = (j + 0.5f) * 100 / MODART_SIZE - 50;
            if (light) {
                float v = ma_unit(1 - ma_max(star(x, y, 3.0f, NULL), 0) / 17) * ma_unit((49 - ma_len(x, y)) / 12);
                px[0] = 0xB0; px[1] = 0x40; px[2] = 0xFF;
                px[3] = (unsigned char)(255 * v * v);
            } else {
                const float step = 50.0f / MODART_SIZE;   /* twice as fine as the picture */
                float sum[3] = {0, 0, 0}, add[3], on = 1;
                memset(px, 0, 4);
                if (star(x, y, 3.75f, NULL) > 8) continue;
                for (m = 0; m < 4; m++) {
                    on -= gem_star_lit(x + ((m & 1) - 0.5f) * step, y + ((m >> 1) - 0.5f) * step, step, add) / 4;
                    for (k = 0; k < 3; k++) sum[k] += add[k] / 4;
                }
                if (on < 0.004f) continue;
                for (k = 0; k < 3; k++) px[k] = (unsigned char)ma_min(255, sum[k] / on);
                px[3] = (unsigned char)(255 * ma_unit(on));
            }
        }
}
static void put(int light, float cx, float cy, float size, float z, float seen) {
    MBBlit* b;
    float kx, ky;
    if (NumTempBlits > 0x240 - 80) return;   /* mb_blit.c MAX_TEMP_BLITS */
    b = MBNewTempBlit((s32)MBOX_FindTexture("KEY_ICON", 0), 0, 0, 16, 16);
    kx = b->width / 16.0f;                   /* blits count in parts of a unit */
    ky = b->height / 16.0f;
    b->x = (s16)((cx - size / 2) * kx + 0.5f);
    b->y = (s16)((cy - size / 2) * ky + 0.5f);
    b->width = (u16)(size * kx + 0.5f);
    b->height = (u16)(size * ky + 0.5f);
    b->prompt_player = ICON_BASE + ICON_PRESTIGE + light;
    if (z > 0) MBBlitSetZ(b, z);
    MBBlitSetColor(b, 0xFFFFFF);
    MBBlitSetAlpha(b, (u32)(255 - 255 * seen));
}
#define APART 1.02f      /* of a star's size, from one to the next */
#define PICTURE 1.40f    /* the picture is that much larger than the star in it */
float prestige_width(int stars, float size) { return stars > 0 ? size * (1 + (stars - 1) * APART) : 0; }
void prestige_draw(int stars, float cx, float cy, float size, float z) {
    static int made;
    float x = cx - prestige_width(stars, size) / 2 + size / 2, t = (float)(host_seconds() - (double)(long long)(host_seconds() / 60) * 60);
    int i;
    if (stars <= 0) return;
    if (!made) {
        static unsigned char px[MODART_SIZE * MODART_SIZE * 4];
        for (i = 0; i < 2; i++) {
            paint(i, px);
            gfx_icon_picture_size(ICON_PRESTIGE + i, MODART_SIZE, MODART_SIZE, px);
        }
        made = 1;
    }
    for (i = 0; i < stars; i++)      /* all the light first, or it lies on the star before */
        put(1, x + i * size * APART, cy, size * PICTURE * 1.25f, z, 0.35f + 0.2f * __builtin_sinf(t * 6.2831853f * 0.5f - i * 0.7f));
    for (i = 0; i < stars; i++) put(0, x + i * size * APART, cy, size * PICTURE, z, 1);
}

/* ---- the file and online ---- */
void prestige_clear(int num) {
    if (HERO(num)) memset(s_stars[num], 0, sizeof s_stars[num]);
}
static u8 held(int v) { return (u8)(v < 0 ? 0 : v > PRESTIGE_MOST ? PRESTIGE_MOST : v); }
void prestige_read(int num, const char* text) {
    const char* at = strstr(text, "\nPrestige=");
    int i;
    if (!HERO(num) || at == NULL) return;
    at += 10;
    for (i = 0; i < PRESTIGE_CHARACTERS && at[i] >= '0' && at[i] <= '9'; i++) {
        u8 v = held(at[i] - '0');
        if (v > s_stars[num][i]) s_stars[num][i] = v;
    }
}
int prestige_write(int num, char* out, int size) {
    char line[PRESTIGE_CHARACTERS + 1];
    int i;
    if (prestige_all(num) == 0) return 0;
    for (i = 0; i < PRESTIGE_CHARACTERS; i++) line[i] = (char)('0' + s_stars[num][i]);
    line[i] = 0;
    return snprintf(out, (size_t)size, "Prestige=%s\n", line);
}
void prestige_get(int num, unsigned char out[PRESTIGE_BYTES]) {
    int i;
    for (i = 0; i < PRESTIGE_BYTES; i++) out[i] = (unsigned char)(prestige_stars(num, i * 2) | prestige_stars(num, i * 2 + 1) << 4);
}
void prestige_set(int num, const unsigned char in[PRESTIGE_BYTES]) {
    int i;
    if (!HERO(num)) return;
    for (i = 0; i < PRESTIGE_CHARACTERS; i++) s_stars[num][i] = held(in[i / 2] >> (i % 2 * 4) & 15);
}
