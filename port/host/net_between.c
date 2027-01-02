/* Online play, the game's side: loading, movies, and the pages between the levels (see net_game.c). */
#include "net_shared.h"

/* ---- loading: everybody who comes along to a level starts it together. A PC shows the loading picture until the host
 * knows that all have loaded; whoever is slow, silent or gone holds nobody up for ever, and comes in later ---- */
#define LOAD_SILENT 15.0     /* seconds the host waits for a PC that has not said a word about the level */
#define LOAD_SLOW 60.0       /* ... and for one that is still loading; counted from when the host has loaded it */
static struct { u16 target; int began, done, gone; double at, sent, said; u8 slots; } s_load;
static struct { u16 target; u8 along, done; } s_loads[NET_PEERS];   /* host: the other PCs */

static void send_load(int peer, int what, u16 target, int slots) {
    MLoad m;
    ng_head(&m.h, K_LOAD, net_guest() ? net_slot() : 0);
    m.target = target;
    m.what = (u8)what;
    m.slots = (u8)slots;
    net_send(peer, &m, sizeof m);
}
/* host, as a level is left: the PCs whose heroes are in it come along */
static void load_expect(void) {
    int p, i;
    for (p = 1; p < NET_PEERS; p++) {
        s_loads[p].along = 0;
        for (i = 1; i < NPLAYERS && net_connected(p); i++)
            if (net_owner(i) == p && ng_h[i].at > 0 && host_seconds() - ng_h[i].at < HERO_LOST && (ng_h[i].m.h.seq == ng_loaded || ng_watches(i, HERO_LOST))) s_loads[p].along = 1;
    }
}
void ng_got_load(int peer, const MLoad* m) {
    if (net_guest()) {
        if (m->target != ng_target) return;
        if (m->what == LOAD_GO) s_load.gone = m->target;
        s_load.slots = m->slots;
        return;
    }
    if (peer <= 0 || peer >= NET_PEERS || (m->what != LOAD_ON && m->what != LOAD_DONE)) return;
    s_loads[peer].target = m->target;
    s_loads[peer].done = m->what == LOAD_DONE;
    if (m->what == LOAD_DONE && m->target == ng_target && (s_load.gone == ng_target || (!ng_announced && ng_loaded == ng_target)))
        send_load(peer, LOAD_GO, m->target, 0);   /* the others are in it already */
}

int net_all_loaded(int done) {
    static int slow;
    double now = host_seconds();
    int i, p, slots = 0;
    slow = done ? slow + 1 : 0;   /* headless test */
    if (slow <= g_coop_test_slow) done = 0;
    if (!net_on() || ng_target == 0 || game_wave != ng_target_wave || (!net_guest() && !ng_announced)) {
        s_load.began = 0;
        return done;
    }
    if (!s_load.began || s_load.target != ng_target) {
        int gone = s_load.gone;
        memset(&s_load, 0, sizeof s_load);
        s_load.gone = gone;
        s_load.began = 1;
        s_load.target = ng_target;
        if (net_guest()) send_load(0, LOAD_ON, ng_target, 0);
    }
    if (done && !s_load.done) {
        s_load.done = 1;
        s_load.at = now;
        host_log("online: level %03X is loaded here\n", (int)game_wave);
        if (net_guest()) send_load(0, LOAD_DONE, ng_target, 0);
    }
    if (net_guest()) {
        if (!done) return 0;
        if (s_load.gone != ng_target && !(ng_h[0].at > 0 && ng_h[0].m.h.seq == ng_target) && now - s_load.at < LOAD_SLOW + 5.0) return 0;
    } else {
        for (p = 1; p < NET_PEERS; p++) {
            int said = s_loads[p].target == ng_target;
            if (!net_connected(p) || (said ? s_loads[p].done : !s_loads[p].along)) continue;
            if (done && now - s_load.at > (said ? LOAD_SLOW : LOAD_SILENT)) continue;
            for (i = 1; i < NPLAYERS; i++)
                if (net_owner(i) == p) slots |= 1 << i;
        }
        s_load.slots = (u8)(slots | (done ? 0 : 1));
        if (!done || slots) {
            if (now - s_load.sent > 0.5) {
                s_load.sent = now;
                send_load(-1, LOAD_WAIT, ng_target, s_load.slots);
            }
            return 0;
        }
        s_load.gone = ng_target;
        send_load(-1, LOAD_GO, ng_target, 0);
    }
    host_log("online: level %03X starts for everybody, %.1f s after it was loaded here\n", (int)game_wave, now - s_load.at);
    s_load.began = 0;
    ng_started = ng_target;
    return 1;
}
/* host: this hero's PC has loaded the level too; a guest only knows that the host waited */
int ng_loads_too(int num) {
    int p = net_owner(num);
    return net_guest() || (p > 0 && s_loads[p].done && s_loads[p].target == ng_loaded);
}

