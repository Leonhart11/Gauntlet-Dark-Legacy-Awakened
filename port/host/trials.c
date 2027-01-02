/* The random portal, its modifiers and the currency they pay (trials.h). Game code calls in here from small PLATFORM_PC hooks.
 *
 * The host (or whoever plays offline) picks the level and the modifiers when everybody stands on the portal. The trial counts
 * while that level is played: a secret level reached from it has no modifiers, and it goes on afterwards. The next time the
 * tower begins it is over, whether it was completed or not. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/atree.h"
#include "code/game/boss.h"
#include "code/game/bosscam.h"
#include "code/game/btext.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/action.h"
#include "code/game/enemy.h"
#include "code/game/glue.h"
#include "code/game/items.h"
#include "code/game/sounds.h"
#include "code/game/main.h"
#include "code/game/options.h"
#include "code/game/player.h"
#include "code/game/sfx.h"
#include "code/game/tower.h"
#include "code/game/world.h"
#include "code/game/worldcol.h"
#include "code/mb/mb_blit.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "game/gamemode.h"
#include "trials.h"
#include "trialmods.h"
#include "trialshow.h"
#include "prices.h"
#include "recolor.h"
#include "rewards.h"
#include "achieve.h"
#include "prestige.h"
#include "coop.h"
#include "gfx.h"
#include "host.h"
#include "net.h"
#include "net_game.h"
#include "online.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NPLAYERS 8
#define WORLD_SECRET 12
#define WORLD_TOWER 13
#define PORTAL_WAVE 0xE00            /* no world has this number: the exit's own, until a level is picked */
#define OVERRIDE_BASE 0x10000        /* gamemain.c WORLD_OVERRIDE_BASE */
#define RUSH_WAVE 0xE01
#define MOST_SEALS 9999999
#define MOST_GOLD 99999              /* player.c PlayerGiveGold */

extern s32 full_screen_inventory_up, messagebox_state;   /* message.c */
extern s32 PlayerWindowsHidden;      /* player.c */
extern s32 view_mode;
extern f32 unitmat[];   /* only for CopyMat4: it lies anywhere, and clang takes 16 bytes for granted in a memcpy */
s32 pc_cutscene(void);               /* bosscam.c */
s32 PlayerWaves(Player* pp, s32 wld);   /* tower.c */
void pc_trials_menu(int num);        /* options.c */
void pc_rewards_menu(int num);
void pc_tokens_menu(int num);
int pc_hero_file_of(int num);        /* player.c */
int pc_hero_end_read(int num, char* buf, int size, int tries);   /* port/sdk/card.c: 1 read, 0 there is none, -1 it can't be read */
int pc_hero_end_keep(int num);   /* a copy of a damaged one */
int pc_hero_end_write(int num, const void* buf, int size);

/* on the tower's open floor, both */
static const f32 s_portal_at[3] = {-14.0f, 0.5f, -24.0f};
static const f32 s_rush_at[3] = {20.0f, 0.5f, -24.0f};
/* where the heroes come out after a random level and after the boss rush: before that portal, clear of the scroll and the shops. Up to 8 stand as far as 4 to each
 * side of it (pmotion.c new_offset_start), and the portal reaches about 4 itself */
static const f32 s_back_at[2][3] = {{-14.0f, 0.0f, -13.5f}, {20.0f, 0.0f, -13.5f}};
static const f32 s_scroll_at[3] = {-7.5f, 0.0f, -26.0f};
static const f32 s_shop_at[3] = {-21.0f, 0.0f, -26.0f};
static const f32 s_token_at[3] = {-28.0f, 0.0f, -26.0f};
#define SCROLL_REACH 2.5f
#define SCROLL_LEAVE 4.0f            /* the menu opens again only for a hero who was this far away */
#define LABEL_NEAR 30.0f

static const struct { const char* name; int seals; } s_mods[TRIALS] = { MOD_PAY };

static TrialState s_trial;
enum { RED_ONE, BLACK_ONE, GROWER, THIEF };   /* s_trial.slot */
static int s_thieved;                /* he was caught in this level */
static int s_on;                     /* it is the trial's level that is played */
static int s_began;                  /* ... and has been since the portal: back from a secret level it only goes on */
static int s_paid;                   /* this level is completed and paid */
static f32 s_end;                    /* seconds the scroll at the end has been up */
static int s_finished, s_earned;     /* the level was finished, paid and saved as it came up; what each hero got */
static int s_ended;                  /* a guest: the host is back in the tower, but here it goes on until the level is left */
static int s_back;                   /* the last level was 1: a random one, 2: a fight of the boss rush, however it ended: the tower begins before that portal */
static const struct { const char* name; int world, seals; } s_boss[] = { RUSH_BOSSES };
#define BOSSES ((int)(sizeof s_boss / sizeof s_boss[0]))
static int s_rush_all;               /* what comes on top for the last of all the bosses */
static int s_run_paid;               /* the Seals of the boss rush so far */
static int s_rush, s_rush_pay;       /* the fight being played, by its number, and its pay: s_trial may tell of the next one already */
static int s_exit;                   /* the host: where its portal leads, 0: nobody has gone through yet */
static int s_last;                   /* the level picked before */
static void shut_frame(void);
/* how many levels each world has, its boss last. WorldNumLevels only knows the worlds loaded since the start, and says -1 for others */
int trials_levels(int world) {
    static const unsigned char n[12] = {0, 6, 6, 5, 5, 2, 2, 5, 4, 5, 6, 5};
    return world > 0 && world < 12 ? n[world] : 0;
}
/* the difficulty of what is being played: the trial's, or in the game's own levels the one that was chosen in the tower */
static int s_story = 1;
static int tier_now(void) {
    if (s_on) return s_trial.tier > 1 ? s_trial.tier : 1;
    return (game_mode & MODE_GROUP_GAME) && CurWorld != WORLD_TOWER ? s_story : 1;
}
static f32 tiers(int percent, int tier) { return 1.0f + 0.01f * percent * (tier - 1); }
float trials_tier_health(void) { return tiers(TIER_HEALTH, tier_now()); }
float trials_tier_damage(void) { return tiers(TIER_DAMAGE, tier_now()); }
float trials_tier_gold(void) { return s_on || s_trial.wave != 0 ? 1.0f : tiers(TIER_GOLD, tier_now()); }   /* (nor in a secret level on the way) */
int trials_tiers(void) { return TIERS; }
static int tier_pay(int seals) {   /* rounded; the tier of the trial that is on or about to begin */
    return (seals * (100 + TIER_PAY * (s_trial.tier > 1 ? s_trial.tier - 1 : 0)) + 50) / 100;
}
static struct { int seals, want, tier, shut; f32 wait; } s_hero[NPLAYERS];   /* shut: 1 + the file that is there and couldn't be read */

static struct { u16 of[TRIALS], blank; TrialMods queue; } s_token[NPLAYERS];   /* the modifier tokens; queue: those for the next random level */

/* ---- the modifiers ---- */
TrialMods trials_known(void) {
    TrialMods known = 1ull << 61;   /* the form of the message; 62 until the difficulty counted in the story too */
    int i;
    for (i = 0; i < TRIALS; i++) known |= s_mods[i].seals != NEVER ? 1ull << i : 0;
    return known;
}
int trials_on(int mod) { return s_on && (s_trial.mods >> mod & 1); }
TrialMods trials_mods(void) { return s_on && s_trial.rush == 0 ? s_trial.mods : 0; }
int trials_most_pay(void) { return s_trial.pay; }
int trials_tier(void) { return tier_now(); }
const char* trials_mod_name(int mod) { return s_mods[mod].name; }
const char* trials_mod_about(int mod) {   /* in the order of the TR_ numbers */
    static const char* const about[] = {
        "Enemies come twice as fast and in larger crowds",
        "Enemies move and attack twice as fast",
        "All food is bad and hurts you",
        "Every hit is split among all heroes",
        "Death hunts whoever is It and drains health. Touch a hero to pass it on",
        "A stronger Death hunts whoever is It and drains health. Touch a hero to pass it on",
        "Death hunts whoever is It and drains experience. Touch a hero to pass it on",
        "A stronger Death hunts whoever is It and drains experience. Touch a hero to pass it on",
        "Treasure is junk that costs gold. The gold you have left is doubled at the end",
        "Many barrels and chests hold something else",
        "One chest hides a huge bomb. Run when it is opened",
        "One glowing enemy grows stronger until somebody hurts it",
        "Potions and magic do not work",
        "The turbo meter stays empty",
        "Special items do not work, and new ones turn into silver",
        "Heroes deal and take twice the damage",
        "Enemies explode a moment after they fall",
        "One enemy in ten is larger and has five times the health",
        "Enemies heal themselves when they hit you",
        "Finish before the time runs out, or earn nothing",
        "A golden enemy runs from you. Defeat it for more Seals",
        "Each trap hit makes all traps hurt more for 6 seconds",
        "Enemies steal gold with every hit. Defeat them to get it back",
        "Barrels explode farther and hurt far more",
        "Generals wear a crown. Allies in their ring hit harder and take less damage",
        "Enemies get faster and stronger when they are nearly defeated",
        "Some fallen enemies leave a cloud of poison",
        "Meteors fall from the sky. Step out of their shadow",
        "A few generators are crowned: faster and tougher. Destroy them for more Seals",
        "A potato that explodes. Touch somebody to pass it on, enemies do it too",
        "Heroes are chained in pairs. Too far apart, both lose health",
        "You only see what is near a hero. Magic and turbo light up the room",
    };
    _Static_assert(sizeof about / sizeof about[0] == TRIALS, "a line for every modifier");
    return about[mod];
}
float trials_enemy_speed(void) { return trials_on(TR_FAST) ? 2.0f : 1.0f; }
int trials_junk(void) { return trials_on(TR_JUNK) ? 5 : 1; }

static iteminfo* info_named(s32 type, s32 subtype, const char* desc) {
    s32 i;
    for (i = 0; i < WorldInfo.niteminfos; i++) {
        iteminfo* info = &WorldInfo.iteminfo[i];
        if (info->type == type && info->info.subtype == subtype && strcmp(info->info.desc, desc) == 0) return info;
    }
    return NULL;
}
/* Every item goes through here as it is made: what lies in the level, comes out of a chest or falls from an enemy. What it becomes is
 * another of the level's own kinds, so online the others make the same of it. */
iteminfo* trials_item(iteminfo* info) {
    iteminfo* other = NULL;
    if (!s_on || info->type != 1) return info;
    if (info->info.subtype >= 5 && info->info.subtype <= 9 && trials_on(TR_NO_ITEMS)) {   /* the special items: silver instead */
        other = info_named(1, 1, "TREAS_SILVER");
        if (other != NULL) info = other;
    }
    if (info->info.subtype == 1 && trials_on(TR_JUNK)) other = info_named(1, 1, "TREAS_JUNK");
    if (info->info.subtype == 3 && info->info.value > 0 && trials_on(TR_BAD_FOOD)) other = info_named(1, 3, info->info.value > 75 ? "BADMEAT" : "GAPPLE");
    return other != NULL ? other : info;
}

static int count_of(TrialMods mods) {
    int i, n = 0;
    for (i = 0; i < TRIALS; i++) n += (int)(mods >> i & 1);
    return n;
}
static int worth(TrialMods mods, int heroes) {   /* without the bonus for more than one */
    int i, n = 0;
    for (i = 0; i < TRIALS; i++) n += mods >> i & 1 ? s_mods[i].seals * (i == TR_SHARED_HURT ? heroes : 1) : 0;
    return n;
}
/* what can't come together: the two strengths of one Death, both super Deaths, and Random Items with what decides about items itself */
#define M(x) (1ull << TR_##x)
static TrialMods clashes(int mod) {
    switch (mod) {
    case TR_RED: return M(SUPER_RED);
    case TR_SUPER_RED: return M(RED) | M(SUPER_BLACK);   /* never two of the super ones */
    case TR_BLACK: return M(SUPER_BLACK);
    case TR_SUPER_BLACK: return M(BLACK) | M(SUPER_RED);
    case TR_RANDOM_ITEMS: return M(BAD_FOOD) | M(JUNK) | M(NO_ITEMS);
    case TR_JUNK: return M(RANDOM_ITEMS) | M(PICKPOCKETS);   /* the gold on the ground is junk then */
    case TR_PICKPOCKETS: return M(JUNK);
    case TR_BAD_FOOD: case TR_NO_ITEMS: return M(RANDOM_ITEMS);
    }
    return 0;
}

/* ---- the pick ---- */
static unsigned s_random;
static int random_of(int n) {
    if (s_random == 0) s_random = (unsigned)(host_seconds() * 1000003.0) | 1;
    s_random = s_random * 1664525u + 1013904223u;
    return (int)((s_random >> 8) % (unsigned)n);
}

int trials_chooser(void) {
    int i;
    if (net_guest()) return -1;
    for (i = 0; i < NPLAYERS; i++)
        if (!net_remote(i) && (players[i].state == 1 || players[i].state == 4 || players[i].state == 5)) return i;
    return -1;
}

/* The levels player 1 has opened. Not the bosses (a world's last level), not the Temple and the Underworld, which end in Skorne,
 * not the secret levels */
static int any_world(void) {   /* a new hero has none: even the first world's gate wants the tower's crystals */
    int w;
    for (w = 1; w < WORLD_SECRET; w++)
        if (w != 5 && w != 6 && WorldOpen(w)) return 1;
    return 0;
}
/* The portals are only there once player 1 has beaten the last boss, with any character; online the host's word counts, so that a
 * friend who hasn't can come along */
