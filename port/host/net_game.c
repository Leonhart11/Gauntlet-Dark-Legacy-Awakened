/* Online play, the game's side (see net_game.h): the match itself: who runs what, levels, the pause, who comes and goes, and the frame.
 * net_heroes.c   the heroes of every PC, what the party has reached, and damage
 * net_voice.c    sounds and the narrator
 * net_between.c  loading, movies, and the pages between the levels
 * net_trials.c   the random portal, rewards and achievements
 * net_enemies.c  enemies, golems and the like, and bosses
 * net_items.c    items, doors and switches
 * net_receive.c  the messages that come in
 * net_test.c     the headless tests
 * net_shared.h holds what they share. */
#include "net_shared.h"
#include "name_words.h"

/* ---- state ---- */
int ng_was_on;
u16 ng_target, ng_loaded;   /* the host's level and the one set up here (0 none) */
int ng_ready;              /* ng_loaded is being played */
s32 ng_target_wave = -1;
int ng_announced;          /* host: ng_target is where everybody goes next, not begun yet */
u16 ng_from;               /* guest: the level ng_target is reached from by its exit */
int ng_quest = -1;         /* the hero who brings the boss weakener to ng_target */
int ng_quit;               /* ... 1 given up from the host's menu, 2 everybody fell */
double ng_called_at;       /* ... since when */
int ng_resuming;           /* back in the level ng_target after a menu screen: ng_log is done again */
int ng_replaying;
double ng_ready_at;        /* this level began here; what happened before is made up for right after it */
double ng_safe_until;
NetProgress ng_progress;   /* what the party has reached, in the host's level */
int ng_members;            /* bits: this PC's heroes who have entered the match's game: from then on they get what it finds */
double ng_save_at;         /* they are written to their files then */
int ng_called_away;
NgBack ng_back = {-1};   /* guest: MLevel's back */
double ng_joined_at;
int ng_together;           /* bits: the heroes who were in the last level here as it was left: they come along */
u16 ng_started;            /* the level everybody loaded together (net_all_loaded) */
u32 ng_seed;
s32 ng_party_size;
int ng_applying;           /* doing what another PC said: it is not sent on as our own */
int ng_in_enemies;
int ng_awarding;
static int s_here[NET_PEERS];

Hero ng_h[NPLAYERS];

Slot ng_e[ENEMY_SLOTS];
Crit ng_c[CRITTERS];
NgBoss ng_host_boss;   /* a guest: the host's */
u32 ng_crit_clock;
int ng_crit_time_known;
u32 ng_snap_clock;
double ng_snap_at;
int ng_snap_time_known;

u8 *ng_log, *ng_pend;       /* {int size; data}... */
/* host: the level a secret level was entered from. It goes on where it was: made anew, and all of ng_log done again */
static struct { u8* log; int size, wave; u32 seed; s32 party; u16 made; } s_kept;
u16 ng_kept_made;
int ng_came_back;          /* from a secret level */
int ng_goes_on;            /* ng_target is that level */
u16 ng_made;               /* items the host added, counted */
int ng_log_size, ng_log_cap, ng_pend_size, ng_pend_cap;

/* ---- who runs what ---- */
int net_on(void) {
    int st = net_state();
    return st == NET_HOSTING || st == NET_JOINED;
}
int net_guest(void) { return net_state() == NET_JOINED; }
int net_follows(void) { return net_guest() && ng_loaded != 0; }
int net_target(void) { return ng_target_wave; }
int net_replays(void) { return ng_replaying; }
int net_first_slot(void) { return net_guest() ? net_slot() : 0; }

u8 ng_seat[NPLAYERS];          /* the PC whose friend has this slot, 0 nobody's; the host says so */
double ng_seat_idle[NPLAYERS]; /* a guest: since when nobody plays in this seat of ours */
double ng_seat_asked;

int net_owner(int num) {
    if (num <= 0 || num >= NPLAYERS || !net_on()) return 0;
    if (ng_seat[num] != 0) return net_guest() || net_connected(ng_seat[num]) ? ng_seat[num] : 0;
    return net_guest() || net_connected(num) ? num : 0;
}
int net_extra_seat(int num) { return num > 0 && num < NPLAYERS && net_on() && ng_seat[num] != 0; }

int net_remote(int num) {
    if (num < 0 || num >= NPLAYERS || !net_on()) return 0;
    return net_guest() ? net_owner(num) != net_slot() : net_owner(num) != 0 || ng_h[num].puppet;
}
/* host: another PC takes part with this hero */
int ng_others(int num) { return net_guest() ? net_connected(num) : net_owner(num) != 0; }