const char* ng_load_text(void) {
    static char text[80];
    int i, n = 0, len;
    if (!s_load.began || !s_load.done || !net_on() || host_seconds() - s_load.at < 0.7) return NULL;
    len = snprintf(text, sizeof text, "Waiting for ");
    for (i = 0; i < NPLAYERS; i++)
        if ((s_load.slots & (1 << i)) && net_remote(i)) {
            if (n++ == 3) {
                snprintf(text + len, sizeof text - len, " and others");
                break;
            }
            len += snprintf(text + len, sizeof text - len, "%s%s", n > 1 ? ", " : "", ng_hero_name(i));
        }
    if (n == 0) snprintf(text + len, sizeof text - len, "the others");
    return text;
}

/* host, in the tower: a PC that plays along but has no hero here yet: at the results, in the shop, choosing a hero, loading */
static int is_elsewhere(int peer) {
    double heard = 0.0;
    int i;
    if (!net_connected(peer)) return 0;
    for (i = 1; i < NPLAYERS; i++) {
        const Hero* h = &ng_h[i];
        if (net_owner(i) != peer) continue;
        if (h->puppet) return 0;
        if (h->at > heard) heard = h->at;
        if (h->page_at > heard) heard = h->page_at;
        if ((ng_together >> i & 1) && ng_ready_at > heard) heard = ng_ready_at;   /* they come along from the last level */
    }
    /* loading, a PC says nothing for a while; for longer it has no hero any more, and sits in the title menu */
    return heard > 0.0 && host_seconds() - heard < LOAD_SLOW;
}
/* the tower's portals take nobody until every PC of the match is in the tower: then the game's own rule sees all the heroes */
int ng_portal_waits(void) {
    static int told;
    int p, missing = 0;
    if (game_wave != TowerWave || end_of_stage != 0) return 0;
    if (net_guest()) return ng_loaded == 0;   /* here before the host has begun; later the host decides */
    for (p = 1; p < NET_PEERS; p++) missing |= is_elsewhere(p) << p;
    if (missing != told) host_log("online: the portal waits for players %02X\n", missing);
    told = missing;
    return missing != 0;
}

/* host: the level is over, the others end it too and come along to `wave` */
static void announce(s32 wave, int quit) {
    MLevel m;
    if (!net_on() || net_guest() || ng_loaded == 0 || ng_announced) return;
    load_expect();
    ng_new_target(wave);
    ng_announced = 1;
    ng_quit = quit;
    ng_collect_progress();
    if (quit && game_wave != TowerWave) ng_progress = ng_began;
    ng_level_message(&m);
    m.from = ng_loaded;
    m.quit = (u8)quit;
    if (!quit && trials_rush()) {   /* a version without the boss rush would take the boss as beaten in the story: for it the fight is given up */
        int p;
        for (p = 1; p < NET_PEERS; p++) {
            if (!net_connected(p)) continue;
            m.quit = (ng_trials_known[p] >> 61 & 3) == 0;   /* trials_known: 61, or 62 in the version before */
            ng_tell_target(p, &m);
        }
    } else {
        ng_tell_target(-1, &m);
    }
    host_log("online: everybody goes to level %03X, number %d%s\n", (int)wave, ng_target, quit ? " (level given up)" : "");
}

