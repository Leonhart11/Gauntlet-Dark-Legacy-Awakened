/* Co-op rules (see coop.h). Game code calls in here from small PLATFORM_PC hooks. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/pmotion.h"
#include "code/game/btext.h"
#include "code/game/message.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/player.h"
#include "code/game/sfx.h"
#include "code/game/enemy.h"
#include "code/game/combat.h"
#include "code/game/atree.h"
#include "code/game/items.h"
#include "code/game/tower.h"
#include "code/game/bosscam.h"
#include "code/game/options.h"
#include "game/gamemode.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_model.h"
#include "code/mb/vsprintf.h"
#include "coop.h"
#include "achieve.h"
#include "party.h"
#include "vetshow.h"
#include "net_game.h"
#include "trials.h"
#include "rewards.h"
#include "host.h"

#define NPLAYERS 8
#define WORLD_SECRET 12
#define WORLD_TOWER 13
#define ST_ACTIVE 1
#define ST_FALLEN 0xB

#define REVIVE_REACH 8.0f      /* world units from the marker */
/* each revive of the same hero in a level is harder than the one before; the last line counts for all that follow */
static const struct { f32 seconds, health; } s_revive[] = {{3.0f, 0.3f}, {5.0f, 0.2f}, {7.0f, 0.1f}};   /* one helper (two take half as long); part of full health */
#define REVIVE_SETBACK 1.0f    /* seconds lost when a helper is hit, at most once in REVIVE_SETBACK_WAIT: a crowd would make it hopeless */
#define REVIVE_SETBACK_WAIT 1.0f
#define NEXT_LEVEL_HEALTH 0.2f
#define GOLD_PER_HERO 0.35f    /* Coop Scaling */

static struct {
    s32 down;          /* fell in wave `wave`, at pos, and can be revived there */
    s32 wave;
    f32 pos[4];
    f32 progress;      /* of the help it takes: 0 to 1 */
    f32 setback_wait;  /* seconds until a hit on a helper counts again */
    u8 hits, hits_seen;   /* counts the hits on this hero; other PCs hear the number */
    s32 hit;           /* hit since the last frame */
    f32 next_fx;
    s32 shown;         /* the meter is drawn this frame, moved by lift where another one is in its place */
    f32 lift, at[2];
    f32 xp_part;       /* experience and gold not yet given, less than one point or piece */
    f32 gold_part;
    s32 gold_sent;     /* online: gold sent to this hero's PC that their gold, as known here, may not show yet */
    double gold_sent_at;
    s32 has_items;     /* the special items of a fallen hero: the game takes them, and only the tower gives any back */
    PlayerPowerup items[11];
    u8 items_on[11];
    s32 nitems;
} s_p[NPLAYERS];
static s32 s_party = 1;         /* the heroes Coop Scaling counts now */
static s32 s_party_start = 1;   /* ... and as this level started: the enemies' places were made for them */
static u32 s_counted;           /* who they are (bits); online the host's */
int pc_party_count(void) { return s_party; }

static s32 in_play(const Player* p) {
    return p->state == ST_ACTIVE || p->state == 4 || p->state == 5 || p->state == 8;
}

static s32 standing(const Player* p) {
    return p->state == ST_ACTIVE && p->health > 0.0f && p->node != NULL;
}

/* another hero who can still help */
static s32 has_teammate(s32 num) {
    s32 i;
    for (i = 0; i < NPLAYERS; i++) {
        if (i != num && standing(&players[i])) {
            return 1;
        }
    }
    return 0;
}

/* ---- Coop Scaling: each hero beyond the first adds to the enemies and to what they are worth ---- */

static f32 veteran_for(f32 per_hero, s32 heroes) {
    if (!g_coop.veteran || heroes <= 1 || (game_mode & MODE_GROUP_GAME) == 0) {
        return 1.0f;
    }
    return 1.0f + per_hero * (heroes - 1);
}
static f32 veteran(f32 per_hero) {
    return veteran_for(per_hero, s_party);
}

float coop_rewards(void) {
    return veteran(GOLD_PER_HERO) * trials_tier_gold();
}

float coop_enemy_health(void) {
    return veteran(0.35f) * trials_tier_health();
}

/* bosses: the original game counts the heroes already, each hit on one does 1/2 with two of them, 3/10 with three
 * (critter.c crit_player_damage_mul). Coop Scaling's part on top counted them twice */
float coop_boss_health(void) {
    return trials_tier_health();
}

