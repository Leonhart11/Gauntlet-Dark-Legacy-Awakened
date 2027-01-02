/* Online play, the game's side: sounds and the narrator (see net_game.c). */
#include "net_shared.h"

/* ---- sounds ----
 * Steps, blows and shots come with a hero's movements, which are done here as well. A cry, a meal or a pickup is known to the
 * hero's own PC only, which tells the others. */
float net_listen_distance(const float* pos) {
    f32 best = 1e12f, d;
    int i, any = 0;
    if (!net_on()) return DistanceToClosestPlayer((f32*)pos);
    for (i = 0; i < NPLAYERS; i++) {
        if (!ng_local(i) || players[i].state != 1) continue;
        d = ng_dist2(players[i].pos, pos);
        if (d < best) best = d;
        any = 1;
    }
    if (!any) best = ng_dist2(Cam[0].attn, pos);   /* they fell: what the camera looks at */
    return sqrtf(best);
}

void net_hero_sound(int num, int sound, int vol, int pri) {
    MSound m;
    if (!net_on() || !ng_local(num) || sound < 0 || !ng_ready || !ng_in_level()) return;
    memset(&m, 0, sizeof m);
    ng_head(&m.h, K_SOUND, num);
    m.sound = sound;
    m.vol = (u8)vol;
    m.pri = (u8)pri;
    ng_tell(&m, sizeof m);
}

/* ---- the narrator ----
 * The hero's own PC knows what happens to them and tells the others which line it is. What every PC sees by itself (who waits
 * at the exit, a golem's end, the tower, the results) is not sent. On each PC the lines wait here until the one before was
 * said; one that waited too long to be true still is left out. */
static int s_voicing;            /* saying what another PC told */

#define VOICES 16
static struct { MVoice m; double at, until; } s_voice[VOICES];
static int s_voices;
static double s_voice_clock, s_voice_seen;   /* seconds of play: stands still while the game is paused */

static int voice_same(const MVoice* a, const MVoice* b) {   /* the later one takes the place of the other */
    if (a->what != b->what) return 0;
    if (a->what == NET_VOICE_HINT && a->value == 0x32 && b->value == 0x32) return 1;   /* who is It: only one is */
    return a->who == b->who && (a->value == b->value || a->what == NET_VOICE_FOOD || a->what == NET_VOICE_BRAVE);
}
static void voice_remove(int i) {
    s_voices--;
    memmove(&s_voice[i], &s_voice[i + 1], (s_voices - i) * sizeof s_voice[0]);
}
static void voice_add(const MVoice* m) {
    double now = s_voice_clock, wait = 30.0;
    int i, food = m->what == NET_VOICE_FOOD;
    if (food || m->what == NET_VOICE_BRAVE) wait = 8.0;
    else if (m->what == NET_VOICE_HINT && m->value == 0x32) wait = 10.0;
    else if (m->what == NET_VOICE_HINT && m->value == 0x22) wait = 45.0;   /* eight heroes may gain a level at once */
    for (i = 0; i < s_voices; i++)
        if (voice_same(&s_voice[i].m, m)) {   /* it keeps its place */
            s_voice[i].m = *m;
            s_voice[i].until = now + wait;
            return;
        }
    if (s_voices == VOICES) {
        if (!food) return;
        s_voices--;
    }
    for (i = s_voices; food && i > 0 && s_voice[i - 1].m.what != NET_VOICE_FOOD; i--) ;   /* a life in danger goes first */
    memmove(&s_voice[i + 1], &s_voice[i], (s_voices - i) * sizeof s_voice[0]);
    s_voice[i].m = *m;
    s_voice[i].at = now;
    s_voice[i].until = now + wait;
    s_voices++;
}
int net_voice_busy(void) { return s_voices > 0 || audQuePos[1] > 0; }

static void tell_voice(int num, int what, int value, int waits) {
    MVoice m;
    memset(&m, 0, sizeof m);
    m.h.kind = NET_K_VOICE;
    m.h.slot = (u8)(num >= 0 && ng_local(num) ? num : net_first_slot());
    m.h.seq = 0xFFFF;
    m.level = ng_loaded;
    m.what = (u8)what;
    m.who = (s8)num;
    m.value = (s16)value;
    if (num >= 0) {
        m.character = (u8)players[num].character;
        m.color = (u8)players[num].class_id;
    }
    ng_tell(&m, sizeof m);
    if (waits) voice_add(&m);
}

int net_voice(int num, int what, int value) {
    if (!net_on() || s_voicing) return 1;
    if (net_remote(num)) return 0;
    if (what == NET_VOICE_WELCOME) {
        tell_voice(num, what, value, 0);
        return 1;
    }
    if (!ng_ready) return 1;
    if (!ng_replaying) tell_voice(num, what, value, 1);
    return 0;
}

/* a hint about another PC's hero is that PC's to say; but only the host knows what enemies do to a hero, and who is It. One that
 * both see is said once: it counts as heard from then on (tutorial.c) */