int trials_campaign(void) {
    if (net_guest()) return net_trials_heard() && !(s_trial.open & 16);
    return achieve_finished(trials_chooser());
}
/* a modifier that this level has nothing for */
static int unsuited(int wave, TrialMods mods, int heroes) {
    return ((mods & M(BARRELS)) != 0 && (wave == 0xA04 || wave == 0x203)) ||   /* no barrels that explode */
           ((mods & M(GENERALS)) != 0 && wave == 0x200 && heroes < 2);         /* no general for a single hero */
}
static int pick_wave(int num, TrialMods mods, int heroes) {
    int waves[64], n = 0, w, l, levels;
    for (w = 1; w < WORLD_SECRET; w++) {
        if (w == 5 || w == 6 || !WorldOpen(w)) continue;   /* a shut world's later levels, won as somebody's guest, neither */
        levels = trials_levels(w) - 1;
        for (l = 0; l < levels && n < 64; l++)
            if (l == 0 || PlayerWaves(&players[num], w) >> (l - 1) & 1) waves[n++] = w << 8 | l;
    }
    if (n == 0) return 0;
    for (l = levels = 0; l < n; l++) levels += !unsuited(waves[l], mods, heroes);
    if (levels > 0)
        for (l = n - 1; l >= 0; l--)
            if (unsuited(waves[l], mods, heroes)) waves[l] = waves[--n];
    if (n > 1)
        for (l = 0; l < n; l++)
            if (waves[l] == s_last) {   /* not the same one twice in a row */
                waves[l] = waves[--n];
                break;
            }
    return waves[random_of(n)];
}
static TrialMods can_come(int count, int heroes) {
    return trials_known() & ((1ull << TRIALS) - 1) & ~(heroes < 2 ? M(SHARED_HURT) | M(CLOSE) : 0) & ~(count < 2 ? M(THIEF) : 0);
}
static TrialMods pick_mods(int count, int heroes, TrialMods forced) {   /* the forced ones, and by chance what is missing */
    TrialMods mods = forced, left = can_come(count, heroes) & ~forced;
    int i, k, n;
    for (i = 0; i < TRIALS; i++)
        if (forced >> i & 1) left &= ~clashes(i);
    count -= count_of(forced);
    while (count > 0 && left != 0) {
        for (i = n = 0; i < TRIALS; i++) n += (int)(left >> i & 1);
        k = random_of(n);
        for (i = 0; i < TRIALS; i++)
            if ((left >> i & 1) && k-- == 0) break;
        mods |= 1ull << i;
        left &= ~(1ull << i | clashes(i));
        count--;
    }
    return mods;
}

/* ---- the fair share of the enemies ---- the host counts and tells the others ---- */
static int s_told_done, s_told_total, s_told_late, s_told_left;
static f32 s_left, s_time;           /* Time Limit: seconds, and all of them */
static f32 s_told_wait;
static void share_told(int now) {
    if (!s_on || net_guest() || (s_told_done == s_trial.done && s_told_total == s_trial.total && s_told_late == s_trial.late &&
        (!trials_on(TR_TIME) || (!now && s_told_left - s_trial.left < 5)))) return;
    if (s_told_late != s_trial.late) now = 1;
    if (!now && (s_told_wait += SPF) < 0.5f) return;
    s_told_wait = 0;
    s_told_done = s_trial.done;
    s_told_late = s_trial.late;
    s_told_left = s_trial.left;
    s_told_total = s_trial.total;
    net_trials_say();
}
/* What the level holds at its start counts: a generator GEN_COUNTS, an enemy placed in it 1. What a generator lets out doesn't */
static u8* s_counts;   /* a number for each place in Items: what is there still counts */
static int s_counts_n;
static u8 s_placed[ENEMY_SLOTS];   /* 1: this enemy was placed in the level */
static f32 s_look_wait;
static int s_recount;      /* back from a secret level: what is gone already is taken away after the items were loaded, so they are counted once play goes on */

static void add_done(int n) {
    int done = s_trial.done + n;
    s_trial.done = (u16)(done > s_trial.total ? s_trial.total : done);
}
static void not_there(int n) {   /* nobody can defeat it: it doesn't count against the heroes */
    s_trial.total = (u16)(s_trial.total > n ? s_trial.total - n : 0);
    if (s_trial.done > s_trial.total) s_trial.done = s_trial.total;
}
static int counting(void) { return s_on && !net_guest() && s_counts_n != 0; }
static int counts(const Item* item) {
    if (item->active == -1 || item->info == NULL || item->minoff) return 0;
    if (item->info->type == 3) return item->data.gen.strength > 0 && item->data.gen.etype != -1 ? GEN_COUNTS : 0;
    if (item->info->type == 4) return item->data.enemy.etype >= 0 && item->data.enemy.etype != E_DEATH && item->data.enemy.etype != E_IT;
    return 0;
}
/* Time Limit: by the size of the level, to full quarters of a minute */
static void time_level(int count) {
    f32 low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f}, way = 0;
    int i, k;
    for (i = 0; i < NumItems; i++) {
        if (Items[i].active == -1 || Items[i].info == NULL) continue;
        for (k = 0; k < 2; k++) {
            f32 at = Items[i].objgrp.worldmat[3][2 * k];
            low[k] = at < low[k] ? at : low[k];
            high[k] = at > high[k] ? at : high[k];
        }
    }
    for (k = 0; k < 2; k++) way += high[k] > low[k] ? high[k] - low[k] : 0;
    if (way > TIME_MOST_WAY) way = TIME_MOST_WAY;
    s_left = 15.0f * (int)((TIME_LEAST + TIME_FOR_ONE * count + TIME_FOR_WAY * way) / 15.0f + 0.5f);
    s_trial.left = (u16)s_left;
    s_time = s_left;
    host_log("trials: %d to defeat, %.0f units: %.0f seconds\n", count, way, s_left);
}
static void count_level(int now) {
    int i, k, n = 0, again = s_trial.total != 0;   /* again: back from a secret level, what was done stays */
    s_counts_n = 0;
    memset(s_placed, 0, sizeof s_placed);
    if (net_guest()) return;
    free(s_counts);
    s_counts = calloc((size_t)MaxItems + 1, 1);
    if (s_counts == NULL) return;   /* full pay, as in a level with nothing to count */
    s_recount = again && !now;
    if (s_recount) return;
    s_counts_n = MaxItems;
    for (i = 0; i < NumItems; i++) s_counts[i] = (u8)counts(&Items[i]);
    for (i = 0; i < NumItems; i++) {   /* what sits in a chest or a barrel */
        if (Items[i].active == -1 || Items[i].info == NULL || Items[i].info->type != 2 || Items[i].data.container.contents == NULL) continue;
        k = (int)((Item*)Items[i].data.container.contents - Items);
        if (k >= 0 && k < NumItems) s_counts[k] = 0;
    }
    for (i = 0; i < NumItems; i++) n += s_counts[i];
    if (!again) {
        s_trial.total = (u16)n;
        s_trial.done = 0;
        time_level(n);
    } else if (s_trial.done + n < s_trial.total) {
        s_trial.total = (u16)(s_trial.done + n);   /* who was awake when they left isn't there any more */
    }
    host_log("trials: %d to defeat counts, %d done\n", s_trial.total, s_trial.done);
    net_trials_say();
}
static void look_at_items(int now) {
    int i;
    if (s_recount && s_on && game_mode == MG_PLAY && start_of_stage == 0 && cam_wait == 0) count_level(1);
    if (!counting() || (!now && (s_look_wait += SPF) < 0.25f)) return;
    s_look_wait = 0;
    for (i = 0; i < s_counts_n && i < NumItems; i++) {
        const Item* item = &Items[i];
        if (s_counts[i] == 0) continue;
        if (item->active != -1 && item->info != NULL && item->minoff && (item->info->type == 3 || item->info->type == 4)) {
            not_there(s_counts[i]);   /* fewer players now */
            s_counts[i] = 0;
        } else if (s_counts[i] == GEN_COUNTS) {
            if (item->active != -1 && item->info != NULL && item->info->type == 3 && item->data.gen.strength > 0) continue;
            add_done(GEN_COUNTS);
            s_counts[i] = 0;
        }
    }
}
void trials_woke(const Item* item, int slot) {   /* a placed enemy comes to life; slot -1: it failed, -2: a golem or a gargoyle */
    int i = (int)(item - Items);
    if (!counting() || i < 0 || i >= s_counts_n || s_counts[i] == 0) return;
    s_counts[i] = 0;
    if (slot >= 0 && slot < ENEMY_SLOTS) s_placed[slot] = 1;
    else if (slot == -1) not_there(1);
}
void trials_slot_new(int slot) {
    tm_new(slot);
    if (slot >= 0 && slot < ENEMY_SLOTS) s_placed[slot] = 0;
}
void trials_slot_gone(int slot) {   /* not defeated (that clears it): its place was needed for another */
    if (s_on) tm_gone(slot);
    if (slot < 0 || slot >= ENEMY_SLOTS || !s_placed[slot]) return;
    s_placed[slot] = 0;
    if (counting() && end_of_stage == 0) not_there(1);
}
static void boom_add(const Enemy* e);
void trials_killed(int slot) {
    const Enemy* e = &enemies[slot];
    if (s_on && s_rush == 0) tm_killed(slot);
    if (s_on && slot == s_trial.slot[THIEF]) {
        if (!net_guest()) {
            s_thieved = 1;
            s_trial.slot[THIEF] = -1;
            s_trial.caught = (u16)tier_pay(THIEF_PAY);
            net_trials_say();
        }
    } else if (trials_on(TR_BOOM) && e->type >= 0 && e->type < 27 && e->algorithm != 18) {
        boom_add(e);
    }
    if (slot < 0 || slot >= ENEMY_SLOTS || !s_placed[slot]) return;
    s_placed[slot] = 0;
    if (counting()) add_done(1);
}
void trials_big_killed(void) { if (counting()) add_done(1); }   /* those come from the level alone */

static int share_now(void) { return s_trial.total == 0 ? 100 : s_trial.done * 100 / s_trial.total; }
static int pay_now(void) {
    int share = share_now();
    if (s_trial.late) return 0;
    if (share >= FULL_PAY_SHARE) return s_trial.pay + s_trial.caught + tm_super_pay();
    return s_trial.caught + tm_super_pay() + (s_trial.pay * (LEAST_PAY * FULL_PAY_SHARE + (100 - LEAST_PAY) * share) + 50 * FULL_PAY_SHARE) / (100 * FULL_PAY_SHARE);
}

static int s_drained[NPLAYERS];   /* percent of a level, on this way through the portal */
int trials_drain(int num, int percent) {
    int left = LEVELS_LOST * 100 - s_drained[num];
    if (percent > left) percent = left;
    s_drained[num] += percent;
    return percent;
}

/* everybody stands on an exit; the host's PC picks once, all else is as with any exit */
/* ---- the boss rush ---- */
static int boss_wave(int i) { return s_boss[i].world << 8 | (trials_levels(s_boss[i].world) - 1); }
static int boss_of(int wave) {
    int i;
    for (i = 0; i < BOSSES; i++)
        if (s_boss[i].world == wave >> 8) return i;
    return 0;
}
/* the bosses player 1 has beaten, 0: none */
static int rush_list(int* list) {
    int num = trials_chooser(), i, n = 0;
    if (num < 0) return 0;
    for (i = 0; i < BOSSES; i++)
        if (PlayerWaves(&players[num], s_boss[i].world) >> (trials_levels(s_boss[i].world) - 1) & 1) list[n++] = i;
    return n;
}
static int s_list[16], s_list_n;
static void rush_fight(int n) {   /* the n-th comes, from 1 */
    int i = s_list[n - 1];
    s_trial.rush = (u8)n;
    s_trial.count = (u8)s_list_n;
    s_trial.gate = 0;
    s_trial.pay = (u16)tier_pay((s_boss[i].seals * (100 + RUSH_STREAK * (n - 1)) + 50) / 100);
    s_trial.wave = (s16)boss_wave(i);
    host_log("trials: boss rush, fight %d of %d: %s, level %03X\n", n, s_list_n, s_boss[i].name, s_trial.wave);
}
static int rush_begin(void) {
    if (net_guest()) return 0;
    if (s_trial.wave != 0) return s_trial.wave;
    if (!net_trials_ready() || !trials_campaign() || (s_list_n = rush_list(s_list)) == 0) return 0;
    s_trial.mods = s_trial.forced = 0;
    s_trial.dry = s_trial.broken = 0;
    s_trial.done = s_trial.total = 0;
    s_trial.tier = (u8)trials_wanted_tier();
    s_trial.late = 0;
    s_trial.left = s_trial.caught = 0;
    s_trial.it = -1;
    memset(s_trial.slot, -1, sizeof s_trial.slot);
    rush_fight(1);
    net_trials_say();
    return s_trial.wave;
}
int trials_rush(void) { return s_on && s_rush != 0; }
int trials_rush_next(void) {
    if (net_guest()) return net_target();
    return s_exit != 0 ? s_exit : TowerWave;
}

static TrialMods take_queue(int num, int heroes);
int trials_leave(int wave) {
    int num, i, heroes = 0;
    if (trials_rush() && s_exit != 0) return s_exit;
    if (wave == RUSH_WAVE) return rush_begin();
    if (wave != PORTAL_WAVE) {
        look_at_items(1);
        if (wave != 0) share_told(1);   /* before the level is over for the others */
        return wave;
    }
    if (net_guest()) return 0;   /* the host leads */
    if (s_trial.wave != 0) return s_trial.wave;
    num = trials_chooser();
    if (num < 0 || !net_trials_ready() || !trials_campaign() || !any_world()) return 0;
    s_trial.rush = s_trial.gate = 0;
    for (i = 0; i < NPLAYERS; i++) heroes += players[i].state == 1 || players[i].state == 4 || players[i].state == 5;
    s_trial.forced = take_queue(num, heroes);
    s_trial.count = (u8)(count_of(s_trial.forced) > trials_wanted() ? count_of(s_trial.forced) : trials_wanted());
    s_trial.mods = pick_mods(s_trial.count, heroes, s_trial.forced);
    s_trial.dry = s_trial.broken = 0;
    memset(s_trial.super, -1, sizeof s_trial.super);
    memset(s_trial.pot, 0, sizeof s_trial.pot);
    s_trial.tier = (u8)trials_wanted_tier();
    s_trial.heroes = (u8)heroes;
    s_trial.late = 0;
    s_trial.left = s_trial.caught = 0;
    s_trial.pay = (u16)tier_pay(worth(s_trial.mods, heroes) * (100 + PAY_BONUS * (count_of(s_trial.mods) - 1)) / 100);
    s_trial.done = s_trial.total = 0;
    s_trial.seed = (unsigned)random_of(0x7FFFFF) + 1;
    s_trial.it = -1;
    memset(s_trial.slot, -1, sizeof s_trial.slot);
    s_trial.wave = (s16)pick_wave(num, s_trial.mods, heroes);
    s_last = s_trial.wave;
    host_log("trials: level %03X, modifiers %llX, difficulty %d, worth %d\n", s_trial.wave, s_trial.mods, s_trial.tier, s_trial.pay);
    for (i = 0; i < TRIALS; i++)
        if (s_trial.mods >> i & 1) host_log("trials: %s\n", s_mods[i].name);
    net_trials_say();   /* before the level itself is announced (net_leaving) */
    return s_trial.wave;
}

