/* The rewards bought with Garm's Seals: rewards.h. */
#include "common.h"
#include "code/game/clock.h"
#include "code/game/gamedefs.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/options.h"
#include "code/game/player.h"
#include "code/game/psfx.h"
#include "game/gamemode.h"
#include "host.h"
#include "net_game.h"
#include "prices.h"
#include "rewards.h"
#include "trials.h"
#include "achieve.h"
#include <stdio.h>
#include <string.h>

int pc_cutscene(void);
int pc_hero_file_of(int num);
void PlayerUpdateAtts(Player* pp, s32 alttype, PlayerSaveAttributes* atts);
void PlayerAddPowerup(Player* pp, s32 type, s32 properties, f32 value, f32 duration);
s32 heal_player(Player* pp, f32 amt);
f32 player_max_health(Player* pp);
extern s32 trig_cam_active;

#define NPLAYERS 8
static const struct { const char *name, *key; int first, rise, every, most; float step, base; const char *unit, *about, *next; } s_kind[REWARDS] = { REWARD_PRICES };
static const struct { const char* name; int price, type; unsigned flags; float uses, seconds; const char* about; } s_item[] = { ENDLESS_PRICES };
#define ITEMS (int)(sizeof s_item / sizeof s_item[0])
typedef char at_most_32_items[ITEMS <= 32 ? 1 : -1];

typedef char room_for_the_parts[REWARDS <= SENT_PARTS ? 1 : -1];

static struct { u16 n[REWARDS]; unsigned endless; int potions; f32 xp_part, gold_part, unhurt; } s_own[NPLAYERS];
#define HERO(num) ((num) >= 0 && (num) < NPLAYERS)

/* ---- what they do ---- */
static float rewards_with(int kind, int steps) {
    float v = s_kind[kind].base + steps * s_kind[kind].step;
    return (kind == RW_XP || kind == RW_GOLD) && v > RATE_MOST ? RATE_MOST : v;
}
float rewards_has(int num, int kind) { return rewards_with(kind, HERO(num) ? s_own[num].n[kind] : 0); }
int rewards_most_keys(int num) { return (int)rewards_has(num, RW_KEYS); }
int rewards_most_potions(int num) { return (int)rewards_has(num, RW_POTIONS); }
static f32 level_health(const Player* p);
float rewards_health(int num) {
    if (HERO(num) && trials_shut(num)) {   /* what was bought can't be read yet: the hero keeps what they have */
        f32 over = players[num].health - level_health(&players[num]);
        return over < 0 ? 0 : over > 90000 ? 90000 : over;
    }
    return rewards_has(num, RW_HEALTH);
}
float rewards_full_health(const Player* p) { return level_health(p) + rewards_health(p->index); }
float rewards_stat(int num, int kind) { return rewards_has(num, kind); }
float rewards_range(int num) { return 1.0f + 0.01f * rewards_has(num, RW_RANGE); }
float rewards_turbo(int num) { return 1.0f + 0.01f * rewards_has(num, RW_TURBO); }
/* the game's ranges go with a stat from 0 to 1000: the same line goes on */
float rewards_stat_most(float most, float least, float stat) { return stat <= 999.0f ? most : least + 0.001f * stat * (most - least); }

float rewards_walk(int num, float walk, float most, float least) {
    float ends = rewards_stat_most(most, least, SPEED_ENDS), fast = walk + 0.001f * ENDLESS_WALK * (most - least);
    int i;
    if (!HERO(num) || walk >= ends) return walk;
    for (i = 0; i < ITEMS; i++)
        if (s_item[i].type == 9 && s_item[i].flags == 0x10000 && (s_own[num].endless >> i & 1)) return fast < ends ? fast : ends;
    return walk;
}

static int more(int num, int kind, int amount, f32* part) {   /* what doesn't make a whole one is kept for the next */
    int whole;
    if (!HERO(num) || amount <= 0 || s_own[num].n[kind] == 0) return amount;
    *part += amount * 0.01f * rewards_has(num, kind);
    whole = (int)(*part + 0.001f);
    *part -= whole;
    return amount + whole;
}
int rewards_xp(int num, int xp) { return HERO(num) ? more(num, RW_XP, xp, &s_own[num].xp_part) : xp; }
int rewards_gold(int num, int gold) { return HERO(num) ? more(num, RW_GOLD, gold, &s_own[num].gold_part) : gold; }

