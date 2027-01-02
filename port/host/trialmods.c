/* What the newer modifiers of random levels do (trialmods.h). The host decides about enemies, items and potatoes; what hurts a hero
 * happens on that hero's own PC, and what is only seen is made on every PC from the state of the level (trials.h TrialState) and a few
 * events (net_game.c NET_K_TRIAL_EVENT). */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/combat.h"
#include "code/game/btext.h"
#include "code/game/boss.h"
#include "code/game/bosscam.h"
#include "code/game/critter.h"
#include "code/game/enemy.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/glue.h"
#include "code/game/items.h"
#include "code/game/player.h"
#include "code/game/sfx.h"
#include "code/game/sounds.h"
#include "code/game/world.h"
#include "code/game/worldcol.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_util.h"
#include "code/mb/mb_window.h"
#include "code/mb/ml_fmath.h"
#include "game/gamemode.h"
#include "game/leveldata.h"
#include "trialmods.h"
#include "trialshow.h"
#include "items_pc.h"
#define WORLDART_NAMES
#include "worldart.h"
#include "prices.h"
#include "coop.h"
#include "gfx.h"
#include "host.h"
#include "net.h"
#include "net_game.h"
#include "online.h"
#include "party.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define NPLAYERS 8
#define BIGS 16                      /* critter.h CritterInsts */
#define BIG_GENERAL 8                /* critter.h: these have kinds of their own, 3 golem, 4 boss, 7 gargoyle */
#define COUNT(a) ((int)(sizeof (a) / sizeof (a)[0]))
#define STOLEN 0x5EA17               /* powerup.properties of gold that an enemy had stolen; nothing reads it for treasure */

extern s32 ShakeCamera(s32 type, s32 delay, s32 time, s32 pri, f32 val);
extern s32 newcam_mode;
extern f32 gVpScaleY;
float gfx_sub_share(void);            /* gfx_gl.c: above 0 while a window of Party Cameras is drawn */

static f32 apart(const f32* a, const f32* b) {
    f32 x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return __builtin_sqrtf(x * x + y * y + z * z);
}
static int standing(int num) { return players[num].state == 1; }
static int own(int num) { return !net_remote(num) && standing(num); }
static int fights(int slot) { return slot >= 0 && slot < ENEMY_SLOTS && enemies[slot].state == 1 && enemies[slot].type >= 0 && enemies[slot].type < 27 && enemies[slot].health > 0; }
static void hurt_part(int num, f32 part, s32 type) {   /* of the full health, whatever the armor; the potion of invulnerability helps */
    f32 amount = part * player_max_health(&players[num]);
    if (!(type & 0xA00)) amount = -amount;   /* combat.c ModifyDamage: below 0 it goes past the armor; gas does so by itself */
    else if (level_data->damagemul > 0) amount /= level_data->damagemul;
    trials_exact(1);
    net_own_hurt(num, amount, 1, type);
    trials_exact(0);
}

/* ---- rings on the floor, as the dragon's lava has them (lava.c) ---- */
enum { RINGS_METEOR = 0, RINGS = 8 };
static struct { int fx; s16 id; f32 left; } s_ring[RINGS];
static s32 s_ring_model;
static int alive(int fx, s16 id) { return fx >= 0 && Effects[fx].id == id && Effects[fx].node != NULL; }
static void ring_off(int k) {
    if (s_ring[k].left > 0 && alive(s_ring[k].fx, s_ring[k].id)) DeleteEffect(s_ring[k].fx, 1);
    s_ring[k].left = 0;
}
static void ring_show(int k, const f32* at, f32 radius, const char* colour, s32 see_through) {
    f32 size = radius / 12.0f;
    if (s_ring_model == -1) return;
    if (s_ring[k].left < 0.5f || !alive(s_ring[k].fx, s_ring[k].id)) {   /* it lasts 20 s, and then another one takes its place */
        f32 pos[3] = {at[0], at[1], at[2]};
        s32 tex = MBOX_FindTexture_Err((char*)colour, NULL, -1);
        mbnode* ring;
        ring_off(k);
        if (tex == -1) return;
        s_ring[k].fx = StartFXSub(FX_NONE, pos, 0x80000000, 0x800, 20.0f);
        if (s_ring[k].fx < 0) return;
        s_ring[k].id = Effects[s_ring[k].fx].id;
        s_ring[k].left = 20.0f;
        ring = MBNewObject(s_ring_model, NULL, Effects[s_ring[k].fx].node, 0x880);
        if (ring != NULL) {
            MBTreeSetAltTex(ring, -2, tex, 1);
            MBTreeSetAmbientAdd(ring, 999, 1);
            MBTreeSetAlpha(ring, see_through, 1);
        }
    }
    s_ring[k].left -= SPF;
    memcpy(Effects[s_ring[k].fx].node->mat[3], at, 3 * sizeof(f32));
    if (size < 0.01f) size = 0.01f;
    ScaleFX(s_ring[k].fx, size, size, size);
}

/* ---- Lethal Traps ---- one count for everybody; the host has it and tells the guests ---- */
static int s_trap_hits;
static f32 s_trap_secs;
int tm_trap(int num, int type, float* damage) {
    f32 part;
    if (!trials_on(TR_TRAPS) || num < 0 || num >= NPLAYERS) return 0;
    part = TRAP_STEP * (s_trap_hits + 1);
    *damage = -(part < TRAP_MOST ? part : TRAP_MOST) * player_max_health(&players[num]);
    if (type & 0xA00) *damage = -*damage;   /* see hurt_part */
    {   /* fire, lightning and gas do more to a hero without the right shield: that is in the percent already */
        f32 plain = *damage < 0 ? -100.0f : 100.0f;
        u32 kind = (u32)type;
        ModifyDamage(&plain, &kind, 0, 0.0f);
        if (plain > 1.0f) *damage *= 100.0f / plain;
        if (*damage > 1.0f && level_data->damagemul > 0) *damage /= level_data->damagemul;
    }
    trials_exact(1);
    return 1;
}
static void trap_count(void) {   /* the host, or offline */
    if (s_trap_hits < 100) s_trap_hits++;
    s_trap_secs = TRAP_SECS;
    net_trials_event(TE_TRAP, 0, s_trap_hits, 0, NULL);
}
void tm_trap_hit(int num, float before) {
    trials_exact(0);
    if (net_remote(num) || !(players[num].health < before)) return;
    if (!net_guest()) trap_count();
    else net_trials_event(TE_TRAP, num, 0, 0, NULL);
}
static void traps_step(void) {
    if (s_trap_hits != 0 && (s_trap_secs -= SPF) <= 0) s_trap_hits = 0;
}
int tm_trap_secs(void) { return trials_on(TR_TRAPS) && s_trap_hits != 0 ? (int)(s_trap_secs + 0.99f) : 0; }