int net_seat(int friend_number) {
    int i, n = 0;
    MSeat m;
    if (!net_guest()) return -1;
    for (i = 1; i < NPLAYERS; i++)
        if (ng_seat[i] == net_slot() && ++n == friend_number) return i;
    if (host_seconds() - ng_seat_asked > 0.5) {
        ng_seat_asked = host_seconds();
        memset(&m, 0, sizeof m);
        m.h.kind = K_SEAT;
        m.h.slot = (u8)net_slot();
        m.want = (u8)friend_number;
        net_send(0, &m, sizeof m);
    }
    return -1;
}
int net_slot_free(int num) {
    int st = net_state();
    if (st == NET_JOINING) return 0;
    return !net_remote(num);
}
int net_no_help(void) { return net_on(); }
int ng_local(int num) { return num >= 0 && !net_remote(num); }
/* does this PC decide what hero `num` (or nobody, below 0) does to enemies and items? */
int ng_decides(int num) { return num < 0 ? !net_guest() : ng_local(num); }

void ng_head(Head* h, int kind, int slot) {
    h->kind = (u8)kind;
    h->slot = (u8)slot;
    h->seq = ng_loaded;
}
#define KEEP_MOST (8 << 20)   /* far more than a level ever needs: somebody floods us */
void ng_keep(u8** buf, int* size, int* cap, const void* data, int n) {
    if (*size > KEEP_MOST) return;
    if (*size + n + 4 > *cap) {
        *cap = (*size + n + 4) * 2;
        *buf = realloc(*buf, *cap);
    }
    memcpy(*buf + *size, &n, 4);
    memcpy(*buf + *size + 4, data, n);
    *size += n + 4;
}
/* what became of the level: for a guest who joins later, and for this PC when it comes back from a menu screen */
void ng_log_it(const void* data, int size) {
    const Head* h = (const Head*)data;
    if (h->kind > K_LOGGED && h->seq == ng_target && !ng_replaying) ng_keep(&ng_log, &ng_log_size, &ng_log_cap, data, size);
}
/* reliable, to everybody else in the game: a guest tells the host, who passes it on */
void ng_tell(const void* data, int size) {
    ng_log_it(data, size);
    net_send(net_guest() ? 0 : -1, data, size);
}
void ng_tell_but(int peer, const void* data, int size) {
    int p;
    ng_log_it(data, size);
    for (p = 1; p < NET_PEERS; p++)
        if (p != peer && net_connected(p)) net_send(p, data, size);
}
/* to the PC of hero `num`; a guest knows only the host, who passes it on (got_message) */
void ng_tell_owner(int num, const void* data, int size) { net_send(net_guest() ? 0 : net_owner(num), data, size); }

f32 ng_wrap(f32 a) {
    while (a > PI) a -= 2.0f * PI;
    while (a <= -PI) a += 2.0f * PI;
    return a;
}
f32 ng_dist2(const f32* a, const f32* b) {
    f32 x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return x * x + y * y + z * z;
}
int ng_in_level(void) {
    return ng_ready && game_mode == MG_PLAY && start_of_stage == 0 && end_of_stage == 0 && cam_wait == 0;
}

/* another PC's hero may step in: while a level is played, and as it starts, so that everybody appears at once */
int ng_may_appear(void) {
    return ng_ready && game_mode == MG_PLAY && end_of_stage == 0 && (start_of_stage != 0 || cam_wait == 0);
}

/* ---- the pause ----
 * Offline a menu stops the game. Online each PC says when its menu opens and closes, and the host says when nobody plays any more:
 * then every PC stops its game as offline (paused, no time passes); the wire, the menus, the chat and joining go on. Who can't
 * open the menu is not waited for. A PC whose menu closes goes on at once, the others a moment later, by the host's word. */
#define PAUSE_SILENT 5.0     /* a guest who has not said a word about it this long after coming has a version that can't */
static struct { MPause m; double since; } s_say[NET_PEERS];   /* the host: of each guest; m.what 0: nothing said yet */
static MPause s_said, s_word;    /* what this PC said last; the host's word */
MParty ng_heroes;          /* the host: told last; a guest: heard last (Coop Scaling) */
static int s_pause;

static int pause_mine(u8* who) {
    int i;
    *who = 0;
    if (!ng_ready || ng_loaded == 0 || game_mode != MG_PLAY) return PAUSE_OUT;
    for (i = 0; i < NPLAYERS; i++)
        if (ng_local(i) && (active_players & (1 << i)) && (players[i].state == 1 || players[i].state == 4 || players[i].state == DYING_HERO))
            *who |= 1 << i;
    if (optmenu_active != 0) return PAUSE_MENU;
    return *who ? PAUSE_PLAYS : PAUSE_OUT;
}