static void heal(int num, f32 amount) {   /* only a PC's own heroes: the others' health is their PCs' */
    Player* p = &players[num];
    s32 was = (s32)p->health;
    if (amount <= 0 || net_remote(num) || p->state != 1 || p->health <= 0) return;
    heal_player(p, amount);
    if ((s32)p->health != was) WritePlayerInfo(num);
}
void rewards_steal(int num, float dealt) {
    achieve_hit(num);
    if (HERO(num) && s_own[num].n[RW_STEAL] != 0) heal(num, dealt * 0.01f * rewards_has(num, RW_STEAL));
}
void rewards_hurt(int num) {
    if (HERO(num)) s_own[num].unhurt = 0;
}
static int steps_of(int kind, int n) {   /* read from a file or another PC */
    int most = s_kind[kind].most;
    return n < 0 ? 0 : n > most ? most : n;
}
void rewards_frame(void) {
    int i;
    if (game_mode != MG_PLAY || CurWorld == 13 || start_of_stage != 0 || end_of_stage != 0 || (paused | help) != 0 || optmenu_active != 0 ||
        trig_cam_active != 0 || pc_cutscene()) return;
    for (i = 0; i < NPLAYERS; i++)
        if ((s_own[i].unhurt += SPF) >= HEAL_AFTER && s_own[i].n[RW_HEAL] != 0) heal(i, player_max_health(&players[i]) * 0.01f * rewards_has(i, RW_HEAL) * SPF);
}

static int item_of(int type, unsigned flags) {
    int i;
    for (i = 0; i < ITEMS; i++)
        if (s_item[i].type == type && s_item[i].flags == flags) return i;
    return -1;
}
int rewards_endless(int num, int type, unsigned flags) {
    int i;
    if (!HERO(num) || (s_own[num].endless == 0 && !trials_shut(num))) return 0;
    i = item_of(type, flags);
    if (trials_shut(num)) return i >= 0;   /* not known yet: none of them runs down until then */
    return i >= 0 && (s_own[num].endless >> i & 1);
}

/* ---- the hero's own file ---- Versions before 1.1.0 read it too, and more than 9 potions would crash 1.0.0. So the file holds what
 * they know, and the rest is in the bytes behind the class's items, which no version reads or changes. It counts only on top of
 * a full 9 (or full health): what was used up in an older version is gone. */
#define MARK 0xE7
void pc_autosave(s32 pidx);   /* player.c */
static f32 level_health(const Player* p) {
    f32 h = 100.0f * (p->level - 1) + 500.0f;
    return h > 9999.0f ? 9999.0f : h;
}
void rewards_store(Player* p, int c) {
    PlayerCharSave* s = &p->save.stuff[c];
    u8* x = s->powerup_states;
    f32 full = level_health(p);
    int potions = p->numpotions > 9 ? p->numpotions - 9 : 0, keys = p->keys > 9 ? p->keys - 9 : 0, i;
    int health = HERO(p->index) && (s_own[p->index].n[RW_HEALTH] != 0 || trials_shut(p->index)) && p->health > full ? (int)(p->health - full) : 0;
    if (x[0] == MARK) memset(x, 0, 7);
    if (potions + keys + health == 0) return;
    if (potions) s->potions = 9;
    if (keys) s->keys = 9;
    if (health) p->save.atts[c].health = full;
    x[0] = MARK;
    x[1] = (u8)(potions > 90 ? 90 : potions);
    x[2] = (u8)(keys > 90 ? 90 : keys);
    for (i = 0; i < 4; i++) x[3 + i] = (u8)(health >> (8 * i));
}
void rewards_fetch(Player* p, int c) {
    const u8* x = p->save.stuff[c].powerup_states;
    int health;
    if (p->numpotions > MOST_CARRIED) p->numpotions = MOST_CARRIED;
    if (x[0] != MARK) return;
    if (p->numpotions == 9) p->numpotions += x[1] > 90 ? 90 : x[1];
    if (p->keys == 9) p->keys += x[2] > 90 ? 90 : x[2];
    health = x[3] | x[4] << 8 | x[5] << 16;
    if (health > 90000) health = 90000;
    if (p->health >= level_health(p) - 0.5f) p->health += health;
}

/* ---- EXP Rate and Gold Rate for versions up to 1.1.0-beta3 ---- They know only steps of 25%. So the file and the message hold whole
 * ones in the old place and the rest beside it. The file also holds the Seals paid for that rest as Seals: an older version drops the
 * line "Parts=" when it saves, and the hero has them back instead. */
static int parts_of(int kind) { return kind == RW_XP || kind == RW_GOLD ? RATE_PARTS : 1; }
static int rest_of(int num, int kind) { return s_own[num].n[kind] % parts_of(kind); }
static int price_at(int kind, int n) { return s_kind[kind].first + s_kind[kind].rise * (n / s_kind[kind].every); }
static int whole_ones(int kind, int n) { return n < 0 || n > s_kind[kind].most ? steps_of(kind, n) : n * parts_of(kind); }   /* never too big for an int */
int rewards_refund(int num) {
    int kind, k, sum = 0;
    for (kind = 0; kind < REWARDS; kind++)
        for (k = 1; k <= rest_of(num, kind); k++) sum += price_at(kind, s_own[num].n[kind] - k);
    return sum;
}
static int parts_in(const char* text, int* xp, int* gold, int* paid) {
    const char* at = strstr(text, "\nParts=");
    return at != NULL && sscanf(at + 7, "%d,%d,%d", xp, gold, paid) == 3 && *xp >= 0 && *xp < RATE_PARTS && *gold >= 0 && *gold < RATE_PARTS && *paid >= 0;
}
int rewards_refunded(const char* text) {
    int xp, gold, paid;
    return parts_in(text, &xp, &gold, &paid) ? paid : 0;
}

