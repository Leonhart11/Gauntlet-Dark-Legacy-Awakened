/* Co-op rules: the PC's own additions to the couch game, on the Coop Rules page (Options).
 * coop.ini beside the program, [Coop], each 0 or 1 (0: as the original game) but MultiplayerMode:
 *   Revive      a fallen hero can be brought back by a teammate who stands at the spot, each time in a level slower and with less
 *               health (coop.c s_revive), and returns at the next level
 *   SharedLoot  (on by default) gold is split evenly between the heroes in play; everything else stays with who picks it up
 *   SharedXP    (on by default) the experience for every hit, kill and boss is split evenly between the heroes still standing, with
 *               up to 50% more for a hero of a lower level; how much there is to split is Coop Scaling's (coop.c)
 *   PartyCameras  (on by default) a hero who walks out of the shared view gets a window of their own (party.h)
 *   HeroCollision (off by default since 1.1.0-beta5) heroes block and push each other, as in the original; off: they walk through each other
 *   VeteranMode (on by default) "Coop Scaling" in the menus, Veteran Mode until 1.1.0-beta4: each hero beyond the first
 *               adds 35% enemy health (not to bosses), 25% enemy damage, 25% spawn rate and most enemies at once,
 *               35% gold and 50% experience. Who joins or leaves in the middle of a level counts at once (a fallen hero still
 *               does), but enemies who are there keep their health, and the most at once stays as the level began. vetshow.c shows the numbers
 *   MultiplayerMode  Friendly Fire in the menus, the original's own option: 0 off, 1 shots stun other heroes, 2 shots hurt them; GamePrefs.multiplayer
 *               follows it (options.c pc_prefs_frame)
 * Player Markers, always on and no setting (PlayerMarkers in an older coop.ini is not read): arrows on the edge of the screen point
 * to heroes who are out of view (party.c), those with a window of Party Cameras and, also without it, those of other PCs.
 * Wide Swings, always on and no setting (WideSwings in an older coop.ini is not read): a close strong attack hits every enemy and
 * generator in front, not just one, and does 2.5 times a light hit instead of 2 (against small enemies 1, as ever). Thrown ones are
 * as they were (pmotion.c pc_swing_) */
