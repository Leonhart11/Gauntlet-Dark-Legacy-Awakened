/* Online play, the game's side: the heroes of every PC, what the party has reached, and damage (see net_game.c). */
#include "net_shared.h"

/* ---- heroes ---- */
static void get_stats(const Player* p, Stats* s) {
    int i;
    memset(s, 0, sizeof *s);
    s->health = p->health;
    s->exp = p->exp;
    s->gold = p->gold;
    s->keys = p->keys;
    s->potions = p->numpotions > 9 ? 9 : p->numpotions;   /* 1.0.0 has no room for more; NET_K_REWARDS says how many */
    s->level = p->level;
    s->npowerups = p->npowerups;
    for (i = 0; i < 9; i++) s->potion_type[i] = p->potion_type[i];
    memcpy(s->powerup, p->powerup, sizeof s->powerup);
    memcpy(s->powerup_state, p->powerup_state, sizeof s->powerup_state);
}
void ng_put_stats(Player* p, const Stats* s) {
    int i;
    p->exp = s->exp;
    p->gold = s->gold;
    p->keys = s->keys;
    p->numpotions = rewards_seen_potions(p->index, s->potions);
    p->level = s->level;
    p->npowerups = s->npowerups;
    for (i = 0; i < 9; i++) p->potion_type[i] = s->potion_type[i];
    memcpy(p->powerup, s->powerup, sizeof s->powerup);
    memcpy(p->powerup_state, s->powerup_state, sizeof s->powerup_state);
    for (i = 0; i < 11; i++)   /* the hourglass at the edge of the screen runs from here */
        if ((p->powerup[i].specialflags & 8) && p->powerup_state[i] == 2 && p->powerup[i].timeleft > MaxStopTime) MaxStopTime = p->powerup[i].timeleft;
}

/* ---- what the party has reached: crystals, runes, levels done. It is the host's player 1's, so the tower is the
 * same on every PC: a guest who is further opens nothing, one who is behind goes along. Only the legendary items and whether somebody
 * has played before are everybody's together. Nobody's own save gets what they did not earn, nor loses what they had ---- */
struct NetProgress* net_progress(void) { return net_on() && ng_loaded != 0 ? &ng_progress : NULL; }

static s16 more(s16 a, s16 b) { return a < 0 || b < 0 ? -1 : a > b ? a : b; }   /* below 0: all, and the gate is open */

static void add_progress(NetProgress* to, const PlayerSave* save, int character) {   /* of every hero in the match */
    int i;
    to->legend_items |= save->stuff[character].legend_items;
    for (i = 0; i < 16; i++) to->veterans |= save->atts[i].exp > 0;
}

static int is_sumner(const Player* p) { return p->hidden_code == player_sumner_desc && player_sumner_desc != NULL; }

/* what this PC's player 1 has open; 0: nobody plays here */
static int leader_progress(NetProgress* to) {
    int num = pc_leader(), sumner, i;
    const Player* p = &players[num < 0 ? 0 : num];
    const PlayerCharSave *c = &p->save.stuff[p->character], *was = &p->save_backup.stuff[p->character];
    if (num < 0) return 0;
    sumner = is_sumner(p);
    for (i = 0; i < 14; i++) to->waves[i] = sumner ? 0xFF : p->save.waves[p->character][i];
    for (i = 0; i < 9; i++) to->crystals[i] = sumner ? -1 : c->crystals[i];
    for (i = 0; i < 3; i++) to->garg_items[i] = sumner ? -1 : c->garg_items[i];
    to->shards = sumner ? 0x7FE : c->shards | p->shards;
    to->runes = sumner ? 0x1FFF : c->runes | p->runes;
    to->shards_seen = sumner ? 0x7FE : was->shards;
    to->runes_seen = sumner ? 0x1FFF : was->runes;
    return 1;
}

void ng_collect_progress(void) {
    NetProgress n;
    int i;
    if (g_coop_test_far) {   /* headless test: a hero who is far along */
        Player* p = &players[net_first_slot()];
        PlayerCharSave* c = &p->save.stuff[p->character];
        for (i = 0; i < 14; i++) p->save.waves[p->character][i] = 0x1F;
        for (i = 0; i < 9; i++) c->crystals[i] = -1;
        c->garg_items[0] = -1;
        c->shards |= 6;
        c->runes |= 5;
        p->save_backup = p->save;
        p->exp = p->save.atts[p->character].exp = 5000;
    }
    n = ng_progress;   /* with nobody playing on the host's PC the gates stay as they are */
    n.legend_items = 0;
    n.veterans = 0;
    leader_progress(&n);
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        if (ng_local(i) && (active_players & (1 << i)) && p->state != 0) add_progress(&n, &p->save, p->character);
        else if (!ng_local(i) && ng_others(i) && ng_h[i].known) add_progress(&n, &ng_h[i].hero.save, ng_h[i].hero.character);
    }
    ng_progress = n;
}