/* the way gamemain.c goes on after the exit to `dest` */
void net_leaving(int dest) {
    s32 wave = TowerWave;
    if (!net_on() || net_guest() || ng_announced) return;
    if (game_wave == TowerWave || (skip_wave != 0 && skip_wave != 12)) wave = dest;
    else if (BossType == E_GARM || BossType == E_SKORNE2) wave = TowerWave;
    else if (CurWorld == 12 || ((CurWorld == 5 || CurWorld == 6) && CurLevel == 0)) wave = game_wave + 1;
    announce(wave, 0);
}
void net_rush_on(int wave) { announce(wave, 0); }
void net_quit_level(void) { announce(TowerWave, 1); }
void net_level_ends(void) { announce(TowerWave, game_wave != TowerWave ? 2 : 0); }   /* nobody is left standing: no exit was taken */

int net_guest_wave(int wave) {   /* gamemain.c next_world: a guest goes where the host is by now */
    return net_guest() && ng_target != 0 ? ng_target_wave : wave;
}

/* a screen of its own (hero select, the shop) opens from the tower's menu: the level stays the same for the others */
void net_menu_screen(void) {
    if (!ng_was_on) return;
    host_log("online: this PC leaves the tower for a menu\n");
    net_level_over();
}

/* ---- between the levels: every PC has its own results screen and shop. The heroes who were in the level with this PC's
 * have a column there too, which follows what their owner's shows ---- */
#define PAGE_TIME 0.25
#define PAGE_LOST 3.0        /* seconds without a word: they are past it */

const char* net_hero_name(int num) { return ng_hero_name(num); }

s32 pc_shop_stage(s32 player);   /* shop.c */

void ng_send_pages(void) {
    static double next;
    static int told[NPLAYERS];
    double now = host_seconds();
    int i;
    if (game_mode != MG_SHOP && game_mode != MG_PLAYER_SELECT) return;
    if (game_mode == MG_SHOP) {   /* the next stage of the counting: said at once */
        for (i = 0; i < NPLAYERS; i++) {
            int at = ng_local(i) ? players[i].shop_x << 8 | pc_shop_stage(i) : 0;
            if (at != told[i]) next = 0.0;
            told[i] = at;
        }
    }
    if (now < next) return;
    next = now + PAGE_TIME;
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        MPage m;
        if (!ng_local(i) || !(active_players & (1 << i))) continue;
        memset(&m, 0, sizeof m);
        ng_head(&m.h, Q_PAGE, i);
        m.place = game_mode == MG_SHOP ? PLACE_SHOP : PLACE_SELECT;
        if (game_mode == MG_SHOP) {
            const PlayerSave *s = &p->save, *b = &p->save_backup;
            int c = p->character;
            if (p->state != 1 && p->state != 5) continue;
            m.page = shop_did_setup ? (s16)p->shop_x : 0;
            m.stage = (u8)pc_shop_stage(i);
            m.character = (s16)c;
            m.class_id = (s16)p->class_id;
            m.level = p->level;
            m.exp = p->exp;
            m.gold = p->gold;
            m.keys = p->keys;
            m.potions = p->numpotions > 9 ? 9 : p->numpotions;
            m.health = p->health;
            m.gold_before = b->stuff[c].gold;
            m.atts = s->atts[c];
            m.atts_before = b->atts[c];
            m.stats = s->stats[c];
            m.stats_before = b->stats[c];
            m.shown[0] = p->shop_dfight;
            m.shown[1] = p->shop_darmor;
            m.shown[2] = p->shop_dmagic;
            m.shown[3] = p->shop_dspeed;
        }
        net_send_quick(net_guest() ? 0 : -1, &m, sizeof m);
    }
}

void ng_got_page(const MPage* m) {
    Hero* h = &ng_h[m->h.slot];
    if (!net_remote(m->h.slot)) return;
    h->page = *m;
    h->page_at = host_seconds();
}