/* bosses (made: 2) and other big monsters (1): how much of their health is left is asked all the time */
float coop_critter_health(int index, int made) {
    static f32 health[16];   /* critter.c CritterInsts */
    if (made) {
        health[index & 15] = made == 2 ? coop_boss_health() : coop_enemy_health();
    }
    return health[index & 15] > 0.0f ? health[index & 15] : 1.0f;
}

float coop_enemy_damage(void) {
    return veteran(0.25f) * trials_tier_damage();
}

int coop_enemy_cap(int cap) {
    cap = (s32)(cap * veteran(0.25f) + 0.5f);
    if (trials_on(TR_DOUBLE)) {
        cap *= 2;
        cap = cap > 120 ? 120 : cap;   /* counted in an s8 */
    }
    return cap;
}

int coop_enemy_slots(int slots) {
    slots = (s32)(slots * veteran_for(0.25f, s_party_start) + 0.5f) * (trials_on(TR_DOUBLE) ? 2 : 1) + 2 * trials_need_death() + trials_on(TR_THIEF);
    slots = slots > ENEMY_SLOTS ? ENEMY_SLOTS : slots;
    party_base_slots(slots);
    return slots;
}

int coop_spawn_wait(int ticks) {
    return (s32)(ticks / (veteran(0.25f) * (trials_on(TR_DOUBLE) ? 2.0f : 1.0f)));
}

/* ---- loot and experience ---- */

void coop_net_gold(int num, int gold) {
    Player* p = &players[num];
    if (!in_play(p) && p->state != ST_FALLEN) {   /* fell since it was shared: still theirs */
        return;
    }
    gold = rewards_gold(num, gold);
    PlayerGiveGold(num, gold);
    p->save.stats[p->character].gold_found += gold;
    add_got_it(num, 1, gold);
}

#define GOLD_MOST 99999        /* player.c PlayerGiveGold */
#define GOLD_SENT_WAIT 2.0     /* seconds; the other PCs tell their heroes' gold twice a second */

/* how much a hero can still take, before their Gold Rate adds to it */
static double gold_room(s32 num) {
    double room = (GOLD_MOST - players[num].gold) / (1.0 + 0.01 * rewards_has(num, RW_GOLD)) - s_p[num].gold_part;
    if (net_remote(num) && host_seconds() - s_p[num].gold_sent_at < GOLD_SENT_WAIT) {
        room -= s_p[num].gold_sent;
    }
    return room > 0.0 ? room : 0.0;
}

/* everybody's part of gold found by hero `num`: even, but what a hero has no room for goes to those who have. Only when
 * nobody has any is it split evenly, and lost. */
static void gold_parts(s32 num, double amount, double* part) {
    double room[NPLAYERS];
    s32 i, turn, open, heroes = 0;
    for (i = 0; i < NPLAYERS; i++) {
        part[i] = 0.0;
        room[i] = 0.0;
        if (i == num || (g_coop.shared_loot && in_play(&players[i]))) {
            room[i] = gold_room(i);
            heroes++;
        }
    }
    if (heroes == 1) {
        part[num] = amount;
        return;
    }
    for (turn = 0; turn < NPLAYERS && amount > 0.0001; turn++) {   /* each turn fills at least one hero, or gives all */
        double least;
        open = 0;
        for (i = 0; i < NPLAYERS; i++) {
            open += room[i] > 0.0001;
        }
        if (open == 0) {
            break;
        }
        least = amount / open;
        for (i = 0; i < NPLAYERS; i++) {
            if (room[i] > 0.0001 && room[i] < least) {
                least = room[i];
            }
        }
        for (i = 0; i < NPLAYERS; i++) {
            if (room[i] > 0.0001) {
                part[i] += least;
                room[i] -= least;
                amount -= least;
            }
        }
    }
    if (turn == 0) {
        for (i = 0; i < NPLAYERS; i++) {
            if (i == num || (g_coop.shared_loot && in_play(&players[i]))) {
                part[i] = amount / heroes;
            }
        }
    }
}

/* `amount` of gold found by a hero: gives the others their parts and returns the finder's. What does not divide
 * is kept for each hero's next part, so nothing is lost and nobody is ahead. */