/* ---- the Deaths, the enemy that grows, the bomb ----
 * The host makes and moves the enemies; the others see them as any other and are told which ones they are. Both Deaths go for the
 * hero who is It, the game's own tag: whoever touches another hero hands it on. */
#define DEATH_COMES 5.0f       /* seconds after the level begins, and before a lost one is back */
#define SUPER_PACE 11.5f       /* units a second; a hero's most is 12.5 (player.c speed_range) */
#define BOMB_FUSE 1.2f
#define BOMB_REACH 18.0f       /* a bomb of the game's reaches 6 to 7.5 */

static f32 s_secs, s_it_secs, s_wait[2], s_fuse, s_bomb_at[3];
static int s_bomb, s_grown, s_hurt, s_sharing, s_tagged;
static mbnode* s_lit[ENEMY_SLOTS];   /* whose looks were changed */
static u8 s_elite[ENEMY_SLOTS];
static f32 s_health_made[ENEMY_SLOTS];
static struct { f32 at[3], secs; } s_boom[10];
static struct { f32 down, crowd; } s_blasted[NPLAYERS];   /* seconds left, see prices.h BOOM_DOWN and BOOM_CROWD */
static int s_making_thief, s_caught_told, s_exact;
static f32 s_thief_secs;
static int s_late_told;
static f32 s_health, s_health_set, s_fight, s_fight_set, s_factor;
static struct { f32 at[3], secs; int still; } s_path[4];

int trials_need_death(void) { return s_on && (s_trial.mods & (M(RED) | M(SUPER_RED) | M(BLACK) | M(SUPER_BLACK))) != 0; }
static int super_one(int k) { return trials_on(k == RED_ONE ? TR_SUPER_RED : TR_SUPER_BLACK); }
static int death_of(const Enemy* e) {   /* RED_ONE, BLACK_ONE or -1 */
    int k, slot = (int)(e - enemies);
    if (s_on && e->type == E_DEATH)
        for (k = 0; k < 2; k++)
            if (s_trial.slot[k] == slot) return k;
    return -1;
}
int trials_death(const Enemy* e) { return death_of(e) >= 0; }
int trials_keep(const Enemy* e) { return s_on && (death_of(e) >= 0 || s_trial.slot[GROWER] == (int)(e - enemies) || s_trial.slot[THIEF] == (int)(e - enemies)); }
float trials_enemy_pace(const Enemy* e, float speed) {
    int k = death_of(e);
    if (k >= 0) return super_one(k) || speed > SUPER_PACE * SPF ? SUPER_PACE * SPF : speed;
    if (s_on && s_trial.slot[THIEF] == (int)(e - enemies)) {   /* he runs at twice this (move_logic20), and stops for breath */
        f32 tired = s_thief_secs / THIEF_TIRES, pace = THIEF_FAST + (THIEF_SLOW - THIEF_FAST) * (tired > 1 ? 1 : tired);
        return 0.5f * SPF * pace * (fmodf(s_thief_secs, 7.0f) > 5.5f ? 0.3f : 1.0f);
    }
    speed *= tm_enemy_pace((int)(e - enemies));
    return s_on && s_trial.slot[GROWER] == (int)(e - enemies) ? speed * s_factor : speed;
}
/* one enemy in ten is an elite: the host's count of who came to this place tells which, the same on every PC */
unsigned trials_hash(int slot) {
    unsigned h = s_trial.seed ^ (unsigned)slot * 0x9E3779B1u ^ (unsigned)(net_enemy_gen(slot) & 0xFF) * 0x85EBCA6Bu;
    h = (h ^ h >> 15) * 0x2C1B3C6Du;
    return h ^ h >> 12;
}
float trials_enemy_health(int slot, int type) {
    unsigned h = trials_hash(slot);
    s_elite[slot] = trials_on(TR_ELITES) && type >= 0 && type < 27 && !s_making_thief && h % ELITE_ONE_IN == 0;
    return s_elite[slot] ? ELITE_HEALTH : 1.0f;
}
void trials_enemy_made(int slot) { s_health_made[slot] = enemies[slot].health; }
float trials_hero_damage(void) { return trials_on(TR_GLASS) ? GLASS : 1.0f; }
void trials_bite(int slot, int num) {
    Enemy* e = &enemies[slot];
    f32 full = s_health_made[slot];
    tm_melee(slot, num);
    if (!trials_on(TR_VAMPIRES) || net_guest() || e->type >= 27 || e->state != 1 || e->health <= 0 || e->health >= full) return;
    e->health += VAMPIRE_HEALS * full;
    if (e->health > full) e->health = full;
    StartGemFX(e->objgrp.coll_pos, 0);
}

int trials_death_attack(Enemy* e) {
    int k = death_of(e), num = e->coll_pnum;
    if (s_on && s_trial.slot[THIEF] == (int)(e - enemies)) return -1;   /* he only runs */
    if (k < 0) return 0;
    if (num < 0 || e->stun_timer > 0 || ((players[num].shield_flags & 0x80000) && !rewards_endless(num, 6, 0x80000))) return -1;   /* the anti-Death halo, but not a bought one */
    RequestEnemyAction(e, E_ATTACK);
    if ((e->attack_timer -= vb_elapsed) <= 0) {
        if (k == BLACK_ONE && !tm_dry(num)) {   /* (who has none left to lose loses health as with the red one) of a level's experience, 20 times a second as the game's own */
            e->attack_timer += 3;
            net_drain_xp(num, super_one(k) ? 3 : 1);
        } else if (super_one(k)) {   /* of the hero's full health, twice a second */
            e->attack_timer += 30;
            damage_player(num, -0.03f * player_max_health(&players[num]), 1, 0x1000, NULL);
        } else {
            e->attack_timer += 3;
            damage_player(num, -e->atts.fight, 1, 0x1000, NULL);
        }
    }
    if (e->specialfx < 0) e->specialfx = StartDeathFX(e->objgrp.node, e->org_lvl, 0);
    do_death_sound(e->objgrp.worldmat[3], num);
    return 1;
}

static void set_it(int num) {
    int i;
    for (i = 0; i < NPLAYERS; i++) players[i].is_it = 0;
    It = num;
    s_it_secs = 0;
    s_tagged = num >= 0;
    if (num >= 0) {
        players[num].is_it = 1;
        AudioItSwap(players[num].col_pos);   /* only this sound: the narrator's words each time were too much */
    }
    WritePlayerInfo(-1);
}
static void tag_step(void) {
    int i, n = 0, pick;
    for (i = 0; i < NPLAYERS; i++) n += players[i].state == 1;
    if (n == 0) return;
    if (It < 0 || players[It].state != 1) {
        for (i = 0, pick = random_of(n); i < NPLAYERS; i++)
            if (players[i].state == 1 && pick-- == 0) break;
        set_it(i);
        return;
    }
    if ((s_it_secs += SPF) < 1.5f) return;
    for (i = 0; i < NPLAYERS; i++) {
        const Player *a = &players[It], *b = &players[i];
        f32 dx = a->pos[0] - b->pos[0], dz = a->pos[2] - b->pos[2], reach = a->col_radius + b->col_radius + 0.8f;
        if (i == It || b->state != 1 || __builtin_fabsf(a->pos[1] - b->pos[1]) > 4.0f || dx * dx + dz * dz > reach * reach) continue;
        set_it(i);
        return;
    }
}

static f32 far_apart(const f32* a, const f32* b) {
    f32 x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return __builtin_sqrtf(x * x + y * y + z * z);
}
/* on free floor some steps from this hero, and not close to `away` if given */
static int put_around(int slot, const f32* at, int least, const f32* away) {
    Enemy* e = &enemies[slot];
    f32 old[3], base[3], d[3], a;
    int r, k, from = random_of(16);
    memcpy(old, e->objgrp.worldmat[3], sizeof old);
    memcpy(base, at, sizeof base);
    base[1] += e->coll_offset[1];
    for (r = 16; r >= least; r -= r > 8 ? 4 : 2)
        for (k = 0; k < 16; k++) {
            a = (f32)((k + from) & 15) * 0.392699f;
            d[0] = r * __builtin_sinf(a);
            d[1] = 0.0f;
            d[2] = r * __builtin_cosf(a);
            if (check_enemy_pos(base, d, slot) <= 0) continue;
            if (away != NULL && far_apart(e->objgrp.worldmat[3], away) < 12.0f) continue;
            e->objgrp.worldmat[3][1] += e->flooroffset;
            MBNodeSetParent(e->objgrp.node, EnemyRootNode);
            UpdateObjWorldMat(&e->objgrp);
            UpdateObjOffsets(&e->objgrp, e->coll_offset, e->attn_offset);
            e->floory = e->objgrp.worldmat[3][1];
            e->floor_wobj = NULL;
            e->dead_end = 0;
            e->coll_pnum = -1;
            StartGemFX(e->objgrp.coll_pos, 0);
            return 1;
        }
    memcpy(e->objgrp.worldmat[3], old, sizeof old);
    UpdateObjColOffset(&e->objgrp, e->coll_offset);
    return 0;
}
static int put_near(int slot, int hero) {
    int k, other;
    for (k = 0; k < 2 && enemies[slot].type == E_DEATH; k++) {   /* the two Deaths come apart, or only one of them is seen */
        other = s_trial.slot[k];
        if (other >= 0 && other != slot && enemies[other].type == E_DEATH && enemies[other].state == 1 && put_around(slot, players[hero].pos, 8, enemies[other].objgrp.worldmat[3])) return 1;
    }
    return put_around(slot, players[hero].pos, 8, NULL);
}
static void path_from(int k, const f32* at) {
    memcpy(s_path[k].at, at, sizeof s_path[k].at);
    s_path[k].secs = 0;
}
/* one that follows or runs from a hero: too far off, or stuck somewhere, it comes back near them */
static void keep_near(int k, int hero, f32 far) {
    Enemy* e = &enemies[s_trial.slot[k]];
    f32 off;
    e->sight = 100000.0f;
    if ((s_path[k].secs += SPF) < 3.0f) return;
    off = far_apart(e->objgrp.worldmat[3], players[hero].pos);
    s_path[k].still = far_apart(e->objgrp.worldmat[3], s_path[k].at) < 3.0f ? s_path[k].still + 1 : 0;
    if (off > far || (off > 8.0f && s_path[k].still >= (k == THIEF ? 5 : 1))) {   /* the thief waits in a corner for 15 s: the chance to catch it */
        put_near(s_trial.slot[k], hero);
        s_path[k].still = 0;
    }
    path_from(k, e->objgrp.worldmat[3]);
}
static void death_step(int k) {
    static f32 dir[3] = {0.0f, 0.0f, 1.0f};
    int slot = s_trial.slot[k];
    if (It < 0 || players[It].state != 1 || StopTime != 0) return;
    if (slot >= 0 && (enemies[slot].type != E_DEATH || enemies[slot].state != 1)) {
        s_trial.slot[k] = -1;
        slot = -1;
        s_wait[k] = 1.0f;
    }
    if (slot < 0) {
        f32 pos[3];
        if ((s_wait[k] -= SPF) > 0) return;
        s_wait[k] = 1.0f;
        memcpy(pos, players[It].pos, sizeof pos);
        slot = generate_enemy(pos, E_DEATH, k + 1, dir, 3, NULL, 1, 1.0f);
        if (slot < 0) return;
        if (!put_near(slot, It)) {   /* no room there: again in a second */
            kill_enemy(slot);
            return;
        }
        s_trial.slot[k] = (s8)slot;
        path_from(k, enemies[slot].objgrp.worldmat[3]);
        host_log("trials: %s Death comes, enemy %d\n", k == RED_ONE ? "Red" : "Black", slot);
        return;
    }
    keep_near(k, It, 70.0f);
}

/* the Golden Thief: one of the level's own enemies that runs from the nearest hero */
static void thief_step(void) {
    static f32 dir[3] = {0.0f, 0.0f, 1.0f}, wait;
    int i, n = 0, hero = -1, slot = s_trial.slot[THIEF], type = -1;
    Enemy* e;
    f32 near = 1e9f;
    if (s_thieved || s_secs < THIEF_COMES || StopTime != 0) return;
    if (slot >= 0 && enemies[slot].state != 1 && enemies[slot].state != 7) slot = s_trial.slot[THIEF] = -1;   /* gone without being caught */
    for (i = 0; i < NPLAYERS; i++) {
        f32 off = slot >= 0 ? far_apart(players[i].pos, enemies[slot].objgrp.worldmat[3]) : 0;
        if (players[i].state != 1) continue;
        n++;
        if (slot >= 0 ? off < near : random_of(n) == 0) {
            hero = i;
            near = off;
        }
    }
    if (hero < 0) return;
    if (slot < 0) {
        f32 pos[3], its[3];
        if ((wait -= SPF) > 0) return;
        wait = 1.0f;
        for (i = n = 0; i < NumEnemies; i++) {
            int t = enemies[i].type;
            if (enemies[i].state != 1 || t < 0 || t >= 26 || t == E_WORM || t == E_ACID || t == E_HAND || t == E_TREEFOLK) continue;
            if (random_of(++n) == 0) {
                type = t;
                memcpy(its, enemies[i].objgrp.worldmat[3], sizeof its);
            }
        }
        if (type < 0) return;
        memcpy(pos, players[hero].pos, sizeof pos);
        s_making_thief = 1;
        slot = generate_enemy(pos, type, 2, dir, 5, NULL, 1, 1.0f);
        s_making_thief = 0;
        if (slot < 0) return;
        if (!put_around(slot, players[hero].pos, 4, NULL) && !put_around(slot, its, 2, NULL)) {   /* a narrow place: by the enemy it looks like */
            kill_enemy(slot);
            return;
        }
        s_trial.slot[THIEF] = (s8)slot;
        e = &enemies[slot];
        e->health = s_health_made[slot] = e->health * THIEF_HEALTH;
        path_from(THIEF, e->objgrp.worldmat[3]);
        host_log("trials: the Golden Thief comes, enemy %d of type %d\n", slot, type);
        return;
    }
    e = &enemies[slot];
    s_thief_secs += SPF;
    e->recognized = 1;
    e->algorithm = 20;
    keep_near(THIEF, hero, 40.0f);
}

