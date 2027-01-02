/* What a profile buys with Garm's Seals in the tower (rewards.c; prices: prices.h). Kept beside the saved hero with the Seals
 * (trials.c), and it counts for every class of the profile. */
#ifndef PORT_REWARDS_H
#define PORT_REWARDS_H
#ifdef __cplusplus
extern "C" {
#endif
struct Player;

/* a number goes over the network: never change one, new ones go to the end (15 at most) */
enum { RW_KEYS, RW_POTIONS, RW_HEALTH, RW_FIGHT, RW_ARMOR, RW_MAGIC, RW_SPEED, RW_XP, RW_GOLD, RW_HEAL, RW_STEAL, RW_RANGE, RW_TURBO, REWARDS };
#define REWARDS_SENT 16
#define SENT_PARTS 15                                 /* the place of what EXP Rate and Gold Rate have beyond whole 25% */
#define MOST_CARRIED 99                               /* keys, potions; player.h potion_type */

/* ---- the game's code asks these ---- */
float rewards_has(int num, int kind);                 /* what the hero has of it now, in its own unit */
int rewards_most_keys(int num);
int rewards_most_potions(int num);
float rewards_health(int num);                        /* more than the level gives */
float rewards_full_health(const struct Player* p);    /* the most health a hero can have: their level's and what was bought */
float rewards_stat(int num, int kind);                /* the highest a stat can be: 999 without a reward. Buying more brings no points */
float rewards_stat_most(float most, float least, float stat);   /* player.c: the end of a stat's range, farther with more than 999 */
float rewards_walk(int num, float walk, float most, float least);   /* player.c: with the endless Speed on, walking goes faster than this */
int rewards_xp(int num, int xp);
int rewards_gold(int num, int gold);
float rewards_range(int num);                         /* times */
float rewards_turbo(int num);
void rewards_steal(int num, float dealt);             /* enemy.c, critter.c: damage done */
int rewards_endless(int num, int type, unsigned flags);
void rewards_store(struct Player* p, int c);          /* player.c: what older versions can't have goes in bytes they don't read */
void rewards_fetch(struct Player* p, int c);
void rewards_frame(void);
void rewards_hurt(int num);                           /* player.c damage_player */

/* ---- the shop (options.c) ---- */
const char* rewards_name(int kind);
void rewards_about(int num, int kind, char* out, int size);   /* what it does and how much the next step adds */
void rewards_value(int num, int kind, char* out, int size);
int rewards_price(int num, int kind);                 /* of the next step; -1: there is none */
int rewards_buy(int num, int kind, int steps);        /* how many it got */
int rewards_any(int num);                             /* bought something */
int rewards_sold_out(int num, int* of);               /* how many rewards and endless items there is no more of to buy; of: of how many */
int rewards_closed(int kind);                         /* not for sale */
const char* endless_about(int i);
int endless_count(void);
const char* endless_name(int i);
int endless_price(int i);
int endless_has(int num, int i);
int endless_buy(int num, int i);

/* ---- trials.c: the hero's file ---- */
void rewards_clear(int num);
void rewards_read(int num, const char* text);
int rewards_write(int num, char* out, int size);
int rewards_refund(int num);                          /* Seals the file holds more than the hero has: rewards.c, "Parts=" */
int rewards_refunded(const char* text);

/* ---- online (net_game.c) ---- */
void rewards_get(int num, unsigned short* steps, unsigned* endless);
void rewards_got(int num, const unsigned short* steps, unsigned endless, int potions);
int rewards_seen_potions(int num, int sent);          /* another PC's hero: how many, where 9 was sent */
#ifdef __cplusplus
}
#endif
#endif