int coop_split_gold(int num, int amount) {
    double part[NPLAYERS];
    s32 i, whole, mine = 0;
    if (!g_coop.shared_loot && !(coop_rewards() > 1.0f)) {
        return amount;
    }
    gold_parts(num, amount * coop_rewards(), part);
    for (i = 0; i < NPLAYERS; i++) {
        if (part[i] <= 0.0) {
            continue;
        }
        s_p[i].gold_part += part[i];
        whole = (s32)(s_p[i].gold_part + 0.001f);
        s_p[i].gold_part -= whole;
        if (i == num) {
            mine = whole;
        } else if (whole > 0 && net_give_gold(i, whole)) {
            if (host_seconds() - s_p[i].gold_sent_at >= GOLD_SENT_WAIT) {
                s_p[i].gold_sent = 0;
            }
            s_p[i].gold_sent += whole;
            s_p[i].gold_sent_at = host_seconds();
            if (players[i].state == ST_ACTIVE) {
                add_got_it(i, 1, (s32)(whole * (1.0 + 0.01 * rewards_has(i, RW_GOLD))));
            }
        } else if (whole > 0) {
            coop_net_gold(i, whole);
        }
    }
    return mine;
}

/* what hero `i` got of gold that another PC's hero `num` found, to show it; about: that PC counts the fractions */
int coop_gold_shown(int num, int i, int amount) {
    double part[NPLAYERS];
    gold_parts(num, amount * coop_rewards(), part);
    return (s32)(part[i] * (1.0 + 0.01 * rewards_has(i, RW_GOLD)) + 0.01);
}

int coop_shares_loot(void) {
    return g_coop.shared_loot;
}

/* what AddExp multiplies this hero's experience by on this level (less once the hero has outgrown it) */
static f32 xp_scale(const Player* p) {
    f32 scale = level_data->xpmul;
    if (level_data->plevel > 0.0f && p->level > level_data->plevel) {
        scale = scale * (1.0 / (0.1 * (p->level - level_data->plevel) + 1.0));
    }
    return scale;
}

/* AddExp with whole points only, keeping the rest for the hero's next points */
static void give_xp(s32 num, f32 xp, s32 close) {
    f32 scale = xp_scale(&players[num]);
    s32 points, whole;
    if (net_give_xp(num, xp)) {
        return;   /* online: its own PC gives it */
    }
    s_p[num].xp_part += xp;
    points = (s32)(s_p[num].xp_part * scale + 0.001f);
    if (points <= 0 || scale <= 0.0f) {
        return;
    }
    whole = (s32)(points / scale);
    while ((s32)((f32)whole * scale) < points) {
        whole++;
    }
    s_p[num].xp_part -= (s32)((f32)whole * scale) / scale;   /* what the points given are worth, not all of `whole`: that lost up to a third */
    AddExp(num, whole, close);
}

/* ---- the group's experience ----
 * How much a kill is worth to the group is Coop Scaling's alone: XP_PER_HERO more for each standing hero beyond the first, or the
 * original's amount while it is off. Shared XP only says who gets it:
 * on: one pot for the heroes who stand, whoever hit. A hero below the highest level in the group gets CATCH_UP more for each level,
 * up to CATCH_UP_MOST; nobody pays for it. A fallen hero gets nothing, and the others share as if they were fewer.
 * off: whoever hits earns it, and nobody catches up.
 * Bosses, and the part for a big monster's fall that nobody hits for, are split evenly with either of the two on; with both off
 * they are as in the original, where every hero gets the whole. */
#define XP_PER_HERO 0.5f
#define CATCH_UP 0.05f
#define CATCH_UP_MOST 0.5f

static s32 standing_heroes(s32 num) {   /* num: counts in any case */
    s32 i, n = 0;
    for (i = 0; i < NPLAYERS; i++) {
        n += i == num || standing(&players[i]);
    }
    return n;
}

static f32 xp_bonus(s32 heroes) {
    return veteran_for(XP_PER_HERO, heroes);
}

float coop_xp_rewards(void) {
    return xp_bonus(s_party);
}

static f32 catch_up(s32 num) {
    s32 i, top = players[num].level;
    f32 more;
    if (!g_coop.shared_xp) {
        return 1.0f;
    }
    for (i = 0; i < NPLAYERS; i++) {
        if ((in_play(&players[i]) || players[i].state == ST_FALLEN) && players[i].level > top) {
            top = players[i].level;
        }
    }
    more = CATCH_UP * (top - players[num].level);
    return 1.0f + (more > CATCH_UP_MOST ? CATCH_UP_MOST : more);
}

/* what a share is worth to this hero, on their own PC; AddExp multiplies it by their EXP Rate, which so counts in full in any group */
static f32 own_xp(s32 num, f32 xp) {
    return xp * catch_up(num);
}