/* Exploding Enemies: it hurts heroes only, so none sets off another. Every PC shows it and hurts its own */
static void boom_add(const Enemy* e) {
    int i;
    for (i = 0; i < (int)(sizeof s_boom / sizeof s_boom[0]); i++)
        if (s_boom[i].secs <= 0) {
            memcpy(s_boom[i].at, e->objgrp.worldmat[3], sizeof s_boom[i].at);
            s_boom[i].secs = BOOM_FUSE;
            return;
        }
}
static void boom_hurt(int k) {
    f32 hurt = BOOM_HURT * level_data->ene_damage * coop_enemy_damage();
    int down = s_blasted[k].down <= 0;
    if (s_blasted[k].crowd > 0) hurt *= BOOM_MORE;
    else s_blasted[k].crowd = BOOM_CROWD;
    if (down) s_blasted[k].down = BOOM_DOWN;
    net_own_hurt(k, hurt, 1, down ? 0x20 : 0);
}
static void boom_step(void) {
    int i, k, shown = 0;
    for (k = 0; k < NPLAYERS; k++) {
        s_blasted[k].down -= SPF;
        s_blasted[k].crowd -= SPF;
    }
    for (i = 0; i < (int)(sizeof s_boom / sizeof s_boom[0]); i++) {
        if (s_boom[i].secs <= 0) continue;
        if ((s_boom[i].secs -= SPF) > 0) continue;
        if (shown++) {   /* one a frame, the next one a moment later */
            s_boom[i].secs = 0.02f;
            continue;
        }
        s_boom[i].secs = 0;
        SuicideExplosion(s_boom[i].at, 0.0f);
        for (k = 0; k < NPLAYERS; k++)
            if (!net_remote(k) && players[k].state == 1 && far_apart(players[k].pos, s_boom[i].at) < BOOM_REACH)
                boom_hurt(k);
    }
}

/* one enemy gets 1% more health, damage and speed for every second of the level, until it is hurt */
static void grower_step(void) {
    int i, n = 0, slot = s_trial.slot[GROWER];
    Enemy* e;
    if (slot >= 0 && enemies[slot].state != 1 && enemies[slot].state != 7) {
        s_trial.slot[GROWER] = -1;   /* it fell: there is only the one */
        return;
    }
    if (slot < 0) {
        if (s_grown || s_secs < 6.0f) return;
        for (i = 0; i < NumEnemies; i++) {
            e = &enemies[i];
            if (e->state != 1 || e->type < 0 || e->type >= 27 || e->algorithm == 18 || e->algorithm == 11 || s_elite[i] || i == s_trial.slot[THIEF] || e->health <= 0 || e->actual_dist < 10.0f) continue;
            if (random_of(++n) == 0) slot = i;
        }
        if (slot < 0) return;
        s_trial.slot[GROWER] = (s8)slot;
        s_grown = 1;
        s_hurt = 0;
        s_health = s_health_set = enemies[slot].health;
        s_fight = s_fight_set = enemies[slot].atts.fight;
        host_log("trials: enemy %d of type %d grows\n", slot, (int)enemies[slot].type);
    }
    e = &enemies[slot];
    if (e->health < s_health_set - 0.01f) s_hurt = 1;
    if (!s_hurt) {
        s_factor = 1.0f + 0.01f * (f32)(s32)s_secs;
        e->health = s_health_set = s_health * s_factor;
    }
    if (e->atts.fight != s_fight_set) s_fight = e->atts.fight;   /* the game sets it anew as the enemy gets weaker */
    e->atts.fight = s_fight_set = s_fight * s_factor;
}

/* larger than the others, and they glow; the thief is gold */
static void looks(void) {
    static u8 red[ENEMY_SLOTS];
    int i, k, breath;
    for (i = 0; i < ENEMY_SLOTS; i++) {
        mbnode* node = enemies[i].state != 0 ? enemies[i].objgrp.node : NULL;
        f32 size = 0;
        int glow = 0;
        breath = 0;
        if (node != NULL) {
            if (i == s_trial.slot[THIEF]) size = 1.3f, glow = 120;
            else if (i == s_trial.slot[GROWER]) size = 1.5f, glow = 110;
            else if (s_elite[i]) size = 1.4f, glow = 70;
            for (k = 0; k < 2; k++)
                if (i == s_trial.slot[k] && super_one(k) && trials_death(&enemies[i])) size = 1.35f, glow = 90;
            {
                f32 its = 0;
                int g = i == s_trial.slot[THIEF] ? 0 : tm_glow(i, &its);
                if (g != 0) {   /* Last Breath: red, whatever else it is */
                    breath = 1;
                    glow = g;
                    if (size == 0) size = its;
                }
            }
        }
        if (s_lit[i] != NULL && (size == 0 || s_lit[i] != node)) {   /* it isn't the one any more; its node may be gone already */
            if (s_lit[i] == node) {
                MBTreeSetAmbientAdd(node, 0, 1);
                MBTreeSetColor(node, 0xFFFFFFFF, 1);
            }
            s_lit[i] = NULL;
            red[i] = 0;
        }
        if (size == 0) continue;
        if (s_lit[i] != node) red[i] = 0;
        if (red[i] != breath) {
            MBTreeSetColor(node, breath ? 0xFFFF5030 : 0xFFFFFFFF, 1);
            red[i] = (u8)breath;
        }
        if (s_lit[i] == NULL && i == s_trial.slot[THIEF]) MBTreeSetColor(node, 0xFFFFC020, 1);
        s_lit[i] = node;
        size *= EnemyShrink;
        MBTreeSetFlags(node, 8, 0);
        node->scale[0] = node->scale[1] = node->scale[2] = size;
        MBTreeSetAmbientAdd(node, (s32)(glow + 40 * __builtin_sinf(s_secs * 5.0f + i)), 1);
    }
}

static void bomb_step(void) {
    int i;
    f32 at[3];
    if (s_fuse <= 0 || (s_fuse -= SPF) > 0) return;
    s_fuse = 0;
    SuicideExplosion(s_bomb_at, 0.0f);
    for (i = 0; i < 4; i++) {
        memcpy(at, s_bomb_at, sizeof at);
        at[0] += i == 0 ? 9.0f : i == 1 ? -9.0f : 0.0f;
        at[2] += i == 2 ? 9.0f : i == 3 ? -9.0f : 0.0f;
        SuicideExplosion(at, 0.0f);
    }
    s_exact = 1;   /* its 99% leave a hero of glass standing too */
    for (i = 0; i < NPLAYERS; i++)   /* every PC hurts its own heroes */
        if (!net_remote(i) && players[i].state == 1 && far_apart(players[i].pos, s_bomb_at) < BOMB_REACH)
            net_share_hurt(i, -0.99f * player_max_health(&players[i]));
    s_exact = 0;
}
void trials_opened(Item* chest) {
    if (!trials_on(TR_SUPER_BOMB) || s_bomb < 0 || chest != &Items[s_bomb] || game_mode != MG_PLAY || start_of_stage != 0) return;
    s_bomb = -1;
    s_fuse = BOMB_FUSE;
    memcpy(s_bomb_at, chest->objgrp.worldmat[3], sizeof s_bomb_at);
    AudioTimeBomb();
    host_log("trials: the bomb's chest is open\n");
}

/* The level's items are made: which barrels and chests hold something else, and where the bomb is. The seed is the host's and the
 * items are the same on every PC, so nothing more has to be told */
static unsigned s_seeded;
static int seeded_of(int n) {
    s_seeded = s_seeded * 1664525u + 1013904223u;
    return (int)((s_seeded >> 8) % (unsigned)n);
}
#define ITEM_KEY 2
static void level_items(void) {
    static s16 kinds[256];
    int i, n = 0, changed = 0, chests = 0;
    s_seeded = s_trial.seed;
    if (trials_on(TR_RANDOM_ITEMS)) {
        for (i = 0; i < WorldInfo.niteminfos && n < 256; i++) {
            const iteminfo* info = &WorldInfo.iteminfo[i];
            if (info->type == 1 && info->info.subtype >= 1 && info->info.subtype <= 9 && info->info.atreeheader != NULL &&
                strncmp(info->info.desc, "COIN_", 5) != 0) kinds[n++] = (s16)i;
        }
        for (i = 0; i < NumItems && n > 0; i++) {
            Item* item = &Items[i];
            const iteminfo* in;
            int sub;
            if (item->active == -1 || item->info == NULL || item->info->type != 2) continue;
            sub = item->info->info.subtype;
            if ((sub != 0x2B && sub != 0x2E && sub != 0x30) || seeded_of(2) == 0) continue;
            in = item->data.container.index >= 0 ? &WorldInfo.iteminfo[item->data.container.index] : NULL;
            if (in != NULL && in->type == 1 && in->info.subtype >= 10) continue;   /* a rune, a scroll, a legendary item */
            if (in != NULL && in->type == 1 && in->info.subtype == ITEM_KEY) continue;   /* a level can need every key it has */
            item->data.container.index = kinds[seeded_of(n)];
            changed++;
        }
        host_log("trials: %d barrels and chests hold something else\n", changed);
    }
    if (trials_on(TR_SUPER_BOMB)) {
        int pass;
        for (pass = 0; pass < 2 && s_bomb < 0; pass++)   /* a chest; a barrel where there is none */
            for (i = 0; i < NumItems; i++) {
                const Item* item = &Items[i];
                if (item->active == -1 || item->info == NULL || item->info->type != 2 || item->data.container.index < 0) continue;
                if (pass == 0 ? item->info->info.subtype != 0x2F && item->info->info.subtype != 0x30 : item->info->info.subtype != 0x2B) continue;
                if (seeded_of(++chests) == 0) s_bomb = i;
            }
        host_log("trials: the bomb is in item %d\n", s_bomb);
    }
}

/* Shared Damage: everybody standing takes the same part */
float trials_share(int num, float damage) {
    int i, n = 0;
    if (s_sharing || damage == 0.0f) return damage;
    if (trials_on(TR_GLASS) && !s_exact) damage *= GLASS;
    if (!trials_on(TR_SHARED_HURT)) return damage;
    for (i = 0; i < NPLAYERS; i++) n += players[i].state == 1;
    if (n < 2) return damage;
    s_sharing = 1;
    for (i = 0; i < NPLAYERS; i++)
        if (i != num && players[i].state == 1) net_share_hurt(i, damage / n);
    s_sharing = 0;
    return damage / n;
}
int trials_sharing(void) { return s_sharing; }
void trials_shared(int num, float damage) {
    s_sharing = 1;
    net_share_hurt(num, damage);
    s_sharing = 0;
}

void trials_enemies(void) {
    static s8 told[5];
    if (!s_on || start_of_stage != 0 || end_of_stage != 0 || trig_cam_active != 0) return;
    s_secs += SPF;
    look_at_items(0);
    share_told(0);
    bomb_step();
    boom_step();
    if (trials_on(TR_TIME) && !s_trial.late && s_left > 0) {   /* the host's word counts */
        s_left -= SPF;
        if (net_guest()) {
            if (s_left < 0.1f) s_left = 0.1f;
        } else {
            if (s_left <= 0) {
                s_left = 0;
                s_trial.late = 1;
            }
            s_trial.left = (u16)(s_left + 0.99f);
        }
    }
    if (s_trial.late && !s_late_told) {
        s_late_told = 1;
        net_note(8.0, "The time is up: this level pays no %s", SEALS_NAME);
    }
    if (net_guest()) {
        if (trials_need_death() && It != s_trial.it) set_it(s_trial.it);
    } else {
        if (trials_need_death()) {
            tag_step();
            if (trials_on(TR_RED) || trials_on(TR_SUPER_RED)) death_step(RED_ONE);
            if (trials_on(TR_BLACK) || trials_on(TR_SUPER_BLACK)) death_step(BLACK_ONE);
            s_trial.it = (s8)It;
        }
        if (trials_on(TR_SUPER_ENEMY)) grower_step();
        if (trials_on(TR_THIEF)) thief_step();
        if (told[0] != s_trial.it || memcmp(told + 1, s_trial.slot, 4) != 0) {
            told[0] = s_trial.it;
            memcpy(told + 1, s_trial.slot, 4);
            net_trials_say();
        }
    }
    if (s_trial.caught != s_caught_told) {
        s_caught_told = s_trial.caught;
        if (s_trial.caught != 0) {
            net_note(6.0, "The Golden Thief is caught: %d more %s for this level", s_trial.caught, SEALS_NAME);
            AudioPickup(0);
        }
    }
    if (s_rush == 0) tm_step();
    looks();
}

/* ---- the tower ---- */
static Item* s_portal;
static Item* s_rush_portal;
static s32 s_portal_active, s_rush_active;
static mbnode* s_scroll;
static atree s_scroll_tree;
static void show_shops(void);
static int s_shops;   /* the shops are there: 1, 0, or -1: as they were loaded */
static mbnode* s_shop;               /* a heap of gold: the rewards */
static atree s_shop_tree;
static mbnode* s_stand;              /* the token shop */
static atree s_stand_tree;
static int s_shop_touched[NPLAYERS], s_stand_touched[NPLAYERS];
static int s_touched;

/* The swirl of a portal lies 0.03 above the bottom of its stones, and the ground that is drawn (not the floor heroes walk on) stands
 * up to 0.06 higher than that all over the tower: it is lifted between the stones, which are 0.5 high */
