/* The achievements: achieve.h. What a save shows (bosses, crystals, levels, stats...) is looked at in the tower and when a level is
 * completed, never in the middle of one, because a level that is given up leaves nothing. So heroes from before get theirs at once.
 * The rest is told by the game's code as it happens, and counts at once. Medals: achieveart.h. */
#include "common.h"
#include "code/game/boss.h"
#include "code/game/btext.h"
#include "code/game/clock.h"
#include "code/game/enemy.h"
#include "code/game/gamedefs.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/options.h"
#include "code/game/player.h"
#include "code/game/sounds.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_model.h"
#include "game/gamemode.h"
#include "achieve.h"
#include "achieveart.h"
#include "badges.h"
#include "coop.h"
#include "gfx.h"
#include "host.h"
#include "items_pc.h"
#include "net_game.h"
#include "online.h"
#include "prestige.h"
#include "prices.h"
#include "rewards.h"
#include "spectate.h"
#include "trials.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

extern s32 full_screen_inventory_up, messagebox_state;   /* message.c */
extern s32 PlayerWindowsHidden;      /* player.c */
extern s32 view_mode, DemoMode;
extern int pc_text_plain;
extern s32 MAX_CRYSTALS[];           /* tower.c */
extern s32 max_garg_items[];
f32 pc_plain_width(s32 font, s32 c, f32 scale);   /* mb_font.c */
s32 pc_party_count(void);            /* coop.c */
s32 pc_cutscene(void);               /* bosscam.c */
int pc_hero_file_of(int num);        /* player.c */
s32 LevelToExp(s32 lv);

#define NPLAYERS 8
#define WORLD_TOWER 13
#define WORLDS 11
#define BIT(i) (1ull << (i))

/* ---- what they need ---- */
#define FAST_SECS 30.0f       /* a level this fast; the way of the shortest ones takes a hero of middle speed 25 */
#define START_SECS 5.0f       /* whoever is there by then was there from the start */
#define WATCH_SECS 45.0f      /* spectating from no later than this ... */
#define COMBOS 10
#define REVIVES 10
#define SPOILS 5
#define JUNKS 5
#define PASSES 10
#define WHIFF_REACH 12.0f     /* a turbo attack with this many enemies so near ... */
#define WHIFF_ENEMIES 3
#define WHIFF_SECS 1.5f       /* ... and none is hit until so long after it (what was thrown still flies) */