/* ---- buying ---- */
const char* rewards_name(int kind) { return s_kind[kind].name; }
static void number(f32 v, const char* unit, char* out, int size) {
    if (v != (f32)(s32)v) snprintf(out, size, "%.1f%s", v, unit);
    else snprintf(out, size, "%d%s", (int)v, unit);
}
void rewards_value(int num, int kind, char* out, int size) {
    f32 v = rewards_has(num, kind);   /* for the stats the limit, not what the hero has */
    number((f32)(s32)(v * 10 + 0.5f) / 10, s_kind[kind].unit, out, size);
}
void rewards_about(int num, int kind, char* out, int size) {
    int n = s_own[num].n[kind];
    char adds[16];
    if (n >= s_kind[kind].most) {   /* there is no next step */
        snprintf(out, size, "%s", s_kind[kind].about);
        return;
    }
    number((f32)(s32)((rewards_with(kind, n + 1) - rewards_with(kind, n)) * 10 + 0.5f) / 10, s_kind[kind].unit, adds, sizeof adds);
    snprintf(out, size, s_kind[kind].next, adds);
}
int rewards_price(int num, int kind) {
    int n = s_own[num].n[kind];
    return n >= s_kind[kind].most ? -1 : price_at(kind, n);
}
static void bought(int num) {
    int file = pc_hero_file_of(num);
    PlayerUpdateAtts(&players[num], players[num].character, NULL);
    WritePlayerInfo(num);
    if (file >= 0) trials_hero_save(num, file);   /* Seals and reward in one go; a new hero's go with the first save */
    achieve_bought(num);
}
/* A higher limit for a stat brings no points: they are bought with gold, or come with levels. The game counts what a
 * character has beyond the limit (levels after 999) and only cuts it off when it shows the stat, so a higher limit would let it out.
 * Called before the limit goes up: what lies beyond it is dropped, for every character of the hero, as the limit is for all of them */
static int drop_beyond(int num, int kind) {
    Player* p = &players[num];
    int secret = p->character == 2 && p->hidden_code == player_sumner_desc, which = kind - RW_FIGHT, c, any = 0;
    f32 most = rewards_stat(num, kind);
    for (c = 0; c < 16; c++) {
        f32 *add = &p->save.atts[c].fight_add + which, *was = &p->save_backup.atts[c].fight_add + which;   /* fight, armor, magic, speed */
        int level = c == p->character && !secret ? p->level : ExpToLevel(p->save.atts[c].exp);
        f32 over = pc_class_stat(c, which, level) + *add - most;
        if (over <= 0 || *add <= 0) continue;
        *add = over < *add ? *add - over : 0;
        if (*was > *add) *was = *add;   /* the tower gives this one back to a hero who falls */
        any = 1;
    }
    return any;
}
int rewards_buy(int num, int kind, int steps) {
    int n = 0, dropped = 0;
    if (!HERO(num) || net_remote(num)) return 0;
    while (n < steps) {
        int price = rewards_price(num, kind);
        if (price < 0 || !trials_spend(num, price)) break;
        if (n == 0 && kind >= RW_FIGHT && kind <= RW_SPEED) dropped = drop_beyond(num, kind);
        s_own[num].n[kind]++;
        n++;
    }
    if (n > 0) {
        host_log("rewards: player %d buys %s, %d steps\n", num + 1, s_kind[kind].key, n);
        if (dropped) pc_autosave(num);   /* the points are in the hero's own file: with only the limit saved they would be back, and count */
        bought(num);
    }
    return n;
}
int rewards_any(int num) {
    int i, n = s_own[num].endless != 0;
    for (i = 0; i < REWARDS; i++) n |= s_own[num].n[i] != 0;
    return n;
}
int rewards_sold_out(int num, int* of) {
    int i, n = 0;
    *of = ITEMS;
    for (i = 0; i < REWARDS; i++) {
        if (rewards_closed(i)) continue;
        ++*of;
        n += s_own[num].n[i] >= s_kind[i].most;
    }
    for (i = 0; i < ITEMS; i++) n += s_own[num].endless >> i & 1;
    return n;
}
int rewards_closed(int kind) { return s_kind[kind].most == 0; }
const char* endless_about(int i) { return s_item[i].about; }
int endless_count(void) { return ITEMS; }
const char* endless_name(int i) { return s_item[i].name; }
int endless_price(int i) { return s_item[i].price; }
int endless_has(int num, int i) { return HERO(num) && (s_own[num].endless >> i & 1); }
int endless_buy(int num, int i) {
    Player* p = &players[num];
    int k;
    if (!HERO(num) || net_remote(num) || i < 0 || i >= ITEMS || endless_has(num, i) || !trials_spend(num, s_item[i].price)) return 0;
    s_own[num].endless |= 1u << i;
    for (k = 0; k < 11; k++)
        if (p->powerup[k].timeleft != 0.0f && p->powerup[k].type == s_item[i].type && p->powerup[k].specialflags == s_item[i].flags) break;
    if (k == 11) PlayerAddPowerup(p, s_item[i].type, (s32)s_item[i].flags, s_item[i].uses, s_item[i].seconds);
    host_log("rewards: player %d buys %s without end\n", num + 1, s_item[i].name);
    pc_autosave(num);   /* the item is in the hero's own file, and that would only be written when the tower is left */
    bought(num);
    return 1;
}