#define SWIRL_UP 0.22f
/* Their swirl and signs aren't purple like the game's own portals, so that they stand out */
#define RANDOM_COLOUR (RECOLOR_GLOW + 4)   /* teal */
#define RUSH_COLOUR (RECOLOR_GLOW + 2)     /* red */
static void dress_portal(struct anode* a, f32 up, int colour) {
    for (; a != NULL; a = a->next) {
        mbnode* n = (mbnode*)a->node;
        if (n != NULL && n->type == 2 && n->data.romobj != NULL && n->data.romobj->ObjDef != NULL) {
            const char* name = n->data.romobj->ObjDef->name;
            int swirl = strcmp(name, "EXIT_PORTALCENT") == 0;
            if (swirl || strncmp(name, "EXIT_PORTALK", 12) == 0) n->extra_byte = (u8)colour;
            if (swirl) {
                a->initpos[1] += up;   /* its turning starts from there */
                n->mat[3][1] += up;
            }
        }
        dress_portal(a->child, up, colour);
    }
}
int trials_portal(const struct item* item) { return item != NULL && (item == s_portal || item == s_rush_portal); }
static Item* add_portal(const f32* at, int wave, int colour, s32* active) {
    static iteminst inst;
    iteminfo* info = info_named(9, 0, "EXIT_PORTAL");
    Item* item;
    f32 mat[4][4];
    if (info == NULL) return NULL;
    memset(&inst, 0, sizeof inst);
    inst.ctriidx = -1;
    inst.params[0] = 1;   /* its level is not looked up by name */
    CopyMat4(unitmat, &mat[0][0]);
    memcpy(mat[3], at, 3 * sizeof(f32));
    item = NewItemPtr();
    SetItem(item, &inst, info, mat[0]);
    dress_portal(item->atree.root, SWIRL_UP, colour);
    item->data.exit.wave = (s16)wave;
    PlaceItem(item);
    *active = item->active;
    return item;
}
/* as HideExits shuts one */
static void show_portal(Item* item, s32* active, int open) {
    if (item == NULL || item->objgrp.node == NULL) return;
    if (!open) {
        if (!(item->active & 0x8000)) {   /* (the game adds 0x4000 to a shut one in view: that is no state to go back to) */
            *active = item->active;
            MBTreeSetFlags(item->objgrp.node, 2, 0);
        }
        item->active = -0x8000;
    } else if (item->active & 0x8000) {
        item->active = (s16)*active;
        MBTreeClearFlags(item->objgrp.node, 2, 0);
    }
}

void trials_items_loaded(void) {
    struct atreeheader* model;
    f32 mat[4][4];
    int i;
    if (s_on && s_rush == 0) {
        level_items();
        count_level(0);
    }
    s_portal = s_rush_portal = NULL;
    s_scroll = NULL;
    s_shop = s_stand = NULL;
    s_shops = -1;
    for (i = 0; i < NPLAYERS; i++) s_shop_touched[i] = s_stand_touched[i] = 1;
    s_touched = 1;   /* whoever starts beside it has to walk up to it first */
    if (CurWorld != WORLD_TOWER || DemoMode != 0) return;
    s_portal = add_portal(s_portal_at, PORTAL_WAVE, RANDOM_COLOUR, &s_portal_active);
    if (s_portal == NULL) return;
    s_rush_portal = add_portal(s_rush_at, RUSH_WAVE, RUSH_COLOUR, &s_rush_active);
    CopyMat4(unitmat, &mat[0][0]);

    if ((model = AtreeMatchAnyHeader("SCROLL", 0)) != NULL) {
        memcpy(mat[3], s_scroll_at, sizeof s_scroll_at);
        s_scroll = MBNewNode(ItemRootNode, mat[0], 1);
        memset(&s_scroll_tree, 0, sizeof s_scroll_tree);
        s_scroll_tree.root = AtreeInit(model, &s_scroll_tree, NULL, 0x800);
        s_scroll_tree.animinfo.repeat = 1;
        MBNodeSetParent(s_scroll_tree.root->node, s_scroll);
        s_scroll->scale[0] = s_scroll->scale[1] = s_scroll->scale[2] = 1.7f;
    }
    if ((model = AtreeMatchAnyHeader("TREAS_GOLDGEM", 0)) != NULL) {
        memcpy(mat[3], s_shop_at, sizeof s_shop_at);
        s_shop = MBNewNode(ItemRootNode, mat[0], 1);
        memset(&s_shop_tree, 0, sizeof s_shop_tree);
        s_shop_tree.root = AtreeInit(model, &s_shop_tree, NULL, 0x800);
        s_shop_tree.animinfo.repeat = 1;
        MBNodeSetParent(s_shop_tree.root->node, s_shop);
        s_shop->scale[0] = s_shop->scale[1] = s_shop->scale[2] = 2.5f;
    }
    if ((model = AtreeMatchAnyHeader("TREAS_SILVER", 0)) != NULL) {
        memcpy(mat[3], s_token_at, sizeof s_token_at);
        s_stand = MBNewNode(ItemRootNode, mat[0], 1);
        memset(&s_stand_tree, 0, sizeof s_stand_tree);
        s_stand_tree.root = AtreeInit(model, &s_stand_tree, NULL, 0x800);
        s_stand_tree.animinfo.repeat = 1;
        MBNodeSetParent(s_stand_tree.root->node, s_stand);
        s_stand->scale[0] = s_stand->scale[1] = s_stand->scale[2] = 2.5f;
    }
    show_portal(s_portal, &s_portal_active, 0);   /* until tower_frame knows better */
    show_portal(s_rush_portal, &s_rush_active, 0);
    show_shops();
    host_log("trials: token shop %s\n", s_stand != NULL ? "there" : "without a model");
    host_log("trials: rewards %s\n", s_shop != NULL ? "there" : "without a model");
    host_log("trials: portal %s, scroll %s\n", s_portal->objgrp.node != NULL ? "there" : "without a model", s_scroll != NULL ? "there" : "without a model");
}

/* shut while somebody's version doesn't know it, and for a guest while the host says so */
static int may_open(void) { return net_guest() ? net_trials_heard() && (s_trial.open & 1) : net_trials_ready(); }

/* Seals are only ever spent on rewards, so whoever has a reward had some; tokens are older than this rule in some files */
int trials_earned(int num) {
    int i;
    if (num < 0 || num >= NPLAYERS) return 0;
    if (s_hero[num].seals > 0 || s_token[num].blank != 0 || rewards_any(num)) return 1;
    for (i = 0; i < TRIALS; i++)
        if (s_token[num].of[i] != 0) return 1;
    return 0;
}
static void show_shops(void) {   /* for a PC's own heroes, as soon as one of them has earned Seals */
    int i, there = 0;
    for (i = 0; i < NPLAYERS; i++) there |= players[i].state != 0 && !net_remote(i) && trials_earned(i);
    if (there == s_shops) return;
    s_shops = there;
    for (i = 0; i < 2; i++) {
        mbnode* n = i ? s_stand : s_shop;
        if (n == NULL) continue;
        if (there) MBTreeClearFlags(n, 2, 1);
        else MBTreeSetFlags(n, 2, 1);
    }
    host_log("trials: shops %s\n", there ? "shown" : "hidden, no Seals yet");
}

static int playing(void) {
    return game_mode == MG_PLAY && start_of_stage == 0 && end_of_stage == 0 && cam_wait == 0 && optmenu_active == 0 && (paused | help) == 0 &&
           messagebox_state == 0 && !full_screen_inventory_up && PlayerWindowsHidden == 0 && view_mode == 0 && !pc_cutscene();
}
static f32 flat_far(const f32* a, const f32* b) { return __builtin_sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[2] - b[2]) * (a[2] - b[2])); }
static int hero_near(const f32* at, f32 far) {
    int i;
    for (i = 0; i < NPLAYERS; i++)
        if (!net_remote(i) && players[i].state == 1 && flat_far(players[i].pos, at) < far) return 1;
    return 0;
}
static void label(const f32* at, f32 high, s32 font, f32 scale, const char* text) {
    f32 pos[4] = {at[0], at[1] + high, at[2], 1.0f};
    pc_draw_world_label(NULL, NULL, pos, 0, 0.0f, font, scale, text, 0);
}

static int next_count(int num) {   /* tokens can bring more than what is chosen at the scroll */
    int n = count_of(s_token[num].queue);
    return n > trials_wanted() ? n : trials_wanted();
}
static void tower_frame(void) {
    static f32 turn, spark;
    int num = trials_chooser(), open, beaten, world, i, list[16], campaign = trials_campaign();
    char text[48];
    if (!net_guest() && num >= 0) {
        int story = net_trials_ready() ? trials_wanted_tier() : 1;   /* (somebody's older version would not know of it) */
        if (story != s_story) {
            s_story = story;
            net_trials_say();
        }
    }
    if (!net_guest() && s_trial.wave == 0 && num >= 0 && (s_trial.count != next_count(num) || s_trial.tier != trials_wanted_tier())) {
        s_trial.count = (u8)next_count(num);   /* the others read it at the portals */
        s_trial.tier = (u8)trials_wanted_tier();
        net_trials_say();
    }
    if (s_portal == NULL || s_portal->objgrp.node == NULL) return;
    open = may_open();
    beaten = net_guest() ? s_trial.open >> 1 & 1 : rush_list(list) != 0;
    world = net_guest() ? !(s_trial.open & 4) : any_world();
    show_portal(s_portal, &s_portal_active, campaign && open && world);
    show_portal(s_rush_portal, &s_rush_active, campaign && open && beaten);
    show_shops();
    if (s_scroll != NULL) {   /* larger than the levels' scrolls, turning in the air, glowing and sparkling */
        f32 s, c;
        turn += SPF;
        if (turn > 6.2831853f * 10) turn -= 6.2831853f * 10;
        s = __builtin_sinf(turn);
        c = __builtin_cosf(turn);
        s_scroll->mat[0][0] = c;
        s_scroll->mat[0][2] = -s;
        s_scroll->mat[2][0] = s;
        s_scroll->mat[2][2] = c;
        s_scroll->mat[3][1] = s_scroll_at[1] + 1.6f + 0.35f * __builtin_sinf(turn * 2);
        MBTreeSetAmbientAdd(s_scroll, (s32)(90 + 70 * __builtin_sinf(turn * 3)), 1);
        AnimateATree(&s_scroll_tree, 0, 0);
        if ((spark += SPF) > 1.4f && playing()) {
            f32 pos[3] = {s_scroll_at[0], s_scroll->mat[3][1] + 0.6f, s_scroll_at[2]};
            spark = 0;
            StartGemFX(pos, 1);
        }
    }
    if (s_shop != NULL && s_shops) {
        MBTreeSetAmbientAdd(s_shop, (s32)(60 + 50 * __builtin_sinf(turn * 2)), 1);
        AnimateATree(&s_shop_tree, 0, 0);
    }
    if (s_stand != NULL && s_shops) {
        MBTreeSetAmbientAdd(s_stand, (s32)(60 + 50 * __builtin_sinf(turn * 2 + 1)), 1);
        AnimateATree(&s_stand_tree, 0, 0);
    }
    if (!playing()) return;
    if (s_shops && hero_near(s_token_at, 6.0f)) label(s_token_at, 4.6f, 7, 0.45f, "TOKENS");   /* (the rewards are right beside it) */
    for (i = 0; i < NPLAYERS && s_shops; i++) {
        f32 off;
        if (net_remote(i) || players[i].state != 1) continue;
        off = flat_far(players[i].pos, s_token_at);
        if (!s_stand_touched[i] && off < SCROLL_REACH && fabsf(players[i].pos[1] - s_token_at[1]) < 4) {
            s_stand_touched[i] = 1;
            pc_tokens_menu(i);
            return;
        }
        if (off > SCROLL_LEAVE) s_stand_touched[i] = 0;
    }
    if (s_shops && hero_near(s_shop_at, 12.0f)) label(s_shop_at, 4.6f, 7, 0.45f, "REWARDS");
    for (i = 0; i < NPLAYERS && s_shop != NULL && s_shops; i++) {   /* every hero for their own profile, guests too */
        f32 off;
        if (net_remote(i) || players[i].state != 1) continue;
        off = flat_far(players[i].pos, s_shop_at);
        if (!s_shop_touched[i] && off < SCROLL_REACH && fabsf(players[i].pos[1] - s_shop_at[1]) < 4) {
            s_shop_touched[i] = 1;
            pc_rewards_menu(i);
            return;
        }
        if (off > SCROLL_LEAVE) s_shop_touched[i] = 0;
    }
    if (campaign && hero_near(s_portal_at, LABEL_NEAR)) {
        label(s_portal_at, 5.0f, 7, 0.5f, "RANDOM LEVEL");
        if (!open) label(s_portal_at, 3.2f, 1, 0.5f, "Everybody needs the newest version");
        else if (!world) label(s_portal_at, 3.2f, 1, 0.5f, net_guest() ? "The host has to open a world first" : "Open a world first");
        else if (s_trial.count != 0) {
            snprintf(text, sizeof text, "%d modifier%s, difficulty %d", s_trial.count, s_trial.count == 1 ? "" : "s", s_trial.tier);
            if (num >= 0 && s_token[num].queue != 0) snprintf(text + strlen(text), sizeof text - strlen(text), ", %d by token", count_of(s_token[num].queue));
            label(s_portal_at, 3.2f, 1, 0.5f, text);
        }
    }
    if (campaign && s_rush_portal != NULL && hero_near(s_rush_at, LABEL_NEAR)) {
        label(s_rush_at, 5.0f, 7, 0.5f, "BOSS RUSH");
        if (!open) label(s_rush_at, 3.2f, 1, 0.5f, "Everybody needs the newest version");
        else if (!beaten) label(s_rush_at, 3.2f, 1, 0.5f, net_guest() ? "The host has to defeat a boss first" : "Defeat a boss first");
        else if (s_trial.tier != 0) {
            snprintf(text, sizeof text, "Difficulty %d", s_trial.tier);
            label(s_rush_at, 3.2f, 1, 0.5f, text);
        }
    }
    if (hero_near(s_scroll_at, 12.0f)) label(s_scroll_at, 4.6f, 7, 0.45f, net_guest() ? "THE HOST CHOOSES HERE" : campaign ? "DIFFICULTY AND MODIFIERS" : "DIFFICULTY");
    if (num < 0 || s_scroll == NULL || players[num].state != 1) return;
    if (!s_touched && flat_far(players[num].pos, s_scroll_at) < SCROLL_REACH && fabsf(players[num].pos[1] - s_scroll_at[1]) < 4) {
        s_touched = 1;
        pc_trials_menu(num);
    } else if (s_touched && flat_far(players[num].pos, s_scroll_at) > SCROLL_LEAVE) {
        s_touched = 0;
    }
}