static const struct { const char *name, *about; short seals; unsigned char group; } s_list[ACHIEVEMENTS] = {
    {"Bone Breaker", "Defeat the Lich", 10, AG_STORY},
    {"Dragonslayer", "Defeat the Dragon", 10, AG_STORY},
    {"Three Heads Fewer", "Defeat the Chimera", 10, AG_STORY},
    {"The Cure", "Defeat the Plague Fiend", 15, AG_STORY},
    {"Pest Control", "Defeat the Spider Queen", 15, AG_STORY},
    {"No More Wishes", "Defeat the Genie", 15, AG_STORY},
    {"Cold Welcome", "Defeat the Yeti", 20, AG_STORY},
    {"Ghost Hunter", "Defeat the Wraith", 20, AG_STORY},
    {"Temple Cleansed", "Defeat Skorne in his temple", 25, AG_STORY},
    {"To Hell and Back", "Defeat Skorne in the Underworld", 50, AG_STORY},
    {"The End of Garm", "Defeat Garm and finish the game", 150, AG_STORY},
    {"Crystal Clear", "Collect all crystals of every color with one character", 75, AG_STORY},
    {"Golden Touch", "Collect all golden fangs, feathers and claws with one character", 100, AG_STORY},
    {"Rune Master", "Collect all 13 runes with one character", 75, AG_STORY},

    {"Living Legend", "Reach level 99 with a character", 100, AG_MASTERY},
    {"Picture of Health", "Have 9999 health", 100, AG_MASTERY},
    {"Specialist", "Reach 999 in Strength, Armor, Magic or Speed", 75, AG_MASTERY},
    {"Perfection", "Reach 999 in all four stats with one character", 200, AG_MASTERY},
    {"Full House", "Unlock all characters", 100, AG_MASTERY},
    {"Legends, All of Them", "Reach level 99 with all 16 characters", 1000, AG_MASTERY},
    {"Beyond the Limit", "Have more than 9999 health or 999 in a stat", 100, AG_MASTERY},
    {"Not a Scratch That Counts", "Defeat a boss without falling", 25, AG_MASTERY},
    {"Blink and You Miss It", "Complete a level in 30 seconds", 150, AG_MASTERY},

    {"First Purchase", "Buy a reward in the tower", 10, AG_ENDLESS},
    {"Sold Out", "Buy all endless rewards until every one is sold out", 5000, AG_ENDLESS},
    {"All in a Row", "Win a whole boss rush with all 11 fights", 150, AG_ENDLESS},
    {"Boss of Bosses", "Win a whole boss rush with all 11 fights at difficulty 10", 500, AG_ENDLESS},
    {"Into the Unknown", "Complete a random level", 10, AG_ENDLESS},
    {"Full Hand", "Complete a random level with 5 modifiers", 50, AG_ENDLESS},
    {"Turned Up to Ten", "Complete a random level at difficulty 10", 100, AG_ENDLESS},
    {"Asking for Trouble", "Complete a random level with 5 modifiers at difficulty 10", 300, AG_ENDLESS},
    {"Double Date", "Complete a random level with two Deaths", 50, AG_ENDLESS},
    {"Till Death Do Us Part", "Complete a random level with a Death and a Super Death", 100, AG_ENDLESS},
    {"Hot Hands", "Pass a Hot Potato on 10 times in one level", 50, AG_ENDLESS},

    {"Party of Four", "Complete a level with 4 heroes", 25, AG_COOP},
    {"Eight Is Enough", "Complete a level with 8 heroes", 75, AG_COOP},
    {"Dynamic Duo", "Take part in 10 team combos", 25, AG_COOP},
    {"On Your Feet", "Help to revive a friend 10 times", 25, AG_COOP},
    {"Better Together", "Complete every level with at least one more hero", 300, AG_COOP},

    {"Hoarder", "Pick up 5 junk in one level", 10, AG_SILLY},
    {"Bad Taste", "Spoil 5 pieces of food", 10, AG_SILLY},
    {"Money Down the Drain", "Spoil 5 treasures", 10, AG_SILLY},
    {"Seen Red", "Let a Red Death drain you until it has had enough", 25, AG_SILLY},
    {"Black Out", "Let a Black Death drain you until it has had enough", 25, AG_SILLY},
    {"Swing and a Miss", "Miss everybody with a turbo attack among 3 enemies", 5, AG_SILLY},
    {"Go On Without Me", "Fall while playing with others", 5, AG_SILLY},
    {"Moral Support", "Spectate a level from near its beginning to its end", 15, AG_SILLY},

    {"Window Seat", "Play a match with somebody on Windows", 10, AG_OTHER},
    {"Greener Orchard", "Play a match with somebody on a Mac", 25, AG_OTHER},
    {"Penguin Friend", "Play a match with somebody on Linux", 25, AG_OTHER},
    {"Infected", "Play a match with somebody who has this", 50, AG_OTHER},

    {"Starting Over", "Take a character of level 99 back to level 1 with prestige", 250, AG_MASTERY},
    {"Constellation", "Have a prestige star on all 16 characters", 2500, AG_MASTERY},
};
static const char* const s_group[ACHIEVE_GROUPS] = {"Story", "Mastery", "Endless", "Co-op", "Silly", "Other"};

/* ---- a hero's ---- */
static struct {
    unsigned long long has;
    int combos, revives, food, treasure;
    unsigned char with[WORLDS + 1];   /* the levels of each world that were completed with somebody else */
    int testing;                      /* for trying things out: earns nothing and passes nothing on */
    int save;                         /* to be written */
} s_own[NPLAYERS];
static int s_heard[NPLAYERS];         /* achieve_sent of other PCs' heroes */

/* of the level being played */
static int s_stages;                  /* begun since the title or since this PC came into the match, the tower too */
static struct {
    int whole;                        /* this PC saw it from its beginning */
    float secs;
    int party;                        /* heroes, as long as it is played */
    struct { u8 start, fell, watch, combo, turbo, potato; int junk, passes; float after; int hits, crowd; } p[NPLAYERS];
} s_l;
static int s_fights[NPLAYERS];        /* of a boss rush won one after the other */
static struct { double at; } s_help[NPLAYERS][NPLAYERS];   /* [the fallen][who helps] */
static struct { unsigned char passes; } s_pot[POTATOES];

static int plays(const Player* p) { return p->state == 1 || p->state == 4 || p->state == 5 || p->state == 8 || p->state == 0xB; }
/* a hero of this PC who can earn something */
static int own(int num) {
    const Player* p;
    if (num < 0 || num >= NPLAYERS || DemoMode != 0 || !(game_mode & MODE_GROUP_GAME)) return 0;
    p = &players[num];
    return plays(p) && !net_remote(num) && p->save.name[0] > ' ' && !trials_shut(num) && !s_own[num].testing &&
           !(p->character == 2 && p->hidden_code == player_sumner_desc);
}

