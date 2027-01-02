/* The achievements (achieve.c): what a profile has done, each once, and each pays Garm's Seals. Kept beside the saved hero with the
 * Seals (trials.c). The game's code tells what happens through the small calls below; they do nothing for another PC's hero. */
#ifndef PORT_ACHIEVE_H
#define PORT_ACHIEVE_H
#ifdef __cplusplus
extern "C" {
#endif

/* an achievement's number is its bit in the hero's file: never change one, new ones go to the end (64 at most) */
enum { AC_LICH, AC_DRAGON, AC_CHIMERA, AC_PLAGUE, AC_SPIDER, AC_GENIE, AC_YETI, AC_WRAITH, AC_SKORNE, AC_SKORNE2, AC_FINISH,
       AC_CRYSTALS, AC_GOLDEN, AC_RUNES,
       AC_LEVEL, AC_HEALTH, AC_STAT, AC_STATS, AC_UNLOCKED, AC_LEVELS, AC_BEYOND, AC_NO_FALL, AC_FAST,
       AC_REWARD, AC_REWARDS, AC_RUSH, AC_RUSH_10, AC_RANDOM, AC_RANDOM_5, AC_RANDOM_10, AC_RANDOM_BOTH, AC_TWO_DEATHS, AC_SUPER_DEATH, AC_POTATO,
       AC_FOUR, AC_EIGHT, AC_COMBOS, AC_REVIVES, AC_TOGETHER,
       AC_JUNK, AC_FOOD, AC_TREASURE, AC_RED, AC_BLACK, AC_WHIFF, AC_FELL, AC_WATCHED,
       AC_WINDOWS, AC_MAC, AC_LINUX, AC_INFECTED,
       AC_PRESTIGE, AC_PRESTIGE_ALL, ACHIEVEMENTS };
enum { AG_STORY, AG_MASTERY, AG_ENDLESS, AG_COOP, AG_SILLY, AG_OTHER, ACHIEVE_GROUPS };

/* ---- the game's code ---- */
void achieve_level_start(int reload);             /* coop.c; reload: back from a secret level */
void achieve_level_done(void);                    /* player.c pc_autosave_level: completed, on every PC */
void achieve_random(unsigned long long mods, int tier);          /* trials.c: a random level is completed, in time */
void achieve_rush(int fight, int count, int all, int tier);      /* ... a fight of the boss rush, from 1; all: how many bosses there are */
void achieve_fell(int num);                       /* coop.c */
void achieve_helps(int num, int helper);          /* ... stands by the fallen hero num */
void achieve_revived(int num);                    /* ... who is back */
void achieve_junk(int num);                       /* items.c */
void achieve_spoiled(int num, const float* at, int treasure);    /* ... food or treasure; num -1: by nobody, the nearest hero counts */
void achieve_exhausted(int num, const float* at, int black);     /* enemy.c: a Death has had enough of this hero; -1: the nearest */
void achieve_hit(int num);                        /* rewards.c: did damage to an enemy */
void achieve_bought(int num);                     /* rewards.c */
void achieve_frame(void);                         /* net_game.c: at the end of every frame */

/* ---- trials.c: the hero's file ---- */
void achieve_clear(int num);
void achieve_read(int num, const char* text);
int achieve_write(int num, char* out, int size);

/* ---- online (net_game.c) ---- what another PC's hero can pass on: a bit each for Windows, Mac, Linux and Infected */
int achieve_sent(int num);
void achieve_heard(int num, int bits);            /* 0: nobody's yet, or nothing */

/* ---- the menu (options.c) ---- */
const char* achieve_group_name(int group);
int achieve_group(int group, int* list);          /* its achievements, how many; list may be NULL */
const char* achieve_name(int which);
const char* achieve_about(int which);
int achieve_seals(int which);
int achieve_has(int num, int which);
int achieve_finished(int num);                    /* the last boss is beaten, with any of the hero's characters */
int achieve_shown(int num, int group);            /* the endless content's are no secret once the game is finished, or one of them is earned */
int achieve_count(int num, int group);            /* how many the hero has; group -1: of all */
void achieve_progress(int num, int which, char* out, int size);  /* "3/10", or "" */
int achieve_testing(int num);                     /* this hero is for testing and earns none */
void achieve_picture(int which, float cx, float cy, float size, float seen);   /* its symbol, the middle there; seen: 0 to 1 */
#ifdef __cplusplus
}
#endif
#endif