static void pause_message(MPause* m, int what, int who) {
    memset(m, 0, sizeof *m);
    m->h.kind = NET_K_PAUSE;
    m->h.slot = (u8)net_first_slot();
    m->h.seq = 0xFFFF;
    m->level = ng_loaded;
    m->what = (u8)what;
    m->who = (u8)who;
}

static void pause_reset(void) {
    memset(s_say, 0, sizeof s_say);
    memset(&s_said, 0, sizeof s_said);
    memset(&s_word, 0, sizeof s_word);
    memset(&ng_heroes, 0, sizeof ng_heroes);
    s_pause = 0;
}

void ng_got_pause(int peer, const MPause* m) {
    if (net_guest()) {
        s_word = *m;
    } else if (peer > 0 && peer < NET_PEERS) {
        if (s_say[peer].m.what == 0 && s_said.what != 0) net_send(peer, &s_said, sizeof s_said);
        s_say[peer].m = *m;
    }
}

/* after the menus and the messages of this frame */
static void pause_frame(void) {
    MPause m;
    u8 who;
    int i, mine = pause_mine(&who), here = ng_loaded != 0 && ng_loaded == ng_target && skip_wave == 0 && quit_level == 0, was = s_pause;
    if (net_guest()) {
        pause_message(&m, mine, who);
    } else {
        int wait = mine == PAUSE_PLAYS ? who : 0, menu = mine == PAUSE_MENU, never = !here || ng_announced || !ng_in_level();
        for (i = 1; i < NET_PEERS; i++) {
            const MPause* s = &s_say[i].m;
            if (!net_connected(i)) continue;
            if (s->what == 0) never |= host_seconds() - s_say[i].since > PAUSE_SILENT;
            else if (s->level != ng_loaded) continue;   /* not here yet */
            else if (s->what == PAUSE_PLAYS) wait |= s->who;
            else if (s->what == PAUSE_MENU) menu = 1;
        }
        pause_message(&m, never ? PAUSE_NEVER : menu && !wait ? PAUSE_ON : PAUSE_WAITS, never ? 0 : wait);
        s_word = m;
    }
    if (memcmp(&m, &s_said, sizeof m)) {
        s_said = m;
        ng_tell(&m, sizeof m);
    }
    s_pause = here && s_word.what == PAUSE_ON && s_word.level == ng_loaded && (mine == PAUSE_MENU || (mine == PAUSE_OUT && ng_in_level()));
    if (s_pause != was) host_log("online: the game %s\n", s_pause ? "pauses, everybody has the menu open" : "goes on");
}

int net_paused(void) { return s_pause && net_on() && game_mode == MG_PLAY; }

const char* net_pause_text(void) {
    static char t[64];
    int i, n = 0, one = 0;
    if (!net_on()) return NULL;
    if (net_paused()) return "The game is paused";
    if (s_word.what != PAUSE_WAITS || s_word.level != ng_loaded) return NULL;
    for (i = 0; i < NPLAYERS; i++)
        if ((s_word.who >> i & 1) && net_remote(i)) {
            n++;
            one = i;
        }
    if (n == 0) return NULL;
    if (n > 1) {
        snprintf(t, sizeof t, "Waiting for %d players to pause", n);
    } else {
        char* c;
        snprintf(t, sizeof t, "Waiting for %s to pause", ng_hero_name(one));
        for (c = t; *c; c++)
            if (*c == '_') *c = ' ';
    }
    return t;
}

/* ---- a line or two at the top of any screen: who comes and goes ---- */
#define NOTES 4
static struct { char text[80]; double until; } s_note[NOTES];

void ng_note(double seconds, const char* fmt, ...) {   /* net_note */
    va_list ap;
    memmove(&s_note[1], &s_note[0], sizeof s_note[0] * (NOTES - 1));
    va_start(ap, fmt);
    vsnprintf(s_note[0].text, sizeof s_note[0].text, fmt, ap);
    va_end(ap);
    s_note[0].until = host_seconds() + seconds;
    host_log("online: note: %s\n", s_note[0].text);
}
void net_note(double seconds, const char* fmt, ...) {
    char text[80];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    ng_note(seconds, "%s", text);
}
/* ---- the host is gone (net_game.h) ---- */
unsigned ng_gone;
static char s_gone_text[80];
unsigned net_host_gone(void) { return ng_gone; }
static void gone_note(void) {
    int i;
    for (i = 0; i < NOTES; i++) s_note[i].until = 0.0;   /* it is the only news now */
    ng_note(12.0, "%s", s_gone_text);
}
void net_host_gone_saved(int how) {
    int why = net_host_left();
    snprintf(s_gone_text, sizeof s_gone_text, "%s.%s", why == 2 ? "The host's game stopped working" : why == 3 ? "The connection to the host was lost" :
             "The host left", how > 0 ? " Your progress is saved." : how < 0 ? " Saving failed!" : "");
    gone_note();
}
void net_host_gone_over(void) {
    ng_gone = 0;
    online_end();
    if (net_state() == NET_LOST) net_stop();
    if (s_gone_text[0]) gone_note();   /* once more: a loading screen may have been in between */
    s_gone_text[0] = 0;
}