/* tell: another PC's hero hears of it (coop_net_xp there); otherwise that PC counts it itself */
static void share_xp(s32 num, f32 xp, s32 tell) {
    net_awards(tell);
    give_xp(num, net_remote(num) ? xp : own_xp(num, xp), -1);
    net_awards(0);
}

void coop_net_xp(int num, float xp) {
    give_xp(num, own_xp(num, xp), -1);
}

/* takes the place of AddExp for fights; split: whoever hits more would run ahead (a hit that does not kill is worth as much as a
 * kill), so with Shared XP these points go to every hero who stands. Not split: every hero is asked for in turn (a big monster's
 * fall), and takes their own share, with Coop Scaling alone too. `close` as in AddExp. */
void coop_add_xp(int num, int xp, int close, int split) {
    Player* p = &players[num];
    s32 i, heroes = standing_heroes(num);
    f32 part;
    if (net_remote(num)) {
        return;   /* online: its own PC counts what this hero earns */
    }
    part = xp * xp_bonus(heroes) / (g_coop.shared_xp || (!split && g_coop.veteran) ? heroes : 1);
    split = split && g_coop.shared_xp && heroes > 1;
    if (xp <= 0 || (!split && part == xp && own_xp(num, part) == part)) {
        AddExp(num, xp, close);
        return;
    }
    if (close == 1 && p->attack_type < 11) {   /* the power meter fills as in the original game */
        p->power_target += 0.025f * (s32)(xp * xp_scale(p)) * rewards_turbo(num);
        if (p->power_target > 100.0f) {
            p->power_target = 100.0f;
        }
    }
    if (!split) {
        give_xp(num, own_xp(num, part), close < 0 ? close : 0);
        return;
    }
    for (i = 0; i < NPLAYERS; i++) {
        if (i == num || standing(&players[i])) {
            share_xp(i, part, 1);
        }
    }
}

/* a boss's experience: divided by the number of heroes who stand, whoever hit it, as every enemy's with Shared XP, but also with
 * Coop Scaling alone. num: whose hit it was, -1: it fell, which every PC counts for its own heroes. 0: the original's way */
int coop_boss_xp(int num, float xp) {
    s32 i, heroes = standing_heroes(-1);
    if (heroes < 2 || (!g_coop.shared_xp && !g_coop.veteran)) {
        return 0;
    }
    if (num >= 0 && net_remote(num)) {
        return 1;   /* online: its own PC counts what this hero earns */
    }
    for (i = 0; i < NPLAYERS; i++) {
        if (standing(&players[i])) {
            share_xp(i, xp * xp_bonus(heroes) / heroes, num >= 0);
        }
    }
    return 1;
}

/* ---- falling and coming back ---- */

/* somebody came out of the last level alive (a wiped out party goes the original way) */
static s32 has_any_survivor(void) {
    s32 i;
    if (net_progress() != NULL) {
        return 1;   /* online the others are not here yet; when all of them fell the party is in the tower */
    }
    for (i = 0; i < NPLAYERS; i++) {
        if ((active_players & (1 << i)) && players[i].state != ST_FALLEN && players[i].health > 0.0f) {
            return 1;
        }
    }
    return 0;
}

static void give_items_back(s32 num) {
    Player* p = &players[num];
    if (!s_p[num].has_items || net_remote(num)) {
        return;
    }
    s_p[num].has_items = 0;
    memcpy(p->powerup, s_p[num].items, sizeof s_p[num].items);
    memcpy(p->powerup_state, s_p[num].items_on, sizeof s_p[num].items_on);
    p->npowerups = s_p[num].nitems;
}

void coop_player_killed(int num) {
    Player* p = &players[num];
    achieve_fell(num);
    s_p[num].down = 0;
    s_p[num].has_items = 0;
    if (!g_coop.revive || CurWorld == WORLD_TOWER || CurWorld == WORLD_SECRET || p->node == NULL) {
        return;
    }
    s_p[num].down = 1;
    s_p[num].wave = game_wave;
    s_p[num].pos[0] = p->pos[0];
    s_p[num].pos[1] = p->pos[1];
    s_p[num].pos[2] = p->pos[2];
    s_p[num].progress = 0.0f;
    s_p[num].setback_wait = 0.0f;
    s_p[num].next_fx = 0.0f;
    s_p[num].has_items = 1;
    memcpy(s_p[num].items, p->powerup, sizeof s_p[num].items);
    memcpy(s_p[num].items_on, p->powerup_state, sizeof s_p[num].items_on);
    s_p[num].nitems = p->npowerups;
    host_log("coop: player %d fell, can be revived\n", num + 1);
}