/* the tower this PC's heroes stand in shows more than the host has: a gate can't be shut again, nor a shard taken off the window.
 * (Exits can: pc_tower_follow) */
static int shows_more(const NetProgress* own, const NetProgress* host) {
    int i;
    for (i = 0; i < 9; i++)
        if (MAX_CRYSTALS[i] != 0 && (own->crystals[i] < 0 || own->crystals[i] >= MAX_CRYSTALS[i]) &&
            host->crystals[i] >= 0 && host->crystals[i] < MAX_CRYSTALS[i]) return 1;
    for (i = 0; i < 3; i++)
        if ((own->garg_items[i] < 0 || own->garg_items[i] >= max_garg_items[i]) && host->garg_items[i] >= 0 && host->garg_items[i] < max_garg_items[i]) return 1;
    return (own->shards_seen & ~host->shards_seen) != 0 || (own->runes_seen & ~host->runes_seen) != 0 || (own->waves[8] & ~host->waves[8] & 1) != 0;
}

/* a guest who came into the tower before the host stands in it alone. It is the same tower: once the host is in it too it
 * becomes the host's where it is, without loading it again. (Only a party with experience beside new heroes, whose tower starts
 * with other things in it, and a guest who has more open than the host: then it is loaded.) */
void pc_tower_shows(const NetProgress* own);   /* tower.c */
int ng_take_tower(void) {
    NetProgress own;
    int i;
    if (ng_target_wave != TowerWave || game_wave != TowerWave || CurWorld != 13 || ng_loaded != 0 || game_mode != MG_PLAY || end_of_stage != 0 ||
        skip_wave != 0 || quit_level != 0 || (TowerNewPlayer != 0 && ng_progress.veterans)) return 0;
    memset(&own, 0, sizeof own);
    if (leader_progress(&own) && shows_more(&own, &ng_progress)) return 0;
    pc_tower_shows(&own);
    if (ng_progress.crystals[1] < 0 || ng_progress.crystals[1] >= MAX_CRYSTALS[1])   /* the party has them: none lie about (items.c NewItem) */
        for (i = 0; i < NumItems; i++)
            if (Items[i].active != -1 && Items[i].info != NULL && Items[i].info->type == 1 && Items[i].info->info.subtype == 15) DeleteItem(&Items[i], 0);
    ng_loaded = ng_target;
    ng_from = 0;
    ng_called_at = 0.0;
    ng_resuming = 0;
    ng_ready = 1;
    ng_ready_at = host_seconds();
    for (i = 0; i < NPLAYERS; i++) ng_h[i].hero_sent = 0;
    host_log("online: the tower here is the host's now\n");
    return 1;
}

/* host, twice a second in the tower: a player 1 who came in while everybody is here counts from now on, not from the next visit.
 * Only ever more: whoever leaves takes nothing away until the tower is entered again */
void ng_grow_progress(void) {
    static double next;
    NetProgress was = ng_progress;
    MLevel m;
    int i;
    if (net_guest() || !ng_ready || ng_loaded != ng_target || game_wave != TowerWave || ng_target_wave != TowerWave || game_mode != MG_PLAY ||
        host_seconds() < next) return;
    next = host_seconds() + 0.5;
    for (i = 0; i < NPLAYERS; i++)
        if (ng_local(i) && (active_players & (1 << i)) && players[i].state == 2) return;   /* still choosing a hero */
    ng_collect_progress();
    for (i = 0; i < 14; i++) ng_progress.waves[i] |= was.waves[i];
    for (i = 0; i < 9; i++) ng_progress.crystals[i] = more(ng_progress.crystals[i], was.crystals[i]);
    for (i = 0; i < 3; i++) ng_progress.garg_items[i] = more(ng_progress.garg_items[i], was.garg_items[i]);
    ng_progress.shards |= was.shards;
    ng_progress.shards_seen |= was.shards_seen;
    ng_progress.runes |= was.runes;
    ng_progress.runes_seen |= was.runes_seen;
    ng_progress.legend_items |= was.legend_items;
    ng_progress.veterans |= was.veterans;
    if (memcmp(&was, &ng_progress, sizeof was) == 0) return;
    ng_level_message(&m);   /* the level they are in already: only its progress is taken over */
    net_send(-1, &m, sizeof m);
    host_log("online: the progress has changed: crystals %d %d %d %d garg %d shards %X runes %X\n", ng_progress.crystals[1], ng_progress.crystals[2],
             ng_progress.crystals[3], ng_progress.crystals[4], ng_progress.garg_items[0], ng_progress.shards, ng_progress.runes);
}