/* the Online pages say it themselves */
static int on_pages(void) { return online_from_menu() && game_mode == 0x8009; }

const char* ng_hero_name(int num) {
    static char name[NPLAYERS][16];
    if (ng_h[num].known && ng_h[num].hero.save.name[0] > ' ') {
        snprintf(name[num], sizeof name[num], "%.8s", ng_h[num].hero.save.name);
        if (name_is_bad(name[num])) snprintf(name[num], sizeof name[num], "Player %d", num + 1);
    }
    else if (online_name(num)[0] && _stricmp(online_name(num), "Player")) snprintf(name[num], sizeof name[num], "%s", online_name(num));
    else snprintf(name[num], sizeof name[num], "Player %d", num + 1);
    return name[num];
}

/* the name over a hero and in the panels; capitals, their font has no small letters. Also right after the connection is lost */
const char* net_shown_name(int num) {
    static char name[NPLAYERS][12];
    snprintf(name[num], sizeof name[num], "%.8s", (const char*)players[num].save.name);
    if ((net_remote(num) || ng_h[num].puppet) && name_is_bad(name[num])) snprintf(name[num], sizeof name[num], "PLAYER %d", num + 1);
    return name[num];
}

/* as it was sent: for comparing and passing on, not for the screen */
const char* net_hero_known(int num) {
    return num >= 0 && num < NPLAYERS && ng_h[num].known && ng_h[num].hero.save.name[0] > ' ' ? (const char*)ng_h[num].hero.save.name : NULL;
}
int net_hero_colour(int num) { return num >= 0 && num < NPLAYERS && ng_h[num].known ? ng_h[num].hero.class_id & 7 : -1; }

static int draw_line(int row, const char* text) {   /* returns the rows it takes: a long one breaks in two in a 4:3 picture */
    return pc_draw_prompt(0.55f, (start_of_stage != 0 && game_mode == MG_PLAY ? 84 : 16) + 22 * row, 20, 1, text);   /* clear of the level's name */
}

static float s_notes_low;
float net_notes_low(void) { return s_notes_low; }
static void draw_notes(void) {
    static double alone_since, before;
    double now = host_seconds(), gone = now - before;
    int i, row = 0, seen = 0;
    before = now;
    s_notes_low = 0;
    if (pc_cutscene()) {   /* they wait, and keep the time they have left */
        for (i = 0; i < NOTES; i++)
            if (now - gone < s_note[i].until) s_note[i].until += gone;
        alone_since = now;
        return;
    }
    if (on_pages()) return;
    if (net_state() == NET_JOINING) row += draw_line(row, "Connecting to the host");
    for (i = 0; i < NPLAYERS; i++) seen |= ng_h[i].puppet;
    if (!net_guest() || !ng_in_level() || seen) alone_since = now;
    if (now - alone_since > 3.0) row += draw_line(row, "Waiting for the host");
    if (ng_load_text() != NULL) row += draw_line(row, ng_load_text());
    if (net_paused() && optmenu_active == 0) row += draw_line(row, "The others have paused the game");   /* fallen, or watching */
    for (i = NOTES - 1; i >= 0; i--)
        if (now < s_note[i].until) row += draw_line(row, s_note[i].text);
    s_notes_low = row > 0 ? 16.0f + 22 * row : 0;
}

/* ---- levels ---- */
void ng_level_message(MLevel* m) {
    memset(m, 0, sizeof *m);
    ng_head(&m->h, K_LEVEL, 0);
    m->h.seq = ng_target;
    m->progress = ng_progress;
    m->wave = ng_target_wave;
    m->quest = (s8)ng_quest;
    m->seed = ng_seed;
    m->party = (u8)ng_party_size;
    m->revive = (u8)g_coop.revive;
    m->shared_loot = (u8)g_coop.shared_loot;
    m->shared_xp = (u8)g_coop.shared_xp;
    m->veteran = (u8)g_coop.veteran;
    m->hero_collision = (u8)g_coop.hero_collision;
    m->multiplayer = (u8)g_coop.multiplayer;
    m->back_wave = -1;
    if (recorded_wave >= 0 && (SECRET(ng_target_wave) || (ng_goes_on && recorded_wave == ng_target_wave))) {
        m->back_wave = recorded_wave;
        m->back_hero = (u8)secret_leader[0];
        memcpy(m->back, pc_stage_pos(), 12);
    }
}