int net_hint_mine(int num, int every_time) {
    if (ng_replaying) return 0;
    return num < 0 || !net_remote(num) || (!net_guest() && !every_time);
}
void net_hint_said(int num, int hint) { tell_voice(num, NET_VOICE_HINT, hint, 0); }
void net_hint_wait(int num, int hint, int told) {
    MVoice m;
    if (!told) {
        tell_voice(num, NET_VOICE_HINT, hint, 1);
        return;
    }
    memset(&m, 0, sizeof m);
    m.level = ng_loaded;
    m.what = NET_VOICE_HINT;
    m.who = (s8)num;
    m.value = (s16)hint;
    voice_add(&m);
}

void ng_got_voice(const MVoice* m) {
    int num = m->who;
    if (num < -1 || num >= NPLAYERS) return;
    if (m->what == NET_VOICE_WELCOME) {   /* on the hero screen, whose sounds are loaded there only. The hero is not known here yet */
        Player* p;
        s32 character, color, flags;
        if (num < 0 || audio_select_state == 0 || m->character >= 16 || m->color >= NUM_COLORS) return;
        p = &players[num];
        character = p->character;
        color = p->class_id;
        flags = p->flags;
        p->character = m->character;
        p->class_id = m->color;
        p->flags &= ~0x400;
        s_voicing = 1;
        if (m->value & 2) AudioWelcomeBack(num, m->value & 1);
        else AudioWelcome(num, m->value & 1);
        s_voicing = 0;
        p->character = character;
        p->class_id = color;
        p->flags = flags;
        return;
    }
    if (!ng_ready || m->level != ng_loaded) return;
    if (m->what == NET_VOICE_HINT) {
        if (ng_in_level()) pc_hint_voice(m->value, num, 1);
    } else if (num >= 0) voice_add(m);
}

/* every frame of play: the next line, when the narrator is silent */
void ng_voices_frame(void) {
    double now, waited, seen = host_seconds(), step = seen - s_voice_seen;
    MVoice m;
    int i, num;
    s_voice_seen = seen;
    if (net_paused()) return;
    now = s_voice_clock += step < 0.25 ? step : 0.25;   /* nor while it loads */
    for (i = 0; i < s_voices; )
        if (s_voice[i].m.level != ng_loaded || now > s_voice[i].until) voice_remove(i);
        else i++;
    if (s_voices == 0 || !ng_in_level() || pc_cutscene() || GoodWizard > 2 || audQuePos[1] > 0) return;
    m = s_voice[0].m;
    waited = now - s_voice[0].at;
    voice_remove(0);
    num = m.who;
    if (num < 0 || players[num].state == 0) return;
    if (m.what == NET_VOICE_FOOD && waited > 1.0 && (players[num].state != 1 || players[num].health > 150.5f)) return;   /* fed, or fallen */
    s_voicing = 1;
    if (m.what == NET_VOICE_HINT) pc_hint_say(m.value, num);
    else if (m.what == NET_VOICE_FOOD) AudioNeedFood(m.value, num);
    else if (m.what == NET_VOICE_LOST) AudioGainedLevel(num, -1);
    else if (m.what == NET_VOICE_RUNES) AudioNumRunesFound(m.value);
    else if (m.what == NET_VOICE_BRAVE && m.value) AudioSuchBravery(num);
    else if (m.what == NET_VOICE_BRAVE) AudioHeroicEffort(num);
    s_voicing = 0;
}

int net_puppet_camera(int num, float* yaw) {
    if (!net_remote(num) || !ng_h[num].puppet) return 0;
    *yaw = ng_h[num].m.camyaw;
    return 1;
}

int net_puppet_move(int num, const float* pos, float* dpos) {
    const Hero* h = &ng_h[num];
    f32 age, k, to[3], d;
    int i;
    if (!net_remote(num) || !h->puppet) return 0;
    age = (f32)(host_seconds() - h->at);
    age = age > 0.2f ? 0.2f : age;
    for (i = 0; i < 3; i++) to[i] = h->m.pos[i] + h->vel[i] * age;
    d = ng_dist2(to, pos);
    k = d > SNAP_DIST * SNAP_DIST ? 1.0f : 1.0f - __builtin_expf(-15.0f * SPF);
    for (i = 0; i < 3; i++) dpos[i] = (to[i] - pos[i]) * k;
    return 1;
}

int net_puppet_yaw(int num, float* yaw) {
    if (!net_remote(num) || !ng_h[num].puppet) return 0;
    *yaw = ng_wrap(*yaw + ng_wrap(ng_h[num].m.yaw - *yaw) * (1.0f - __builtin_expf(-20.0f * SPF)));
    return 1;
}

int net_puppet_action(int num, int now, int* next) {
    const Hero* h = &ng_h[num];
    if (!net_remote(num) || !h->puppet || players[num].state == DYING_HERO || h->m.state == DYING_HERO) return 0;
    if (players[num].hud_flags & COMBO_HELD) return 0;   /* taken in a team combo: at once, before their own PC has heard of it */
    if (BossType >= 0 && players[num].quest_state >= 2) return 0;   /* the boss weakener is used here too */
    if (h->m.action < 0) return 0;
    *next = h->m.action;
    return *next != now;
}

void net_puppet_grabs(struct Player* p) {
    if (net_remote(p->index)) p->speech_req = NULL;
}