/* ---- Pickpockets ---- the host keeps what each enemy has; whoever sees the hit takes it from the hero ---- */
static s16 s_has[ENEMY_SLOTS + BIGS];
static struct { s16 id; u8 slot, there; } s_shots[1024];
static void rob(int slot, int num) {
    int room = STEAL_MOST - s_has[slot], take = players[num].gold;
    if (!trials_on(TR_PICKPOCKETS) || !standing(num)) return;
    if (take > STEAL) take = STEAL;
    if (take > room) take = room;
    if (take <= 0) return;
    if (net_on() && net_remote(num)) {
        if (net_guest()) return;
        net_trials_event(TE_LOSES, num, slot, (f32)take, NULL);
    } else {
        players[num].gold -= take;
        add_got_it(num, GOT_STOLEN, -take);
        AudioJunk(num);
        if (net_guest()) net_trials_event(TE_STOLEN, num, slot, (f32)take, NULL);
    }
    s_has[slot] = (s16)(s_has[slot] + take);
}
void tm_melee(int slot, int num) {   /* the host's enemies hit everybody's heroes */
    if (!net_guest() && num >= 0 && num < NPLAYERS && slot >= 0 && slot < ENEMY_SLOTS) rob(slot, num);
}
void tm_shot(int fx, int slot) {
    if (fx < 0 || fx >= COUNT(s_shots) || !trials_on(TR_PICKPOCKETS)) return;
    s_shots[fx].id = Effects[fx].id;
    s_shots[fx].slot = (u8)slot;
    s_shots[fx].there = 1;
}
void tm_shot_hit(int fx, int num) {   /* every PC sees its own heroes hit */
    int i;
    if (!trials_on(TR_PICKPOCKETS) || net_remote(num) || fx < 0 || fx >= COUNT(s_shots)) return;
    if (Effects[fx].owner >= 4096) {   /* a general's, a gargoyle's: by its number (critter.c CritterDamagedPlayer) */
        for (i = 0; i < NumCritterInsts && i < BIGS; i++)
            if (CritterInsts[i].hdr != NULL && CritterInsts[i].id == (Effects[fx].owner & 0xFFF)) rob(ENEMY_SLOTS + i, num);
        return;
    }
    if (!s_shots[fx].there || s_shots[fx].id != Effects[fx].id) return;
    s_shots[fx].there = 0;
    if (fights(s_shots[fx].slot)) rob(s_shots[fx].slot, num);
}
void tm_big_hit(const struct Critter* c, int num) {
    int i = (int)(c - CritterInsts);
    if (i >= 0 && i < BIGS && !net_remote(num)) rob(ENEMY_SLOTS + i, num);
}
static struct { f32 at[3]; int gold; } s_drops[24];
static void drop(int slot, const f32* at) {   /* it falls in the next frame: enemies die in many places of the code */
    int i, gold = s_has[slot];
    s_has[slot] = 0;
    if (gold <= 0 || net_guest() || !trials_on(TR_PICKPOCKETS)) return;
    for (i = 0; i < COUNT(s_drops) - 1 && s_drops[i].gold != 0; i++) {}
    memcpy(s_drops[i].at, at, sizeof s_drops[i].at);
    s_drops[i].gold += gold;
}
static void drops_step(void) {
    Item* item;
    const f32* at;
    int i, gold;
    for (i = 0; i < COUNT(s_drops) && s_drops[i].gold == 0; i++) {}
    if (i == COUNT(s_drops)) return;
    gold = s_drops[i].gold;
    at = s_drops[i].at;
    s_drops[i].gold = 0;
    item = AddItem(1, 1, "TREAS_SILVER", 0);
    if (item == NULL || item->objgrp.node == NULL) return;
    item->data.powerup.value = gold;
    item->data.powerup.properties = STOLEN;
    item->data.powerup.nograb = 60;
    item->minoff = 0;
    MBTreeClearFlags(item->objgrp.node, 2, 0);
    memcpy(item->objgrp.worldmat[3], at, 3 * sizeof(f32));
    pc_place_dropped(item);
}
void tm_big_gone(const struct Critter* c) {
    int i = (int)(c - CritterInsts);
    if (i >= 0 && i < BIGS) drop(ENEMY_SLOTS + i, c->worldpos);
}
int tm_own_gold(const struct item* item) { return item->info != NULL && item->info->type == 1 && item->info->info.subtype == 1 && item->data.powerup.properties == STOLEN; }

/* ---- King Barrels ---- */
void tm_barrel(int type, float* damage, float* radius, float* wide) {
    if (!trials_on(TR_BARRELS) || (type != 0x18 && type != 0x19 && type != 0x1D)) return;
    *damage *= KING_HURT;
    *radius *= KING_REACH;
    *wide *= KING_REACH;
}

/* ---- the Deaths: which heroes have nothing left for a black one ---- */
static const void* s_death_node;
static int s_death_red;
int tm_dry(int num) { return num >= 0 && num < NPLAYERS && (trials_its()->dry >> num & 1); }
void tm_say_dry(int num) {
    if (num < 0 || num >= NPLAYERS || tm_dry(num)) return;
    if (net_guest()) {
        static f32 again;
        if (again > trials_secs() || again < trials_secs() - 0.5f) {   /* until the host has it: the experience is asked for 20 times a second */
            again = trials_secs();
            net_trials_event(TE_DRY, num, 0, 0, NULL);
        }
        return;
    }
    trials_its()->dry |= (u8)(1 << num);
    net_trials_say();
}
static void death_step(void) {   /* the Black Death looks red while it hunts one of them */
    int slot = trials_its()->slot[1], red = It >= 0 && tm_dry(It);
    Enemy* e;
    f32 mat[16];
    if (slot < 0 || slot >= ENEMY_SLOTS || enemies[slot].type != E_DEATH || enemies[slot].state != 1 || enemies[slot].objgrp.node == NULL) {
        s_death_node = NULL;
        s_death_red = 0;
        return;
    }
    e = &enemies[slot];
    if (s_death_node != e->objgrp.node) s_death_red = 0;   /* a new one is black */
    s_death_node = e->objgrp.node;
    if (red == s_death_red) return;
    CopyMat4(&e->objgrp.worldmat[0][0], mat);
    SetEnemyObj(e, E_DEATH, red ? 1 : 2);
    CopyMat4(mat, &e->objgrp.worldmat[0][0]);
    UpdateObjWorldMat(&e->objgrp);
    UpdateObjOffsets(&e->objgrp, e->coll_offset, e->attn_offset);
    MBTreeClearFlags(e->objgrp.node, 2, 0);
    s_death_node = e->objgrp.node;
    s_death_red = red;
    StartGemFX(e->objgrp.coll_pos, 0);
    StartGemFX(e->objgrp.attn_pos, 1);
    AudioDeathLaugh(e->objgrp.worldmat[3]);
}