/* ---- the pop-up ---- one after the other, for all players of this PC */
#define POPUPS 16
#define SHOWN 5.0f
#define FADE 0.3f
#define SEVERAL 3                     /* found all at once: more than these get one pop-up together */
static struct { int num, which, seals; } s_pop[POPUPS];   /* which < 0: so many */
static int s_pops;
static float s_pop_at;
static void pop(int num, int which, int seals) {
    if (s_pops == POPUPS) return;     /* the page has them all */
    s_pop[s_pops].num = num;
    s_pop[s_pops].which = which;
    s_pop[s_pops++].seals = seals;
}

static int give(int num, int which) {   /* the Seals it brings, 0: they had it */
    if (s_own[num].has >> which & 1) return 0;
    s_own[num].has |= BIT(which);
    s_own[num].save = 1;
    trials_give(num, s_list[which].seals);
    host_log("achievements: player %d: %s, %d\n", num + 1, s_list[which].name, s_list[which].seals);
    return s_list[which].seals;
}
static void earn(int num, int which) {
    int seals;
    if (own(num) && (seals = give(num, which)) > 0) pop(num, which, seals);
}
static void keep(void) {
    int i, file;
    for (i = 0; i < NPLAYERS; i++) {
        if (!s_own[i].save) continue;
        s_own[i].save = 0;
        file = pc_hero_file_of(i);
        if (file >= 0 && !net_remote(i)) trials_hero_note(i, file);   /* (a new hero's go with the first save) */
    }
}

/* ---- what a hero is and has ---- */
static int won(const Player* p, int world) {   /* its boss, with any character */
    int c, bit = trials_levels(world) - 1;
    for (c = 0; c < 16; c++)
        if (p->save.waves[c][world] >> bit & 1) return 1;
    return 0;
}
static s32 exp_of(const Player* p, int c) { return c == p->character && p->exp > p->save.atts[c].exp ? p->exp : p->save.atts[c].exp; }
static int legends(const Player* p) {
    int c, n = 0;
    s32 most = LevelToExp(99);
    for (c = 0; c < 16; c++) n += exp_of(p, c) >= most || prestige_stars(p->index, c) > 0;   /* it was there */
    return n;
}
static int starred(int num) {
    int c, n = 0;
    for (c = 0; c < 16; c++) n += prestige_stars(num, c) > 0;
    return n;
}
static int crystals_of(const PlayerCharSave* s) {   /* the colors that are complete */
    int i, n = 0;
    for (i = 1; i < 9; i++) n += s->crystals[i] < 0 || s->crystals[i] >= MAX_CRYSTALS[i];
    return n;
}
static int golden_of(const PlayerCharSave* s) {
    int i, n = 0;
    for (i = 0; i < 3; i++) n += s->garg_items[i] < 0 || s->garg_items[i] >= max_garg_items[i];
    return n;
}
static int bits_of(unsigned v) { return __builtin_popcount(v); }
static int most_of(const Player* p, int what) {   /* the best of their characters */
    int c, n = 0, k;
    for (c = 0; c < 16; c++) {
        const PlayerCharSave* s = &p->save.stuff[c];
        k = what == AC_CRYSTALS ? crystals_of(s) : what == AC_GOLDEN ? golden_of(s) : bits_of(s->runes & 0x1FFF);
        if (k > n) n = k;
    }
    return n;
}
static int with_levels(int num) {
    int w, n = 0;
    for (w = 1; w <= WORLDS; w++) n += bits_of(s_own[num].with[w] & ((1u << trials_levels(w)) - 1));
    return n;
}
static int all_levels(void) {
    int w, n = 0;
    for (w = 1; w <= WORLDS; w++) n += trials_levels(w);
    return n;
}