/* ---- for trialmods.c ---- */
TrialState* trials_its(void) { return &s_trial; }
int trials_random(int n) { return random_of(n); }
int trials_playing(void) { return s_on && s_rush == 0 && playing(); }
float trials_secs(void) { return s_secs; }
float trials_full(int slot) { return s_health_made[slot]; }
void trials_exact(int on) { s_exact = on; }
void trials_label(const float* at, float high, int font, float scale, const char* text) { label(at, high, font, scale, text); }
int trials_bonus(int seals) { return tier_pay(seals); }

/* ---- the level ---- */
static f32 s_show;   /* seconds the scroll with the modifiers still shows */
static f32 s_show_all;   /* as long as it was to show */
static f32 s_paid_secs;  /* since a boss of the rush fell: what it paid shows */
#define SHOW_SECS 8.0f
#define SHOW_MORE 1.2f   /* for each modifier */
#define SHOW_RUSH 10.0f
#define SHOW_FADE 0.4f

static void trial_over(void) {
    s_on = s_began = s_ended = 0;
    s_show = 0;
    if (s_trial.wave == 0) return;
    s_trial.wave = 0;
    s_trial.mods = s_trial.forced = 0;
    s_trial.dry = s_trial.broken = 0;
    s_trial.count = s_trial.tier = s_trial.late = 0;
    s_trial.rush = s_trial.gate = 0;
    if (!net_guest()) net_trials_say();
}

/* ---- the portal after a boss ----
 * The host sets it down where everybody can reach it, and it opens for all who still stand. No level with a boss has the model of an
 * exit, so the tower's items are loaded for it (items.c LoadItems). */
#define GATE_COMES 4.0f        /* seconds after the boss is gone: time for its gold */
#define GATE_REACH 5.0f
#define GATE_OPENS 3.0f        /* it may come up right where they stand: time to walk off to the gold */
#define GATE_MOVES 45.0f       /* nobody took it that long: it comes to a hero, whatever was in the way */
#define GATE_FADE 0.6f         /* the light on the heroes, before they go */
static mbnode* s_gate;
static atree s_gate_tree;
static int s_gate_shown;
static f32 s_gate_secs, s_gate_go, s_gate_shown_at[3];

/* an open place on the flat floor in front of each boss, from the levels' floors: clear of its rocks, steps and edges, and in the
 * picture. The Spider Queen's web and the Genie's ring have none that suits everybody */
static const struct { s32 boss; f32 at[3]; } s_gate_at[] = {
    {E_LICH, {0, 0, 16}},     {E_DRAGON, {-6, 29, 20}}, {E_CHIMERA, {0, 0, 4}},    {E_PBOSS, {0, 0, 23}},    {E_YETI, {7, -3.8f, -38}},
    {E_WRAITH, {0, 0, 12}},   {E_SKORNE1, {0, -10, 18}}, {E_SKORNE2, {0, -10, 18}}, {E_GARM, {0, 0, 14}},
};
#define GENIE_RING 34.0f   /* the wide stone path round his pit */

static int gate_floor(const f32* at, f32* out) {   /* is there a floor near this height? */
    f32 pos[3] = {at[0], at[1] + 1.0f, at[2]};
    worldcol below;
    memset(&below, 0, sizeof below);
    if (FloorCollide(pos, &below, 1, 0, 1.0f, 4.0f, -5.0f) == NULL || fabsf(below.mat[3][1] - at[1]) > 3.0f) return 0;
    out[0] = at[0];
    out[1] = below.mat[3][1] + 0.5f;
    out[2] = at[2];
    return 1;
}
static int gate_spot(f32* out, int to_hero) {
    f32 mid[3] = {0, 0, 0}, boss[3], first[3] = {0, 0, 0}, share;
    int i, n = 0;
    for (i = 0; i < NPLAYERS; i++) {
        if (players[i].state != 1) continue;
        if (n++ == 0) memcpy(first, players[i].pos, sizeof first);
        mid[0] += players[i].pos[0];
        mid[2] += players[i].pos[2];
    }
    if (n == 0) return 0;
    mid[0] /= n;
    mid[2] /= n;
    memcpy(boss, BossStartPos, sizeof boss);
    for (i = 0; i < (int)(sizeof s_gate_at / sizeof s_gate_at[0]) && !to_hero; i++)
        if (s_gate_at[i].boss == BossType && gate_floor(s_gate_at[i].at, out)) return 1;
    if (BossType == E_DJINN && !to_hero) {   /* on the path, on the first hero's side */
        f32 x = first[0] - boss[0], z = first[2] - boss[2], far = __builtin_sqrtf(x * x + z * z);
        f32 at[3] = {boss[0] + x * GENIE_RING / (far + 0.01f), 6.0f, boss[2] + z * GENIE_RING / (far + 0.01f)};
        if (far > 1.0f && gate_floor(at, out)) return 1;
    }
    for (share = 0.5f; share > -0.01f && !to_hero; share -= 0.125f) {   /* between the heroes and where the boss began */
        f32 pos[3] = {mid[0] + (boss[0] - mid[0]) * share, first[1], mid[2] + (boss[2] - mid[2]) * share};
        if (gate_floor(pos, out)) return 1;
    }
    out[0] = first[0];   /* there is a floor under a hero */
    out[1] = first[1] + 0.5f;
    out[2] = first[2];
    return 1;
}
static void gate_show(void) {
    struct atreeheader* model = item_anim != NULL ? AtreeMatch(item_anim, "EXIT_PORTAL", 0) : NULL;
    f32 mat[4][4];
    s_gate_shown = 1;
    memcpy(s_gate_shown_at, s_trial.at, sizeof s_gate_shown_at);
    CopyMat4(unitmat, &mat[0][0]);
    memcpy(mat[3], s_trial.at, sizeof s_trial.at);
    if (s_gate != NULL) {
        memcpy(s_gate->mat[3], s_trial.at, sizeof s_trial.at);
    } else if (model != NULL) {
        s_gate = MBNewNode(ItemRootNode, mat[0], 1);
        memset(&s_gate_tree, 0, sizeof s_gate_tree);
        s_gate_tree.root = AtreeInit(model, &s_gate_tree, NULL, 0x800);
        s_gate_tree.animinfo.repeat = 1;
        dress_portal(s_gate_tree.root, 0, RUSH_COLOUR);
        MBNodeSetParent(s_gate_tree.root->node, s_gate);
    }
    host_log("trials: the portal opens at %.1f %.1f %.1f%s\n", s_trial.at[0], s_trial.at[1], s_trial.at[2], s_gate != NULL ? "" : ", without a model");
}
static void gate_enter(void) {   /* the host: everybody is in it */
    s_exit = s_rush < s_list_n ? boss_wave(s_list[s_rush]) : TowerWave;
    if (s_rush < s_list_n) {
        rush_fight(s_rush + 1);
        net_trials_say();   /* before the level itself is announced */
    }
    net_rush_on(s_exit);
}
static void rush_frame(void) {
    static f32 spark;
    int i, standing = 0, in = 0, gone = net_guest() ? net_level_won() : s_exit != 0;
    if (!trials_rush() || game_mode != MG_PLAY || BossIsDead == 0 || end_of_stage != 0 || (paused | help) != 0) return;
    if (gone) {
        if (s_gate_go == 0)
            for (i = 0; i < NPLAYERS; i++)
                if (players[i].state == 1) SetSkinFX(&players[i].skinfx, TextureExit, 10, 1, 0.5f);
        if ((s_gate_go += SPF) >= GATE_FADE) auto_exit_flag = 1;   /* as after the wizard's words */
        return;
    }
    s_gate_secs += SPF;
    if (!net_guest() && ((s_trial.gate == 0 && s_gate_secs > GATE_COMES) || (s_trial.gate != 0 && s_gate_secs > GATE_MOVES))) {
        if (gate_spot(s_trial.at, s_trial.gate != 0)) {
            s_trial.gate = (u8)s_rush;
            s_gate_secs = 0;
            net_trials_say();
        }
    }
    if (s_trial.gate != s_rush) return;
    if (!s_gate_shown || memcmp(s_gate_shown_at, s_trial.at, sizeof s_gate_shown_at) != 0) gate_show();
    if (s_gate != NULL) AnimateATree(&s_gate_tree, 0, 0);
    if ((spark += SPF) > 0.7f) {
        f32 pos[3] = {s_trial.at[0], s_trial.at[1] + 1.5f, s_trial.at[2]};
        spark = 0;
        StartGemFX(pos, 1);
    }
    if (playing()) {
        char text[48];
        if (s_rush < s_trial.count) snprintf(text, sizeof text, "FIGHT %d OF %d", s_rush + 1, s_trial.count);
        else snprintf(text, sizeof text, "TO THE TOWER");
        label(s_trial.at, 5.0f, 7, 0.5f, text);
    }
    if (net_guest() || s_gate_secs < GATE_OPENS) return;   /* the host sees when all who stand are in it */
    for (i = 0; i < NPLAYERS; i++) {
        if (players[i].state != 1 && players[i].state != 4) continue;
        standing++;
        in += flat_far(players[i].pos, s_trial.at) < GATE_REACH && fabsf(players[i].pos[1] - s_trial.at[1]) < 6;
    }
    if (standing > 0 && in == standing) gate_enter();
}

void trials_level(void) {
    int n = 0;
    s_portal = s_rush_portal = NULL;
    s_scroll = s_shop = s_stand = NULL;
    s_gate = NULL;
    s_gate_shown = 0;
    s_gate_secs = s_gate_go = s_paid_secs = 0;
    if (game_wave >> 8 == WORLD_TOWER) s_run_paid = 0;   /* a run ends there */
    s_rush = s_exit = s_paid = 0;
    s_end = 0;
    s_finished = 0;
    trialshow_begin();
    if (s_tagged) set_it(-1);   /* the tag ends with the level */
    memset(s_lit, 0, sizeof s_lit);
    if (s_ended) trial_over();
    s_secs = s_it_secs = 0;
    s_grown = s_hurt = 0;
    s_thief_secs = 0;
    memset(s_elite, 0, sizeof s_elite);
    memset(s_boom, 0, sizeof s_boom);
    memset(s_blasted, 0, sizeof s_blasted);
    s_counts_n = 0;   /* the items are other ones now */
    s_bomb = -1;
    s_fuse = 0;
    s_wait[0] = s_wait[1] = DEATH_COMES;
    if (!net_guest()) memset(s_trial.slot, -1, sizeof s_trial.slot);
    s_on = s_trial.wave != 0 && game_wave == s_trial.wave;
    if (s_on) s_back = s_trial.rush != 0 ? 2 : 1;
    else if (game_wave >> 8 != WORLD_SECRET && game_wave >> 8 != WORLD_TOWER) s_back = 0;
    if (s_on) {
        s_rush = s_trial.rush;
        s_rush_pay = s_trial.pay;
        if (s_rush <= 1) s_run_paid = 0;
        s_rush_all = s_rush != 0 && s_rush == s_trial.count && s_trial.count == BOSSES ? tier_pay(RUSH_FINISH) : 0;
        n = count_of(s_trial.mods);
        tm_level(!s_began);
        if (!s_began || s_rush != 0) {
            s_show = s_show_all = s_rush != 0 ? SHOW_RUSH : SHOW_SECS + SHOW_MORE * n;
            s_told_done = s_told_total = s_told_late = s_told_left = 0;
            s_thieved = s_caught_told = s_late_told = 0;
            memset(s_drained, 0, sizeof s_drained);
        }
        s_began = 1;
        host_log("trials: level %03X begins with modifiers %llX\n", (int)game_wave, s_trial.mods);
    } else if (net_guest()) {
        s_began = s_began && game_wave >> 8 == WORLD_SECRET;   /* the host says when it is over */
    } else if (game_wave >> 8 != WORLD_SECRET) {
        trial_over();
    }
}

/* the tower begins, and the place of the world played last is set: every PC puts its own heroes there (pmotion.c get_player_pos) */
void trials_tower_start(int chosen) {
    f32 at[3];
    int back = s_back;
    s_back = 0;
    if (!back || chosen || (back == 2 ? s_rush_portal : s_portal) == NULL || StartTransmitterList[0] == NULL) return;   /* chosen: back from a menu of the tower's, where they were */
    if (!gate_floor(s_back_at[back - 1], at)) return;
    SetPlayerStartPos(0);   /* the camera of the tower's middle */
    PlayerStartPos[0] = at[0];
    PlayerStartPos[1] = at[1] - 0.5f;
    PlayerStartPos[2] = at[2];
    /* Facing the portal. Online the first hero of a PC is placed by this angle, the others by the camera's: the same one, so nobody shares
     * a place */
    PlayerStartYaw = StartTransmitter->pyr[1];
    host_log("trials: back before the %s portal, %.1f %.1f %.1f\n", back == 2 ? "boss rush" : "random", PlayerStartPos[0], PlayerStartPos[1], PlayerStartPos[2]);
}

/* what a scroll in a level looks like, over play: small, at the left edge, gone again after a while. It stops nobody.
 * seen: 0 to 1 */
