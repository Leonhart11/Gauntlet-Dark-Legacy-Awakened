/* Online play, the game's side: what the net_*.c files share. Only they include it; everybody else uses net_game.h.
 * ng_: belongs to them together. What only one of them needs is static there. */
#ifndef PORT_NET_SHARED_H
#define PORT_NET_SHARED_H
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/action.h"
#include "code/game/mathfunc.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/world.h"
#include "code/game/player.h"
#include "code/game/enemy.h"
#include "code/game/combat.h"
#include "code/game/critter.h"
#include "code/game/items.h"
#include "code/game/sfx.h"
#include "code/game/options.h"
#include "code/game/atree.h"
#include "code/game/psfx.h"
#include "code/game/tower.h"
#include "code/game/sounds.h"
#include "code/game/audio.h"
extern u16 AudioSFX(s32 idx, f32* pos, s32 svol, s32 pri);
#include "code/game/bosscam.h"
#include "code/game/boss.h"
#include "code/game/auxscreen.h"
#include "code/game/recorder.h"
#include "code/game/shop.h"
extern s32 item_model2;
#include "code/game/camera.h"
#include "code/game/glue.h"
#include "game/gamemode.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_window.h"
#include "code/mb/mb_objects.h"
#include "code/mb/pb_tree.h"
#include "coop.h"
#include "party.h"
#include "net.h"
#include "net_game.h"
#include "lava.h"
#include "spectate.h"
#include "online.h"
#include "badges.h"
#include "vetshow.h"
#include "trials.h"
#include "trialmods.h"
#include "rewards.h"
#include "achieve.h"
#include "prestige.h"
#include "chat.h"
#include "host.h"
#include "code/game/btext.h"
#include <stdlib.h>
#include <stdarg.h>

void pc_scroll_draw(int playing, int covered);   /* message.c */
void TriggerCameraActivate(u8* wobj, f32* pos, f32* pyr, s32 delay, s32 wait, s32 hold);   /* bosscam.c */
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);

extern s32 pc_mouse_aimed[MAX_PLAYERS];      /* controls.c */
extern f32 pc_mouse_world_yaw[MAX_PLAYERS];
int controls_pad_hero(int pad);

#define NPLAYERS 8
#define PI 3.14159265f
#define FALLEN 0xB
#define DYING_HERO 8
#define WATCHING 0x20       /* MMove.state of a player who spectates; its seq is 0, no level, so that versions before beta7 see a hero who is not here */
#define HERO_LOST 1.5       /* seconds without a word about a hero: they leave the level here */
#define SNAP_DIST 12.0f     /* a hero or enemy this far from where it should be jumps there */
#define START_DIST 20.0f    /* as a level starts, the camera shows the others this close too */
#define FAR_DIST 50.0f      /* heroes of another PC this far away have enemies of their own */
#define SNAPSHOT_TIME 0.05  /* the host's enemies are sent this often */
#define KILL_TIME 1.5       /* a guest's kill the host does not know of after this long did not happen */
#define GONE_TIME 0.25      /* a guest's enemy that the host has no more waits this long for word of how it went */
#define GONE_NEAR 40.0f     /* without any, one this close to a hero here fell: the host only takes away what nobody is near */
/* a hero's fighting buttons; the item bar (sent as it looks, MMoveBar) and the menus stay with their owner */
#define ACTION_BITS 0x3FEFF