/* ---- King Generals ---- */
static int general(int i) {
    const Critter* c = &CritterInsts[i];
    return i < NumCritterInsts && c->hdr != NULL && c->hdr->desc != NULL && c->hdr->desc->etype == BIG_GENERAL && c->state >= 2 && c->health > 0 && c->mbnode != NULL;
}
static int led(int slot) {   /* it stands in a general's ring; two of them do no more than one */
    int i;
    if (!trials_on(TR_GENERALS) || slot < 0 || slot >= ENEMY_SLOTS || enemies[slot].type >= 27) return 0;
    for (i = 0; i < BIGS; i++)
        if (general(i) && apart(CritterInsts[i].worldpos, enemies[slot].objgrp.worldmat[3]) < CROWN_REACH) return 1;
    return 0;
}

/* ---- Last Breath ---- */
static int last_breath(int slot) { return trials_on(TR_LAST_BREATH) && fights(slot) && trials_full(slot) > 0 && enemies[slot].health < BREATH_AT * trials_full(slot); }

float tm_enemy_hurts(int slot) { return (led(slot) ? CROWN_HURTS : 1.0f) * (last_breath(slot) ? BREATH_HURTS : 1.0f); }
float tm_enemy_takes(int slot) { return led(slot) ? CROWN_TAKES : 1.0f; }
float tm_enemy_pace(int slot) { return last_breath(slot) ? BREATH_PACE : 1.0f; }
int tm_glow(int slot, float* size) {
    if (last_breath(slot)) {
        *size = 1.0f;
        return 90;
    }
    return 0;
}

/* ---- Bad Air ---- every PC knows from the same numbers which of them leave a cloud ---- */
static struct { f32 at[3], secs; } s_cloud[12];
static f32 s_choke[NPLAYERS];
static void cloud_add(const f32* at) {
    int i, fx;
    f32 pos[3] = {at[0], at[1] + 0.3f, at[2]};
    for (i = 0; i < COUNT(s_cloud) && s_cloud[i].secs > 0; i++) {}
    if (i == COUNT(s_cloud)) return;
    memcpy(s_cloud[i].at, at, sizeof s_cloud[i].at);
    s_cloud[i].secs = CLOUD_SECS;
    fx = StartFXSub(25, pos, 0, 0x800, 0.0f);   /* the poison barrel's: it bursts, hangs there and drifts away */
    if (fx >= 0) {
        Effects[fx].fxhit = 0;
        SfxSetMorph(fx, 26, 27, CLOUD_SECS - 1.0f);
        ScaleFX(fx, 2.4f, 1.0f, 2.4f);
    }
    AudioPoisonBarrel(pos);
}
static void cloud_step(void) {
    int i, k;
    for (i = 0; i < COUNT(s_cloud); i++) s_cloud[i].secs -= s_cloud[i].secs > 0 ? SPF : 0;
    for (k = 0; k < NPLAYERS; k++) {
        if ((s_choke[k] -= SPF) > 0 || !own(k)) continue;
        for (i = 0; i < COUNT(s_cloud); i++)
            if (s_cloud[i].secs > 0 && s_cloud[i].secs < CLOUD_SECS - 0.4f && apart(players[k].pos, s_cloud[i].at) < CLOUD_REACH) {
                hurt_part(k, CLOUD_HURT, 0x800);   /* a gas mask helps */
                s_choke[k] = 0.5f;
                break;
            }
    }
}

/* ---- Meteors ---- */
static struct { f32 at[3], secs, all; int ball; s16 id; } s_meteor[RINGS - RINGS_METEOR];
static f32 s_next_meteor;
static void blast_enemies(const f32* at, f32 reach, f32 part) {   /* the host's word */
    int i;
    f32 pos[3] = {at[0], at[1], at[2]};
    if (net_guest()) return;
    for (i = 0; i < NumEnemies && i < ENEMY_SLOTS; i++)
        if (fights(i) && apart(enemies[i].objgrp.worldmat[3], at) < reach) {
            f32 dir[3] = {enemies[i].objgrp.worldmat[3][0] - at[0], 0.1f, enemies[i].objgrp.worldmat[3][2] - at[2]}, len = apart(dir, (f32[3]){0, 0, 0});
            dir[0] /= len, dir[1] /= len, dir[2] /= len;
            damage_enemy(&enemies[i], part * trials_full(i), -1, DMG_EXPLODE, enemies[i].objgrp.attn_pos, dir, 1);
        }
    for (i = 0; i < NumCritterInsts && i < BIGS; i++) {
        Critter* c = &CritterInsts[i];
        if (c->hdr != NULL && c->state >= 2 && c->health > 0 && apart(c->worldpos, at) < reach + 1.0f)
            CritterDamage(c, 0.15f * part * c->hdr->health * level_data->ene_health, -1, DMG_EXPLODE, pos, NULL, 0);
    }
}
static int floor_near(f32* at, f32 below) {
    f32 pos[3] = {at[0], at[1] + 1.0f, at[2]};
    worldcol col;
    memset(&col, 0, sizeof col);
    if (FloorCollide(pos, &col, 1, 0, 0.5f, 4.0f, -below) == NULL) return 0;
    at[1] = col.mat[3][1];
    return 1;
}
static void meteor_add(const f32* at, f32 secs) {
    int i;
    for (i = 0; i < COUNT(s_meteor) && s_meteor[i].secs > 0; i++) {}
    if (i == COUNT(s_meteor) || !(secs > 0.2f && secs < 10.0f)) return;
    memcpy(s_meteor[i].at, at, sizeof s_meteor[i].at);
    s_meteor[i].secs = s_meteor[i].all = secs;
    s_meteor[i].ball = -1;
    AudioRockFall(s_meteor[i].at);
}
static void meteor_lands(int i) {
    f32 at[3] = {s_meteor[i].at[0], s_meteor[i].at[1] + 0.5f, s_meteor[i].at[2]};
    int k;
    ring_off(RINGS_METEOR + i);
    if (alive(s_meteor[i].ball, s_meteor[i].id)) DeleteEffect(s_meteor[i].ball, 1);
    SuicideExplosion(at, 0.0f);
    AudioBarrelExplode(at);
    ShakeCamera(0, 0, 25, 40, 0.05f);
    for (k = 0; k < NPLAYERS; k++)
        if (own(k) && apart(players[k].pos, s_meteor[i].at) < METEOR_REACH) hurt_part(k, METEOR_HURT, 0x20);
    blast_enemies(s_meteor[i].at, METEOR_REACH, METEOR_ENEMY);
}
static void meteors_step(void) {
    static f32 glow[4] = {1.0f, 0.5f, 0.15f, 1.0f};
    int i, k, n = 0;
    for (i = 0; i < COUNT(s_meteor); i++) {
        f32 at[3], done, high;
        if (s_meteor[i].secs <= 0) continue;
        if ((s_meteor[i].secs -= SPF) <= 0) {
            s_meteor[i].secs = 0;
            meteor_lands(i);
            continue;
        }
        memcpy(at, s_meteor[i].at, sizeof at);
        at[1] += 0.2f;
        done = 1 - s_meteor[i].secs / s_meteor[i].all;
        ring_show(RINGS_METEOR + i, at, METEOR_REACH * (0.25f + 0.75f * done), "GLOWRING_ORANGE", (s32)(200 - 160 * done));
        if (s_meteor[i].secs > 0.7f) continue;
        high = s_meteor[i].secs / 0.7f;
        at[1] += 32.0f * high;
        at[0] += 8.0f * high;
        if (s_meteor[i].ball < 0) {   /* the burning ball comes down in the last moment */
            s_meteor[i].ball = StartFXSub(23, at, 0x80000000, 0x800, 1.0f);
            if (s_meteor[i].ball < 0) continue;
            s_meteor[i].id = Effects[s_meteor[i].ball].id;
            Effects[s_meteor[i].ball].fxhit = 0;
            ScaleFX(s_meteor[i].ball, 1.8f, 1.8f, 1.8f);
            SfxSetLight(s_meteor[i].ball, glow, 16.0f);
        } else if (alive(s_meteor[i].ball, s_meteor[i].id)) {
            memcpy(Effects[s_meteor[i].ball].node->mat[3], at, sizeof at);
        }
    }
    if (net_guest() || (s_next_meteor -= SPF) > 0) return;
    s_next_meteor = 0.3f;   /* no place found: soon again */
    for (i = 0, k = -1; i < NPLAYERS; i++)
        if (standing(i) && trials_random(++n) == 0) k = i;
    if (k < 0) return;
    {
        f32 at[3], a = 0.001f * trials_random(6283), r = 0.1f * trials_random(120);
        memcpy(at, players[k].pos, sizeof at);
        at[0] += r * __builtin_sinf(a);
        at[2] += r * __builtin_cosf(a);
        if (!floor_near(at, 6.0f)) return;
        s_next_meteor = METEOR_WAIT + 0.01f * trials_random((int)(100 * METEOR_MORE));
        meteor_add(at, METEOR_FALLS);
        net_trials_event(TE_METEOR, 0, 0, METEOR_FALLS, at);
    }
}