/* ---- the file beside the hero's (trials.c) ---- */
void rewards_clear(int num) {
    if (HERO(num)) memset(&s_own[num], 0, sizeof s_own[num]);
}
void rewards_read(int num, const char* text) {
    const char* at;
    char key[24];
    int i, n, type, xp, gold, paid;
    unsigned flags;
    for (i = 0; i < REWARDS; i++) {
        snprintf(key, sizeof key, "\nBuy%s=", s_kind[i].key);
        if ((at = strstr(text, key)) == NULL || sscanf(at + strlen(key), "%d", &n) != 1) continue;
        s_own[num].n[i] = (u16)steps_of(i, whole_ones(i, n));
    }
    if (parts_in(text, &xp, &gold, &paid)) {
        s_own[num].n[RW_XP] = (u16)steps_of(RW_XP, s_own[num].n[RW_XP] + xp);
        s_own[num].n[RW_GOLD] = (u16)steps_of(RW_GOLD, s_own[num].n[RW_GOLD] + gold);
    }
    if ((at = strstr(text, "\nEndless=")) == NULL) return;
    for (at += 9; sscanf(at, "%d:%x", &type, &flags) == 2; at++) {
        if ((i = item_of(type, flags)) >= 0) s_own[num].endless |= 1u << i;
        while (*at != 0 && *at != '\n' && *at != ',') at++;
        if (*at != ',') break;
    }
}
int rewards_write(int num, char* out, int size) {
    int i, n = 0, first = 1;
    out[0] = 0;
    for (i = 0; i < REWARDS; i++)
        if (s_own[num].n[i] / parts_of(i) != 0) n += snprintf(out + n, size - n, "Buy%s=%d\n", s_kind[i].key, s_own[num].n[i] / parts_of(i));
    if (rest_of(num, RW_XP) + rest_of(num, RW_GOLD) != 0) n += snprintf(out + n, size - n, "Parts=%d,%d,%d\n", rest_of(num, RW_XP), rest_of(num, RW_GOLD), rewards_refund(num));
    for (i = 0; i < ITEMS; i++) {
        if (!(s_own[num].endless >> i & 1)) continue;
        n += snprintf(out + n, size - n, "%s%d:%X", first ? "Endless=" : ",", s_item[i].type, s_item[i].flags);
        first = 0;
    }
    if (!first) n += snprintf(out + n, size - n, "\n");
    return n;
}

/* ---- online ---- */
void rewards_get(int num, unsigned short* steps, unsigned* endless) {
    int i;
    memset(steps, 0, REWARDS_SENT * sizeof *steps);
    for (i = 0; i < REWARDS; i++) steps[i] = (u16)(s_own[num].n[i] / parts_of(i));
    steps[SENT_PARTS] = (u16)(rest_of(num, RW_XP) + RATE_PARTS * rest_of(num, RW_GOLD));
    *endless = s_own[num].endless;
}
void rewards_got(int num, const unsigned short* steps, unsigned endless, int potions) {
    int i;
    for (i = 0; i < REWARDS; i++) s_own[num].n[i] = (u16)steps_of(i, whole_ones(i, steps[i]) + (steps[SENT_PARTS] >= RATE_PARTS * RATE_PARTS ? 0 : i == RW_XP ? steps[SENT_PARTS] % RATE_PARTS : i == RW_GOLD ? steps[SENT_PARTS] / RATE_PARTS : 0));
    s_own[num].endless = endless;
    s_own[num].potions = potions;
}
int rewards_seen_potions(int num, int sent) {
    int n = HERO(num) ? s_own[num].potions : 0;
    return sent == 9 && n > 9 && n <= MOST_CARRIED ? n : sent;
}