static void scroll_text(char text[][64], s32 n, f32 seen) {
    const f32 scale = 0.36f;
    s32 i, w = 0, h, x, y = 84, line = 13, clear;
    MBBlit* blit;
    seen = seen < 0 ? 0 : seen > 1 ? 1 : seen;
    clear = 255 - (s32)(255 * seen);
    for (i = 0; i < n; i++) {
        s32 wide = FontStringWidth(text[i], 6, scale);
        w = wide > w ? wide : w;
    }
    w += 34;
    h = n * line + 32;
    x = (s32)(256 - 256 * gfx_corner_factor()) + 6;
    blit = MBNewTempBlit((s32)MBOX_FindTexture("SCROLL_A", 0), x, y, w, h);
    blit->prompt_player = PC_BLIT_UNDER_TEXT;
    MBBlitSetAlpha(blit, (u32)clear);
    for (i = 0; i < n; i++) {
        MBTextMsg* m = DrawTextScaled(1, y + 15 + i * line, 6, i == n - 1 ? 0x5C1A03 : 0x160C03, scale, text[i]);
        if (m == NULL) continue;
        m->x = (s16)(x + (w - FontStringWidth(text[i], 6, scale)) / 2);   /* also left of the 4:3 part */
        MBFontMsgSetAlpha(m, clear);
    }
}
static f32 start_seen(void) {   /* the scroll of the level's start fades in and out */
    f32 seen = s_show / SHOW_FADE, in = (s_show_all - s_show) / SHOW_FADE;
    return seen < in ? seen : in;
}
/* what the fight pays, in one number: the same before it, after it and in the note as it is paid. Returns the number of lines */
static s32 rush_reward_lines(char text[][64], s32 n) {
    if (s_rush_all != 0) snprintf(text[n++], sizeof text[0], "Boss: %d, bonus for all %d: %d", s_rush_pay, BOSSES, s_rush_all);
    snprintf(text[n++], sizeof text[0], "Reward: %d " SEALS_NAME, s_rush_pay + s_rush_all);
    return n;
}
/* the boss is defeated: what it pays and what the run comes to with it, until everybody leaves. Only then is it paid (trials_won) */
static void rush_paid_message(void) {
    char text[5][64];
    s32 n = 0;
    s_paid_secs += SPF;
    snprintf(text[n++], sizeof text[0], "%s defeated", s_boss[boss_of(game_wave)].name);
    n = rush_reward_lines(text, n);
    if (s_run_paid > 0) snprintf(text[n++], sizeof text[0], "Run total with this: %d", s_run_paid + s_rush_pay + s_rush_all);
    snprintf(text[n++], sizeof text[0], "Enter the portal to collect");
    scroll_text(text, n, s_paid_secs / SHOW_FADE);
}
static void rush_message(void) {
    char text[6][64];
    s32 n = 0;
    s_show -= SPF;
    snprintf(text[n++], sizeof text[0], "Boss rush: fight %d of %d", s_rush, s_trial.count);
    snprintf(text[n++], sizeof text[0], "%s", s_boss[boss_of(game_wave)].name);
    if (s_trial.tier > 1) snprintf(text[n++], sizeof text[0], "Difficulty %d", s_trial.tier);
    if (s_run_paid > 0) snprintf(text[n++], sizeof text[0], "Run total so far: %d", s_run_paid);
    n = rush_reward_lines(text, n);
    scroll_text(text, n, start_seen());
}
/* the hourglass of the game's own levels with a time (gamemain.c init_wave_timer), small, and the time beside it */
static void hourglass(s32 x, s32 y, s32 size, f32 gone) {
    static const s32 part[3][2] = {{0, 128}, {24, 41}, {106, 23}};
    s32 i;
    for (i = 0; i < 3; i++) {   /* the glass, the sand above, the sand below */
        f32 top = i == 1 ? 24 + 39 * gone : i == 2 ? 106 - 38 * gone : 0, high = i == 1 ? 41 - 39 * gone : i == 2 ? 23 + 38 * gone : part[0][1];
        s32 at = (s32)(top * size / 128), h = (s32)(high * size / 128 + 0.5f);
        MBBlit* blit;
        if (h < 1) continue;
        blit = MBNewTempBlit((s32)MBOX_FindTexture(i == 0 ? "TIMER" : "TIMER_SAND", 0), x, y + at, size, h);
        if (i == 1) MBBlitSetCrop(blit, -1.0f, -1.0f, (41 * gone + 23) / 128, 0.5f);
        if (i == 2) MBBlitSetCrop(blit, -1.0f, -1.0f, (105 - 38 * gone) / 128, 1.0f);
        MBBlitSetZ(blit, i == 0 ? 63913.0f : 63911.0f);
    }
}
static void clock_show(void) {
    char text[16];
    s32 secs = s_trial.late ? 0 : (s32)(s_left + 0.99f), rgb = secs > 30 ? 0xFFFFFF : secs > 0 && (s32)(s_left * 4) % 2 ? 0xFFC040 : 0xFF4040;
    hourglass(212, 26, 32, s_time > 0 ? 1.0f - (s_trial.late ? 0 : s_left) / s_time : 1.0f);
    snprintf(text, sizeof text, "%d:%02d", (int)secs / 60, (int)secs % 60);
    DrawTextScaled(248, 32, 6, rgb, 0.7f, text);
}
/* the ten stones: all of them are lit when the level can't pay more, none after the time is up; -1: nothing in it counts */
static int stones_lit(void) {
    int lit = share_now() * TRIAL_STONES / FULL_PAY_SHARE;
    return s_trial.total == 0 ? -1 : s_trial.late ? 0 : lit > TRIAL_STONES ? TRIAL_STONES : lit;
}
static int leaving(void) { return game_mode == MG_PLAY && end_of_stage != 0 && (paused | help) == 0 && optmenu_active == 0; }   /* on the exit: they stay until the scroll */
static int earns(int num) { return !net_remote(num) && players[num].state != 0 && players[num].state != 2 && players[num].state != 3; }
static void end_frame(void) {   /* this PC's own heroes: what they have with it */
    char have[NPLAYERS][32];
    int i, n = 0, own = 0;
    for (i = 0; i < NPLAYERS; i++) own += earns(i);
    for (i = 0; i < NPLAYERS; i++) {
        if (!earns(i)) continue;
        if (own == 1) snprintf(have[n++], sizeof have[0], "You have %d", s_hero[i].seals);
        else if (players[i].save.name[0] > ' ') snprintf(have[n++], sizeof have[0], "%.8s has %d", (const char*)players[i].save.name, s_hero[i].seals);
        else snprintf(have[n++], sizeof have[0], "Player %d has %d", i + 1, s_hero[i].seals);
    }
    if (s_trial.late) snprintf(have[0], sizeof have[0], "The time ran out"), n = 1;   /* why there are none */
    trialshow_end(s_end, stones_lit(), s_earned, have, n);
    if (!s_trial.late) trialshow_tokens(s_end, s_trial.mods & ~s_trial.forced, n);
}
/* the level is over for everybody: is it completed (as gamemain.c sees it before trials_won), and has its scroll been up long enough? */
int trials_finished(void) { return s_finished; }
int trials_end_shown(void) {
    int i, to = skip_wave, standing = 0;
    if (!s_on || s_rush != 0 || !active_players || quit_level != 0) return 1;
    if (s_finished) goto shown;
    for (i = 0; i < NPLAYERS; i++) standing |= players[i].state != 0 && players[i].state != 11;
    if ((!standing || (net_was_called_away() && to >= OVERRIDE_BASE)) && !net_level_won()) return 1;
    if (to >= 2 && to != 12 && to < OVERRIDE_BASE) return 1;   /* into a secret level: this one goes on afterwards */
    host_log("trials: the scroll: %d stones, %d Seals\n", stones_lit(), pay_now());
    s_finished = 1;
    pc_level_complete();   /* first: whoever closes the game now, or loses the host, keeps it */
shown:
    s_end += SPF;
    if (s_end >= TRIAL_END_READ)
        for (i = 0; i < NPLAYERS; i++)
            if (!net_remote(i) && (PlayerControl[i].edges & 0xF000000)) return 1;
    return s_end >= TRIAL_END_SECS;
}
static void message_frame(void) {
    char text[TRIALS_MOST + 7][64];
    s32 i, n = 0;
    if (s_on && s_rush == 0) {
        trialshow_make();
        if (s_end > 0) end_frame();
        else if (stones_lit() >= 0 && s_show <= 0 && (playing() || leaving())) trialshow_stones(stones_lit());
        if (s_end <= 0 && s_show <= 0 && (playing() || leaving())) trialshow_mods(trials_mods(), TR_TRAPS, tm_trap_secs(), TR_SUPER_GEN, tm_super_pay());   /* the scroll of the start named them */
    }
    if (s_on && s_rush == 0) tm_frame();
    if (trials_on(TR_TIME) && playing()) clock_show();
    if (trials_on(TR_BOOM) && playing())
        for (i = 0; i < (int)(sizeof s_boom / sizeof s_boom[0]); i++)   /* the warning: it blinks faster and faster */
            if (s_boom[i].secs > 0 && (int)(8.0f / (s_boom[i].secs + 0.4f)) % 2 == 0) label(s_boom[i].at, 2.0f, 7, 0.9f, "!");
    if (trials_rush() && BossIsDead != 0 && !s_paid) {
        if (playing()) rush_paid_message();
        return;
    }
    if (!s_on || s_show <= 0 || !playing()) return;
    if (s_rush != 0) {
        rush_message();
        return;
    }
    s_show -= SPF;
    for (i = 0; i < TRIALS && n <= TRIALS_MOST; i++)
        if (s_trial.mods >> i & 1) {
            if (i == TR_TIME) snprintf(text[n++], sizeof text[0], "%s %d:%02d", s_mods[i].name, s_trial.left / 60, s_trial.left % 60);
            else snprintf(text[n++], sizeof text[0], "%s", s_mods[i].name);
        }
    if (s_trial.tier > 1) snprintf(text[n++], sizeof text[0], "Difficulty %d", s_trial.tier);
    snprintf(text[n++], sizeof text[0], "Up to %d " SEALS_NAME, s_trial.pay);
    scroll_text(text, n, start_seen());
}

/* the level is completed. Every PC pays its own heroes, also those who fell on the way */
void trials_won(void) {
    int i, seals = s_rush != 0 ? s_rush_pay + s_rush_all : pay_now();
    if (!s_on) return;
    if (s_paid) {   /* as its scroll came up, which is over now */
        s_on = 0;
        return;
    }
    s_earned = seals;
    for (i = 0; i < NPLAYERS; i++) {
        Player* p = &players[i];
        if (!earns(i)) continue;
        trials_give(i, prestige_pay(i, seals));
        if (prestige_pay(i, seals) > seals) net_note(8.0, "%.8s: %d more for prestige", (const char*)p->save.name, prestige_pay(i, seals) - seals);
        if (trials_on(TR_JUNK) && p->state != 0xB) {
            p->gold += p->gold < MOST_DOUBLED ? p->gold : MOST_DOUBLED;
            if (p->gold > MOST_GOLD) p->gold = MOST_GOLD;
        }
        if (s_rush == 0 && !s_trial.late) {   /* a token of every modifier that came by chance */
            int k;
            for (k = 0; k < TRIALS; k++)
                if ((s_trial.mods & ~s_trial.forced) >> k & 1 && s_token[i].of[k] < TOKEN_MOST) s_token[i].of[k]++;
        }
        host_log("trials: player %d gets %d and has %d\n", i + 1, prestige_pay(i, seals), s_hero[i].seals);
    }
    if (s_rush != 0) {
        s_run_paid += seals;
        if (s_rush == s_trial.count) net_note(15.0, "Collected %d %s. Boss rush complete! Run total: %d", seals, SEALS_NAME, s_run_paid);
        else net_note(8.0, "Collected %d %s. Run total: %d", seals, SEALS_NAME, s_run_paid);
    }
    if (s_rush != 0) achieve_rush(s_rush, s_trial.count, BOSSES, s_trial.tier);
    else if (!s_trial.late) achieve_random(s_trial.mods, s_trial.tier);
    s_paid = 1;   /* once */
    if (!s_finished) s_on = 0;   /* (else the scroll shows it still) */
}

void trials_frame(void) {
    if (!(game_mode & MODE_GROUP_GAME)) {   /* the title: the next game begins anew */
        s_back = 0;
        if (s_trial.wave != 0 && !net_on()) trial_over();
        return;
    }
    if (CurWorld == WORLD_TOWER && game_mode == MG_PLAY) tower_frame();
    shut_frame();
    rush_frame();
    message_frame();
    rewards_frame();
}

/* ---- the profile ---- A text file, so that a later version can add lines and this one still reads it. A game before 1.1.0 leaves
 * it alone; the name tells a hero apart from another one it saved under the same number since */