/* ---- Super Generators ---- the host picks them when play begins ---- */
static int s_supers_picked, s_broken_told;
static mbnode* s_super_lit[SUPER_GENS];
static int working(const Item* g) { return g->active != -1 && g->info != NULL && g->info->type == 3 && g->data.gen.strength > 0 && g->data.gen.etype != -1; }
static int super_of(const Item* gen) {
    int k, i = (int)(gen - Items);
    if (trials_on(TR_SUPER_GEN))
        for (k = 0; k < SUPER_GENS; k++)
            if (trials_its()->super[k] == i && !(trials_its()->broken >> k & 1)) return k;
    return -1;
}
int tm_gen_cap(const struct item* gen, int own_cap, int cap) {
    int most;
    if (super_of(gen) < 0) return cap;
    most = own_cap * 2 > cap ? own_cap * 2 : cap;
    return most < SUPER_CAP ? most : cap > SUPER_CAP ? cap : SUPER_CAP;
}
int tm_gen_wait(const struct item* gen, int ticks) { return super_of(gen) >= 0 ? ticks / SUPER_FAST : ticks; }
float tm_gen_takes(const struct item* gen) { return super_of(gen) >= 0 ? SUPER_TAKES : 1.0f; }
int tm_super_pay(void) { return __builtin_popcount(trials_its()->broken) * trials_bonus(SUPER_PAY); }
static void supers_step(void) {
    TrialState* t = trials_its();
    int i, k, n;
    if (!net_guest()) {
        if (!s_supers_picked) {
            s16 found[256];
            int want = 2 + trials_random(2);
            s_supers_picked = 1;
            for (i = n = 0; i < NumItems && n < COUNT(found); i++)
                if (working(&Items[i]) && !Items[i].minoff && Items[i].data.gen.ai != 15) found[n++] = (s16)i;
            for (k = 0; k < SUPER_GENS; k++) {
                t->super[k] = -1;
                if (k >= want || n == 0) continue;
                i = trials_random(n);
                t->super[k] = found[i];
                found[i] = found[--n];
            }
            host_log("trials: super generators %d %d %d\n", t->super[0], t->super[1], t->super[2]);
            net_trials_say();
        }
        for (k = 0; k < SUPER_GENS; k++)
            if (t->super[k] >= 0 && t->super[k] < NumItems && !(t->broken >> k & 1) && !working(&Items[t->super[k]])) {
                t->broken |= (u8)(1 << k);
                net_trials_say();
            }
    }
    for (k = 0; k < SUPER_GENS; k++) {   /* larger, and glowing */
        Item* g = t->super[k] >= 0 && t->super[k] < NumItems ? &Items[t->super[k]] : NULL;
        mbnode* node = g != NULL && working(g) ? g->objgrp.node : NULL;
        if (node == NULL) {
            if (g != NULL && s_super_lit[k] != NULL && s_super_lit[k] == g->objgrp.node) {   /* what is left of it looks as always */
                MBTreeSetAmbientAdd(s_super_lit[k], 0, 1);
                s_super_lit[k]->scale[0] = s_super_lit[k]->scale[1] = s_super_lit[k]->scale[2] = 1.0f;
            }
            s_super_lit[k] = NULL;
            continue;
        }
        MBTreeSetFlags(node, 8, 0);
        node->scale[0] = node->scale[1] = node->scale[2] = 1.35f;
        MBTreeSetAmbientAdd(node, (s32)(60 + 40 * __builtin_sinf(trials_secs() * 3.0f + k)), 1);
        s_super_lit[k] = node;
    }
    if (t->broken != s_broken_told) {
        if (__builtin_popcount(t->broken) > __builtin_popcount((unsigned)s_broken_told)) AudioPickup(0);   /* what it brought stands beside the symbol at the top */
        s_broken_told = t->broken;
    }
}