static u32 progress_sum(const Player* p) {
    const PlayerCharSave* c = &p->save.stuff[p->character];
    u32 sum = c->shards | p->shards;
    int i;
    sum = sum * 31 + (c->runes | p->runes);
    sum = sum * 31 + c->legend_items;
    for (i = 0; i < 14; i++) sum = sum * 31 + p->save.waves[p->character][i];
    for (i = 0; i < 9; i++) sum = sum * 31 + (u16)c->crystals[i];
    for (i = 0; i < 3; i++) sum = sum * 31 + (u16)c->garg_items[i];
    for (i = 0; i < 4; i++) sum = sum * 31 + (u32)(s32)(&p->save.atts[p->character].fight_add)[i];   /* bought stats: rewards.c drop_beyond */
    return sum;
}

void pc_hero_gains(s32 pidx, s32 kind, s32 idx);   /* tower.c */
void pc_autosave(s32 pidx);                        /* player.c */
s32 pc_level_was_failed(void);

void ng_gain(int kind, int index) {
    int i;
    switch (kind) {
    case NET_GAIN_CRYSTAL:
        if (index < 0 || index >= 9) return;
        if (ng_progress.crystals[index] >= 0 && ng_progress.crystals[index] < MAX_CRYSTALS[index]) ng_progress.crystals[index]++;
        break;
    case NET_GAIN_GARG:
        if (index < 0 || index >= 3) return;
        if (ng_progress.garg_items[index] >= 0 && ng_progress.garg_items[index] < max_garg_items[index]) ng_progress.garg_items[index]++;
        break;
    case NET_GAIN_RUNE: ng_progress.runes |= 1 << index; break;
    case NET_GAIN_SHARD: ng_progress.shards |= 1 << index; break;
    case NET_GAIN_LEGEND: ng_progress.legend_items |= 1 << index; break;
    case NET_GAIN_WAVE:
        if (index >> 8 >= 14) return;
        ng_progress.waves[index >> 8] |= 1 << (index & 0xFF);
        break;
    default: return;
    }
    for (i = 0; i < NPLAYERS; i++)
        if ((ng_local(i) && (ng_members & (1 << i)) && ng_loaded != 0 && !pc_level_was_failed()) ||   /* whoever gave the level up gets nothing more of it */
             (ng_h[i].puppet && !ng_h[i].hero.sumner)) pc_hero_gains(i, kind, index);   /* the others' heroes for the pop-up; their own PC keeps the count */
    if (ng_members && ng_save_at == 0.0) ng_save_at = host_seconds() + 2.0;
    ng_test_own("after a find");
    host_log("online: found together: kind %d, %X%s\n", kind, index, ng_members ? "" : " (not here yet: not ours)");
}

/* ---- a level that is not completed leaves the party what it had before it (player.c does this PC's own heroes) ---- */
NetProgress ng_began;
void net_level_began(void) { ng_began = ng_progress; }
void net_level_failed(void) {
    int i;
    if (!net_on() || net_guest()) return;
    for (i = 0; i < NPLAYERS; i++) {   /* what is known here of the others, until they say it themselves in the tower */
        MHero* h = &ng_h[i].hero;
        if (ng_local(i) || !ng_h[i].known) continue;
        h->save.stuff[h->character].legend_items &= ng_began.legend_items;   /* all that counts of theirs here */
    }
}
/* this PC's heroes all fell or were still on their way, and the others took the exit */
int net_level_won(void) {
    if (!net_guest()) return net_on() && ng_announced && !ng_quit;
    return ng_loaded != 0 && ng_target != ng_loaded && ng_from == ng_loaded && !ng_quit;
}

static void tell_gain(int kind, int index) {
    MGain m;
    ng_head(&m.h, K_GAIN, 0);
    m.gain = (u8)kind;
    m.index = (u16)index;
    ng_tell(&m, sizeof m);
}

int net_gain(int kind, int index) {
    static int last_kind, last_index, last_frame;
    if (net_progress() == NULL) return 0;
    if (ng_applying) return 1;
    if (kind != NET_GAIN_CRYSTAL && kind != NET_GAIN_GARG) {   /* called for each hero in turn */
        if (kind == last_kind && index == last_index && host_frame_number() == last_frame) return 1;
        last_kind = kind;
        last_index = index;
        last_frame = host_frame_number();
    }
    ng_gain(kind, index);
    tell_gain(kind, index);
    return 1;
}

int net_was_called_away(void) { return ng_called_away; }

/* the heroes of this PC into their save files, wherever they are; last: they leave the game now */

void ng_save_heroes(void) {
    int i;
    ng_save_at = 0.0;
    if (game_mode == MG_PLAYER_SELECT || pc_in_level()) return;   /* a level is saved once it is completed */
    for (i = 0; i < NPLAYERS; i++) {
        Player* p = &players[i];
        if (!(ng_members & (1 << i)) || !(active_players & (1 << i)) || p->state == 0 || p->state == 2 || p->state == 3 || is_sumner(p)) continue;
        if (p->state == FALLEN || p->state == DYING_HERO || p->health <= 0.0f) {
            continue;   /* what they keep is in their file already (pc_autosave_level) */
        }
        pc_autosave(i);
    }
    ng_test_own("saved");
}