#define WANT_FIRST 3
int trials_spend(int num, int seals) {
    if (seals < 0 || trials_seals(num) < seals || s_hero[num].shut) return 0;   /* (shut: what was bought isn't known) */
    s_hero[num].seals -= seals;
    return 1;
}
void trials_give(int num, int seals) {
    if (num >= 0 && num < NPLAYERS && seals > 0) s_hero[num].seals = s_hero[num].seals + seals > MOST_SEALS ? MOST_SEALS : s_hero[num].seals + seals;
}
int trials_shut(int num) { return num >= 0 && num < NPLAYERS && s_hero[num].shut != 0; }
int trials_seals(int num) { return num >= 0 && num < NPLAYERS ? s_hero[num].seals : 0; }
int trials_wanted(void) {
    int num = trials_chooser(), want = num >= 0 ? s_hero[num].want : 0;
    return want >= 1 && want <= TRIALS_MOST ? want : WANT_FIRST;
}
int trials_wanted_tier(void) {
    int num = trials_chooser(), tier = num >= 0 ? s_hero[num].tier : 0;
    return tier >= 1 && tier <= TIERS ? tier : 1;
}
void trials_want(int count, int tier) {
    int num = trials_chooser(), file;
    if (num < 0 || count < 1 || count > TRIALS_MOST || tier < 1 || tier > TIERS) return;
    s_hero[num].want = count;
    s_hero[num].tier = tier;
    file = pc_hero_file_of(num);
    if (file >= 0) trials_hero_save(num, file);
}
static void name_hex(const char* name, char* out) {   /* the name's 8 bytes in hex: it may hold anything */
    int i;
    for (i = 0; i < 8; i++) snprintf(out + 2 * i, 3, "%02X", (u8)name[i]);
}
static void name_text(int num, char* out) { name_hex((const char*)players[num].save.name, out); }
static int kills(int num) {   /* it only ever grows */
    int i, n = 0;
    for (i = 0; i < 16; i++) n += players[num].save.stats[i].enemies_killed;
    return n;
}
void trials_hero_clear(int num) {
    if (num < 0 || num >= NPLAYERS) return;
    memset(&s_hero[num], 0, sizeof s_hero[num]);
    memset(&s_token[num], 0, sizeof s_token[num]);
    rewards_clear(num);
    achieve_clear(num);
    prestige_clear(num);
}
/* "Blank=3" and "Tokens=0:2,5:1": a modifier's number and how many */
static int token_sum(int a, int b) { return b < 0 ? a : a + b > TOKEN_MOST ? TOKEN_MOST : a + b; }
static void tokens_read(int num, const char* text) {
    const char* at = strstr(text, "\nBlank=");
    int mod, n, len;
    if (at != NULL && sscanf(at + 7, "%d", &n) == 1) s_token[num].blank = (u16)token_sum(s_token[num].blank, n);
    if ((at = strstr(text, "\nTokens=")) == NULL) return;
    for (at += 8; sscanf(at, "%d:%d%n", &mod, &n, &len) == 2; at++) {
        if (mod >= 0 && mod < TRIALS) s_token[num].of[mod] = (u16)token_sum(s_token[num].of[mod], n);
        at += len;
        if (*at != ',') break;
    }
}
static int tokens_write(int num, char* out, int size) {
    int i, n = snprintf(out, (size_t)size, "Blank=%d\nTokens=", s_token[num].blank), some = 0;
    for (i = 0; i < TRIALS && n < size - 16; i++)
        if (s_token[num].of[i] != 0) n += snprintf(out + n, (size_t)(size - n), "%s%d:%d", some++ ? "," : "", i, s_token[num].of[i]);
    return n + snprintf(out + n, (size_t)(size - n), "\n");
}
static void tokens_keep(int num) {
    int file = pc_hero_file_of(num);
    if (file >= 0) trials_hero_save(num, file);
}
int trials_tokens(int num, int mod) { return num >= 0 && num < NPLAYERS && mod >= 0 && mod < TRIALS ? s_token[num].of[mod] : 0; }
int trials_blank_tokens(int num) { return num >= 0 && num < NPLAYERS ? s_token[num].blank : 0; }
int trials_token_worth(void) { return TOKEN_SELL; }
int trials_token_price(int mod) { return s_mods[mod].seals < 0 ? 0 : TOKEN_CHEAP + (s_mods[mod].seals + (mod == TR_THIEF ? THIEF_PAY : 0)) / TOKEN_STEP; }
int trials_token_sell(int num, int mod) {
    if (trials_tokens(num, mod) == 0 || s_hero[num].shut || s_token[num].blank + TOKEN_SELL > TOKEN_MOST) return 0;
    s_token[num].of[mod]--;
    if (s_token[num].of[mod] == 0) s_token[num].queue &= ~(1ull << mod);
    s_token[num].blank += TOKEN_SELL;
    tokens_keep(num);
    return 1;
}
int trials_token_buy(int num, int mod) {
    int price = trials_token_price(mod);
    if (num < 0 || num >= NPLAYERS || price == 0 || s_hero[num].shut || s_token[num].blank < price || s_token[num].of[mod] >= TOKEN_MOST) return 0;
    s_token[num].blank -= (u16)price;
    s_token[num].of[mod]++;
    tokens_keep(num);
    return 1;
}
int trials_token_ready(int num, int mod) { return num >= 0 && num < NPLAYERS && (s_token[num].queue >> mod & 1); }
/* for the next random level, or not any more. NULL: done; else why not */
const char* trials_token_use(int num, int mod) {
    static char why[80];
    TrialMods queue = s_token[num].queue, bad;
    int i;
    if (queue >> mod & 1) {
        s_token[num].queue &= ~(1ull << mod);
        return NULL;
    }
    if (num != trials_chooser()) return "Only player 1 or the host picks modifiers";
    if (s_token[num].of[mod] == 0) return "You have no token of this kind";
    if (count_of(queue) >= TRIALS_MOST) return "A level can have five modifiers at most";
    bad = queue & clashes(mod);
    for (i = 0; i < TRIALS; i++)
        if (bad >> i & 1) {
            snprintf(why, sizeof why, "Can't come together with %s", s_mods[i].name);
            return why;
        }
    s_token[num].queue |= 1ull << mod;
    return NULL;
}
/* everybody goes through the portal: the tokens that can count are used up */
static TrialMods take_queue(int num, int heroes) {
    TrialMods queue = s_token[num].queue, can;
    int i;
    for (i = 0; i < TRIALS; i++)
        if (s_token[num].of[i] == 0) queue &= ~(1ull << i);
    can = queue & can_come(count_of(queue) > trials_wanted() ? count_of(queue) : trials_wanted(), heroes);
    if (count_of(can) != count_of(queue)) net_note(8.0, "A token was kept: its modifier can't come now");
    for (i = 0; i < TRIALS; i++)
        if (can >> i & 1) s_token[num].of[i]--;
    s_token[num].queue = 0;
    if (can != 0) tokens_keep(num);
    return can;
}

/* what trials_hero_save writes has all of this. An empty file or one cut off doesn't */
static int whole(const char* text) {
    const char* at = strstr(text, "\nName=");
    size_t n = strlen(text);
    return at != NULL && strspn(at + 6, "0123456789ABCDEF") == 16 && strstr(text, "\nSeals=") != NULL && strstr(text, "\nKills=") != NULL && text[n - 1] == '\n';
}
/* what the file says is added to what came in since the hero was loaded: nothing, but for a file that couldn't be read then */
static void take(int num, int file, const char* text) {
    char name[20], whose[20] = "";
    const char* at;
    int seals = 0, want = 0, tier = 0, mark = 0;
    s_hero[num].shut = 0;
    if (!whole(text)) {
        host_log("trials: hero file %d is damaged\n", file);
        net_note(10.0, "Player %d: the file with your %s is damaged. A copy of it is kept.", num + 1, SEALS_NAME);
    }
    name_text(num, name);
    if ((at = strstr(text, "\nName=")) != NULL) sscanf(at + 6, "%16[0-9A-F]", whose);
    if (strcmp(whose, name) != 0 && (at = strstr(text, "\nWas=")) != NULL) sscanf(at + 5, "%16[0-9A-F]", whose);   /* a rename that was cut off */
    if (strcmp(whose, name) != 0) {
        host_log("trials: hero file %d has another hero's\n", file);
        return;
    }
    if ((at = strstr(text, "\nKills=")) != NULL) sscanf(at + 7, "%d", &mark);
    if (kills(num) < mark / 4) {   /* an older version deleted the hero and saved a new one of the same name under the number */
        host_log("trials: hero file %d has those of a hero before this one (%d kills, now %d)\n", file, mark, kills(num));
        return;
    }
    if ((at = strstr(text, "\nSeals=")) != NULL) sscanf(at + 7, "%d", &seals);
    seals = seals < 0 ? 0 : seals - rewards_refunded(text);   /* those stand for rewards the hero has */
    if ((at = strstr(text, "\nModifiers=")) != NULL) sscanf(at + 11, "%d", &want);
    if ((at = strstr(text, "\nDifficulty=")) != NULL) sscanf(at + 12, "%d", &tier);
    seals = seals < 0 ? 0 : seals > MOST_SEALS ? MOST_SEALS : seals;
    s_hero[num].seals = s_hero[num].seals + seals > MOST_SEALS ? MOST_SEALS : s_hero[num].seals + seals;
    if (s_hero[num].want == 0) s_hero[num].want = want < 1 || want > TRIALS_MOST ? 0 : want;
    if (s_hero[num].tier == 0) s_hero[num].tier = tier < 1 || tier > TIERS ? 0 : tier;
    tokens_read(num, text);
    rewards_read(num, text);
    achieve_read(num, text);
    prestige_read(num, text);
    PlayerUpdateAtts(&players[num], players[num].character, NULL);   /* the stats may be higher now */
    host_log("trials: player %d has %d\n", num + 1, s_hero[num].seals);
}
void trials_hero_load(int num, int file) {
    char text[2048];
    int how;
    if (num < 0 || num >= NPLAYERS) return;
    trials_hero_clear(num);
    if (file < 0) return;
    how = pc_hero_end_read(file, text, sizeof text, 6);
    if (how > 0) take(num, file, text);
    if (how >= 0) return;
    s_hero[num].shut = file + 1;
    host_log("trials: hero file %d's can't be read, left alone until it can\n", file);
    net_note(10.0, "Player %d: your %s can't be read right now. Trying again.", num + 1, SEALS_NAME);
}
/* 1: this hero's Seals are known */
static int known_now(int num) {
    char text[2048];
    int file = s_hero[num].shut - 1, how;
    if (file < 0) return 1;
    how = pc_hero_end_read(file, text, sizeof text, 1);
    if (how < 0) return 0;
    s_hero[num].shut = 0;
    if (how > 0) take(num, file, text);
    net_note(6.0, "Player %d: %d %s", num + 1, s_hero[num].seals, SEALS_NAME);
    return 1;
}
static void shut_frame(void) {
    int i;
    for (i = 0; i < NPLAYERS; i++)
        if (s_hero[i].shut && (s_hero[i].wait += SPF) > 2.0f) {
            s_hero[i].wait = 0;
            known_now(i);
        }
}
static void hero_write(int num, int file, int open) {   /* open: a level is, and its kills go if it is given up. The mark stays below what the save has */
    char text[2048], name[20];
    const char* at;
    int n, mark = kills(num), was = 0;
    if (num < 0 || num >= NPLAYERS || file < 0) return;
    if (!known_now(num)) {   /* what it holds would be lost */
        host_log("trials: hero file %d's still can't be read, not written\n", s_hero[num].shut - 1);
        return;
    }
    n = pc_hero_end_read(file, text, sizeof text, 6);
    if (n < 0 || (n > 0 && !whole(text) && !pc_hero_end_keep(file))) {   /* never over one that is damaged without a copy of it */
        host_log("trials: hero file %d can't be read or copied, not written\n", file);
        return;
    }
    if (open) {
        if (n > 0 && (at = strstr(text, "\nKills=")) != NULL) sscanf(at + 7, "%d", &was);
        if (was < mark) mark = was;
    }
    name_text(num, name);
    n = snprintf(text, sizeof text, "[End]\nName=%s\nSeals=%d\nModifiers=%d\nDifficulty=%d\nKills=%d\n", name, s_hero[num].seals + rewards_refund(num), s_hero[num].want, s_hero[num].tier, mark);
    n += tokens_write(num, text + n, (int)sizeof text - n);
    n += rewards_write(num, text + n, (int)sizeof text - n);
    n += achieve_write(num, text + n, (int)sizeof text - n);
    n += prestige_write(num, text + n, (int)sizeof text - n);
    if (!pc_hero_end_write(file, text, n)) host_log("trials: can't write hero file %d's\n", file);
}
void trials_hero_save(int num, int file) { hero_write(num, file, 0); }
void trials_hero_note(int num, int file) { hero_write(num, file, CurWorld != WORLD_TOWER); }

/* the hero in this file, whom nobody plays, gets another name (memcard.c pc_dir_rename): first the file knows both, "Was" the old one;
 * done: the hero has the new one, and the old goes. 0: it can't be read or written, so the hero must keep the name */
int trials_hero_rename(int file, const char* was, const char* name, int done) {
    char text[2048], out[2048 + 32], from[20], to[20], *at, *old, *end;
    int how = pc_hero_end_read(file, text, sizeof text, 6);
    if (how <= 0) return how == 0;
    if (strlen(text) >= sizeof text - 32) return 0;
    name_hex(was, from);
    name_hex(name, to);
    at = strstr(text, "\nName=");
    if (at == NULL || strspn(at + 6, "0123456789ABCDEF") != 16) return 1;   /* damaged: it doesn't say whose it is */
    old = strstr(text, "\nWas=");
    if (strncmp(at + 6, done ? to : from, 16) != 0 && (old == NULL || strncmp(old + 5, from, 16) != 0)) return 1;   /* another hero's */
    if (old != NULL) {   /* the line goes */
        end = strchr(old + 1, '\n');
        if (end != NULL) memmove(old, end, strlen(end) + 1);
        else *old = 0;
        at = strstr(text, "\nName=");
        if (at == NULL) return 0;
    }
    memcpy(at + 6, to, 16);
    at += 6 + 16;
    if (done) snprintf(out, sizeof out, "%s", text);
    else snprintf(out, sizeof out, "%.*s\nWas=%s%s", (int)(at - text), text, from, at);
    return pc_hero_end_write(file, out, (int)strlen(out));
}

/* ---- online ---- */
const TrialState* trials_state(void) {
    if (!net_guest()) {   /* (a guest's is the host's word) */
        int list[16], beaten = trials_campaign();
        /* 4: no world is open yet; 8: the difficulty counts in the story too; 16: the game isn't finished yet. An older version doesn't
         * know 16, so its portals stay shut by 2 and 4 */
        s_trial.open = (u8)((net_trials_ready() ? 1 | (beaten && rush_list(list) != 0) << 1 | !(beaten && any_world()) << 2 | 8 : 0) | !beaten << 4);
    }
    return &s_trial;
}
void trials_got(const TrialState* state) {
    if (s_trial.wave != state->wave || s_trial.mods != state->mods || s_trial.open != state->open)
        host_log("trials: the host's: level %03X, modifiers %llX, portal %s\n", state->wave, state->mods, state->open & 1 ? "open" : "shut");
    if (state->wave == 0) s_story = (state->open & 8) && state->tier > 1 ? state->tier : 1;
    s_ended = state->wave == 0 && s_on;
    if (s_ended) {
        s_trial.open = state->open;
    } else {
        if (s_trial.wave != state->wave || s_trial.mods != state->mods) s_began = 0;
        s_trial = *state;
        if (s_time < s_trial.left || s_began == 0) s_time = s_trial.left;
        if (__builtin_fabsf(s_left - s_trial.left) > 1.5f) s_left = s_trial.left;
        if (!s_on && !s_paid && s_trial.wave != 0 && game_wave == s_trial.wave && (game_mode & MODE_GROUP_GAME)) {
            host_log("trials: told of it after the level began\n");
            trials_level();   /* what is left of it counts, and a boss of the rush isn't one beaten in the story */
        }
    }
}