/* ---- Hot Potato ---- the host moves them; every PC counts on by itself between two words of the host's ---- */
static f32 s_pot_lies[POTATOES], s_pot_held[POTATOES], s_pot_wait;
static int s_pot_tick[POTATOES];
static f32 pot_part(int passes) { return POT_HURT * (passes + 1) < POT_MOST ? POT_HURT * (passes + 1) : POT_MOST; }
static const f32* pot_at(const TrialPotato* p) {
    if (p->kind == POT_HERO && p->who < NPLAYERS) return players[p->who].pos;
    if (p->kind == POT_ENEMY && p->who < ENEMY_SLOTS) return enemies[p->who].objgrp.worldmat[3];
    return p->at;
}
static void pot_drop(const f32* at) {
    TrialState* t = trials_its();
    int k;
    for (k = 0; k < POTATOES && t->pot[k].kind != POT_NONE; k++) {}
    if (k == POTATOES) return;
    memset(&t->pot[k], 0, sizeof t->pot[k]);
    memcpy(t->pot[k].at, at, sizeof t->pot[k].at);
    t->pot[k].kind = POT_GROUND;
    t->pot[k].last = -1;
    s_pot_lies[k] = s_pot_held[k] = 0;
    s_pot_wait = POT_APART;
    net_trials_say();
}
static void pot_blast(const f32* at, f32 part) {   /* every PC hurts its own */
    f32 pos[3] = {at[0], at[1] + 0.5f, at[2]};
    int i;
    SuicideExplosion(pos, 0.0f);
    AudioBarrelExplode(pos);
    for (i = 0; i < NPLAYERS; i++)
        if (own(i) && apart(players[i].pos, at) < POT_REACH) hurt_part(i, part, 0x20);
    blast_enemies(at, POT_REACH, 1.5f * part);
}
static void pot_to(TrialPotato* p, int k, int kind, int who) {
    int armed = p->secs > 0;
    p->last = (signed char)(p->kind == POT_GROUND ? -1 : p->kind == POT_ENEMY ? 100 : p->who);   /* 100: any enemy, slots don't fit */
    if (armed && p->kind != POT_GROUND && p->passes < 200) p->passes++;
    if (!armed) p->secs = POT_SECS;
    p->kind = (u8)kind;
    p->who = (u8)who;
    s_pot_held[k] = 0;
    if (kind == POT_HERO) AudioItSwap(players[who].col_pos);
    net_trials_say();
}
static int pot_near(TrialPotato* p, f32 held, const f32* at, int* kind) {   /* who touches it: a hero first */
    int i;
    for (i = 0; i < NPLAYERS; i++) {
        if (!standing(i) || (p->kind == POT_HERO && p->who == i)) continue;
        if (__builtin_fabsf(players[i].pos[1] - at[1]) < 4.0f && apart(players[i].pos, at) < players[i].col_radius + 2.0f) {
            *kind = POT_HERO;
            return i;
        }
    }
    if (p->kind == POT_ENEMY && held < 3.0f) return -1;   /* or it would never stop in a crowd of enemies */
    for (i = 0; i < NumEnemies && i < ENEMY_SLOTS; i++)
        if (fights(i) && !(p->kind == POT_ENEMY && p->who == i) && apart(enemies[i].objgrp.worldmat[3], at) < 2.5f) {
            *kind = POT_ENEMY;
            return i;
        }
    return -1;
}
static void potatoes_step(void) {
    TrialState* t = trials_its();
    int k;
    s_pot_wait -= SPF;
    for (k = 0; k < POTATOES; k++) {
        TrialPotato* p = &t->pot[k];
        f32 at[3];
        int who, kind = 0;
        if (p->kind == POT_NONE) continue;
        memcpy(at, pot_at(p), sizeof at);
        if (p->secs > 0) {
            p->secs -= SPF * (1.0f + POT_FASTER * p->passes);
            if ((int)p->secs != s_pot_tick[k]) {
                s_pot_tick[k] = (int)p->secs;
                if (p->kind == POT_HERO && !net_remote(p->who)) AudioHeartBeat(p->who);
            }
        }
        if (net_guest()) {
            if (p->secs < 0) p->secs = 0.01f;   /* the host says when */
            continue;
        }
        s_pot_held[k] += SPF;
        if (p->secs < 0) {
            f32 part = pot_part(p->passes);
            memset(p, 0, sizeof *p);
            net_trials_event(TE_BLAST, 0, 0, part, at);
            net_trials_say();
            pot_blast(at, part);
            continue;
        }
        if ((p->kind == POT_HERO && !standing(p->who)) || (p->kind == POT_ENEMY && !fights(p->who))) {   /* it falls from them, and goes on counting */
            memcpy(p->at, at, sizeof p->at);
            p->kind = POT_GROUND;
            s_pot_lies[k] = 0;
            s_pot_held[k] = 0;
            net_trials_say();
            continue;
        }
        if (p->kind == POT_GROUND && p->secs == 0 && (s_pot_lies[k] += SPF) > POT_LIES) {
            memset(p, 0, sizeof *p);
            net_trials_say();
            continue;
        }
        if (s_pot_held[k] < 0.6f || (who = pot_near(p, s_pot_held[k], at, &kind)) < 0) continue;
        if (s_pot_held[k] < 1.0f && (kind == POT_HERO ? p->last == who : p->last == 100)) continue;   /* not straight back */
        pot_to(p, k, kind, who);
    }
}

/* ---- Stay Close ---- each hero with the next one, who with the next... ---- */
static f32 s_far[NPLAYERS], s_far_hurt[NPLAYERS];
static int next_of(int num) {
    int i;
    for (i = num + 1; i < NPLAYERS; i++)
        if (standing(i)) return i;
    return -1;
}
static void close_step(void) {
    int i, k, far[NPLAYERS] = {0};
    for (i = 0; i < NPLAYERS; i++) {
        if (!standing(i) || (k = next_of(i)) < 0 || apart(players[i].pos, players[k].pos) < CLOSE_FAR) continue;
        far[i]++;
        far[k]++;
    }
    for (i = 0; i < NPLAYERS; i++) {
        s_far[i] = far[i] ? s_far[i] + SPF : 0;
        if (s_far[i] < CLOSE_WAIT || !own(i)) continue;
        if ((s_far_hurt[i] -= SPF) > 0) continue;
        s_far_hurt[i] = 1.0f;
        hurt_part(i, CLOSE_HURT, 0);
    }
}