void net_wave_finished(int world, int level) {
    int i;
    if (net_progress() == NULL) return;
    ng_gain(NET_GAIN_WAVE, world << 8 | level);
    if (!net_guest()) tell_gain(NET_GAIN_WAVE, world << 8 | level);
    for (i = 0; i < NPLAYERS; i++)
        if (ng_h[i].known && ng_h[i].m.h.seq == ng_loaded) ng_h[i].hero.save.waves[ng_h[i].hero.character][world] |= 1 << level;
}

static void send_hero(int num) {
    static MHero m;
    Player* p = &players[num];
    memset(&m, 0, sizeof m);
    ng_head(&m.h, K_HERO, num);
    m.character = (s16)p->character;
    m.class_id = (s16)p->class_id;
    m.sumner = is_sumner(p);
    m.shards = p->shards;
    m.runes = p->runes;
    get_stats(p, &m.s);
    m.save = p->save;
    m.save.stuff[p->character].gold = p->gold;
    m.save.stuff[p->character].keys = p->keys;
    m.save.stuff[p->character].potions = m.s.potions;
    m.save.atts[p->character].exp = p->exp;
    m.save.atts[p->character].health = p->health;
    ng_tell(&m, sizeof m);
    if (!(ng_members & (1 << num))) ng_test_own("enters");
    ng_h[num].hero_sent = 1;
    ng_members |= 1 << num;
    ng_h[num].sent_character = p->character;
    ng_h[num].sent_progress = progress_sum(p);
    ng_h[num].sent_class = p->class_id;
}

/* ---- team combos ----
 * The hero who starts one is `p`, the one they take is p->grab_partner, with hud_flags 0x10 (carried) or 0x40 (thrown, or
 * ridden by a dwarf). Every PC plays it by itself: the starter's owner says in each move who is taken (combo_word), and the
 * others do the same with the heroes they show. What it hits counts on the PC of the hero who hits, as ever. The taken
 * hero's PC may have to refuse (they fall, are gone): then its word stays out, and the others let go after COMBO_WAIT. */
#define COMBO_WAIT 1.0
#define COMBO_STARTS(action) ((action) == 88 || (action) == 89)
static u8 combo_word(const Player* p) {   /* 0; the partner's slot + 1; 0x80 and the starter's slot + 1 for the one who is taken */
    const Player* q = p->grab_partner;
    if (q == NULL) return 0;
    if (p->hud_flags & COMBO_HELD) return (u8)(0x80 | (q->index + 1));
    return q->hud_flags & COMBO_HELD ? (u8)(q->index + 1) : 0;
}

/* both go on by themselves; also when one of them is about to be taken out of the level: the other may hang on their hand */
void net_combo_break(int num) {
    Player* pair[2];
    int i, back;
    for (i = 0; i < NPLAYERS; i++)
        if (players[i].grab_pending == &players[num]) players[i].grab_pending = NULL;
    pair[0] = &players[num];
    pair[1] = pair[0]->grab_partner;
    pair[0]->grab_pending = NULL;
    if (pair[1] == NULL) return;
    i = pair[pair[0]->hud_flags & COMBO_HELD ? 1 : 0]->char_type;
    back = i != 0 && i != 4;   /* as pmotion.c lets go: a warrior's and a dwarf's partner has moved on since */
    for (i = 0; i < 2; i++) {
        Player* p = pair[i];
        if ((p->hud_flags & 0x20) && !(p->damagetype & 0x4000) && p->node != NULL) PlayerUnsetParent(p, back);
        p->hud_flags &= ~0xD0;
        p->grab_partner = NULL;
        p->grab_pending = NULL;
    }
    host_log("online: the team combo of heroes %d and %d is broken off\n", pair[0]->index + 1, pair[1]->index + 1);
}

static int can_be_taken(const Player* p, const Player* q) {
    if (q->state != 1 || q->node == NULL || q->grab_partner != NULL || (q->hud_flags & (COMBO_HELD | 0x20)) ||
        ng_dist2(p->pos, q->pos) > SNAP_DIST * SNAP_DIST) return 0;
    if (net_remote(q->index)) return 1;   /* their own PC decides */
    return q->health > 0.0f && !(q->flags & 0x400) && q->floor_wobj != NULL && q->trans_count <= 0 && q->action < 0x6B &&
           !(q->action >= 0x54 && q->action < 0x5B);
}