void ng_forget_enemies(void) {
    int i;
    for (i = 0; i < ENEMY_SLOTS; i++) {
        memset(&ng_e[i], 0, sizeof ng_e[i]);
        ng_e[i].mine = -1;
    }
    ng_snap_time_known = 0;
    memset(ng_c, 0, sizeof ng_c);
    memset(&ng_host_boss, 0, sizeof ng_host_boss);
    ng_crit_time_known = 0;
}

void net_level_over(void) {
    int i;
    if (!ng_was_on) return;
    if (ng_ready)
        for (ng_together = i = 0; i < NPLAYERS; i++)   /* (the host may have gone ahead, some seconds ago) */
            if (ng_h[i].at > 0 && (ng_h[i].m.h.seq == ng_loaded || ng_watches(i, 12.0)) && ng_h[i].at > ng_h[i].page_at && host_seconds() - ng_h[i].at < 12.0) ng_together |= 1 << i;
    ng_ready = 0;
    for (i = 0; i < NPLAYERS; i++) ng_puppet_remove(i, "level over");
}

void ng_new_target(s32 wave) {
    int i, at, k;
    if (SECRET(wave) && !SECRET(ng_target_wave) && ng_target != 0 && recorded_wave == ng_target_wave) {
        free(s_kept.log);
        s_kept.log = malloc(ng_log_size + 1);
        memcpy(s_kept.log, ng_log != NULL ? ng_log : (u8*)"", ng_log_size);
        s_kept.size = ng_log_size;
        s_kept.wave = ng_target_wave;
        s_kept.seed = ng_seed;
        s_kept.party = ng_party_size;
        s_kept.made = ng_made;
    }
    ng_goes_on = SECRET(ng_target_wave) && s_kept.log != NULL && wave == s_kept.wave;
    ng_target = ng_target == 0xFFFF ? 1 : ng_target + 1;
    ng_target_wave = wave;
    ng_seed = (u32)(host_seconds() * 1000.0) & 0x7FFF;
    ng_party_size = 0;
    ng_quest = -1;
    for (i = NPLAYERS - 1; i >= 0; i--) {
        const Player* p = &players[i];
        const MHero* h = &ng_h[i].hero;
        u32 has = ng_local(i) ? ((active_players & (1 << i)) && p->state != 0 ? p->save.stuff[p->character].legend_items : 0)
                : ng_others(i) && ng_h[i].known ? h->save.stuff[h->character].legend_items : 0;
        if (has & (1 << (wave >> 8 & 15))) ng_quest = i;
    }
    if (trials_state()->rush != 0 && trials_state()->wave == wave) ng_quest = -1;   /* the boss rush uses up nobody's legendary item */
    for (i = 0; i < NPLAYERS; i++)
        ng_party_size += ng_others(i) || (ng_local(i) && (active_players & (1 << i)));
    ng_log_size = 0;
    ng_pend_size = 0;
    if (ng_goes_on) {
        ng_seed = s_kept.seed;
        ng_kept_made = s_kept.made;
        ng_party_size = s_kept.party;
        for (at = 0; at < s_kept.size; at += 4 + k) {
            Head* h = (Head*)(s_kept.log + at + 4);
            memcpy(&k, s_kept.log + at, 4);
            h->seq = ng_target;
            ng_keep(&ng_log, &ng_log_size, &ng_log_cap, h, k);
        }
    }
    if (!SECRET(wave)) {
        free(s_kept.log);
        s_kept.log = NULL;
    }
}

/* the level everybody plays next, and what has happened in it; peer -1: to all */
void ng_tell_target(int peer, const MLevel* m) {
    int at, k;
    net_send(peer, m, sizeof *m);
    for (at = 0; at < ng_log_size; at += 4 + k) {
        memcpy(&k, ng_log + at, 4);
        net_send(peer, ng_log + at + 4, k);
    }
}

/* ---- cameras and what is awake around the other PCs' heroes ---- */
static int own_heroes(void) {
    int i, n = 0;
    for (i = 0; i < NPLAYERS; i++) n += ng_local(i) && (players[i].state == 1 || players[i].state == 4);
    return n;
}
/* the camera is this PC's heroes'; only as a level starts, and until one of them walks, does it show whoever starts beside them */
int net_camera_skips(int num) {
    static double until;
    int i;
    if (!net_remote(num)) return 0;
    if (own_heroes() == 0) {
        i = pc_spectate_focus();
        return i >= 0 && i != num;
    }
    if (start_of_stage != 0) until = host_seconds() + 4.0;
    else if (until != 0.0)
        for (i = 0; i < NPLAYERS; i++)
            if (host_seconds() > until || (ng_local(i) && players[i].state == 1 && PlayerControl[i].joymag > 0.1f)) until = 0.0;
    if (until != 0.0 && ng_h[num].puppet)
        for (i = 0; i < NPLAYERS; i++)
            if (ng_local(i) && players[i].state == 1 && ng_dist2(players[i].pos, players[num].pos) < START_DIST * START_DIST) return 0;
    return 1;
}