/* everything the save shows */
static void look(int num) {
    static const u8 world[] = {7, 2, 1, 11, 4, 3, 9, 10, 5, 6, 8};   /* AC_LICH to AC_FINISH */
    const Player* p = &players[num];
    f32 least = p->att_fight, most = p->att_fight, v[3] = {p->att_armor, p->att_magic, p->att_speed};
    unsigned long long now = 0, fresh;
    int i, n = 0, seals = 0;
    if (!own(num)) return;
    for (i = 0; i < 3; i++) {
        if (v[i] < least) least = v[i];
        if (v[i] > most) most = v[i];
    }
    for (i = AC_LICH; i <= AC_FINISH; i++)
        if (won(p, world[i - AC_LICH])) now |= BIT(i);
    if (most_of(p, AC_CRYSTALS) == 8) now |= BIT(AC_CRYSTALS);
    if (most_of(p, AC_GOLDEN) == 3) now |= BIT(AC_GOLDEN);
    if (most_of(p, AC_RUNES) == 13) now |= BIT(AC_RUNES);
    if ((i = legends(p)) > 0) now |= BIT(AC_LEVEL);
    if (i == 16) now |= BIT(AC_LEVELS);
    if (p->health >= 9999.0f) now |= BIT(AC_HEALTH);
    if (most >= 999.0f) now |= BIT(AC_STAT);
    if (least >= 999.0f) now |= BIT(AC_STATS);
    if (p->health >= 10000.0f || most > 999.0f) now |= BIT(AC_BEYOND);
    if ((p->save.class_unlock & 0xFF) == 0xFF) now |= BIT(AC_UNLOCKED);
    if (rewards_any(num)) now |= BIT(AC_REWARD);
    if (rewards_sold_out(num, &i) == i) now |= BIT(AC_REWARDS);
    if (with_levels(num) >= all_levels()) now |= BIT(AC_TOGETHER);
    if ((i = starred(num)) > 0) now |= BIT(AC_PRESTIGE);
    if (i == 16) now |= BIT(AC_PRESTIGE_ALL);
    fresh = now & ~s_own[num].has;
    for (i = 0; i < ACHIEVEMENTS; i++) n += (int)(fresh >> i & 1);
    for (i = 0; i < ACHIEVEMENTS; i++) {
        if (!(fresh >> i & 1)) continue;
        seals += give(num, i);
        if (n <= SEVERAL) pop(num, i, s_list[i].seals);
    }
    if (n > SEVERAL) pop(num, -n, seals);
}

/* ---- the level ---- */
void achieve_level_start(int reload) {
    if (reload) return;
    memset(&s_l, 0, sizeof s_l);
    memset(s_pot, 0, sizeof s_pot);
    memset(s_help, 0, sizeof s_help);
    s_l.whole = s_stages > 0;         /* who comes into a match in the middle of a level didn't see it begin */
    if (s_stages < 1000) s_stages++;
}
void achieve_level_done(void) {
    int i, world = PrevWorld, level = PrevLevel, boss = world >= 1 && world <= WORLDS && level == trials_levels(world) - 1;
    for (i = 0; i < NPLAYERS; i++) {
        if (!own(i)) continue;
        if (world >= 1 && world <= WORLDS && level >= 0 && level < trials_levels(world)) {
            if (s_l.party >= 4) earn(i, AC_FOUR);
            if (s_l.party >= 8) earn(i, AC_EIGHT);
            if (s_l.party >= 2 && !(s_own[i].with[world] >> level & 1)) {
                s_own[i].with[world] |= (u8)(1 << level);
                s_own[i].save = 1;
            }
            if (s_l.whole && s_l.p[i].start) {
                if (boss && !s_l.p[i].fell) earn(i, AC_NO_FALL);
                if (!boss && s_l.secs <= FAST_SECS && players[i].state != 0xB) earn(i, AC_FAST);
            }
            if (s_l.p[i].watch) earn(i, AC_WATCHED);
        }
        look(i);
    }
    host_log("achievements: level %X%02X done in %.1f s with %d heroes%s\n", world, level, s_l.secs, s_l.party, s_l.whole ? "" : ", not seen from its beginning");
    keep();
}
void achieve_random(unsigned long long mods, int tier) {
    int red = (mods & (BIT(TR_RED) | BIT(TR_SUPER_RED))) != 0, black = (mods & (BIT(TR_BLACK) | BIT(TR_SUPER_BLACK))) != 0;
    int i, five = __builtin_popcountll(mods) >= 5, ten = tier >= 10;
    for (i = 0; i < NPLAYERS; i++) {
        earn(i, AC_RANDOM);
        if (five) earn(i, AC_RANDOM_5);
        if (ten) earn(i, AC_RANDOM_10);
        if (five && ten) earn(i, AC_RANDOM_BOTH);
        if (red && black) earn(i, AC_TWO_DEATHS);
        if (red && black && (mods & (BIT(TR_SUPER_RED) | BIT(TR_SUPER_BLACK)))) earn(i, AC_SUPER_DEATH);
    }
    keep();
}
void achieve_rush(int fight, int count, int all, int tier) {
    int i;
    for (i = 0; i < NPLAYERS; i++) {
        s_fights[i] = !own(i) ? 0 : fight == 1 ? 1 : s_fights[i] == fight - 1 ? fight : 0;   /* all of them, not only the last */
        if (fight != count || count != all || s_fights[i] != fight) continue;
        earn(i, AC_RUSH);
        if (tier >= 10) earn(i, AC_RUSH_10);
    }
    keep();
}