/* pmotion.c, before a hero's combo goes on: another PC's hero takes whom their owner said */
void net_combo_partner(struct Player* p) {
    int num = p->index;
    if (!net_remote(num)) {   /* two who asked each other in the same moment: the first one's counts */
        const Player* q = p->grab_pending;
        if (q != NULL && (p->grab_partner != NULL || (p->hud_flags & COMBO_HELD) || q->grab_partner != NULL || (q->hud_flags & COMBO_HELD)))
            p->grab_pending = NULL;
        return;
    }
    p->grab_pending = NULL;
    if (ng_h[num].puppet && COMBO_STARTS(p->action) && p->grab_node != NULL && p->grab_partner == NULL && !(p->hud_flags & (COMBO_HELD | 0x20))) {
        int k = ng_h[num].combo;
        if (k == 0 || k > NPLAYERS || k == num + 1 || !can_be_taken(p, &players[k - 1])) return;
        p->grab_pending = &players[k - 1];
        p->powsub = 0.0f;   /* their power is told with their moves */
        host_log("online: hero %d starts a team combo with hero %d\n", num + 1, k);
    }
}

/* points a hero of this PC earns for their partner too: 1 when these went to the partner's own PC */
int net_combo_xp(int from, int num, int xp) {
    MAmount m;
    if (!net_on()) return 0;
    if (net_remote(from)) return 1;
    if (!net_remote(num)) return 0;
    ng_head(&m.h, K_XP, num);
    m.amount = (f32)xp;
    if (xp > 0) ng_tell_owner(num, &m, sizeof m);
    return 1;
}

static void combos_frame(void) {   /* a combo goes on only while the PCs of both heroes say so */
    static double agreed[NPLAYERS];
    double now = host_seconds();
    int i, k;
    for (i = 0; i < NPLAYERS; i++) {
        const Player* q = players[i].grab_partner;
        if (q == NULL || !(q->hud_flags & COMBO_HELD) || (players[i].hud_flags & COMBO_HELD)) {
            agreed[i] = now;
            continue;
        }
        k = q->index;
        if ((!net_remote(i) || ng_h[i].combo == k + 1) && (!net_remote(k) || ng_h[k].combo == (0x80 | (i + 1)))) agreed[i] = now;
        else if (now - agreed[i] > COMBO_WAIT) net_combo_break(i);
    }
}

/* the hero that stands here for them is another one than their PC says now: another class, color or saved hero */
int ng_looks_old(int num) {
    const Player* p = &players[num];
    const MHero* m = &ng_h[num].hero;
    return p->character != m->character || p->class_id != (m->class_id & (NUM_COLORS - 1)) ||
           memcmp(p->save.name, m->save.name, sizeof p->save.name) != 0;
}

void ng_puppet_remove(int num, const char* why) {
    if (!ng_h[num].puppet) return;
    host_log("online: hero %d leaves the level here (%s)\n", num + 1, why);
    if (BossCritInst != NULL && BossCritInst->hdr != NULL) {
        Critter* c;
        for (c = BossCritInst; c != NULL; c = c->child)
            if (c->grabpidx == num) {
                PlayerUnsetGrabbed(&players[num]);
                c->grabpidx = -1;
            }
    }
    net_combo_break(num);
    players[num].keys = 0;   /* they stay with their owner */
    if (players[num].state != 0) inactivate_player(num);
    controls_net_slot(num, 0);
    players[num].state = 0;
    ng_h[num].puppet = 0;
}

void ng_place(Player* p, const f32* pos, f32 yaw) {
    f32 m[16];
    p->pos[0] = pos[0];
    p->pos[1] = pos[1];
    p->pos[2] = pos[2];
    p->angles[1] = yaw;
    p->move_yaw = yaw;
    CreateYPRMatrix(m, p->angles);
    CopyMat3(m, p->mat);
    p->floor_base = pos[1];
    UpdatePlayerWorldMat(p, 1);
}

static void puppet_add(int num, int with_us) {   /* with_us: at the start of the level, where the game puts them */
    Hero* h = &ng_h[num];
    Player* p = &players[num];
    int again = p->state == FALLEN;
    if (!again) {
        clear_player(num, 1);
        controls_net_slot(num, 1);
    }
    p->index = num;
    if (num == ng_quest && BossType >= 0 && QuestItemState >= 1 && QuestItemState <= 3) p->quest_state = 1;
    p->save = h->hero.save;
    p->save.atts[h->hero.character].exp = h->hero.s.exp;
    p->save_backup = p->save;
    if (h->told_character == h->hero.character + 1) p->save_backup.atts[h->hero.character].exp = h->told_exp;   /* a new level since: told once */
    p->hidden_code = NULL;
    p->character = h->hero.character;
    LoadPlyrData(num, p->character, 0);
    player_get_from_save(p, h->hero.character);
    p->class_id = h->hero.class_id & (NUM_COLORS - 1);
    ng_put_stats(p, &h->hero.s);
    p->motion_state = 0;
    p->health = h->m.health > 1.0f ? h->m.health : 1.0f;
    h->puppet = 1;
    activate_player(num);
    if (game_mode != MG_PLAY) {   /* the level is being set up: gamemain.c loads its heroes the same way */
        load_player_geo(num);
        add_target(p->mat);
        p->prev_state = 0;
    }
    p->exit_dest = game_wave;
    ng_put_stats(p, &h->hero.s);
    p->health = h->m.health > 1.0f ? h->m.health : 1.0f;
    if (with_us) {
        memset(&h->m, 0, sizeof h->m);
        h->bar = 0;
        h->revive = 0;
        h->m.state = 1;
        h->m.health = p->health;
        memcpy(h->m.pos, p->pos, 12);
        h->m.yaw = h->m.camyaw = p->move_yaw;
        memset(h->vel, 0, sizeof h->vel);
        h->at = 0.0;
        UpdatePlayerWorldMat(p, 1);
    } else {
        ng_place(p, h->m.pos, h->m.yaw);
    }
    setup_player_display(num);
    h->edges_known = 0;
    host_log("online: hero %d (%d, level %d) joins the level here at %.1f %.1f %.1f\n", num + 1, (int)p->character, (int)p->level,
             p->pos[0], p->pos[1], p->pos[2]);
}