static int stands(int i) { return net_remote(i) && ng_h[i].puppet && (players[i].state == 1 || players[i].state == 4); }

int net_near(const float* pos, float radius) {
    int i;
    f32 reach = radius + FAR_DIST;
    if (!net_on() || net_guest()) return 0;
    for (i = 0; i < NPLAYERS; i++)
        if (stands(i) && ng_dist2(pos, players[i].pos) < reach * reach) return 1;
    return 0;
}
const float* net_focus(const float* pos, const float* focus) {
    int i;
    if (!net_on() || net_guest()) return focus;
    for (i = 0; i < NPLAYERS; i++)
        if (stands(i) && ng_dist2(pos, players[i].col_pos) < ng_dist2(pos, focus)) focus = players[i].col_pos;
    return focus;
}
int net_enemy_parts(void) {
    int i, j, n = 0;
    if (!net_on()) return 0;
    for (i = 0; i < NPLAYERS; i++) {
        int alone = stands(i);
        for (j = 0; j < NPLAYERS && alone; j++)
            if (j != i && (j < i || ng_local(j)) && (players[j].state == 1 || players[j].state == 4) &&
                ng_dist2(players[i].pos, players[j].pos) < FAR_DIST * FAR_DIST)
                alone = 0;
        n += alone;
    }
    return n;
}

/* ---- the frame ---- */
void net_start(void) {
    if (g_host.netsim[0]) {
        int a = 0, b = 0, c = 0;
        sscanf(g_host.netsim, "%d,%d,%d", &a, &b, &c);
        net_simulate(a, b, c);
    }
    if (g_host.headless) net_this_pc_only();
    ng_forget_enemies();
    if (g_host.net_host) net_host(g_host.net_host);
    else if (g_host.net_join[0] && !g_coop_test_join) net_join(g_host.net_join);
}

/* somebody joined: the level and all that happened in it, and the heroes */
static void welcome(int peer) {
    MLevel m;
    int i;
    host_log("online: player %d is connected\n", peer + 1);
    if (!net_guest()) ng_trials_send(peer);   /* before the level it belongs to */
    if (ng_target != 0) {
        ng_level_message(&m);
        ng_tell_target(peer, &m);
        if (!ng_announced) ng_send_movie(peer, (u32)ng_target << 16 | MOVIE_ANY, MOVIE_OVER, 0, 0, 0);
    }
    for (i = 0; i < NPLAYERS; i++) {
        if (ng_local(i)) ng_h[i].hero_sent = 0;
        else if (net_owner(i) != peer && ng_h[i].known && net_owner(i)) net_send(peer, &ng_h[i].hero, sizeof(MHero));
    }
    if (net_guest()) return;
    if (ng_heroes.heroes > 0) net_send(peer, &ng_heroes, sizeof ng_heroes);
    ng_tell_seats();
}