void net_shop_open(void) {
    int i;
    if (!net_on() || ng_loaded == 0) return;
    for (i = 0; i < NPLAYERS; i++) {
        Hero* h = &ng_h[i];
        Player* p = &players[i];
        h->page_at = 0.0;
        if (!net_remote(i) || !online_here(i) || !h->known || h->puppet || h->at <= 0 || h->m.h.seq != ng_loaded) continue;
        clear_player(i, 1);
        controls_net_slot(i, 1);
        p->index = i;
        p->save = h->hero.save;
        p->hidden_code = NULL;
        p->character = h->hero.character;
        LoadPlyrData(i, p->character, 0);
        player_get_from_save(p, h->hero.character);
        p->class_id = h->hero.class_id;
        h->puppet = 1;
        activate_player(i);
        ng_put_stats(p, &h->hero.s);
        p->health = h->m.health > 1.0f ? h->m.health : 1.0f;
        p->save_backup = p->save;
        h->edges_known = 0;
        host_log("online: hero %d is on the results screen here\n", i + 1);
    }
}

int net_shop_stage(int num) {
    const Hero* h = &ng_h[num];
    if (h->page_at <= 0.0 || h->page.place != PLACE_SHOP || h->page.page != players[num].shop_x) return 0;
    return h->page.stage;
}

int net_shop_page(int num) {
    Hero* h = &ng_h[num];
    const MPage* m = &h->page;
    Player* p = &players[num];
    int c = p->character;
    if (h->page_at <= 0.0) return 0;
    if (m->place != PLACE_SHOP || host_seconds() - h->page_at > PAGE_LOST) return 0x64;
    if (m->character != c) return p->shop_x;
    p->level = m->level;
    p->exp = m->exp;
    p->gold = m->gold;
    p->keys = m->keys;
    p->numpotions = rewards_seen_potions(num, m->potions);
    p->health = m->health;
    p->save.atts[c] = m->atts;
    p->save.stats[c] = m->stats;
    p->save_backup.atts[c] = m->atts_before;
    p->save_backup.stats[c] = m->stats_before;
    p->save_backup.stuff[c].gold = m->gold_before;
    p->shop_dfight = m->shown[0];
    p->shop_darmor = m->shown[1];
    p->shop_dmagic = m->shown[2];
    p->shop_dspeed = m->shown[3];
    return m->page;
}

const char* ng_whereabouts(int num) {
    const Hero* h = &ng_h[num];
    double now = host_seconds();
    if (ng_watches(num, HERO_LOST)) return "is watching";
    if (h->at > 0 && now - h->at < HERO_LOST) return "is playing";
    if (h->page_at > 0 && now - h->page_at < PAGE_LOST && h->page.place == PLACE_SHOP)
        return h->page.page >= 5 && h->page.page < 9 ? "is shopping" : "is at the results";
    return num == 0 ? "is the host" : "is choosing";
}

/* ---- movies: everybody who was in the level sees them together. The host starts them, counts the heroes who want to skip
 * and ends them for all; whoever is late, silent or gone holds nobody up ---- */
#define MOVIE_WAIT 10.0        /* the host starts without whoever has not come by then */
#define MOVIE_WAIT_HOST 15.0   /* a guest who hears nothing from the host by then goes on alone */
#define MOVIE_LAST 2.0         /* after the last picture: for the others to get there too */
static struct {
    u32 id;                    /* the one shown here: the level it leads to and its name; 0 none, or not shared */
    int started, alone;        /* alone: a guest without the host */
    u8 heroes, votes;          /* this PC's */
    int sent_heroes, sent_votes, sent_done;
    int total, wishes;         /* everybody's */
    double since, done;
} s_movie;
NgWatch ng_watch[NET_PEERS];   /* host: what the other PCs show */
u32 ng_movie_over;       /* the last movie that is over for everybody */