/* ---- messages ---- */
enum { Q_HERO = 1, Q_ENEMIES, Q_CRITTERS, Q_ANIMS, Q_BOSS, Q_PAGE };
enum {
    K_LEVEL = 1, K_HERO, K_STATS, K_HURT, K_HEAL, K_XP, K_COINS, K_LEFT,
    K_NAME = NET_K_NAME, K_LOBBY = NET_K_LOBBY, K_SAY = NET_K_SAY, K_READY = NET_K_READY, K_GAIN, K_SEAT, K_MOVIE, K_LOAD, K_SOUND,
    K_BOUND,   /* from here on they belong to the level they were sent in */
    K_HIT, K_CHIT, K_SHOT,
    K_LOGGED,  /* ... and from here on somebody who joins later needs them too */
    K_OPEN, K_DOOR, K_GOLD, K_GRAB, K_DAMAGE, K_TRIGGER, K_GONE, K_WAKE, K_NEW, K_BAG, K_THROWN,
    K_LAVA,    /* not kept for somebody who joins later: it lands before they are there. New kinds go last, the numbers stay */
    K_FELL     /* likewise; since beta7, an older version takes no notice */
};
#pragma pack(push, 1)
typedef NetHead Head;
/* from: the level this one is left from, when everybody goes there together (0: come at once); quit: 1 given up from the menu, 2 everybody fell */
typedef struct { Head h; u16 from; u8 quit; s8 quest; s32 wave; u32 seed; u8 party, revive, shared_loot, shared_xp, veteran, hero_collision, multiplayer; NetProgress progress;
    s32 back_wave; u8 back_hero; f32 back[3]; } MLevel;   /* a secret level: where it was entered from; and on the way back */
typedef struct {
    f32 health;
    s32 exp, gold, keys, potions, level, potion_type[9], npowerups;
    PlayerPowerup powerup[11];
    u8 powerup_state[11];        /* 2: switched on, so the others see and feel it */
} Stats;
typedef struct { Head h; Stats s; } MStats;
typedef struct { Head h; s16 character, class_id; u8 sumner; u16 shards, runes; Stats s; PlayerSave save; } MHero;
typedef struct { Head h; f32 amount; s32 sound, type; f32 dir[3]; u8 has_dir; } MHurt;
typedef struct { Head h; f32 amount; } MAmount;
typedef struct { Head h; s32 sound; u8 vol, pri; } MSound;
typedef struct { Head h; u8 gain; u16 index; } MGain;
/* a line of the narrator's. who: the hero it is about, -1 nobody; h.slot belongs to the PC that says it. level: ng_loaded there */
typedef struct { Head h; u16 level; u8 what; s8 who; s16 value; u8 character, color; } MVoice;
/* level: ng_loaded there. A guest: what its players do, who: its heroes in play (bits). The host: whether the game pauses,
 * who: the heroes it still waits for */
enum { PAUSE_OUT = 1, PAUSE_PLAYS, PAUSE_MENU };          /* a guest; out: nobody who could open the menu (loading, fallen, watching...) */
enum { PAUSE_NEVER = 1, PAUSE_WAITS, PAUSE_ON };          /* the host; never: not now, or somebody's version doesn't know it */
typedef struct { Head h; u16 level; u8 what, who; } MPause;
typedef struct { Head h; u16 level; u8 heroes; } MParty;
/* a guest: the modifiers its version knows; the host: the random portal and the trial that goes on (trials.h) */
typedef struct { Head h; u8 open, count; s16 wave; u32 mods, seed; u16 pay, done, total; s8 it, slot[3]; u8 rush, gate; f32 at[3]; s8 thief; u8 tier, heroes, late; u16 left, caught;
    u32 all[2], forced[2]; u8 dry, broken; s16 super[SUPER_GENS]; TrialPotato pot[POTATOES]; } MTrials;   /* all: every modifier, or a guest's known ones (mods: empty, so that an older host keeps its portals shut) */