void net_input(void) {
    static int last_state;
    int st, i;
    online_tick();
    chat_tick();
    if (g_host.headless && g_coop_test_join && host_frame_number() == g_coop_test_join) net_join(g_host.net_join);
    st = net_state();
    if (st != last_state) {
        host_log("online: %s%s\n", st == NET_HOSTING ? "hosting" : st == NET_JOINING ? "joining" : st == NET_JOINED ? "joined" :
                 st == NET_LOST ? "lost: " : "off", st == NET_LOST ? net_problem() : "");
        if (st == NET_JOINED) ng_joined_at = host_seconds();
        if (on_pages()) ;
        else if (st == NET_HOSTING) ng_note(8.0, "Friends can join you now");
        else if (st == NET_JOINED) ng_note(6.0, "Connected to the host");
        else if (st == NET_LOST && !(net_host_left() && (game_mode & MODE_GROUP_GAME))) ng_note(10.0, "%s", net_problem());   /* (else: net_host_gone_saved) */
        last_state = st;
    }
    if (!net_on()) {
        if (ng_was_on) {   /* back to the title menu if the host is gone (gamemain.c); else the level goes on here alone */
            if (net_host_left() && (game_mode & MODE_GROUP_GAME)) {
                ng_gone = 0x100;
                for (i = 1; i < NPLAYERS; i++)   /* (in the shop the others' heroes have a Player here too, which is no puppet) */
                    if (!ng_h[i].puppet && (i == net_slot() || ng_seat[i] == net_slot())) ng_gone |= 1u << i;
                host_log("online: the host is gone (%d), heroes %02X, mode %X\n", net_host_left(), ng_gone & 0xFF, (int)game_mode);
            }
            for (i = 0; i < NPLAYERS; i++) ng_puppet_remove(i, "connection lost");
            if (!ng_gone) ng_save_heroes();
            ng_members = 0;
            coop_settings_load();
            ng_loaded = ng_target = ng_from = 0;
            ng_announced = ng_resuming = 0;
            ng_log_size = ng_pend_size = 0;
            ng_ready = 0;
            memset(ng_h, 0, sizeof ng_h);
            memset(ng_seat, 0, sizeof ng_seat);
            memset(ng_watch, 0, sizeof ng_watch);
            pause_reset();
            ng_movie_over = 0;
            ng_was_on = 0;
        }
        if (g_host.headless) {
            ng_test_combo();
            ng_test_exit();
        }
        return;
    }
    ng_was_on = 1;
    if (!net_guest()) {
        for (i = 1; i < NET_PEERS; i++) {
            int here = net_connected(i);
            if (here != s_here[i]) {
                s_here[i] = here;
                memset(&ng_watch[i], 0, sizeof ng_watch[i]);
                if (!here) memset(&s_say[i], 0, sizeof s_say[i]);   /* (their first word may be here before this) */
                s_say[i].since = host_seconds();
                if (here) {
                    memset(&ng_h[i], 0, sizeof ng_h[i]);
                    welcome(i);
                    online_peer(i, 1);
                } else {
                    int k;
                    ng_hero_gone(i);
                    for (k = 1; k < NPLAYERS; k++)
                        if (ng_seat[k] == i) {
                            ng_hero_gone(k);
                            ng_seat[k] = 0;
                        }
                    ng_tell_seats();
                }
            }
            if (!here) net_reserve(i, i >= online_max() || ng_seat[i] != 0 || (active_players & (1 << i)) != 0 || pc_pad_port_used(i));
        }
    } else {
        ng_seats_frame();
    }
    if (optmenu_active != 0) {   /* the game goes on behind a menu: this PC's heroes stand still */
        for (i = 0; i < NPLAYERS; i++) {
            PLAYERCONTROL* c = &PlayerControl[i];
            if (ng_local(i)) {
                c->levels = c->edges = c->repedges = c->special = 0;
                c->joymag = c->firemag = 0.0f;
            }
        }
    }
    ng_receive();
    pause_frame();
    ng_puppet_controls();
    if (g_host.headless) {
        ng_test_tour();
        ng_test_boss();
        ng_test_secret();
        ng_test_item();
        ng_test_combo();
        ng_test_fall();
        ng_test_exit();
    }
}

void net_play_frame(void) {
    if (!net_on()) return;
    if (ng_ready && ng_loaded != 0 && game_wave == TowerWave) {
        ng_grow_progress();
        pc_tower_follow();
    }
    if (net_guest() && ng_target != 0 && ng_loaded == 0) ng_take_tower();
    if (net_guest() && ng_target != 0 && ng_loaded != ng_target && skip_wave == 0 && start_of_stage == 0 && end_of_stage == 0 &&
        cam_wait == 0 && ng_from == ng_loaded && ng_loaded != 0 && ((ng_quit && game_wave != TowerWave) || (host_seconds() - ng_called_at < 4.0 &&
        !SECRET(ng_target_wave) && !SECRET(game_wave)))) {
        if (!quit_level && game_wave != TowerWave && (ng_quit == 1 || (ng_quit && host_seconds() - ng_called_at >= 4.0))) {   /* 2: this PC sees it too by then */
            host_log("online: the level is given up\n");
            quit_level = 1;
        }
    } else if (net_guest() && ng_target != 0 && ng_loaded != ng_target && skip_wave == 0 && quit_level == 0 && start_of_stage == 0 &&
               end_of_stage == 0 && cam_wait == 0) {
        host_log("online: following the host to level %03X\n", (int)ng_target_wave);
        if (SECRET(ng_target_wave) && !SECRET(game_wave)) {   /* as the host does: this level goes on afterwards */
            int me = net_first_slot();
            skip_wave = (ng_target_wave & 0xFF) + 3;
            SaveStage(-1, me, players[me].pos, ng_target_wave & 0xFF);
        } else if (!SECRET(ng_target_wave) && ng_back.wave == ng_target_wave) {   /* back to the secret level's entrance, wherever
                                                                                  this PC's hero was when it was left */
            pc_stage_place(ng_back.wave, ng_back.hero, ng_back.pos);
            skip_wave = 13;
            ng_came_back = 1;
        } else {
            skip_wave = 0x10000 + ng_target_wave;
            recorded_wave = -1;
        }
        ng_called_away = 1;
    }
    ng_puppets_frame();
    ng_voices_frame();
    if (ng_save_at != 0.0 && CurWorld == 13 && !pc_in_level()) ng_save_at = 0.0;   /* pc_autosave_watch does it, once for several finds */
    if (ng_save_at != 0.0 && host_seconds() > ng_save_at && ng_in_level()) ng_save_heroes();
}