/* the level is set up, its first picture not drawn yet: whoever starts it together with this PC stands here from the first
 * moment, and so does whoever is in it already */
void ng_puppets_start(void) {
    double now = host_seconds();
    int i, along = ng_started == ng_loaded && !ng_resuming && !ng_came_back ? ng_together : 0;
    ng_together = 0;
    ng_started = 0;
    if (!ng_ready || start_of_stage == 0) return;
    for (i = 0; i < NPLAYERS; i++) {
        Hero* h = &ng_h[i];
        if (!net_remote(i) || !online_here(i) || !h->known || h->puppet || players[i].state != 0) continue;
        if (h->at > 0 && now - h->at < HERO_LOST && h->m.h.seq == ng_loaded) {
            if (h->m.state == 1 || h->m.state == 4) puppet_add(i, 0);
        } else if ((along >> i & 1) && ng_loads_too(i)) {
            puppet_add(i, 1);
            h->awaited = now + 6.0;
        }
    }
}

void ng_puppets_frame(void) {
    double now = host_seconds();
    int i;
    combos_frame();
    for (i = 0; i < NPLAYERS; i++) {
        Hero* h = &ng_h[i];
        Player* p = &players[i];
        int fresh = net_remote(i) && h->at > 0 && now - h->at < HERO_LOST && h->m.h.seq == ng_loaded;
        if (h->awaited != 0.0) {
            if (h->puppet && !fresh && net_remote(i) && online_here(i) && now < h->awaited) continue;
            h->awaited = 0.0;
        }
        if (h->puppet && !fresh && !end_of_stage) {
            ng_puppet_remove(i, !net_on() || (!net_guest() && !net_owner(i)) ? "gone" : "not here");
            continue;
        }
        if (!fresh || !ng_may_appear()) continue;
        if ((!h->puppet || p->state == FALLEN) && h->known && (h->m.state == 1 || h->m.state == 4) &&
            MBBackgroundLoading() == 0) {
            puppet_add(i, 0);
        } else if (h->puppet && h->m.state == DYING_HERO && (p->state == 1 || p->state == 4)) {
            net_combo_break(i);
            p->state = DYING_HERO;
            p->just_killed = 4;
            p->health = 0.0f;
        } else if (h->puppet && h->m.state == FALLEN && (p->state == 1 || p->state == 4)) {
            net_combo_break(i);
            p->health = 0.0f;
            kill_player(i);
        } else if (h->puppet && p->state == 1) {
            p->health = h->m.health;
            p->power_target = h->m.power;
            if (p->node != NULL && (p->node->flags & 2) && p->prev_state == 1) {
                host_log("online: hero %d was hidden here\n", i + 1);
                p->prev_state = 0;   /* do_players shows them */
            }
        }
        if (start_of_stage != 0 && h->puppet && p->state == 1 && ng_dist2(p->pos, h->m.pos) > 0.01f)
            ng_place(p, h->m.pos, h->m.yaw);   /* nobody walks yet: where their own PC has put them */
        if (h->puppet && h->stats_new && (p->state == 1 || p->state == 4)) {
            ng_put_stats(p, &h->hero.s);
            h->stats_new = 0;
        }
        if (h->puppet && p->state == 1) {
            h->told_character = p->character + 1;
            h->told_exp = p->save_backup.atts[p->character].exp;
        }
    }
}