/* how often each hero was revived in this level, by name and class: who leaves and joins again may get another place, and hears
 * their number from the others. It only grows, so everybody comes to the same one */
#define REVIVED_KEPT 16
static struct { char name[8]; s16 character; u8 n; } s_revived[REVIVED_KEPT];
static s32 revived_at(s32 num) {   /* -1: never */
    s32 i;
    for (i = 0; i < REVIVED_KEPT; i++) {
        if (s_revived[i].n != 0 && s_revived[i].character == players[num].character && memcmp(s_revived[i].name, players[num].save.name, 6) == 0) {
            return i;
        }
    }
    return -1;
}
int coop_revived(int num) {
    s32 i = players[num].state == 0 ? -1 : revived_at(num);
    return i < 0 ? 0 : s_revived[i].n;
}
void coop_net_revived(int num, int times) {
    s32 i;
    if (times <= 0 || players[num].state == 0 || times <= coop_revived(num)) {
        return;
    }
    i = revived_at(num);
    if (i < 0) {
        for (i = 0; i < REVIVED_KEPT - 1 && s_revived[i].n != 0; i++) {
        }
        memcpy(s_revived[i].name, players[num].save.name, sizeof s_revived[i].name);
        s_revived[i].character = players[num].character;
    }
    s_revived[i].n = (u8)(times > 200 ? 200 : times);
    achieve_revived(num);
}
static s32 revive_step(s32 num) {
    s32 n = coop_revived(num), last = (s32)(sizeof s_revive / sizeof s_revive[0]) - 1;
    return n > last ? last : n;
}

/* player.c damage_player, on the hero's own PC. Not what trickles in, as from poison, and not another hero's part (Shared Damage) */
void coop_hurt(int num, float damage) {
    if (damage >= 1.0f && !trials_sharing()) {
        s_p[num].hits++;
    }
}
int coop_hits(int num) { return s_p[num].hits; }
void coop_net_hits(int num, int hits) { s_p[num].hits = (u8)hits; }

static s32 can_be_revived(s32 num) {
    return g_coop.revive && s_p[num].down && s_p[num].wave == game_wave && players[num].state == ST_FALLEN;
}

int coop_fallen_text(int num, const char* * line) {
    if (!can_be_revived(num) || !has_teammate(num)) {
        return 0;
    }
    *line = s_p[num].progress > 0.0f ? "Reviving" : "Fallen";
    return 1;
}

float pc_items_row_lift(void);   /* itembar.c */
static f32 text_low(void) {   /* above the status panels, which UI Scale makes taller, and the pictures of the items in use */
    return 290.0f - (gfx_panel_scale() > 1.0f ? 64.0f * (gfx_panel_scale() - 1.0f) : 0.0f) - pc_items_row_lift() * gfx_panel_scale();
}

/* text by a place in the world, kept on the screen; font 7 is the names' (capitals only), 1 the small one */
static void put_text(f32* pos, s32 dy, s32 font, f32 scale, char* text) {
    pc_draw_world_label(NULL, NULL, pos, dy, text_low(), font, scale, text, 1);
}

static void hero_name(s32 num, char* out) {
    const char* name = net_shown_name(num);
    s32 j;
    for (j = 0; name[j] != 0; j++) {
        out[j] = name[j] == '_' ? ' ' : name[j];
    }
    out[j] = 0;
}

/* the texts and the meter of two heroes who fell side by side would cover each other: the later one goes above, or below
 * at the top of the picture */
static void make_room(s32 num, f32 low) {
    f32 screen[4], side = 256.0f * gfx_wide_factor() - 60.0f, step;
    s32 i, again = 1;
    MBWorldToScreen(screen, s_p[num].pos);
    screen[0] -= 256.0f;
    s_p[num].at[0] = screen[0] < -side ? -side : screen[0] > side ? side : screen[0];
    s_p[num].at[1] = screen[1] < 24.0f ? 24.0f : screen[1] > low ? low : screen[1];
    s_p[num].lift = 0.0f;
    step = s_p[num].at[1] < 150.0f ? 1.0f : -1.0f;
    while (again) {
        again = 0;
        for (i = 0; i < num; i++) {
            f32 dx = s_p[i].at[0] - s_p[num].at[0], dy = s_p[i].at[1] + s_p[i].lift - s_p[num].at[1] - s_p[num].lift;
            if (s_p[i].shown && dx > -120.0f && dx < 120.0f && dy > -39.0f && dy < 39.0f) {
                s_p[num].lift += dy + 40.0f * step;
                again = 1;
            }
        }
    }
}