/* ---- as it happens ---- */
void achieve_fell(int num) {
    if (num < 0 || num >= NPLAYERS) return;
    s_l.p[num].fell = 1;
    if (CurWorld != WORLD_TOWER && s_l.party >= 2) earn(num, AC_FELL);
}
void achieve_helps(int num, int helper) { s_help[num][helper].at = host_seconds(); }
void achieve_revived(int num) {
    double now = host_seconds();
    int i;
    for (i = 0; i < NPLAYERS; i++) {
        int there = s_help[num][i].at > 0 && now - s_help[num][i].at < 4.0;   /* (another PC's word takes a moment) */
        s_help[num][i].at = 0;
        if (!there || !own(i)) continue;
        s_own[i].save = 1;
        if (++s_own[i].revives >= REVIVES) earn(i, AC_REVIVES);
    }
}
void achieve_junk(int num) {
    if (own(num) && CurWorld != WORLD_TOWER && ++s_l.p[num].junk >= JUNKS) earn(num, AC_JUNK);
}
static f32 apart(const f32* a, const f32* b) {
    f32 x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return __builtin_sqrtf(x * x + y * y + z * z);
}
static int nearest(const f32* at) {
    int i, best = -1;
    f32 d, least = 0;
    for (i = 0; i < NPLAYERS; i++) {
        if (players[i].state != 1) continue;
        d = apart(players[i].pos, at);
        if (best < 0 || d < least) best = i, least = d;
    }
    return best;
}
void achieve_spoiled(int num, const float* at, int treasure) {
    int* n;
    if (num < 0) num = nearest(at);
    if (!own(num)) return;
    n = treasure ? &s_own[num].treasure : &s_own[num].food;
    s_own[num].save = 1;
    if (++*n >= SPOILS) earn(num, treasure ? AC_TREASURE : AC_FOOD);
}
void achieve_exhausted(int num, const float* at, int black) {
    if (num < 0) num = nearest(at);
    if (own(num) && players[num].state == 1 && players[num].health > 0.0f) earn(num, black ? AC_BLACK : AC_RED);
}
void achieve_hit(int num) {
    if (num >= 0 && num < NPLAYERS) s_l.p[num].hits++;
}
void achieve_bought(int num) {
    look(num);
    keep();
}