int pc_item_bar(int num);   /* player.c */
/* this PC's heroes, every frame */
void ng_send_moves(void) {
    double now = host_seconds();
    int i, k;
    for (i = 0; i < NPLAYERS; i++) {
        Hero* h = &ng_h[i];
        Player* p = &players[i];
        PLAYERCONTROL* c = &PlayerControl[i];
        MMove m;
        MMoveBar mb;
        Stats s;
        const f32* cam;
        u32 e;
        if (!ng_local(i) || !(active_players & (1 << i)) || p->state == 0 || p->state == 2 || p->state == 3) continue;
        if (!ng_ready || game_mode != MG_PLAY || start_of_stage == 1) continue;   /* 1: not even here is the hero seen yet */
        if (pc_spectating(i)) {
            static double said[NPLAYERS];
            h->hero_sent = 0;   /* the whole hero again when they are back */
            if (now - said[i] < 0.2) continue;
            said[i] = now;
            memset(&mb, 0, sizeof mb);
            ng_head(&mb.m.h, Q_HERO, i);
            mb.m.h.seq = 0;
            mb.m.clock = (u32)(now * 1000.0);
            mb.m.state = WATCHING;
            mb.m.health = p->health;
            net_send_quick(net_guest() ? 0 : -1, &mb, sizeof mb);
            continue;
        }
        if (!h->hero_sent || h->sent_character != p->character || h->sent_class != p->class_id) send_hero(i);
        get_stats(p, &s);
        if (now - h->stats_at > 0.5) {   /* at once when it changed, and again every 3 s: one that was missed puts itself right */
            f32 health = h->sent.health;
            if (h->sent_progress != progress_sum(p)) send_hero(i);
            h->sent.health = s.health;   /* the moves carry it */
            if (memcmp(&h->sent, &s, sizeof s) || now - h->stats_at > 3.0) {
                MStats ms;
                ng_head(&ms.h, K_STATS, i);
                ms.s = s;
                ng_tell(&ms, sizeof ms);
                h->sent = s;
                h->stats_at = now;
            } else {
                h->sent.health = health;
            }
        }
        e = (u32)c->edges & ACTION_BITS & ~0xFFu;
        if (e) {
            for (k = EDGES - 1; k > 0; k--) h->edges[k] = h->edges[k - 1];
            h->edges[0] = e;
            h->nedges++;
        }
        memset(&m, 0, sizeof m);
        ng_head(&m.h, Q_HERO, i);
        m.clock = (u32)(now * 1000.0);
        m.state = (u8)p->state;
        m.action = (s16)p->action;
        m.health = p->health;
        m.power = p->power_target;
        m.pos[0] = p->pos[0];
        m.pos[1] = p->pos[1];
        m.pos[2] = p->pos[2];
        m.yaw = p->move_yaw;
        m.levels = (u32)c->levels & ACTION_BITS;
        m.nedges = h->nedges;
        memcpy(m.edges, h->edges, sizeof m.edges);
        m.joyang = c->joyang;
        m.joymag = c->joymag;
        m.fireang = c->fireang;
        m.firemag = c->firemag;
        cam = party_camera(i, MboxWinPtr->worldcammat.mat);
        m.camyaw = atan2(cam[8], cam[10]) + PI;
        m.mouse = (u8)pc_mouse_aimed[i];
        m.mouseyaw = pc_mouse_world_yaw[i];
        mb.m = m;
        mb.bar = (u8)pc_item_bar(i);
        mb.combo = combo_word(p);
        mb.revive = (u8)coop_revive_sent(i);
        mb.hits = (u8)coop_hits(i);
        for (k = 0; k < NPLAYERS; k++) mb.revived[k] = (u8)coop_revived(k);
        net_send_quick(net_guest() ? 0 : -1, &mb, sizeof mb);
    }
}

/* another PC's player watched a moment ago: their hero is still in the match, and goes along to the next level */
int ng_watches(int num, double within) {
    return net_remote(num) && ng_h[num].at > 0 && ng_h[num].m.state == WATCHING && host_seconds() - ng_h[num].at < within;
}
int net_watchers(void) {
    int i;
    if (!net_on()) return 0;
    for (i = 0; i < NPLAYERS; i++)
        if (ng_watches(i, HERO_LOST)) return 1;
    return 0;
}

int net_item_bar(int num) { return net_remote(num) && ng_h[num].puppet ? ng_h[num].bar : 0; }

int net_revive(int num) { return net_remote(num) && ng_h[num].puppet && ng_h[num].m.state == FALLEN ? ng_h[num].revive : 0; }

void ng_got_move(const MMove* m, int bar, int combo, int revive) {
    Hero* h = &ng_h[m->h.slot];
    f32 dt;
    int k, jump;
    if (!net_remote(m->h.slot)) return;
    if (h->at > 0 && h->m.h.seq == m->h.seq && (s32)(m->clock - h->m.clock) <= 0 && host_seconds() - h->at < 1.0) return;
    dt = (m->clock - h->m.clock) * 0.001f;
    jump = h->at <= 0 || h->m.h.seq != m->h.seq || dt <= 0.0f || dt > 0.5f || ng_dist2(m->pos, h->m.pos) > SNAP_DIST * SNAP_DIST;
    for (k = 0; k < 3; k++) {
        f32 v = jump ? 0.0f : (m->pos[k] - h->m.pos[k]) / dt;
        h->vel[k] = jump ? 0.0f : h->vel[k] + 0.4f * (v - h->vel[k]);
    }
    if (m->joymag < 0.1f && h->m.joymag < 0.1f) h->vel[0] = h->vel[1] = h->vel[2] = 0.0f;
    h->m = *m;
    h->bar = (u8)bar;
    h->combo = (u8)combo;
    h->revive = (u8)revive;
    h->at = host_seconds();
}