int coop_revive_meter(int num, float* pos, float* full, float* dy, float* low) {
    if (!s_p[num].shown) {
        return 0;
    }
    pos[0] = s_p[num].pos[0];
    pos[1] = s_p[num].pos[1];
    pos[2] = s_p[num].pos[2];
    pos[3] = 1.0f;
    *full = s_p[num].progress;
    *dy = s_p[num].lift - 5.0f;
    *low = text_low();
    return 1;
}

void coop_revive_drawn(void) {
    s32 i;
    for (i = 0; i < NPLAYERS; i++) {
        s_p[i].shown = 0;
    }
}

int coop_revive_sent(int num) {
    return can_be_revived(num) ? 1 + (int)(254.0f * s_p[num].progress) : 0;
}

static void revive_frame(s32 num) {
    Player* p = &players[num];
    s32 i, helpers = 0, hit = 0;
    f32 seconds = s_revive[revive_step(num)].seconds;
    char text[40];
    s_p[num].shown = 0;
    if (!can_be_revived(num) || !has_teammate(num)) {
        return;
    }
    for (i = 0; i < NPLAYERS; i++) {
        Player* q = &players[i];
        f32 dx = q->pos[0] - s_p[num].pos[0], dy = q->pos[1] - s_p[num].pos[1], dz = q->pos[2] - s_p[num].pos[2];
        if (i != num && standing(q) && dx * dx + dz * dz < REVIVE_REACH * REVIVE_REACH && dy < 6.0f && dy > -6.0f) {
            helpers++;
            achieve_helps(num, i);
            hit |= s_p[i].hit;
        }
    }
    s_p[num].progress += (helpers > 0 ? helpers * SPF : -0.5f * SPF) / seconds;
    if (s_p[num].setback_wait > 0.0f) {
        s_p[num].setback_wait -= SPF;
    } else if (hit) {
        s_p[num].progress -= REVIVE_SETBACK / seconds;
        s_p[num].setback_wait = REVIVE_SETBACK_WAIT;
    }
    if (s_p[num].progress < 0.0f) {
        s_p[num].progress = 0.0f;
    }
    i = net_revive(num);
    if (i > 0) {   /* another PC's hero: that PC decides, and its meter is the right one */
        s_p[num].progress += ((i - 1) / 254.0f - s_p[num].progress) * (1.0f - __builtin_expf(-6.0f * SPF));
    }
    if (s_p[num].progress > 1.0f) {
        s_p[num].progress = 1.0f;
    }
    if (Time >= s_p[num].next_fx || s_p[num].next_fx > Time + 5.0f) {
        StartGemFX(s_p[num].pos, 1);
        s_p[num].next_fx = Time + (helpers > 0 ? 0.5f : 1.5f);
    }
    if (s_p[num].progress >= 1.0f && MBBackgroundLoading() == 0 && !net_remote(num)) {
        f32 health = s_revive[revive_step(num)].health;
        s32 there;
        s_p[num].down = 0;
        p->motion_state = 0;
        give_items_back(num);
        p->health = health * rewards_full_health(p);
        activate_player(num);   /* as a hero who joins: beside a teammate, unseen by enemies for five seconds ... */
        there = pc_place_fallen(num, s_p[num].pos);   /* ... but where they fell */
        p->health = health * rewards_full_health(p);
        coop_net_revived(num, coop_revived(num) + 1);
        setup_player_display(num);
        StartGemFX(p->pos, 1);
        host_log("coop: player %d revived %s at %.1f %.1f %.1f, health %d, time %d in this level\n", num + 1,
                 there ? "where they fell" : "beside a teammate", p->pos[0], p->pos[1], p->pos[2], (int)p->health, coop_revived(num));
        return;
    }
    if (pc_cutscene()) {
        return;
    }
    hero_name(num, text);
    make_room(num, text_low());
    s_p[num].shown = 1;
    put_text(s_p[num].pos, (s32)s_p[num].lift - 24, 7, 0.5f, text);
    put_text(s_p[num].pos, (s32)s_p[num].lift + 2, 1, 1.0f, helpers > 0 ? "Reviving" : "Stand Here To Revive");
}