typedef struct { Head h; u8 what; s8 who; s16 slot; f32 a, at[3]; } MTrialEvent;   /* trialmods.h TE_ */
#define HURT_XP 0x5EA16
typedef struct { Head h; u16 steps[REWARDS_SENT]; u32 endless; u8 potions; } MRewards;
typedef struct { Head h; u8 bits, stars[PRESTIGE_BYTES]; } MAchieve;
#define HURT_SHARED 0x5EA15    /* MHurt.sound: a part of another hero's, with Shared Damage */
typedef struct { Head h; f32 from[3], to[3], flight; } MLava;
/* a guest: how many slots it needs for friends beside it, and which it gives back (bits); the host: who has which slot */
typedef struct { Head h; u8 want, back, owner[8]; } MSeat;
/* a guest says what it shows (a: its heroes, b: those who want to skip; bits); the host how it goes (a of b want to skip) */
enum { MOVIE_SHOWN = 1, MOVIE_GOES, MOVIE_OVER };
typedef struct { Head h; u32 id; u8 what, a, b, done; } MMovie;
/* a guest: it loads level `target`, or has; the host: whose heroes (bits) are not there yet, or everybody is: go */
enum { LOAD_ON = 1, LOAD_DONE, LOAD_WAIT, LOAD_GO };
typedef struct { Head h; u16 target; u8 what, slots; } MLoad;
typedef struct { Head h; s16 enemy; u8 gen; f32 amount; s32 type; f32 dir[3]; u8 has_dir; } MHit;
typedef struct { Head h; s16 enemy; u8 gen, shot; f32 to[3], from[3]; } MShot;
typedef struct { Head h; s16 enemy; u8 gen, how, ai; s32 type; } MFell;
#define EDGES 4
typedef struct {
    Head h;
    u32 clock;
    u8 state, mouse, nedges;
    s16 action;
    f32 health, power, pos[3], yaw;
    u32 levels, edges[EDGES];
    f32 joyang, joymag, fireang, firemag, camyaw, mouseyaw;
} MMove;
/* combo: combo_word; revive: coop_revive_sent, since 1.0.0; hits: coop_hits, revived: coop_revived of everybody, both since 1.1.0-beta4 */
typedef struct { MMove m; u8 bar, combo, revive, hits, revived[8]; } MMoveBar;
#define MOVE_BAR_OLD offsetof(MMoveBar, revive)
#define MOVE_BAR_1_0 offsetof(MMoveBar, hits)
typedef struct { Head h; u32 clock; u8 used[16]; u8 n; } MEnemies;
typedef struct { u8 slot, gen, type, level, state, action, ai, alpha; u16 yaw, health; f32 pos[3]; } EnemyInfo;
typedef struct { Head h; u8 critter, part, gen, audio, has_dir; s16 hitnode; f32 amount; u32 type; f32 dir[3]; } MCHit;
typedef struct { Head h; u32 clock; u8 n; } MCritters;
typedef struct { u8 slot, gen, etype, state; s16 move, yaw; f32 health, pos[3]; } CritterInfo;
#define PARTS 8
#define NODES 16
typedef struct { u8 state; s8 target, grabs; s16 move; f32 health; u8 node[NODES]; } BossPart;   /* node: how broken, 255 all */
typedef struct { Head h; u32 clock; u8 active, dead, quest, nparts; s16 freeze, blind, yaw; f32 fireball, pos[3]; BossPart part[PARTS]; } MBoss;
/* a hero on the results screen, in the shop or on the hero screen; `before`: as the level began */
typedef struct {
    Head h;
    u8 place, stage;   /* stage: pc_shop_stage; 0 from 1.1.0-beta5 and older, where this byte was empty */
    s16 page, character, class_id;
    s32 level, exp, gold, keys, potions, gold_before;
    f32 health, shown[4];
    PlayerSaveAttributes atts, atts_before;
    PlayerCharStats stats, stats_before;
} MPage;
_Static_assert(offsetof(MPage, page) == offsetof(MPage, place) + 2, "stage takes the place of padding");
typedef struct { Head h; u16 n; } MAnims;
typedef struct { u16 index; u8 back; f32 frame; } AnimInfo;
#pragma pack(pop)

/* ---- items ---- */
#pragma pack(push, 1)
typedef struct { Head h; u16 id; s16 index, value; f32 amount; s32 type; f32 pos[3]; } MItem;   /* what the kind needs */
typedef struct { Head h; u16 id; f32 vel[3]; } MThrown;
typedef struct { Head h; u16 id; s16 info; s16 active, nograb; s8 minoff, opener; s32 value, properties; f32 duration, mat[16]; } MNew;
typedef struct { Head h; u16 id; s8 daction, state; u8 flag, camera; } MTrigger;
#pragma pack(pop)