static int bits(int m) {
    int n = 0;
    for (; m != 0; m &= m - 1) n++;
    return n;
}
static int movie_was_over(u32 id) {
    return ng_movie_over == id || ng_movie_over == (id | MOVIE_ANY);
}
void ng_send_movie(int peer, u32 id, int what, int a, int b, int done) {
    MMovie m;
    ng_head(&m.h, K_MOVIE, net_guest() ? net_slot() : 0);
    m.id = id;
    m.what = (u8)what;
    m.a = (u8)a;
    m.b = (u8)b;
    m.done = (u8)done;
    net_send(peer, &m, sizeof m);
}
static void movie_over(u32 id) {   /* host */
    ng_movie_over = id;
    ng_send_movie(-1, id, MOVIE_OVER, 0, 0, 0);
}

void ng_got_movie(int peer, const MMovie* m) {
    if (net_guest()) {
        if (m->what == MOVIE_OVER) ng_movie_over = m->id;
        else if (m->id == s_movie.id && m->what == MOVIE_GOES) {
            if (!s_movie.started) host_log("online: the movie starts for everybody\n");
            s_movie.started = 1;
            s_movie.alone = 0;
            s_movie.wishes = m->a;
            s_movie.total = m->b;
        }
        return;
    }
    if (m->what != MOVIE_SHOWN || peer <= 0 || peer >= NET_PEERS) return;
    ng_watch[peer].id = m->id;
    ng_watch[peer].heroes = m->a;
    ng_watch[peer].votes = m->b & m->a;
    ng_watch[peer].done = m->done;
    if (m->id != 0 && movie_was_over(m->id)) ng_send_movie(peer, m->id, MOVIE_OVER, 0, 0, 0);
    else if (m->id != 0 && m->id == s_movie.id && s_movie.started) ng_send_movie(peer, m->id, MOVIE_GOES, s_movie.wishes, s_movie.total, 0);
}

/* auxscreen.c: a guest who was pulled along to the next level by the host sees the movie before it too, while it lasts */
int net_movie_called(void) {
    return net_guest() && ng_called_away && ng_target != 0 && game_wave == ng_target_wave && !SECRET(game_wave) &&
           !movie_was_over((u32)ng_target << 16 | MOVIE_ANY) && !(ng_h[0].at > 0 && ng_h[0].m.h.seq == ng_target);
}

int net_movie_begin(const char* name) {
    u32 id = 0;
    int i;
    s_movie.id = 0;
    if (!net_on() || game_mode != MG_GAMEMOVIE || ng_target == 0) return 1;
    while (*name) id = id * 31 + (u8)*name++;
    id = (u32)ng_target << 16 | (id % 0xFFFE + 1);
    if (net_guest() && movie_was_over(id)) {
        host_log("online: movie %08X is over already\n", id);
        return 0;
    }
    memset(&s_movie, 0, sizeof s_movie);
    s_movie.id = id;
    s_movie.since = host_seconds();
    s_movie.sent_heroes = -1;
    for (i = 0; i < NPLAYERS; i++)
        if (ng_local(i) && (active_players & (1 << i))) s_movie.heroes |= 1 << i;
    if (s_movie.heroes == 0) s_movie.heroes = (u8)(1 << net_first_slot());
    host_log("online: movie %08X, heroes %02X\n", id, s_movie.heroes);
    return 1;
}

/* host: a PC whose hero was in the level this one just left, and has not said anything about the movie yet */
static int movie_expected(int peer) {
    const Hero* h = &ng_h[peer];
    return ng_watch[peer].id != s_movie.id && h->known && h->at > 0 && (h->m.h.seq == ng_loaded || ng_watches(peer, 20.0)) && h->page_at < h->at &&
           host_seconds() - h->at < 20.0;
}