#ifndef PORT_COOP_H
#define PORT_COOP_H
#ifdef __cplusplus
extern "C" {
#endif

typedef struct CoopSettings {
    int revive, shared_loot, shared_xp, veteran, party_cameras, hero_collision, multiplayer;
} CoopSettings;
extern CoopSettings g_coop;
#define PC_STRONG_SWING 0x80000   /* Player.act_bits: the swing was a strong attack (action.c) */
/* headless tests, -coop "TestKill=<frame>,...": at that frame strike down player 2 (Kill), put gold, a key and food by
 * player 1 and have them kill an enemy (Loot), go to level TestWave (Go), finish the level (Next) */
extern int g_coop_test_kill, g_coop_test_loot, g_coop_test_go, g_coop_test_next, g_coop_test_wave;
extern int g_coop_test_god;     /* TestGod: heroes keep full health */
extern int g_coop_test_tour;    /* TestTour, online: the heroes call at every item (net_game.c) */
extern int g_coop_test_movies;  /* TestMovies=1: -nomovies leaves the ones between the levels */
extern int g_coop_test_exit;    /* TestExit=N: N frames into each level the heroes walk out by an exit; odd: only the first of them */
extern int g_coop_test_far;     /* TestFar: the hero has finished everything */
extern int g_coop_test_find;    /* TestFind=<frame>: finds a crystal, a golden claw, a rune, a boss weakener and beats a boss */
extern int g_coop_test_boss;    /* TestBoss=N, online: from N frames into a boss level the heroes hit the boss (net_game.c) */
extern int g_coop_test_weak;    /* TestWeak: the hero brings the weakener for the boss of TestWave */
extern int g_coop_test_slow;    /* TestSlow=N, online: this PC takes N frames longer to load a level */
extern int g_coop_test_sounds;  /* TestSounds=1: every sound goes to the log */
extern int g_coop_test_item;    /* TestItem=N, online: N frames after the hero first stands somewhere they have a shield, switched on */
extern int g_coop_test_secret;  /* TestSecret=N, online: N frames into its first level the host goes to a secret level */
extern int g_coop_test_prompts; /* TestPrompts=1: the A, B, X and Y prompts on screen during play */
extern int g_coop_test_scroll;  /* TestScroll=<frame>: a message on a scroll */
extern int g_coop_test_quit;    /* TestQuit=<frame>: Quit Game */
extern int g_coop_test_class;   /* TestClass=N: player p is class p+N-1 */
extern int g_coop_test_level;   /* TestLevel=N: every hero is of that level */
extern int g_coop_test_join;    /* TestJoin: -join waits until this frame */
extern int g_coop_test_door, g_coop_test_open;   /* TestDoor, TestOpen: the host closes and opens the room at these frames */
extern int g_coop_test_combo;   /* TestCombo=N: every N frames this PC's first hero starts a team combo with the nearest other one (negative: only writes them down) */
extern int g_coop_test_watch;   /* TestWatch=N: N frames into each level this PC's first hero spectates; again whenever they can */
extern int g_coop_test_fall;    /* TestFall=N, online: every N frames an enemy appears by the host's hero and falls, each in another way */
extern int g_coop_test_party;   /* TestParty: Coop Scaling counts this many heroes */

void coop_settings_load(void);   /* settings.c: coop.ini, then -coop "Key=Value,..." */
void coop_settings_save(void);

/* coop.c, called from the game's code; every one does nothing while its rule is off */
void coop_frame(void);                             /* player.c do_players: once per frame of play */
void coop_level_start(int reload);                 /* gamemain.c init_next_level, before the heroes are placed */
void coop_player_killed(int num);                  /* player.c kill_player, before the hero is removed */
void coop_net_xp(int num, float xp);                /* net_game.c: this hero's part of what another PC's hero earned */
void coop_net_gold(int num, int gold);
int coop_shares_loot(void);
int coop_fallen_text(int num, const char** line);  /* the fallen hero's panel: 1 and the line to show */
int coop_revive_meter(int num, float* pos, float* full, float* dy, float* low);   /* party.c: 1 while a meter is over this fallen hero */
void coop_revive_drawn(void);
void coop_hurt(int num, float damage);             /* player.c damage_player: a hit on a helper sets the revive back */
int coop_hits(int num);                            /* net_game.c: a number that changes with every hit on this PC's hero */
void coop_net_hits(int num, int hits);
int coop_revived(int num);                         /* net_game.c: how often this hero was revived in this level */
void coop_net_revived(int num, int times);
int pc_place_fallen(int num, const float* at);     /* pmotion.c: a revived hero stands where they fell; 0: no floor there any more */
int coop_revive_sent(int num);                     /* net_game.c: 0, or how far this PC's fallen hero is, 1 to 255 */
int coop_split_gold(int num, int amount);          /* items.c: returns the finder's gold, gives the others theirs */
int coop_gold_shown(int num, int i, int amount);   /* net_game.c: hero i's part of what another PC's hero num found */
void coop_add_xp(int num, int xp, int close, int split);   /* combat.c, critter.c: in place of AddExp */

/* Coop Scaling; all of them change nothing while it is off or one hero plays */
float coop_enemy_health(void);                     /* enemy.c, critter.c: times the level's enemy health */
float coop_enemy_damage(void);                     /* enemy.c, critter.c, combat.c: times enemies' damage */
int coop_boss_xp(int num, float xp);               /* critter.c: 1: given */
float coop_boss_health(void);                      /* a boss's: without Coop Scaling's part */
float coop_critter_health(int index, int made);     /* critter.c: the same, as it was when this one was made; made: it is now */
float coop_rewards(void);                          /* times gold */
float coop_xp_rewards(void);                       /* vetshow.c: times experience, for the whole group */
int coop_enemy_cap(int cap);                       /* items.c: the most enemies one generator has out */
int coop_enemy_slots(int slots);                   /* camera.c, enemy.c: the most enemies in the level at once */
int coop_spawn_wait(int ticks);                    /* items.c: time to a generator's next enemy */

#ifdef __cplusplus
}
#endif
#endif