/* ---- every frame ---- */
static int crowd(const Player* p) {
    int i, n = 0;
    for (i = 0; i < NumEnemies; i++)
        n += enemies[i].state == 1 && enemies[i].type != E_DEATH && apart(p->pos, enemies[i].objgrp.worldmat[3]) < WHIFF_REACH;
    return n;
}
static int turbo_start(int action) { return action == P_ATTACK_PWRA_CLOSE || action == P_ATTACK_PWRA_MED || action == P_ATTACK_PWRA_LOW || action == P_ATTACK_PWRA_THROW || action == P_ATTACK_PWRB || action == P_ATTACK_PWRC; }
static int turbo_on(int action) { return turbo_start(action) || action == P_ATTACK_PWRA_CLOSE_R || action == P_ATTACK_PWRA_MED_R || action == P_ATTACK_PWRA_LOW_R || action == P_ATTACK_PWRA_THROW_R; }
static void moves(int num) {
    Player* p = &players[num];
    int combo = p->grab_partner != NULL && p->action >= P_COMBO_WAR1 && p->action <= P_GRABBED, turbo = p->state == 1 && turbo_start(p->action);
    if (combo && !s_l.p[num].combo) {
        s_own[num].save = 1;
        if (++s_own[num].combos >= COMBOS) earn(num, AC_COMBOS);
    }
    s_l.p[num].combo = (u8)combo;
    if (turbo && !s_l.p[num].turbo) {
        s_l.p[num].hits = 0;
        s_l.p[num].crowd = p->grab_partner == NULL && crowd(p) >= WHIFF_ENEMIES;
        s_l.p[num].after = WHIFF_SECS;
    }
    s_l.p[num].turbo = (u8)turbo;
    if (!s_l.p[num].crowd) return;
    if (s_l.p[num].hits > 0 || p->state != 1 || p->grab_partner != NULL) s_l.p[num].crowd = 0;
    else if (!turbo_on(p->action) && (s_l.p[num].after -= SPF) <= 0) {
        s_l.p[num].crowd = 0;
        earn(num, AC_WHIFF);
    }
}
static void potatoes(void) {
    const TrialState* t = trials_state();
    int k;
    if (!trials_on(TR_POTATO)) return;
    for (k = 0; k < POTATOES; k++) {
        const TrialPotato* p = &t->pot[k];
        if (p->kind != POT_NONE && p->passes > s_pot[k].passes && own(p->last) && ++s_l.p[p->last].passes >= PASSES) earn(p->last, AC_POTATO);
        s_pot[k].passes = p->kind == POT_NONE ? 0 : p->passes;
    }
}
static void others(void) {   /* who is in the match */
    int i, k, bits = 0;
    if (!net_on()) return;
    for (i = 0; i < NPLAYERS; i++) {
        int is;
        if (!net_remote(i) || !online_here(i)) continue;
        is = online_gear(i) >> 2;
        bits |= s_heard[i] | (is == GEAR_WINDOWS ? 1 : is == GEAR_MAC ? 2 : is == GEAR_LINUX || is == GEAR_DECK ? 4 : 0);
    }
    for (i = 0; i < NPLAYERS && bits != 0; i++)
        for (k = 0; k < 4; k++)
            if (bits >> k & 1) earn(i, AC_WINDOWS + k);
}
static void pop_frame(void);
void achieve_frame(void) {
    static float wait;
    int i, n = 0;
    if (!(game_mode & MODE_GROUP_GAME)) {   /* the title */
        s_stages = s_pops = 0;
        s_pop_at = 0;
        memset(&s_l, 0, sizeof s_l);
        memset(s_fights, 0, sizeof s_fights);
        return;
    }
    if (game_mode == MG_PLAY && DemoMode == 0 && start_of_stage == 0) {
        int still = (paused | help) != 0;
        if (CurWorld == WORLD_TOWER) {
            if ((wait -= SPF) < 0) {
                wait = 1.0f;
                for (i = 0; i < NPLAYERS; i++) look(i);
            }
        } else if (CurWorld >= 1 && CurWorld <= WORLDS && end_of_stage == 0 && !still) {
            s_l.secs += SPF;
            for (i = 0; i < NPLAYERS; i++) {
                Player* p = &players[i];
                n += plays(p);
                if (p->state == 1 && s_l.secs < START_SECS) s_l.p[i].start = 1;
                if (pc_spectating(i) && s_l.secs < WATCH_SECS && s_l.whole) s_l.p[i].watch = 1;
                if (p->state == 1 || p->state == 0) s_l.p[i].watch = 0;
                if (own(i) && p->health >= 9999.0f && !(s_own[i].has >> AC_HEALTH & 1)) earn(i, AC_HEALTH);
                if (own(i) && p->health >= 10000.0f && !(s_own[i].has >> AC_BEYOND & 1)) earn(i, AC_BEYOND);
            }
            i = pc_party_count();
            s_l.party = n > i ? n : i;
            potatoes();
        }
        if (!still)
            for (i = 0; i < NPLAYERS; i++)
                if (own(i)) moves(i);
        others();
    }
    keep();
    pop_frame();
}