int net_movie_frame(void) {
    double now = host_seconds();
    int i, total, wishes;
    if (s_movie.id == 0) return NET_MOVIE_GOES;
    net_input();   /* the connection, and who comes and goes: the game's own loop stands still meanwhile */
    if (!net_on()) {
        s_movie.id = 0;
        if (ng_gone) return NET_MOVIE_OVER;
        return NET_MOVIE_GOES;
    }
    if (net_guest()) {
        int done = s_movie.done != 0.0;
        if (s_movie.sent_heroes != s_movie.heroes || s_movie.sent_votes != s_movie.votes || s_movie.sent_done != done) {
            s_movie.sent_heroes = s_movie.heroes;
            s_movie.sent_votes = s_movie.votes;
            s_movie.sent_done = done;
            ng_send_movie(0, s_movie.id, MOVIE_SHOWN, s_movie.heroes, s_movie.votes, done);
        }
        if (movie_was_over(s_movie.id) || ng_target != s_movie.id >> 16) return NET_MOVIE_OVER;
        if (!s_movie.started && now - s_movie.since > MOVIE_WAIT_HOST) {
            host_log("online: the movie goes on without the host\n");
            s_movie.started = s_movie.alone = 1;
        }
        if (s_movie.alone) {
            s_movie.wishes = bits(s_movie.votes);
            s_movie.total = bits(s_movie.heroes);
            if (s_movie.wishes * 2 > s_movie.total || done) return NET_MOVIE_OVER;
        }
        if (done && now - s_movie.done > MOVIE_LAST + 1.0) return NET_MOVIE_OVER;
        return s_movie.started ? NET_MOVIE_GOES : NET_MOVIE_WAITS;
    }
    if (movie_was_over(s_movie.id)) return NET_MOVIE_OVER;
    if (!s_movie.started) {
        int missing = 0;
        for (i = 1; i < NET_PEERS; i++) missing |= net_connected(i) && movie_expected(i);
        if (missing && now - s_movie.since < MOVIE_WAIT) return NET_MOVIE_WAITS;
        host_log("online: the movie starts for everybody%s, after %.1f s\n", missing ? " but one" : "", now - s_movie.since);
        s_movie.started = 1;
        s_movie.total = -1;
    }
    total = bits(s_movie.heroes);
    wishes = bits(s_movie.votes);
    for (i = 1; i < NET_PEERS; i++)
        if (net_connected(i) && ng_watch[i].id == s_movie.id) {
            total += bits(ng_watch[i].heroes);
            wishes += bits(ng_watch[i].votes);
        }
    if (total != s_movie.total || wishes != s_movie.wishes) {
        s_movie.total = total;
        s_movie.wishes = wishes;
        host_log("online: movie: %d of %d want to skip\n", wishes, total);
        ng_send_movie(-1, s_movie.id, MOVIE_GOES, wishes, total, 0);
    }
    if (wishes * 2 <= total) {
        int behind = 0;
        if (s_movie.done == 0.0) return NET_MOVIE_GOES;
        for (i = 1; i < NET_PEERS; i++) behind |= net_connected(i) && ng_watch[i].id == s_movie.id && !ng_watch[i].done;
        if (behind && now - s_movie.done < MOVIE_LAST) return NET_MOVIE_GOES;
    }
    host_log("online: the movie is over for everybody (%s)\n", wishes * 2 > total ? "skipped" : "seen");
    movie_over(s_movie.id);
    return NET_MOVIE_OVER;
}

int net_movie_press(int pad) {
    int num = controls_pad_hero(pad);
    if (s_movie.id == 0) return 0;
    if (num < 0 || !(s_movie.heroes & (1 << num))) return 1;
    if (!(s_movie.votes & (1 << num))) host_log("online: hero %d wants to skip the movie\n", num + 1);
    s_movie.votes |= 1 << num;
    return 1;
}

const char* net_movie_text(void) {
    static char text[60];
    if (s_movie.id == 0) return NULL;
    if (!s_movie.started) return host_seconds() - s_movie.since > 0.7 ? "Waiting for the others" : NULL;
    if (s_movie.wishes <= 0) return NULL;
    snprintf(text, sizeof text, s_movie.votes == s_movie.heroes ? "Skip %d/%d" : "Press a button to skip %d/%d", s_movie.wishes, s_movie.total / 2 + 1);
    return text;
}

int net_movie_seen(void) {   /* the last picture was shown; 1: it stays until net_movie_frame says it is over */
    if (s_movie.id == 0) return 0;
    if (s_movie.done == 0.0) s_movie.done = host_seconds();
    return 1;
}