/* ---- Darkness ---- */
static f32 s_turbo_was[NPLAYERS], s_turbo_light[NPLAYERS];
static struct { f32 at[3], secs; } s_light[12];
void tm_magic(const float* at) {
    int i, k = 0;
    if (!trials_on(TR_DARK)) return;
    for (i = 0; i < COUNT(s_light); i++)
        if (s_light[i].secs < s_light[k].secs) k = i;
    memcpy(s_light[k].at, at, sizeof s_light[k].at);
    s_light[k].secs = LIGHT_SECS;
}
static void light_step(void) {
    int i;
    for (i = 0; i < NPLAYERS; i++) {   /* an attack with turbo empties a good part of the meter at once; another PC's hero has one too */
        f32 now = players[i].power_target;
        if (standing(i) && now < s_turbo_was[i] - 8.0f) s_turbo_light[i] = LIGHT_SECS;
        else if (s_turbo_light[i] > 0) s_turbo_light[i] -= SPF;
        s_turbo_was[i] = now;
    }
    for (i = 0; i < COUNT(s_light); i++) s_light[i].secs -= s_light[i].secs > 0 ? SPF : 0;
}
static f32 depth_of(const f32* pos) {   /* from the camera, straight ahead */
    const f32* m = (const f32*)&MboxWinPtr->worldcammat;
    return (pos[0] - m[12]) * m[8] + (pos[1] - m[13]) * m[9] + (pos[2] - m[14]) * m[10];
}
static int in_view(const f32* pos, f32 reach, f32* out) {   /* its middle and size, 1 = half of the picture; one of the picture, or of a window's */
    const f32* m = (const f32*)&MboxWinPtr->worldcammat;
    f32 d[3], x, y, z, wide;
    int j;
    for (j = 0; j < 3; j++) d[j] = pos[j] - m[12 + j];
    z = d[0] * m[8] + d[1] * m[9] + d[2] * m[10];
    if (z <= 1.0f) return 0;
    x = d[0] * m[0] + d[1] * m[1] + d[2] * m[2];
    y = d[0] * m[4] + d[1] * m[5] + d[2] * m[6];
    if (gfx_sub_share() > 0) {
        wide = z * MboxWinPtr->hvam * gVpScaleY;
        out[0] = x / wide;
        out[1] = y / (z * MboxWinPtr->vvam);
        out[2] = reach / wide;
        out[3] = reach / (z * MboxWinPtr->vvam);
    } else {
        f32 a[4], b[4], at[4] = {pos[0], pos[1], pos[2], 1}, side[4] = {pos[0] + reach * m[0], pos[1] + reach * m[1], pos[2] + reach * m[2], 1};
        MBWorldToScreen(a, at);
        MBWorldToScreen(b, side);
        wide = 256.0f * gfx_wide_factor();
        out[0] = (a[0] - 256.0f) / wide;
        out[1] = 1.0f - a[1] / 192.0f;
        out[2] = __builtin_fabsf(b[0] - a[0]) / wide;
        out[3] = out[2] * gfx_aspect();
    }
    out[3] *= 0.8f;   /* a circle on the floor, seen from above and behind */
    return 1;
}
static void tm_darkness(void) {
    f32 spot[NPLAYERS + COUNT(s_light)][4];
    int i, n = 0;
    if (!trials_on(TR_DARK) || game_mode != MG_PLAY || trig_cam_active != 0) return;
    for (i = 0; i < NPLAYERS; i++)
        if (players[i].state == 1 || players[i].state == 4 || players[i].state == 5) {
            f32 more = s_turbo_light[i] / (0.5f * LIGHT_SECS);
            n += in_view(players[i].pos, LIGHT_HERO + LIGHT_TURBO * (more > 1 ? 1 : more), spot[n]);
        }
    for (i = 0; i < COUNT(s_light); i++)
        if (s_light[i].secs > 0) {
            f32 left = s_light[i].secs / (0.5f * LIGHT_SECS);
            n += in_view(s_light[i].at, LIGHT_MAGIC * (left > 1 ? 1 : left), spot[n]);
        }
    if (n == 0 && end_of_stage != 0) return;
    gfx_darkness(spot, n, 0.95f);
}