void coop_level_start(int reload) {
    s32 i;
    party_reset();
    achieve_level_start(reload);
    if (reload) {
        return;   /* back from a secret level: the same level goes on */
    }
    memset(s_revived, 0, sizeof s_revived);
    if (g_coop.revive && CurWorld != WORLD_TOWER && CurWorld != WORLD_SECRET && has_any_survivor()) {
        for (i = 0; i < NPLAYERS; i++) {
            Player* p = &players[i];
            if (p->state == ST_FALLEN && (active_players & (1 << i))) {
                p->state = ST_ACTIVE;
                p->motion_state = 0;
                give_items_back(i);
                p->health = NEXT_LEVEL_HEALTH * rewards_full_health(p);
                host_log("coop: player %d is back for the next level\n", i + 1);
            }
        }
    }
    s_party = 0;
    s_counted = 0;
    for (i = 0; i < NPLAYERS; i++) {
        s_p[i].down = 0;
        s_p[i].has_items = 0;
        if ((active_players & (1 << i)) && players[i].state != ST_FALLEN) {
            s_party++;
            s_counted |= 1u << i;
        } else if (net_on() && net_takes_part(i)) {
            s_counted |= 1u << i;
        }
    }
    s_party = net_party(s_party);
    if (g_host.headless && g_coop_test_party > 0) {
        s_party = g_coop_test_party;
    }
    s_party_start = s_party;
    vetshow_level(g_coop.veteran ? s_party : 0, CurWorld == WORLD_TOWER);
    if (g_coop.veteran) {
        host_log("coop: %d heroes, enemy health x%d%% damage x%d%% cap x%d%% gold x%d%% xp x%d%%\n", (int)s_party,
                 (int)(100.0f * coop_enemy_health()), (int)(100.0f * coop_enemy_damage()), coop_enemy_cap(100),
                 (int)(100.0f * coop_rewards()), (int)(100.0f * coop_xp_rewards()));
    }
}

/* somebody joined or left in the middle of the level. They count from when their hero comes in until they are gone; falling
 * changes nothing. Online the host counts and tells the others (an older host never does: it goes by the level's start) */
static void count_party(void) {
    s32 i, n = 0;
    if (g_host.headless && g_coop_test_party > 0) {
        return;
    }
    if (net_guest()) {
        n = net_party_now();
    } else {
        for (i = 0; i < NPLAYERS; i++) {
            const Player* p = &players[i];
            if (net_remote(i) ? !net_takes_part(i) : !(active_players & (1 << i)) || p->state == 0) {
                s_counted &= ~(1u << i);
            } else if (p->state == ST_ACTIVE) {
                s_counted |= 1u << i;
            }
            n += s_counted >> i & 1;
        }
        net_party_say(n);
    }
    if (n > 0 && n != s_party) {
        host_log("coop: %d heroes now, %d before\n", (int)n, (int)s_party);
        s_party = n;
    }
}

/* ---- headless tests (coop.h) ---- */

static s32 test_due(int* at) {
    if (*at <= 0 || host_frame_number() < *at) {
        return 0;
    }
    *at = 0;
    return 1;
}