void net_movie_end(void) {
    if (s_movie.id != 0 && net_guest()) ng_send_movie(0, 0, MOVIE_SHOWN, 0, 0, 0);
    if (s_movie.id != 0) host_log("online: movie %08X ends here after %.1f s\n", s_movie.id, host_seconds() - s_movie.since);
    s_movie.id = 0;
}

void net_level_begin(void) {
    int i;
    ng_called_away = 0;
    if (!net_on()) return;
    net_level_over();
    ng_forget_enemies();
    ng_resuming = ng_target != 0 && ng_loaded == ng_target && !ng_announced && game_wave == ng_target_wave;
    if (ng_resuming) {
        host_log("online: back in level %03X, number %d\n", (int)game_wave, ng_target);
    } else if (net_guest()) {
        ng_loaded = ng_target != 0 && game_wave == ng_target_wave ? ng_target : 0;
        ng_from = 0;
        ng_called_at = 0.0;
        host_log("online: level %03X %s\n", (int)game_wave, ng_loaded ? "as the host's" : "on our own");
    } else {
        MLevel m;
        int fresh = !ng_announced || ng_target_wave != game_wave;
        if (fresh) ng_new_target(game_wave);
        ng_announced = 0;
        ng_loaded = ng_target;
        movie_over((u32)ng_target << 16 | MOVIE_ANY);   /* the host is past it */
        ng_collect_progress();
        ng_level_message(&m);
        if (fresh) ng_tell_target(-1, &m);
        else net_send(-1, &m, sizeof m);
        if (ng_goes_on) {
            host_log("online: the level goes on, %d bytes of it\n", ng_log_size);
            ng_resuming = 1;
            ng_came_back = 1;
            ng_made = ng_kept_made;
        }
        ng_goes_on = 0;
        host_log("online: level %03X, number %d, %d heroes\n", (int)game_wave, ng_target, (int)ng_party_size);
    }
    for (i = 0; i < NPLAYERS; i++) ng_h[i].hero_sent = 0;
}

void net_level_ready(void) {
    if (net_on()) ng_ready = !net_guest() || ng_loaded != 0;
    ng_ready_at = host_seconds();
    ng_safe_until = ng_target != 0 && ng_came_back ? ng_ready_at + 4.0 : 0.0;   /* old explosions are not to hurt */
    ng_puppets_start();
    ng_came_back = 0;
    if (g_host.headless && ng_ready)
        host_log("online test: progress: waves %02X %02X %02X %02X crystals %d %d %d %d %d %d %d %d garg %d %d %d shards %X/%X runes %X/%X legend %X veterans %d new %d\n",
                 ng_progress.waves[1], ng_progress.waves[2], ng_progress.waves[7], ng_progress.waves[8], ng_progress.crystals[0],
                 ng_progress.crystals[1], ng_progress.crystals[2], ng_progress.crystals[3], ng_progress.crystals[4], ng_progress.crystals[5],
                 ng_progress.crystals[6], ng_progress.crystals[7], ng_progress.garg_items[0], ng_progress.garg_items[1],
                 ng_progress.garg_items[2], ng_progress.shards, ng_progress.shards_seen, ng_progress.runes, ng_progress.runes_seen,
                 ng_progress.legend_items, ng_progress.veterans, (int)TowerNewPlayer);
}

unsigned net_item_seed(unsigned seed) { return net_on() && (!net_guest() || ng_loaded) ? ng_seed : seed; }
int net_takes_part(int num) { return ng_others(num); }
void net_party_say(int heroes) {
    MParty m;
    if (!net_on() || net_guest() || !ng_ready || (ng_heroes.level == ng_loaded && ng_heroes.heroes == heroes)) return;
    memset(&m, 0, sizeof m);
    m.h.kind = NET_K_PARTY;
    m.h.seq = 0xFFFF;
    m.level = (u16)ng_loaded;
    m.heroes = (u8)heroes;
    ng_heroes = m;
    ng_tell(&m, sizeof m);
}