/* ---- the chain of Stay Close and the hot potatoes: part of the 3D view, so the panels and texts lie over them ---- */
#define LINK_LONG 0.7f         /* units from one link to the next */
#define LINK_WIDE 1.1f         /* its picture; the link itself takes half of that */
#define LINK_ROOM 1.5f         /* how much longer its picture is than its step, so one goes through the next */
#define POT_WIDE 2.2f
static GfxSprite s_seen[640];
static int s_seen_n;
static void show(int art, f32 x, f32 y, f32 w, f32 h, f32 turn, f32 seen, f32 deep) {   /* deep: from the camera, so what stands before it hides it */
    GfxSprite* s = &s_seen[s_seen_n];
    if (s_seen_n >= COUNT(s_seen) || !(x > -1.5f && x < 1.5f && y > -1.5f && y < 1.5f)) return;
    s->which = ICON_SPRITES + SPRITE_WORLD + art;
    s->x = x, s->y = y, s->w = w, s->h = h, s->turn = turn, s->seen = seen, s->deep = deep;
    s_seen_n++;
}
static void chain_at(const f32* a, const f32* b, f32 full, f32 sag, f32 along, f32* out) {   /* along: units from its middle */
    f32 t = 0.5f + along / full;
    int c;
    for (c = 0; c < 3; c++) out[c] = a[c] + (b[c] - a[c]) * t;
    out[1] += 2.8f - sag * 4 * t * (1 - t);
}
static void chain(const f32* a, const f32* b) {   /* iron, gold when it gets tight, red-hot when it is too long; it hangs less and less */
    f32 full = apart(a, b), off = full / CLOSE_FAR, sag = off < 1 ? 1.8f * (1 - off) : 0;
    int heat = off < 0.65f ? 0 : off < 1 ? 1 : 2, half = (int)(full / 2 / LINK_LONG - 0.5f), side, j;
    static const f32 seen[3] = {0.30f, 0.36f, 0.42f};   /* you should notice it, not look at it */
    if (full < 1.5f * LINK_LONG) return;
    if (half > 44) half = 44;
    for (side = 0; side < 2; side++)   /* those seen from the side go through the others: over them */
        for (j = -half; j <= half; j++) {
            f32 p[3], q[3], u[4], v[4], wide, high, x, y, deep;
            if ((j & 1) != side) continue;
            chain_at(a, b, full, sag, (j - 0.5f) * LINK_LONG, p);
            chain_at(a, b, full, sag, (j + 0.5f) * LINK_LONG, q);
            deep = depth_of(p);
            if (!in_view(p, LINK_WIDE, u) || !in_view(q, LINK_WIDE, v) || u[2] <= 0) continue;
            high = (u[3] + v[3]) / 1.6f;
            wide = u[3] / (0.8f * u[2]);   /* the picture's width through its height */
            x = (v[0] - u[0]) * wide, y = v[1] - u[1];
            if (x < 0) x = -x, y = -y;     /* lit from above both ways */
            if (gfx_sub_share() > 0 && high < 0.05f) high = 0.05f;
            show(WORLDART_LINK + 2 * heat + side, (u[0] + v[0]) / 2, (u[1] + v[1]) / 2, LINK_ROOM * __builtin_sqrtf(x * x + y * y) + 0.12f * high, high, __builtin_atan2f(y, x), seen[heat], deep);
        }
}
/* a thin line of light on the floor, as far as a general's crown reaches: it breathes slowly */
#define CROWN_PARTS 96
static void crown_ring(const f32* mid) {
    f32 seen = 0.40f + 0.08f * __builtin_sinf(trials_secs() * 2.0f), was[4], now[4], old = 0;
    int k, had = 0;
    for (k = 0; k <= CROWN_PARTS; k++) {
        f32 turn = 6.2832f * k / CROWN_PARTS, p[3] = {mid[0] + CROWN_REACH * __builtin_sinf(turn), mid[1] + 0.4f, mid[2] + CROWN_REACH * __builtin_cosf(turn)};
        f32 deep = depth_of(p) - 1.5f;   /* a little nearer, or the floor would cut its lower half */
        int has = in_view(p, 1.3f, now) && now[2] > 0 && deep > 1;
        if (has && had) {
            f32 wide = now[3] / (0.8f * now[2]), x = (now[0] - was[0]) * wide, y = now[1] - was[1], high = (now[3] + was[3]) / 1.6f;
            show(WORLDART_GLOW, (now[0] + was[0]) / 2, (now[1] + was[1]) / 2, 1.01f * __builtin_sqrtf(x * x + y * y), high, __builtin_atan2f(y, x), seen, (deep + old) / 2);
        }
        memcpy(was, now, sizeof was);
        had = has, old = deep;
    }
}
static void pot_place(const TrialPotato* p, f32* out) {   /* on the back of whoever has it */
    f32 m[16], up, back;
    int c;
    memcpy(out, p->at, sizeof p->at);
    out[1] += 1.0f;
    if (p->kind == POT_HERO && p->who < NPLAYERS) {
        const Player* pp = &players[p->who];
        GetWorldMat(pp->node, m, NULL);
        up = 3.6f, back = 1.3f;
    } else if (p->kind == POT_ENEMY && p->who < ENEMY_SLOTS) {
        const Enemy* e = &enemies[p->who];
        memcpy(m, e->objgrp.worldmat, sizeof m);
        up = 1.3f * e->hht, back = 0.6f * e->rad + 0.3f;
    } else return;
    for (c = 0; c < 3; c++) out[c] = m[12 + c] + up * m[4 + c] - back * m[8 + c];
}
static void potato(const TrialPotato* p) {   /* it pulses red, faster and faster */
    f32 pos[3], spot[4], size, hot = 0, least = gfx_sub_share() > 0 ? 0.11f : 0.055f;
    pot_place(p, pos);
    if (!in_view(pos, POT_WIDE, spot)) return;
    size = spot[3] / 0.8f;
    if (size > 1.0f) return;
    if (size < least) size = least;
    if (p->secs > 0) {
        hot = 0.5f + 0.5f * __builtin_sinf(6.2832f * (p->secs < 4 ? 3 : 1.5f) * p->secs);
        size *= 1 + 0.16f * hot;
        hot = 0.35f + 0.65f * hot;
    }
    show(WORLDART_POTATO, spot[0], spot[1], size, size, 0, 1, depth_of(pos));
    show(WORLDART_POTATO_HOT, spot[0], spot[1], size, size, 0, hot, depth_of(pos));
}
void tm_world(void) {
    int i, k;
    tm_darkness();
    if (!trials_playing() || game_mode != MG_PLAY || trig_cam_active != 0) return;
    s_seen_n = 0;
    if (trials_on(TR_CLOSE))
        for (i = 0; i < NPLAYERS; i++)
            if (standing(i) && (k = next_of(i)) >= 0) chain(players[i].pos, players[k].pos);
    if (trials_on(TR_GENERALS))
        for (i = 0; i < BIGS; i++)
            if (general(i)) crown_ring(CritterInsts[i].worldpos);
    if (trials_on(TR_POTATO))
        for (k = 0; k < POTATOES; k++)
            if (trials_its()->pot[k].kind != POT_NONE) potato(&trials_its()->pot[k]);
    gfx_sprites(s_seen, s_seen_n);
}

/* ---- all of it ---- */
void tm_level(int anew) {
    TrialState* t = trials_its();
    int i;
    for (i = 0; i < RINGS; i++) s_ring[i].left = 0;   /* the effects went with the last level */
    s_ring_model = MBOX_FindObject_Sub("EXPRINGNSRING", -1, -1, -1);
    s_trap_hits = 0;
    memset(s_has, 0, sizeof s_has);
    memset(s_shots, 0, sizeof s_shots);
    memset(s_drops, 0, sizeof s_drops);
    memset(s_cloud, 0, sizeof s_cloud);
    memset(s_choke, 0, sizeof s_choke);
    memset(s_meteor, 0, sizeof s_meteor);
    memset(s_far, 0, sizeof s_far);
    memset(s_far_hurt, 0, sizeof s_far_hurt);
    memset(s_light, 0, sizeof s_light);
    memset(s_turbo_light, 0, sizeof s_turbo_light);
    memset(s_turbo_was, 0, sizeof s_turbo_was);
    memset(s_super_lit, 0, sizeof s_super_lit);
    memset(s_pot_lies, 0, sizeof s_pot_lies);
    memset(s_pot_held, 0, sizeof s_pot_held);
    s_pot_wait = 0;
    s_next_meteor = 8.0f;
    s_death_node = NULL;
    s_death_red = 0;
    if (anew) {
        s_supers_picked = 0;
        s_broken_told = 0;
    }
    if (!net_guest()) memset(t->pot, 0, sizeof t->pot);
}
void tm_step(void) {
    static int looked;
    if (s_ring_model == -1 && !looked++) s_ring_model = MBOX_FindObject_Sub("EXPRINGNSRING", -1, -1, -1);   /* the level's models came after tm_level */
    if (trials_secs() < 0.1f) looked = 0;
    if (trials_on(TR_TRAPS)) traps_step();
    if (trials_on(TR_PICKPOCKETS)) drops_step();
    if (trials_need_death()) death_step();
    if (trials_on(TR_CURSED)) cloud_step();
    if (trials_on(TR_METEORS)) meteors_step();
    if (trials_on(TR_SUPER_GEN)) supers_step();
    if (trials_on(TR_POTATO)) potatoes_step();
    if (trials_on(TR_CLOSE)) close_step();
    if (trials_on(TR_DARK)) light_step();
}
void tm_killed(int slot) {
    const Enemy* e = &enemies[slot];
    if (slot < 0 || slot >= ENEMY_SLOTS) return;
    drop(slot, e->objgrp.worldmat[3]);
    if (e->type < 0 || e->type >= 27) return;
    if (trials_on(TR_CURSED) && (trials_hash(slot) >> 8) % CLOUD_ONE_IN == 0) cloud_add(e->objgrp.worldmat[3]);
    if (trials_on(TR_POTATO) && !net_guest() && s_pot_wait <= 0 && trials_random(POT_ONE_IN) == 0) pot_drop(e->objgrp.worldmat[3]);
}
void tm_gone(int slot) { if (slot >= 0 && slot < ENEMY_SLOTS) drop(slot, enemies[slot].objgrp.worldmat[3]); }
void tm_new(int slot) { if (slot >= 0 && slot < ENEMY_SLOTS) s_has[slot] = 0; }