#define CRITTERS 16
int pc_pad_port_used(int port);   /* pad.c: a device plays here */
void pc_tower_follow(void);   /* tower.c */
s32 pc_in_level(void);
void controls_net_slot(int num, int on);   /* controls.c */
#define COMBO_HELD 0x50
#define SECRET(wave) ((wave) >> 8 == 12)
#define MOVIE_ANY 0xFFFF       /* over: whichever movie leads to this level */
#define BOSS 255                 /* MCHit.critter */
void pc_item_thrown(struct item* item, f32* vel);       /* boss.c */
extern f32 BossActivateTime;   /* critter.c */

typedef struct { s32 wave; int hero; f32 pos[3]; } NgBack;
typedef struct {
    int known;                   /* the hero's data arrived */
    MHero hero;
    int puppet;                  /* stands in this PC's level */
    MMove m;
    u8 bar;                      /* what stands in their item bar (player.c pc_item_bar); 0 from an older version */
    u8 combo;                    /* whom they take, or are taken by (combo_word) */
    u8 revive;                   /* how far they are brought back (coop_revive_sent); 0 from an older version */
    double at;                   /* when m came, 0 never */
    MPage page;
    double page_at;              /* when page came, 0 never */
    f32 vel[3];
    u8 edges_seen;
    int edges_known;
    /* this PC's own hero */
    u8 nedges;
    u32 edges[EDGES];
    Stats sent;
    double stats_at;
    int stats_new;               /* what they carry came while they could not take it (at the exit, falling) */
    int greeted;                 /* the others were told that they are here */
    int hero_sent;               /* 0: the others need the whole hero again */
    u32 sent_progress;
    s32 sent_character, sent_class;
    double awaited;              /* they start the level with us: they stand here until then, though no word of them has come */
    s32 told_exp, told_character; /* the level Sumner knows of (tower.c), kept while they are away */
} Hero;
typedef struct {
    u8 gen, level;               /* host: which enemy in this slot, counted up */
    u8 have, killed_gen;
    int mine;                    /* guest: the generation standing in the slot, -1 none of the host's */
    EnemyInfo i;
    double at, hit_at, killed_at, gone_at;
    f32 vel[3];
} Slot;
typedef struct {
    u8 gen;                      /* host: which critter in this slot, counted up */
    u8 have, seen, mine, killed_gen;
    Critter* c;                  /* guest: the one that stands for it here */
    CritterInfo i;
    double at, hit_at, killed_at;
    f32 vel[3];
} Crit;
typedef struct { int have; MBoss m; double at, quest_at, grab_at; f32 vel[3]; } NgBoss;
enum { PLACE_SHOP = 1, PLACE_SELECT };
typedef struct { u32 id; u8 heroes, votes, done; } NgWatch;

/* ---- the state they share ---- */
extern int ng_was_on;
extern u16 ng_target, ng_loaded;
extern int ng_ready;
extern s32 ng_target_wave;
extern int ng_announced;
extern u16 ng_from;
extern int ng_quest;
extern int ng_quit;
extern double ng_called_at;
extern int ng_resuming;
extern int ng_replaying;
extern double ng_ready_at;
extern double ng_safe_until;
extern NetProgress ng_progress;
extern int ng_members;
extern double ng_save_at;
extern int ng_called_away;
extern NgBack ng_back;
extern double ng_joined_at;
extern int ng_together;
extern u16 ng_started;
extern u32 ng_seed;
extern s32 ng_party_size;
extern int ng_applying;
extern int ng_in_enemies;
extern int ng_awarding;
extern Hero ng_h[NPLAYERS];
extern Slot ng_e[ENEMY_SLOTS];
extern Crit ng_c[CRITTERS];
extern NgBoss ng_host_boss;
extern u32 ng_crit_clock;
extern int ng_crit_time_known;
extern u32 ng_snap_clock;
extern double ng_snap_at;
extern int ng_snap_time_known;
extern u8 *ng_log, *ng_pend;
extern u16 ng_kept_made;
extern int ng_came_back;
extern int ng_goes_on;
extern u16 ng_made;
extern int ng_log_size, ng_log_cap, ng_pend_size, ng_pend_cap;
extern u8 ng_seat[NPLAYERS];
extern double ng_seat_idle[NPLAYERS];
extern double ng_seat_asked;
extern MParty ng_heroes;
extern unsigned ng_gone;
extern NetProgress ng_began;
extern NgWatch ng_watch[NET_PEERS];
extern u32 ng_movie_over;
extern TrialMods ng_trials_known[NET_PEERS];
extern signed char ng_rewards_of[NPLAYERS];
extern int ng_first_made;