extern s32 MBNumNodes, sort_object_count, AnimDataNum;
static void test_frame(void) {
    static s32 last;
    s32 i;
    if (host_frame_number() >= last + 30) {
        s32 active = 0, best = -1, awake = 0;
        last = host_frame_number();
        for (i = 0; i < NumEnemies; i++) {
            active += enemies[i].state != 0;
            awake += enemies[i].state != 0 && enemies[i].visactive != 0;
            if (enemies[i].state == 1 && best < 0) {
                best = i;
            }
        }
        if (best >= 0) {
            host_log("coop test: enemy %d type %d health %d hits for %d\n", (int)best, (int)enemies[best].type,
                     (int)enemies[best].health, (int)enemies[best].atts.fight);
        }
        host_log("coop test: frame %d enemies %d (%d awake) of %d, tree nodes %d, scene nodes %d, sorted %d\n", host_frame_number(),
                 (int)active, (int)awake, (int)NumEnemies, (int)AnimDataNum, (int)MBNumNodes, (int)sort_object_count);
        for (i = 0; i < NPLAYERS; i++) {
            Player* p = &players[i];
            if (p->state != 0) {
                if (g_coop_test_god && !net_remote(i) && p->state == ST_ACTIVE) {
                    p->health = 500.0f;
                }
                host_log("coop test: frame %d wave %03X P%d%s out %.2f state %d health %d gold %d keys %d exp %d at %.1f %.1f %.1f\n",
                         host_frame_number(), (int)game_wave, i + 1, party_apart(i) ? " apart" : "", party_out(i), (int)p->state, (int)p->health, (int)p->gold,
                         (int)p->keys, (int)p->exp, p->pos[0], p->pos[1], p->pos[2]);
            }
        }
    }
    if (g_coop_test_kill == 1) {   /* TestKill=1: 2 s after a hero left, everyone in the main group falls */
        static s32 frames;
        s32 n = 0;
        for (i = 0; i < NPLAYERS; i++) {
            n += party_apart(i) != 0;
        }
        frames = n != 0 ? frames + 1 : 0;
        for (i = 0; i < NPLAYERS && frames == 60; i++) {
            if (!party_apart(i) && players[i].state == ST_ACTIVE && !net_remote(i)) {
                host_log("coop test: hero %d falls\n", (int)i + 1);
                damage_player(i, 99999.0f, 0, 0, NULL);
            }
        }
    } else if (test_due(&g_coop_test_kill) && players[1].state == ST_ACTIVE) {
        damage_player(1, 99999.0f, 0, 0, NULL);
    }
    if (test_due(&g_coop_test_loot)) {
        static char* const names[3] = {"TREAS_GOLD", "KEY", "APPLE"};
        static const s32 kinds[3] = {1, 2, 3}, values[3] = {25, 2, 50};
        for (i = 0; i < NPLAYERS; i++) {
            players[i].health *= 0.5f;
        }
        for (i = 0; i < 3; i++) {
            Item* item = AddItem(1, kinds[i], names[i], players[0].mat);
            host_log("coop test: %s %s\n", names[i], item != NULL ? "placed" : "not placed");
            if (item != NULL) {
                item->data.powerup.value = values[i];
                GrabPowerup(&players[0], item);
            }
        }
        for (i = 0; i < NumEnemies; i++) {
            if (enemies[i].state == 1 && enemies[i].objgrp.node != NULL) {
                host_log("coop test: enemy %d health %d struck down\n", (int)i, (int)enemies[i].health);
                PlayerDamagedEnemy(&players[0], &enemies[i], 1,
                                   damage_enemy(&enemies[i], 9999.0f, 0, 0, NULL, NULL, 0), 0);
                break;
            }
        }
    }
    if (test_due(&g_coop_test_go)) {
        skip_wave = 0x10000 + g_coop_test_wave;
    }
    if (test_due(&g_coop_test_find)) {
        PlayerGiveCrystal(-1, 2);
        PlayerGiveGargItem(-1, 0);
        for (i = 0; i < NPLAYERS; i++) {
            PlayerGiveRune(i, 4);
            PlayerGiveShard(i, 5);
        }
        PlayerGiveLegendItem(-1, 3);
    }
    if (g_coop_test_prompts) {
        DrawTextScaled(120, 80, 6, 0xFFFFFF, 1.0f, "A *X B *T X *O Y *S");
    }
    if (test_due(&g_coop_test_scroll)) {
        s32 ScrollMessageBox(s32 pmask, s32 msg, s32 idx, s32 sound);
        s32 FindScrollMessage(s32 a, char* name);
        host_log("coop test: scroll, frame %d\n", host_frame_number());
        ScrollMessageBox(-1, FindScrollMessage(0, "AllCoins"), 0, -1);
        host_log("coop test: scroll closed, frame %d\n", host_frame_number());
    }
    if (test_due(&g_coop_test_quit)) {
        quit_game = 1;
    }
    if (test_due(&g_coop_test_next)) {
        skip_wave = 1;
    }
}

void coop_frame(void) {
    s32 i;
    if (game_mode != MG_PLAY || start_of_stage != 0 || end_of_stage != 0 || cam_wait != 0) {
        return;
    }
    count_party();
    vetshow_count(g_coop.veteran ? s_party : 0);
    if (g_host.headless && g_host.coop[0]) {
        test_frame();
    }
    for (i = 0; i < NPLAYERS; i++) {
        s_p[i].hit = s_p[i].hits != s_p[i].hits_seen;
        s_p[i].hits_seen = s_p[i].hits;
    }
    for (i = 0; i < NPLAYERS; i++) {
        revive_frame(i);
    }
}
