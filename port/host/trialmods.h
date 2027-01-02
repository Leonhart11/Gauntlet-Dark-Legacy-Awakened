/* The modifiers of random levels that need more than a line or two (trialmods.c). trials.c picks them, pays for them and calls in here;
 * game code calls the ones below the line from small PLATFORM_PC hooks, always, whether such a level is played or not. */
#ifndef PORT_TRIALMODS_H
#define PORT_TRIALMODS_H
#include "trials.h"
#ifdef __cplusplus
extern "C" {
#endif
struct item;
struct Critter;

/* ---- from trials.c ---- */
TrialState* trials_its(void);
int trials_random(int n);                          /* 0 to n - 1, the host's */
int trials_playing(void);                          /* the level is played and nothing stands over it */
float trials_secs(void);                           /* since it began */
float trials_full(int slot);                       /* the health this enemy came with */
unsigned trials_hash(int slot);                    /* the same on every PC for whoever is in this place now */
void trials_exact(int on);                         /* damage that Glass Heroes doesn't double */
void trials_label(const float* at, float high, int font, float scale, const char* text);
int trials_bonus(int seals);                       /* with the difficulty */

/* ---- for trials.c ---- */
void tm_level(int anew);                           /* a level begins; anew: not back from a secret level */
void tm_step(void);                                /* every frame of play, on every PC */
void tm_frame(void);                               /* every frame: the words on the screen */
void tm_killed(int slot);                          /* an enemy falls */
void tm_gone(int slot);                            /* its place is free */
void tm_new(int slot);                             /* another one has it */
int tm_glow(int slot, float* size);                /* 0: looks like any other */
int tm_super_pay(void);                            /* Seals for the Super Generators that are destroyed */
int tm_dry(int num);                               /* a Black Death finds no experience: 1, and it takes health */
void tm_say_dry(int num);

/* ---- hooks ---- */
int tm_trap(int num, int type, float* damage);             /* items.c, a trap hits: 1 it does this much instead */
int tm_trap_secs(void);                            /* until the traps are harmless again, 0: they are */
void tm_trap_hit(int num, float before);           /* ... and has; before: the health */
void tm_melee(int slot, int num);                  /* enemy.c, through trials_bite */
void tm_big_hit(const struct Critter* c, int num); /* critter.c */
void tm_big_gone(const struct Critter* c);
void tm_shot(int fx, int slot);                    /* combat.c: this missile is that enemy's */
void tm_shot_hit(int fx, int num);                 /* sfx.c */
int tm_own_gold(const struct item* item);          /* items.c: stolen before, it is neither split nor more with rewards */
void tm_barrel(int type, float* damage, float* radius, float* wide);   /* sfx.c StartExplosion */
float tm_enemy_hurts(int slot);                    /* times what this enemy does */
float tm_enemy_takes(int slot);                    /* times what heroes do to it */
float tm_enemy_pace(int slot);
int tm_gen_cap(const struct item* gen, int own, int cap);
int tm_gen_wait(const struct item* gen, int ticks);
float tm_gen_takes(const struct item* gen);
void tm_magic(const float* at);                    /* player.c start_magic: it lights up the room */
void tm_draw(void);                                /* main.c: the camera stands for this frame */
void tm_draw_window(void);                         /* party.c: the same in a window of Party Cameras, whose camera is set */
void tm_world(void);                               /* pb_tree.cpp: the 3D view is drawn, what lies over it isn't: Darkness, the chain and the potatoes */
void tm_event(int peer, int what, int who, int slot, float a, const float* at);   /* net_game.c */

/* what net_trials_event tells, a number goes over the network: never change one */
enum { TE_METEOR = 1,    /* host to all: at; a: seconds until it is down */
       TE_LOSES,         /* host to the hero's PC: who loses a gold */
       TE_STOLEN,        /* guest to host: slot took a gold of who */
       TE_DRY,           /* guest to host: who */
       TE_BLAST,         /* host to all: a potato at `at`, a: the part of the full health; */
       TE_TRAP,          /* guest to host: a trap hit who; host to all: slot: the hits so far */
       TE_LAST };

#ifdef __cplusplus
}
#endif
#endif