/* ---- on the screen ---- */
#define FONT 6
static f32 wide(const char* t, f32 scale) {
    f32 w = 0;
    for (; *t; t++) w += pc_plain_width(FONT, *t, scale);
    return w;
}
static void letters(f32 x, f32 y, f32 scale, u32 rgb, f32 seen, const char* t) {
    MBTextMsg* m = DrawTextScaled(1, (s32)(y + 0.5f), FONT, rgb, scale, (char*)t);
    if (m == NULL) return;
    m->x = (s16)(x + 0.5f);
    MBFontMsgSetAlpha(m, 255 - (s32)(255 * seen));
}
static void picture(int icon, f32 x, f32 y, f32 w, f32 h, f32 seen) {
    MBBlit* b;
    if (NumTempBlits > 0x240 - 80) return;   /* mb_blit.c MAX_TEMP_BLITS: the game stops when they run out */
    b = MBNewTempBlit((s32)MBOX_FindTexture("KEY_ICON", 0), (s32)floorf(x + 0.5f), (s32)floorf(y + 0.5f), (s32)(w + 0.5f), (s32)(h + 0.5f));
    b->prompt_player = ICON_BASE + icon;
    MBBlitSetColor(b, 0xFFFFFF);
    MBBlitSetAlpha(b, (u32)(255 - 255 * seen));
}
_Static_assert(ICON_ACHIEVE + ACHIEVEMENTS < ICON_PRESTIGE, "every achievement has a medal, and the plate");
void achieve_picture(int which, float cx, float cy, float size, float seen) {
    static unsigned char made[ACHIEVEMENTS], px[MODART_SIZE * MODART_SIZE * 4];
    static int at = -1, row, waits = -1;   /* the medal being painted, its next row, and who asked in vain since */
    if (which < 0 || which >= ACHIEVEMENTS || seen <= 0 || size < 1) return;
    if (!made[which]) {   /* painted when it is first needed, a quarter each frame (two milliseconds), one medal after the other */
        if (at != which) {
            if (at >= 0 && waits != which) {
                if (waits < 0) waits = which;
                return;
            }
            at = which;   /* (the other one isn't shown any more) */
            row = 0;
        }
        waits = -1;
        achieveart_rows(which, s_list[which].seals, row, row + MODART_SIZE / 4, px);
        if ((row += MODART_SIZE / 4) < MODART_SIZE) return;
        gfx_icon_picture_size(ICON_ACHIEVE + which, MODART_SIZE, MODART_SIZE, px);
        made[which] = 1;
        at = -1;
    }
    picture(ICON_ACHIEVE + which, cx - size / 2, cy - size / 2, size, size, seen > 1 ? 1 : seen);
}
static void pop_frame(void) {
    static unsigned char made, plate[AA_PLATE_W * AA_PLATE_H * 4];
    char name[48], what[64];
    f32 seen, w, y, fit;
    int i, n = 0, which;
    if (s_pops == 0) return;
    /* it waits, and keeps the time it has left */
    if (game_mode != MG_PLAY || start_of_stage != 0 || optmenu_active != 0 || (paused | help) != 0 || messagebox_state != 0 || full_screen_inventory_up ||
        PlayerWindowsHidden != 0 || view_mode != 0 || pc_cutscene() || trials_finished()) return;
    which = s_pop[0].which;
    if (s_pop_at == 0) AudioPickup(s_pop[0].num);
    s_pop_at += SPF > 0.1f ? 0.1f : SPF;
    if (s_pop_at >= SHOWN) {
        memmove(&s_pop[0], &s_pop[1], sizeof s_pop[0] * (POPUPS - 1));
        s_pops--;
        s_pop_at = 0;
        return;
    }
    seen = s_pop_at < FADE ? s_pop_at / FADE : s_pop_at > SHOWN - FADE ? (SHOWN - s_pop_at) / FADE : 1;
    if (!made) {
        achieveart_plate(plate);
        gfx_icon_picture_size(ICON_ACHIEVE + ACHIEVEMENTS, AA_PLATE_W, AA_PLATE_H, plate);
        made = 1;
    }
    for (i = 0; i < NPLAYERS; i++) n += plays(&players[i]) && !net_remote(i);
    if (which >= 0) snprintf(name, sizeof name, "%s", s_list[which].name);
    else snprintf(name, sizeof name, "%d achievements so far", -which);
    if (n > 1) snprintf(what, sizeof what, "%.8s: +%d %s", (const char*)players[s_pop[0].num].save.name, s_pop[0].seals, SEALS_NAME);
    else snprintf(what, sizeof what, "Achievement: +%d %s", s_pop[0].seals, SEALS_NAME);
    for (i = 0; what[i]; i++)
        if (what[i] == '_') what[i] = ' ';
    w = 232;
    y = net_notes_low() + 4;
    if (y < 36) y = 36;               /* below a random level's stones */
    picture(ICON_ACHIEVE + ACHIEVEMENTS, 256 - w / 2, y, w, 40, seen);
    achieve_picture(which >= 0 ? which : AC_FINISH, 256 - w / 2 + 22, y + 20, 32, seen);
    pc_text_plain = 1;
    fit = wide(name, 0.52f);
    letters(256 - w / 2 + 44, y + 5, fit > w - 54 ? 0.52f * (w - 54) / fit : 0.52f, 0xFFDC80, seen, name);
    fit = wide(what, 0.4f);
    letters(256 - w / 2 + 44, y + 22, fit > w - 54 ? 0.4f * (w - 54) / fit : 0.4f, 0xE8E0D0, seen, what);
    pc_text_plain = 0;
}

