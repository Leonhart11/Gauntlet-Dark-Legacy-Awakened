/* Online play, the game's side: the random portal, rewards and achievements (see net_game.c). */
#include "net_shared.h"

/* ---- the random portal (trials.c). To level 0xFFFF, so older versions drop it ---- */
TrialMods ng_trials_known[NET_PEERS];   /* the host: what each of the others has told; bit 63: anything */
static int s_trials_heard, s_trials_told;    /* a guest: the host has answered; how often it was told */
void ng_trials_send(int peer) {
    const TrialState* t = trials_state();
    MTrials m;
    memset(&m, 0, sizeof m);
    m.h.kind = NET_K_TRIALS;
    m.h.seq = 0xFFFF;
    if (net_guest()) {
        m.all[0] = (u32)trials_known();
        m.all[1] = (u32)(trials_known() >> 32);
    } else {
        m.open = t->open;
        m.count = t->count;
        m.wave = t->wave;
        m.mods = (u32)(t->mods & 0x1FFFFF);
        m.all[0] = (u32)t->mods;
        m.all[1] = (u32)(t->mods >> 32);
        m.forced[0] = (u32)t->forced;
        m.forced[1] = (u32)(t->forced >> 32);
        m.dry = t->dry;
        m.broken = t->broken;
        memcpy(m.super, t->super, sizeof m.super);
        memcpy(m.pot, t->pot, sizeof m.pot);
        m.seed = t->seed;
        m.pay = t->pay;
        m.done = t->done;
        m.total = t->total;
        m.it = t->it;
        memcpy(m.slot, t->slot, sizeof m.slot);
        m.rush = t->rush;
        m.gate = t->gate;
        memcpy(m.at, t->at, sizeof m.at);
        m.thief = t->slot[3];
        m.tier = t->tier;
        m.heroes = t->heroes;
        m.late = t->late;
        m.left = t->left;
        m.caught = t->caught;
    }
    net_send(peer, &m, sizeof m);
}
int net_trials_heard(void) { return s_trials_heard; }
static int knows_trials(int num) { return ng_trials_known[net_owner(num)] != 0; }   /* the host asks */
/* a hero takes a part of what hurt another one: here, or on their own PC, a guest's word going through the host */
void net_share_hurt(int num, float amount) {
    MHurt m;
    if (ng_local(num) || !net_on()) {
        ng_applying++;
        damage_player(num, amount, 0, 0, NULL);
        ng_applying--;
        return;
    }
    memset(&m, 0, sizeof m);
    ng_head(&m.h, K_HURT, num);
    m.amount = amount;
    m.sound = net_guest() || knows_trials(num) ? HURT_SHARED : 0;   /* to an older version a plain hit */
    net_send(net_guest() ? 0 : net_owner(num), &m, sizeof m);
}
/* what a random level does to a hero of this PC, also while the enemies have their turn (there a guest otherwise waits for the host's word) */
void net_own_hurt(int num, float amount, int sound, int type) {
    ng_applying++;
    damage_player(num, amount, sound, type, NULL);
    ng_applying--;
}
void net_drain_xp(int num, int percent) {
    MHurt m;
    if (ng_local(num) || !net_on()) {
        if (players[num].level < 99 && players[num].exp > 0 && (percent = trials_drain(num, percent)) > 0) AddExp(num, -percent, -2);
        else tm_say_dry(num);   /* from now on he takes this hero's health */
        return;
    }
    if (!knows_trials(num)) return;
    memset(&m, 0, sizeof m);
    ng_head(&m.h, K_HURT, num);
    m.amount = (f32)percent;
    m.sound = HURT_XP;
    net_send(net_owner(num), &m, sizeof m);
}
int net_trials_ready(void) {   /* the host, or offline */
    int p;
    for (p = 1; p < NET_PEERS; p++)
        if (net_on() && net_connected(p) && (ng_trials_known[p] & (trials_known() | 1ull << 63)) != (trials_known() | 1ull << 63)) return 0;
    return 1;
}
void net_trials_say(void) {
    int p;
    if (!net_on() || net_guest()) return;
    for (p = 1; p < NET_PEERS; p++)
        if (net_connected(p) && ng_trials_known[p] != 0) ng_trials_send(p);   /* (an older version couldn't read it) */
}
void net_trials_event(int what, int who, int slot, float a, const float* at) {
    MTrialEvent m;
    int p;
    if (!net_on()) return;
    memset(&m, 0, sizeof m);
    m.h.kind = NET_K_TRIAL_EVENT;
    m.h.seq = 0xFFFF;
    m.what = (u8)what;
    m.who = (s8)who;
    m.slot = (s16)slot;
    m.a = a;
    if (at != NULL) memcpy(m.at, at, sizeof m.at);
    if (net_guest()) net_send(0, &m, sizeof m);
    else if (what == TE_LOSES) net_send(net_owner(who), &m, sizeof m);
    else
        for (p = 1; p < NET_PEERS; p++)
            if (net_connected(p) && ng_trials_known[p] != 0) net_send(p, &m, sizeof m);
}
void ng_got_trials(int peer, const MTrials* m) {
    if (net_guest()) {
        TrialState t;
        t.wave = m->wave;
        t.count = m->count;
        t.open = m->open;
        t.mods = m->all[0] | (TrialMods)m->all[1] << 32;
        t.forced = m->forced[0] | (TrialMods)m->forced[1] << 32;
        t.dry = m->dry;
        t.broken = m->broken;
        memcpy(t.super, m->super, sizeof t.super);
        memcpy(t.pot, m->pot, sizeof t.pot);
        t.seed = m->seed;
        t.pay = m->pay;
        t.done = m->done;
        t.total = m->total;
        t.it = m->it;
        memcpy(t.slot, m->slot, sizeof m->slot);
        t.slot[3] = m->thief;
        t.tier = m->tier;
        t.heroes = m->heroes;
        t.late = m->late;
        t.left = m->left;
        t.caught = m->caught;
        t.rush = m->rush;
        t.gate = m->gate;
        memcpy(t.at, m->at, sizeof t.at);
        s_trials_heard = 1;
        trials_got(&t);
    } else {
        ng_trials_known[peer] = m->all[0] | (TrialMods)m->all[1] << 32 | 1ull << 63;
        ng_trials_send(peer);
    }
}
/* ---- the rewards of a PC's own heroes (rewards.c): told when they change and every 10 s, for whoever came since ---- */
signed char ng_rewards_of[NPLAYERS];   /* whose: 0 nobody's yet, else owner + 1 */
void ng_rewards_step_net(void) {
    static double at[NPLAYERS];
    static MRewards was[NPLAYERS];
    int i;
    for (i = 0; i < NPLAYERS; i++) {
        MRewards m;
        if (!net_on() || !net_remote(i)) ng_rewards_of[i] = 0;
        else if (ng_rewards_of[i] != net_owner(i) + 1) {   /* another PC's hero now: an older version never tells */
            rewards_clear(i);
            ng_rewards_of[i] = (signed char)(net_owner(i) + 1);
        }
        if (!net_on() || !ng_local(i) || !(active_players & (1 << i))) {
            at[i] = 0;
            continue;
        }
        memset(&m, 0, sizeof m);
        m.h.kind = NET_K_REWARDS;
        m.h.slot = (u8)i;
        m.h.seq = 0xFFFF;
        rewards_get(i, m.steps, &m.endless);
        m.potions = (u8)players[i].numpotions;
        if (host_seconds() < at[i] && memcmp(&m, &was[i], sizeof m) == 0) continue;
        at[i] = host_seconds() + 10.0;
        was[i] = m;
        ng_tell(&m, sizeof m);
    }
}
/* ---- what the heroes of this PC can pass on (achieve.c): told when it changes and every 10 s ---- */
void ng_achieve_step_net(void) {
    static double at[NPLAYERS];
    static signed char whose[NPLAYERS];   /* 0 nobody's yet, else owner + 1 */
    static MAchieve was[NPLAYERS];
    int i;
    for (i = 0; i < NPLAYERS; i++) {
        int from = net_on() && net_remote(i) ? net_owner(i) + 1 : 0;
        MAchieve m;
        if (whose[i] != from || (from != 0 && !online_here(i))) {   /* another PC's now, or gone */
            achieve_heard(i, 0);
            if (from != 0) prestige_clear(i);   /* (else a hero of this PC may have it already) */
            whose[i] = (signed char)from;
        }
        if (!net_on() || !ng_local(i) || !(active_players & (1 << i))) {
            at[i] = 0;
            continue;
        }
        memset(&m, 0, sizeof m);
        m.h.kind = NET_K_ACHIEVE;
        m.h.slot = (u8)i;
        m.h.seq = 0xFFFF;
        m.bits = (u8)achieve_sent(i);
        prestige_get(i, m.stars);
        if (host_seconds() < at[i] && memcmp(&m, &was[i], sizeof m) == 0) continue;
        at[i] = host_seconds() + 10.0;
        was[i] = m;
        ng_tell(&m, sizeof m);
    }
}
void ng_trials_step(void) {
    static double next;
    static int was_open = 1;
    int p, open;
    if (!net_on()) {
        s_trials_heard = s_trials_told = 0;
        memset(ng_trials_known, 0, sizeof ng_trials_known);
        return;
    }
    if (net_guest()) {
        if (!net_connected(0)) s_trials_heard = s_trials_told = 0;
        else if ((!s_trials_heard || s_trials_told == 0) && s_trials_told < 10 && host_seconds() > next) {   /* a host of an older version never answers; the first word of a newer one (welcome) can come before this was told */
            next = host_seconds() + 1.0;
            s_trials_told++;
            ng_trials_send(0);
        }
        return;
    }
    {   /* an older version comes into a level of the portal: it can't be told of the modifiers */
        static double since[NET_PEERS];
        static int told[NET_PEERS];
        for (p = 1; p < NET_PEERS; p++) {
            if (!net_connected(p)) {
                ng_trials_known[p] = 0;
                told[p] = 0;
                since[p] = host_seconds();
            } else if (ng_trials_known[p] == 0 && !told[p] && trials_state()->wave != 0 && host_seconds() - since[p] > 15.0) {
                int i;
                for (i = 0; i < NPLAYERS && !told[p]; i++)
                    if (net_owner(i) == p && players[i].state == 1) {   /* said once their hero is there */
                        told[p] = 1;
                        ng_note(10.0, "%s has an older version: no modifiers, no Seals", ng_hero_name(i));
                    }
            }
        }
    }
    open = trials_state()->open;
    if (open != was_open) {
        was_open = open;
        net_trials_say();
    }
}
int net_party_now(void) {   /* before the host's first word, and with an older host: as the level started */
    return ng_heroes.level == ng_loaded && ng_heroes.heroes > 0 && ng_heroes.heroes <= NPLAYERS ? ng_heroes.heroes : ng_party_size;
}
int net_party(int count) { return net_on() && (!net_guest() || ng_loaded) && ng_party_size > count ? ng_party_size : count; }
int net_next_level(int wave) {
    if (g_coop_test_tour && ng_loaded >= 2 && skip_wave == 0) return 0;   /* the test does not leave the level */
    if (wave != 0 && skip_wave == 0 && net_on() && ng_portal_waits()) return 0;
    if (!net_guest() || ng_loaded == 0 || skip_wave != 0) return wave;
    return ng_loaded != ng_target && ng_from == ng_loaded ? ng_target_wave : 0;
}
