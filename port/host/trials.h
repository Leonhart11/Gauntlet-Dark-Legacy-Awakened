/* The random portal in the tower (trials.c): it leads to a level player 1 has unlocked, with 1 to 5 random modifiers, and a level
 * completed that way pays the PC's own currency. The special scroll beside the portal sets how many modifiers.
 * Online the host decides everything and tells the others (net_game.c NET_K_TRIALS). */
#ifndef PORT_TRIALS_H
#define PORT_TRIALS_H
#ifdef __cplusplus
extern "C" {
#endif

/* the currency's name, here and nowhere else */
#define SEALS_NAME "Garm's Seals"
#define SEALS_ONE "Garm's Seal"

/* a modifier's number goes over the network: never change one, new ones go to the end */
enum { TR_DOUBLE, TR_FAST, TR_BAD_FOOD, TR_SHARED_HURT, TR_RED, TR_SUPER_RED, TR_BLACK, TR_SUPER_BLACK, TR_JUNK, TR_RANDOM_ITEMS,
       TR_SUPER_BOMB, TR_SUPER_ENEMY, TR_NO_MAGIC, TR_NO_TURBO, TR_NO_ITEMS,
       TR_GLASS, TR_BOOM, TR_ELITES, TR_VAMPIRES, TR_TIME, TR_THIEF,
       TR_TRAPS, TR_PICKPOCKETS, TR_BARRELS, TR_GENERALS, TR_LAST_BREATH, TR_CURSED, TR_METEORS, TR_SUPER_GEN, TR_POTATO, TR_CLOSE, TR_DARK,
       TRIALS };                /* at most 60: a TrialMods has a bit for each */
typedef unsigned long long TrialMods;
#define TRIALS_MOST 5          /* modifiers at once */

/* a Hot Potato. kind: where it is; who: a hero or an enemy's slot, last: who had it before; secs: until it goes off, 0: nobody took it yet */
enum { POT_NONE, POT_GROUND, POT_HERO, POT_ENEMY };
#define POTATOES 3
typedef struct TrialPotato { unsigned char kind, who, passes; signed char last; float at[3], secs; } TrialPotato;
#define SUPER_GENS 3

/* wave 0: no trial. open: bit 0 the random portal takes heroes (everybody's version knows it), bit 1 the boss rush; the others: trials_state */
typedef struct TrialState {
    short wave;
    unsigned char count, open;
    unsigned seed;                /* which chests, the same on every PC */
    TrialMods mods, forced;       /* forced: those that a token brought */
    unsigned short pay, done, total;   /* what the heroes defeated, of what the level holds; total 0: nothing counts */
    signed char it, slot[4];      /* who is It; the enemies: Red Death, Black Death, the one that grows, the Golden Thief (-1: none) */
    unsigned char rush, gate;     /* the boss rush: which of the count fights, 0: none; gate: the portal after this fight is open, at: where */
    float at[3];
    unsigned char tier, heroes, late;   /* the difficulty from 1, in the tower the one that is chosen; heroes: at the start; late: the time is up */
    unsigned short left, caught;  /* Time Limit: seconds; what the Golden Thief left */
    unsigned char dry, broken;    /* bits: heroes with no experience left for a Black Death; Super Generators that are destroyed */
    short super[SUPER_GENS];      /* Super Generators: their places in Items, -1: none */
    TrialPotato pot[POTATOES];
} TrialState;

struct item;
struct iteminfo;
struct Enemy;

/* ---- the game's code asks these ---- */
int trials_rush(void);                               /* a fight of the boss rush is being played */
int trials_rush_next(void);                          /* gamemain.c: where it leads after this fight */
int trials_on(int mod);                              /* this modifier counts in the level being played */
TrialMods trials_mods(void);                         /* all that do, a bit each; 0 outside a random level. options.c lists them: */
const char* trials_mod_name(int mod);
const char* trials_mod_about(int mod);
int trials_most_pay(void);                           /* Seals this level pays at most */
int trials_tier(void);                               /* the difficulty, from 1; in the game's own levels too */
float trials_tier_health(void);                      /* coop.c: the difficulty */
float trials_tier_damage(void);
float trials_tier_gold(void);                        /* 1 at the portals */
float trials_enemy_health(int slot, int type);       /* enemy.c init_enemy: more for an elite */
void trials_enemy_made(int slot);                    /* ... at its end */
float trials_hero_damage(void);                      /* what heroes do, to enemies, critter.c's and generators */
void trials_bite(int slot, int num);                 /* enemy.c: it hit this hero */
float trials_enemy_speed(void);                      /* enemy.c, critter.c: 2 with fast enemies, else 1 */
struct iteminfo* trials_item(struct iteminfo* info); /* items.c SetItem: what lies there instead */
int trials_need_death(void);                         /* 1: a Death follows whoever is It */
int trials_death(const struct Enemy* e);             /* it is that Death: nothing hurts it */
int trials_death_attack(struct Enemy* e);            /* enemy.c: 1 it drains a hero, -1 it can't now, 0 not one of these */
int trials_keep(const struct Enemy* e);              /* its slot isn't given to another enemy */
float trials_enemy_pace(const struct Enemy* e, float speed);
void trials_enemies(void);                           /* enemy.c, after all of them had their turn */
void trials_killed(int slot);                        /* enemy.c enemy_dies */
void trials_slot_new(int slot);                      /* generate_enemy */
void trials_slot_gone(int slot);                     /* kill_enemy */
void trials_big_killed(void);                        /* critter.c */
void trials_woke(const struct item* item, int slot); /* items.c ProcessEnemyItem */
int trials_drain(int num, int percent);              /* net_game.c: what a Black Death may still take of a level */
void trials_opened(struct item* chest);              /* items.c OpenChest */
float trials_share(int num, float damage);           /* player.c damage_player: the part this hero takes */
int trials_sharing(void);                           /* coop.c: this damage is a part of another hero's */
void trials_shared(int num, float damage);           /* net_game.c: a part of another PC's hero's */
int trials_junk(void);                               /* items.c: times what junk costs */
void trials_items_loaded(void);                      /* items.c AddItemInstList: the portal */
int trials_portal(const struct item* item);          /* one of this file's: the tower's own exits don't count it */
int trials_leave(int wave);                          /* player.c do_players: where the exit everybody stands on leads */
void trials_level(void);                             /* gamemain.c: a level begins, before it is loaded */
void trials_tower_start(int chosen);                 /* tower.c EnterTower: after a random level or the boss rush the heroes stand before that portal */
int trials_finished(void);                           /* gamemain.c: that scroll is up; the level is finished, paid and saved since it came */
void pc_level_complete(void);                        /* gamemain.c, for it: does that */
int trials_end_shown(void);                          /* gamemain.c, every frame everybody is out: 0 the scroll is still up */
void trials_won(void);                               /* gamemain.c: it is completed, before the heroes are saved */
void trials_frame(void);                             /* net_game.c, every frame */

/* ---- the profile: what is kept beside a saved hero, hero_NNNN.gdlend ---- */
void trials_hero_load(int num, int file);            /* player.c, with the hero's own file */
void trials_hero_save(int num, int file);
void trials_hero_note(int num, int file);            /* the same in the middle of a level, of which nothing may be kept yet */
void trials_give(int num, int seals);
void trials_hero_clear(int num);
int trials_hero_rename(int file, const char* was, const char* name, int done);   /* memcard.c */
int trials_seals(int num);
int trials_levels(int world);                       /* the boss is the last one */
int trials_shut(int num);                            /* the file is there and can't be read right now */
int trials_spend(int num, int seals);                /* 0: there aren't as many */
int trials_wanted(void);                             /* how many modifiers player 1 chose */
int trials_wanted_tier(void);
int trials_tiers(void);
void trials_want(int count, int tier);
/* modifier tokens: one for every modifier of a completed level that came by chance. Used, sold for blank ones, or bought with those */
int trials_tokens(int num, int mod);
int trials_blank_tokens(int num);
int trials_token_worth(void);                        /* any of them, sold */
int trials_token_price(int mod);                     /* in blank ones; 0: not to be had */
int trials_token_sell(int num, int mod);             /* 0: can't */
int trials_token_buy(int num, int mod);
int trials_token_ready(int num, int mod);            /* it comes in the next random level */
const char* trials_token_use(int num, int mod);      /* that, on or off. NULL: done, else why not */
int trials_chooser(void);                            /* player 1, -1: nobody on this PC */
int trials_campaign(void);                           /* player 1, online the host's, has finished the game: only then are there portals */
int trials_earned(int num);                          /* this hero has ever had Seals: only then are there shops */

/* ---- online ---- */
TrialMods trials_known(void);                        /* the modifiers this version has */
const TrialState* trials_state(void);
void trials_got(const TrialState* state);            /* a guest: the host's word */

#ifdef __cplusplus
}
#endif
#endif