extern s32 pc_quit_desktop;   /* options.c */
void net_quit_game(void) {
    int i;
    if (net_on()) ng_save_heroes();
    if (pc_quit_desktop) host_quit();   /* says goodbye to the others and takes the match off the list (online_exit) */
    ng_members = 0;
    if (net_guest()) net_stop();
    for (i = 1; i < NET_PEERS && net_on(); i++)
        if (net_connected(i)) net_kick(i);
    online_end();
}

static const char* const s_places[14] = {"", "Castle", "Mountain", "Desert", "Forest", "Temple", "Underworld", "Town",
                                         "Battlefield", "Ice", "Dream", "Sky", "Secret", "Tower"};
int net_place(char* out, int size) {
    int w = game_wave >> 8;
    if (game_mode == MG_PLAYER_SELECT || (ng_target == 0 && game_mode != 0x8009)) snprintf(out, size, "Choosing");
    else if (ng_target == 0 || game_mode == 0x8009) snprintf(out, size, "Lobby");
    else snprintf(out, size, "%s", w > 0 && w < 14 ? s_places[w] : "Playing");
    return ng_target != 0;
}

void net_draw_select(const int* xpos) {
    int i;
    if (!net_on()) return;
    for (i = 0; i < NPLAYERS; i++) {
        int x = -(xpos[i] + 64);
        if (!net_remote(i)) continue;
        if (!online_here(i)) continue;
        DrawGlowText(0.6f, x, 0x90, (char*)ng_hero_name(i));
        DrawGlowText(0.45f, x, 0xA8, (char*)ng_whereabouts(i));
    }
}

/* what a player does whose hero is not in this PC's level */
static const char* away_text(int num) {
    const Hero* h = &ng_h[num];
    double now = host_seconds();
    if (h->at > 0 && now - h->at < HERO_LOST && !(h->page_at > h->at)) {
        if (h->m.state == WATCHING) return "Watching";
        if (h->m.state == FALLEN || h->m.state == DYING_HERO) return "Fallen";
        return h->m.h.seq == ng_loaded ? "Joining" : "On the Way";
    }
    if (h->page_at > 0 && now - h->page_at < HERO_LOST) {
        int page = h->page.page;
        if (h->page.place == PLACE_SELECT) return "Choosing a Hero";
        if ((page >= 1 && page < 5) || page == 0x14 || page == 0x15) return "Results";
        if (page >= 5 && page < 9) return "In the Shop";
        if (page >= 9 && page < 13) return "Inventory";
    }
    return h->known || h->page_at > 0 ? "Loading" : "Choosing a Hero";
}

void pc_away_panel(int num, int color, const char* name, const char* what);   /* player.c */
extern s32 full_screen_inventory_up;   /* message.c */
void net_draw_away(void) {
    static const char* said[NPLAYERS];
    int i;
    for (i = 0; i < NPLAYERS; i++) {
        const char* what = NULL;
        char big[16];
        int k;
        if (net_on() && net_remote(i) && online_here(i) && !ng_h[i].puppet && players[i].state == 0) what = away_text(i);
        if (what != said[i]) {
            said[i] = what;
            host_log("online: panel %d: %s\n", i + 1, what != NULL ? what : "-");
        }
        if (what == NULL || full_screen_inventory_up) continue;
        snprintf(big, sizeof big, "%s", ng_hero_name(i));
        for (k = 0; big[k]; k++) big[k] = (char)toupper((unsigned char)big[k]);   /* the panels' font has no small letters */
        pc_away_panel(i, net_hero_colour(i), big, what);
    }
    badges_panels();
}

void net_frame_end(void) {
    draw_notes();
    pc_scroll_draw(net_on() && ng_in_level(), pc_cutscene() || optmenu_active != 0);
    chat_draw();
    vetshow_frame();
    ng_trials_step();
    ng_rewards_step_net();
    ng_achieve_step_net();
    trials_frame();
    achieve_frame();
    ng_tell_xp();
    if (!net_on()) return;
    ng_test_log();
    ng_send_moves();
    ng_send_pages();
    if (!net_guest()) {
        if (ng_ready) ng_tell_fresh();
        ng_send_enemies();
        ng_send_critters();
        ng_send_anims();
        ng_send_boss();
    }
}