/* net_game.c */
int ng_others(int num);
int ng_local(int num);
int ng_decides(int num);
void ng_head(Head* h, int kind, int slot);
void ng_keep(u8** buf, int* size, int* cap, const void* data, int n);
void ng_log_it(const void* data, int size);
void ng_tell(const void* data, int size);
void ng_tell_but(int peer, const void* data, int size);
void ng_tell_owner(int num, const void* data, int size);
f32 ng_wrap(f32 a);
f32 ng_dist2(const f32* a, const f32* b);
int ng_in_level(void);
int ng_may_appear(void);
void ng_got_pause(int peer, const MPause* m);
void ng_note(double seconds, const char* fmt, ...);
const char* ng_hero_name(int num);
void ng_level_message(MLevel* m);
void ng_forget_enemies(void);
void ng_new_target(s32 wave);
void ng_tell_target(int peer, const MLevel* m);

/* net_heroes.c */
void ng_put_stats(Player* p, const Stats* s);
void ng_collect_progress(void);
int ng_take_tower(void);
void ng_grow_progress(void);
void ng_gain(int kind, int index);
void ng_save_heroes(void);
int ng_looks_old(int num);
void ng_puppet_remove(int num, const char* why);
void ng_place(Player* p, const f32* pos, f32 yaw);
void ng_puppets_start(void);
void ng_puppets_frame(void);
void ng_send_moves(void);
int ng_watches(int num, double within);
void ng_got_move(const MMove* m, int bar, int combo, int revive);
void ng_puppet_controls(void);
void ng_tell_xp(void);

/* net_voice.c */
void ng_got_voice(const MVoice* m);
void ng_voices_frame(void);

/* net_between.c */
void ng_got_load(int peer, const MLoad* m);
int ng_loads_too(int num);
const char* ng_load_text(void);
int ng_portal_waits(void);
void ng_send_pages(void);
void ng_got_page(const MPage* m);
const char* ng_whereabouts(int num);
void ng_send_movie(int peer, u32 id, int what, int a, int b, int done);
void ng_got_movie(int peer, const MMovie* m);

/* net_trials.c */
void ng_trials_send(int peer);
void ng_got_trials(int peer, const MTrials* m);
void ng_rewards_step_net(void);
void ng_achieve_step_net(void);
void ng_trials_step(void);

/* net_enemies.c */
void ng_got_fell(const MFell* m);
void ng_send_enemies(void);
void ng_got_enemies(const MEnemies* m, int size);
int ng_critter_counts(const Critter* c);
void ng_hit_critter(const MCHit* m);
void ng_send_critters(void);
void ng_got_critters(const MCritters* m, int size);
Critter* ng_boss(void);
void ng_send_boss(void);
void ng_got_boss(const void* data, int size);
void ng_send_anims(void);
void ng_got_anims(const MAnims* m, int size);

/* net_items.c */
struct item* ng_find_item(u16 id);
void ng_tell_fresh(void);
void ng_apply_item(const Head* h, int size);

/* net_receive.c */
void ng_tell_seats(void);
void ng_hero_gone(int i);
void ng_seats_frame(void);
void ng_receive(void);

/* net_test.c */
void ng_test_own(const char* when);
void ng_test_log(void);
void ng_test_exit(void);
void ng_test_boss(void);
void ng_test_secret(void);
void ng_test_fall(void);
void ng_test_combo(void);
void ng_test_item(void);
void ng_test_tour(void);

#endif