void tm_event(int peer, int what, int who, int slot, float a, const float* at) {
    if (what == TE_STOLEN || what == TE_DRY || (what == TE_TRAP && !net_guest())) {   /* a guest about its own hero */
        if (net_guest() || !net_remote(who) || net_owner(who) != peer) return;
        if (what == TE_DRY) tm_say_dry(who);
        else if (what == TE_TRAP) {
            if (trials_on(TR_TRAPS) && game_mode == MG_PLAY) trap_count();
        }
        else if (trials_on(TR_PICKPOCKETS) && slot < COUNT(s_has) && a >= 1 && a <= STEAL && s_has[slot] + a <= 2 * STEAL_MOST) s_has[slot] = (s16)(s_has[slot] + a);
        return;
    }
    if (!net_guest() || game_mode != MG_PLAY) return;
    if (what == TE_TRAP && trials_on(TR_TRAPS) && slot >= 1) {
        s_trap_hits = slot;
        s_trap_secs = TRAP_SECS;
    }
    if (what == TE_METEOR && trials_on(TR_METEORS)) meteor_add(at, a);
    if (what == TE_BLAST && trials_on(TR_POTATO) && a > 0 && a <= POT_MOST) pot_blast(at, a);
    if (what == TE_LOSES && trials_on(TR_PICKPOCKETS) && !net_remote(who) && a >= 1 && a <= STEAL) {
        int take = players[who].gold < (int)a ? players[who].gold : (int)a;
        if (take <= 0) return;
        players[who].gold -= take;
        add_got_it(who, GOT_STOLEN, -take);
        AudioJunk(who);
    }
}

/* ---- what is seen over the 3D view ---- */
static void over(const f32* at, f32 high, f32 size, int which) {   /* a picture that stands in the world, size in its units */
    if (gfx_sub_share() > 0) {   /* a window of Party Cameras: smaller, so not too small in it */
        f32 pos[3] = {at[0], at[1] + high, at[2]}, spot[4], big;
        if (!in_view(pos, size, spot)) return;
        big = spot[3] / 0.8f;
        if (big > 1.0f || spot[0] < -1.1f || spot[0] > 1.1f || spot[1] < -1.1f || spot[1] > 1.1f) return;
        trialshow_window(which, spot[0], spot[1], big < 0.12f ? 0.12f : big);
        return;
    }
    f32 pos[4] = {at[0], at[1] + high, at[2], 1.0f}, top[4] = {at[0], at[1] + high + size, at[2], 1.0f}, a[4], b[4], tall, side = 256.0f * gfx_wide_factor() + 40;
    MBWorldToScreen(a, pos);
    MBWorldToScreen(b, top);
    tall = __builtin_fabsf(a[1] - b[1]);
    if (!(a[0] > 256 - side && a[0] < 256 + side && a[1] > -20 && a[1] < 404) || tall < 1 || tall > 200) return;
    if (tall < 9) tall = 9;
    trialshow_sprite(which, a[0], a[1], tall, 1.0f);
}
static f32 far_from_all(const f32* at) {   /* the nearest hero */
    f32 near = 1e9f;
    int i;
    for (i = 0; i < NPLAYERS; i++)
        if (standing(i) && apart(players[i].pos, at) < near) near = apart(players[i].pos, at);
    return near;
}
void tm_draw(void) {
    TrialState* t = trials_its();
    int i, k;
    if (!trials_playing()) return;
    if (trials_on(TR_GENERALS))
        for (i = 0; i < BIGS; i++)
            if (general(i)) over(CritterInsts[i].worldpos, CritterInsts[i].hdr->hht * 2.0f + 1.0f, 2.2f, SPRITE_CROWN);
    if (trials_on(TR_SUPER_GEN))
        for (k = 0; k < SUPER_GENS; k++)
            if (t->super[k] >= 0 && t->super[k] < NumItems && working(&Items[t->super[k]]) && !Items[t->super[k]].minoff && far_from_all(Items[t->super[k]].objgrp.worldmat[3]) < 45.0f)
                over(Items[t->super[k]].objgrp.worldmat[3], Items[t->super[k]].info->info.height > 4.0f ? 8.0f : 6.4f, 2.2f, SPRITE_CROWN);   /* on top of the tall ones, and of the low ones */
}
void tm_draw_window(void) {
    TrialState* t = trials_its();
    int k;
    tm_draw();
    if (!trials_playing() || !trials_on(TR_POTATO)) return;
    for (k = 0; k < POTATOES; k++) {   /* the countdown, as tm_frame writes it in the main view */
        const TrialPotato* p = &t->pot[k];
        const f32* at = pot_at(p);
        f32 pos[3] = {at[0], at[1] + (p->kind == POT_GROUND ? 4.2f : 9.0f), at[2]}, spot[4];
        int n = (int)(p->secs + 0.99f);
        if (p->kind == POT_NONE || p->secs <= 0 || !in_view(pos, 1.0f, spot)) continue;
        if (n > 9) trialshow_window(SPRITE_DIGIT + n / 10 % 10, spot[0] - 0.045f, spot[1], 0.15f);
        trialshow_window(SPRITE_DIGIT + n % 10, spot[0] + (n > 9 ? 0.045f : 0), spot[1], 0.15f);
    }
}
void tm_frame(void) {
    TrialState* t = trials_its();
    char text[8];
    int k;
    if (!trials_playing()) return;
    if (trials_on(TR_CLOSE)) trialshow_world_make(WORLDART_LINK, 6);
    if (trials_on(TR_GENERALS)) trialshow_world_make(WORLDART_GLOW, 1);
    if (trials_on(TR_POTATO)) trialshow_world_make(WORLDART_POTATO, WORLDART_LINK);
    if (trials_on(TR_POTATO))
        for (k = 0; k < POTATOES; k++) {
            const TrialPotato* p = &t->pot[k];
            if (p->kind == POT_NONE || p->secs <= 0) continue;
            snprintf(text, sizeof text, "%d", (int)(p->secs + 0.99f));
            trials_label(pot_at(p), p->kind == POT_GROUND ? 3.6f : 8.4f, 7, 0.6f, text);
        }
}