/* ---- the menu ---- */
const char* achieve_group_name(int group) { return s_group[group]; }
int achieve_group(int group, int* list) {
    int i, n = 0;
    for (i = 0; i < ACHIEVEMENTS; i++)
        if (s_list[i].group == group) {
            if (list != NULL) list[n] = i;
            n++;
        }
    return n;
}
const char* achieve_name(int which) { return s_list[which].name; }
const char* achieve_about(int which) { return s_list[which].about; }
int achieve_seals(int which) { return s_list[which].seals; }
int achieve_has(int num, int which) { return num >= 0 && num < NPLAYERS && (s_own[num].has >> which & 1); }
int achieve_finished(int num) { return num >= 0 && num < NPLAYERS && (won(&players[num], 8) || achieve_has(num, AC_FINISH)); }
int achieve_shown(int num, int group) { return group != AG_ENDLESS || achieve_finished(num) || achieve_count(num, group) > 0; }
int achieve_testing(int num) { return num >= 0 && num < NPLAYERS && s_own[num].testing; }
int achieve_count(int num, int group) {
    int i, n = 0;
    for (i = 0; i < ACHIEVEMENTS; i++) n += (group < 0 || s_list[i].group == group) && achieve_has(num, i);
    return n;
}
void achieve_progress(int num, int which, char* out, int size) {
    const Player* p = &players[num];
    int n = 0, of = 0;
    switch (which) {
    case AC_CRYSTALS: n = most_of(p, which), of = 8; break;
    case AC_GOLDEN: n = most_of(p, which), of = 3; break;
    case AC_RUNES: n = most_of(p, which), of = 13; break;
    case AC_UNLOCKED: n = bits_of(p->save.class_unlock & 0xFF), of = 8; break;
    case AC_LEVELS: n = legends(p), of = 16; break;
    case AC_REWARDS: n = rewards_sold_out(num, &of); break;
    case AC_PRESTIGE_ALL: n = starred(num), of = 16; break;
    case AC_POTATO: n = s_l.p[num].passes, of = PASSES; break;
    case AC_COMBOS: n = s_own[num].combos, of = COMBOS; break;
    case AC_REVIVES: n = s_own[num].revives, of = REVIVES; break;
    case AC_TOGETHER: n = with_levels(num), of = all_levels(); break;
    case AC_JUNK: n = s_l.p[num].junk, of = JUNKS; break;
    case AC_FOOD: n = s_own[num].food, of = SPOILS; break;
    case AC_TREASURE: n = s_own[num].treasure, of = SPOILS; break;
    }
    out[0] = 0;
    if (of > 0) snprintf(out, (size_t)size, "%d/%d", n < of ? n : of, of);
}

/* ---- the file ---- "Achievements=" a bit each in hex, "AchievementCounts=" combos, revives, food, treasures, "Together=" a byte for each
 * world in hex. "Testing=1", written by hand: this hero earns none. A version before 1.0.0-beta6 drops these lines when it saves the hero */
void achieve_clear(int num) {
    if (num < 0 || num >= NPLAYERS) return;
    memset(&s_own[num], 0, sizeof s_own[num]);
    s_fights[num] = 0;
}
static int more(int a, int b) { return b > a && b < 1000000 ? b : a; }
void achieve_read(int num, const char* text) {
    const char* at = strstr(text, "\nAchievements=");
    unsigned long long has;
    int n[4], i, v;
    if (at != NULL && sscanf(at + 14, "%16llx", &has) == 1) s_own[num].has |= has & (BIT(ACHIEVEMENTS) - 1);
    if ((at = strstr(text, "\nAchievementCounts=")) != NULL && sscanf(at + 19, "%d,%d,%d,%d", &n[0], &n[1], &n[2], &n[3]) == 4) {
        s_own[num].combos = more(s_own[num].combos, n[0]);
        s_own[num].revives = more(s_own[num].revives, n[1]);
        s_own[num].food = more(s_own[num].food, n[2]);
        s_own[num].treasure = more(s_own[num].treasure, n[3]);
    }
    if ((at = strstr(text, "\nTogether=")) != NULL)
        for (i = 1, at += 10; i <= WORLDS && sscanf(at, "%2x", &v) == 1; i++, at += 2) s_own[num].with[i] |= (u8)v;
    s_own[num].testing = strstr(text, "\nTesting=1") != NULL;
}
int achieve_write(int num, char* out, int size) {
    int i, n = snprintf(out, (size_t)size, "Achievements=%llX\nAchievementCounts=%d,%d,%d,%d\nTogether=", s_own[num].has, s_own[num].combos, s_own[num].revives,
                        s_own[num].food, s_own[num].treasure);
    for (i = 1; i <= WORLDS; i++) n += snprintf(out + n, (size_t)(size - n), "%02X", s_own[num].with[i]);
    return n + snprintf(out + n, (size_t)(size - n), "\n%s", s_own[num].testing ? "Testing=1\n" : "");
}

/* ---- online ---- */
int achieve_sent(int num) { return own(num) ? (int)(s_own[num].has >> AC_WINDOWS & 15) : 0; }
void achieve_heard(int num, int bits) {
    if (num >= 0 && num < NPLAYERS) s_heard[num] = bits & 15;
}