/* what the other PCs' heroes press, as their owners said */
void ng_puppet_controls(void) {
    int i, k;
    for (i = 0; i < NPLAYERS; i++) {
        Hero* h = &ng_h[i];
        PLAYERCONTROL* c = &PlayerControl[i];
        u32 e = 0;
        if (!h->puppet) continue;
        k = (u8)(h->m.nedges - h->edges_seen);
        if (!h->edges_known) k = 0;
        h->edges_known = 1;
        h->edges_seen = h->m.nedges;
        for (k = k > EDGES ? EDGES : k; k > 0; k--) e |= h->m.edges[k - 1];
        c->inactive = 0;
        c->levels = (s32)h->m.levels;
        c->edges = c->repedges = (s32)e;
        c->special = 0;
        c->joyang = h->m.joyang;
        c->joymag = h->m.joymag;
        c->fireang = h->m.fireang;
        c->firemag = h->m.firemag;
        pc_mouse_aimed[i] = h->m.mouse;
        pc_mouse_world_yaw[i] = h->m.mouseyaw;
    }
}

/* ---- damage ---- */
void net_enemies_run(int on) { ng_in_enemies = on; }

int net_damage_player(int num, float amount, int sound, int type, const float* dir) {
    MHurt m;
    if (net_on() && host_seconds() < ng_safe_until) return 0;
    if (!net_on() || ng_applying) return -2;
    if (ng_local(num)) return net_guest() && ng_in_enemies ? 0 : -2;
    if (net_guest() || !ng_in_enemies || players[num].state != 1) return 0;
    memset(&m, 0, sizeof m);
    ng_head(&m.h, K_HURT, num);
    m.amount = amount;
    m.sound = sound;
    m.type = type;
    if (dir != NULL) {
        memcpy(m.dir, dir, 12);
        m.has_dir = 1;
    }
    ng_tell_owner(num, &m, sizeof m);
    return 0;
}

/* a guest sees another PC's hero hit something: the hit counts elsewhere (the host shows it when it hears of it), but its
 * sparks are shown here too */
int net_shows_hit(int num) { return net_guest() && num >= 0 && net_remote(num); }

int net_damage_enemy(struct Enemy* e, float amount, int num, int type, float* pos, float* dir, int effects) {
    int slot = e - enemies;
    MHit m;
    if (!net_on() || ng_applying) return -2;
    if (!ng_decides(num)) return e->state == 1 || e->state == 7 ? 0 : -1;
    if (!net_guest()) return -2;
    if (ng_e[slot].mine < 0) return -1;
    memset(&m, 0, sizeof m);
    ng_head(&m.h, K_HIT, num);
    m.enemy = (s16)slot;
    m.gen = (u8)ng_e[slot].mine;
    m.amount = amount;
    m.type = type;
    if (dir != NULL) {
        memcpy(m.dir, dir, 12);
        m.has_dir = 1;
    }
    ng_tell(&m, sizeof m);
    ng_e[slot].hit_at = host_seconds();
    return -2;
}

void net_awards(int on) { ng_awarding = on; }
static f32 s_xp_owed[NPLAYERS];   /* the other PCs' heroes' parts of this frame's hits: one message for all of them */
int net_give_xp(int num, float xp) {
    if (!net_remote(num)) return 0;
    if (ng_awarding) s_xp_owed[num] += xp;
    return 1;
}
void ng_tell_xp(void) {
    int i;
    for (i = 0; i < NPLAYERS; i++) {
        MAmount m;
        if (s_xp_owed[i] > 0.0f && net_on() && net_remote(i)) {
            ng_head(&m.h, K_XP, i);
            m.amount = s_xp_owed[i];
            ng_tell_owner(i, &m, sizeof m);
        }
        s_xp_owed[i] = 0.0f;
    }
}

void net_heal(int from, int num, float amount) {
    MAmount m;
    if (!ng_decides(from) || !net_remote(num) || ng_applying) return;
    ng_head(&m.h, K_HEAL, num);
    m.amount = amount;
    ng_tell_owner(num, &m, sizeof m);
}

int net_give_gold(int num, int gold) {
    MAmount m;
    if (!net_remote(num)) return 0;
    ng_head(&m.h, K_COINS, num);
    m.amount = (f32)gold;
    ng_tell_owner(num, &m, sizeof m);
    return 1;
}
