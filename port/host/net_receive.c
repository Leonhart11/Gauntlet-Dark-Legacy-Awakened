/* Online play, the game's side: the messages that come in (see net_game.c). */
#include "net_shared.h"

/* ---- messages come in ---- */
#include "net_check.h"

/* check_message, for what can only be told in the level the message is about. 0: it is dropped, and not passed on */
static int item_message_ok(const Head* h, int size) {
    const MItem* m = (const MItem*)h;
    const struct item* item;
    int kind, value;
    if (h->kind == K_NEW) {
        const MNew* n = (const MNew*)h;
        const struct iteminfo* info;
        if (size < (int)sizeof *n || n->info < 0 || n->info >= WorldInfo.niteminfos || NumItems >= MaxItems - 16) return 0;
        info = &WorldInfo.iteminfo[n->info];
        if (info->type != 1) return 1;
        kind = info->info.subtype;
        value = n->value;
        if (kind == 4 && (n->properties < 0 || n->properties > 4)) return 0;   /* a potion's kind */
    } else if (h->kind == K_OPEN || h->kind == K_DAMAGE) {
        return size >= (int)sizeof *m && m->index >= -1 && m->index < WorldInfo.niteminfos;
    } else if (h->kind == K_GRAB) {
        if (size < (int)sizeof *m) return 0;
        item = ng_find_item(m->id);
        if (item == NULL || item->info->type != 1) return 1;
        kind = item->info->info.subtype;
        value = m->type;
    } else return 1;
    /* which rune, legend item, crystal or gargoyle item it is */
    return kind == 10 || kind == 13 ? value >= 0 && value < 16 : kind == 15 ? value >= 0 && value < 9 : kind == 16 ? value >= 0 && value < 3 : 1;
}

static void apply_level_event(int peer, const Head* h, int size) {
    int num = h->slot;
    ng_applying++;
    switch (h->kind) {
    case K_HIT: {
        const MHit* m = (const MHit*)h;
        Enemy* e = &enemies[m->enemy];
        f32 dir[3];
        if (net_guest() || size < (int)sizeof *m || net_owner(num) != peer || m->enemy < 0 || m->enemy >= ENEMY_SLOTS) break;
        if (e->state == 0 || e->state == 8 || ng_e[m->enemy].gen != m->gen) break;
        memcpy(dir, m->dir, 12);
        damage_enemy(e, m->amount, num, m->type, NULL, m->has_dir ? dir : NULL, 1);
        break;
    }
    case K_CHIT: {
        const MCHit* m = (const MCHit*)h;
        if (!net_guest() && size >= (int)sizeof *m && net_owner(num) == peer && (m->critter < CRITTERS || m->critter == BOSS)) ng_hit_critter(m);
        break;
    }
    case K_SHOT: {
        const MShot* m = (const MShot*)h;
        if (!net_guest() || size < (int)sizeof *m || m->enemy < 0 || m->enemy >= ENEMY_SLOTS) break;
        if (enemies[m->enemy].state == 1 && ng_e[m->enemy].mine == m->gen && enemies[m->enemy].type >= 0 && enemies[m->enemy].type < 28) {   /* EnemyMissileInfo */
            f32 to[3], from[3];
            memcpy(to, m->to, 12);
            memcpy(from, m->from, 12);
            EnemyStartMissile(&enemies[m->enemy], to, from, m->shot);
        }
        break;
    }
    case K_FELL:
        if (net_guest() && size >= (int)sizeof(MFell)) ng_got_fell((const MFell*)h);
        break;
    case K_LAVA: {
        const MLava* m = (const MLava*)h;
        if (net_guest() && size >= (int)sizeof *m) {
            f32 from[3], to[3];
            memcpy(from, m->from, 12);
            memcpy(to, m->to, 12);
            lava_throw(from, to, m->flight);
        }
        break;
    }
    default:
        if (h->kind < K_LOGGED || !item_message_ok(h, size)) break;
        ng_apply_item(h, size);
        if (ng_replaying) break;
        if (net_guest()) ng_log_it(h, size);
        else ng_tell_but(peer, h, size);   /* a guest's hero did it: the others and the log */
        break;
    }
    ng_applying--;
}

/* ---- friends beside a guest ---- */
void ng_tell_seats(void) {
    MSeat m;
    int i;
    memset(&m, 0, sizeof m);
    m.h.kind = K_SEAT;
    for (i = 0; i < NPLAYERS; i++) m.owner[i] = ng_seat[i];
    net_send(-1, &m, sizeof m);
}

/* host: whoever had this slot is gone from everybody's level */
void ng_hero_gone(int i) {
    Head gone;
    host_log("online: player %d is gone\n", i + 1);
    ng_note(6.0, "%s left the game", ng_hero_name(i));
    online_peer(i, 0);
    ng_head(&gone, K_LEFT, i);
    ng_tell(&gone, sizeof gone);
    ng_puppet_remove(i, "gone");
    ng_h[i].known = 0;
    ng_h[i].at = 0;
}

static void got_seats(int peer, const MSeat* m) {
    int i, n = 0;
    if (net_guest()) {
        for (i = 1; i < NPLAYERS; i++) {
            int owner = m->owner[i] < NPLAYERS ? m->owner[i] : 0;
            if (owner == ng_seat[i]) continue;
            if (owner == net_slot()) {
                ng_puppet_remove(i, "a friend here takes the place");
                memset(&ng_h[i], 0, sizeof ng_h[i]);
                ng_seat_idle[i] = 0;
                host_log("online: player %d is a friend beside this one\n", i + 1);
            } else if (ng_seat[i] == net_slot() && game_mode == 0x8009 && (active_players & (1 << i))) {
                controls_net_slot(i, 0);   /* the waiting room: the place is somebody else's now */
            }
            ng_seat[i] = (u8)owner;
        }
        return;
    }
    if (!net_connected(peer) || peer == 0) return;
    for (i = 1; i < NPLAYERS; i++) {
        if (ng_seat[i] != peer) continue;
        if (m->back >> i & 1) {
            ng_hero_gone(i);
            ng_seat[i] = 0;
        } else n++;
    }
    for (i = 1; i < NPLAYERS && i < online_max() && n < m->want; i++) {   /* (also while new players are kept out: their PC is in the match) */
        if (ng_seat[i] != 0 || net_connected(i) || ng_h[i].puppet || (active_players & (1 << i)) || pc_pad_port_used(i)) continue;
        net_reserve(i, 1);
        if (net_connected(i)) continue;   /* a PC came in this very moment */
        memset(&ng_h[i], 0, sizeof ng_h[i]);
        ng_seat[i] = (u8)peer;
        online_friend(i, peer);
        n++;
        host_log("online: player %d is a friend beside player %d\n", i + 1, peer + 1);
    }
    ng_tell_seats();
}

/* a guest: a seat nobody plays in goes back to the host */
void ng_seats_frame(void) {
    double now = host_seconds();
    int i;
    for (i = 1; i < NPLAYERS; i++) {
        if (ng_seat[i] != net_slot()) continue;
        if ((active_players & (1 << i)) || pc_pad_port_used(i)) ng_seat_idle[i] = 0;
        else if (ng_seat_idle[i] == 0) ng_seat_idle[i] = now;
        else if (now - ng_seat_idle[i] > 5.0) {
            MSeat m;
            memset(&m, 0, sizeof m);
            m.h.kind = K_SEAT;
            m.h.slot = (u8)net_slot();
            m.back = (u8)(1 << i);
            net_send(0, &m, sizeof m);
            ng_seat_idle[i] = now;
            ng_members &= ~(1 << i);
            host_log("online: player %d's place is given back\n", i + 1);
        }
    }
}

void net_seat_back(int num) {
    MSeat m;
    if (!net_guest() || num <= 0 || num >= NPLAYERS || ng_seat[num] != net_slot()) return;
    memset(&m, 0, sizeof m);
    m.h.kind = K_SEAT;
    m.h.slot = (u8)net_slot();
    m.back = (u8)(1 << num);
    net_send(0, &m, sizeof m);
    ng_seat[num] = 0;          /* whoever presses Start next asks for a new one, which the host hears after this */
    ng_seat_idle[num] = 0;
    ng_seat_asked = 0;
    ng_members &= ~(1 << num);
    host_log("online: player %d's place is given back\n", num + 1);
}

static void got_message(int peer, const u8* data, int size) {
    const Head* h = (const Head*)data;
    int num = h->slot;
    if (size < (int)sizeof *h || num >= NPLAYERS) return;
    if (h->kind == NET_K_GEAR || h->kind == NET_K_SCENE) {
        online_message(peer, data, size);
        return;
    }
    if (h->kind == NET_K_PAUSE) {
        if (size >= (int)sizeof(MPause)) ng_got_pause(peer, (const MPause*)data);
        return;
    }
    if (h->kind == NET_K_PARTY) {
        if (size >= (int)sizeof(MParty) && net_guest()) ng_heroes = *(const MParty*)data;
        return;
    }
    if (h->kind == NET_K_TRIALS) {
        if (size >= (int)sizeof(MTrials) && peer >= 0 && peer < NET_PEERS) ng_got_trials(peer, (const MTrials*)data);
        return;
    }
    if (h->kind == NET_K_TRIAL_EVENT) {
        const MTrialEvent* m = (const MTrialEvent*)data;
        if (size >= (int)sizeof *m && ng_in_level()) tm_event(peer, m->what, m->who, m->slot, m->a, m->at);
        return;
    }
    if (h->kind == NET_K_REWARDS) {
        const MRewards* m = (const MRewards*)data;
        u16 steps[REWARDS_SENT];
        if (size < (int)sizeof *m || !net_remote(num) || (!net_guest() && net_owner(num) != peer)) return;
        if (!net_guest()) ng_tell_but(peer, data, size);
        memcpy(steps, m->steps, sizeof steps);
        rewards_got(num, steps, m->endless, m->potions);
        if (ng_h[num].puppet) PlayerUpdateAtts(&players[num], players[num].character, NULL);   /* a stat above 999 */
        ng_rewards_of[num] = (signed char)(net_owner(num) + 1);
        return;
    }
    if (h->kind == NET_K_ACHIEVE) {
        if (size < (int)sizeof(MAchieve) || !net_remote(num) || (!net_guest() && net_owner(num) != peer)) return;
        if (!net_guest()) ng_tell_but(peer, data, size);
        achieve_heard(num, ((const MAchieve*)data)->bits);
        prestige_set(num, ((const MAchieve*)data)->stars);
        return;
    }
    if (h->kind == NET_K_VOICE) {
        if (size < (int)sizeof(MVoice) || !net_remote(num) || (!net_guest() && net_owner(num) != peer)) return;
        if (!net_guest()) ng_tell_but(peer, data, size);
        ng_got_voice((const MVoice*)data);
        return;
    }
    if (h->kind > K_BOUND) {
        if (h->seq != ng_target && (h->seq != ng_loaded || !ng_ready || game_mode != MG_PLAY)) return;
        if (!ng_ready || ng_loaded != h->seq || game_mode != MG_PLAY || ng_resuming) {
            if (h->kind == K_LAVA || h->kind == K_FELL) return;
            ng_keep(&ng_pend, &ng_pend_size, &ng_pend_cap, data, size);
            return;
        }
        apply_level_event(peer, h, size);
        return;
    }
    switch (h->kind) {
    case K_LEVEL: {
        const MLevel* m = (const MLevel*)data;
        if (!net_guest() || size < (int)sizeof *m) break;
        if (h->seq == ng_target) {   /* it was announced; what the party has may have grown since */
            ng_progress = m->progress;
            break;
        }
        ng_target = h->seq;
        ng_target_wave = m->wave;
        ng_from = m->from;
        ng_quit = m->quit;
        ng_quest = m->quest;
        ng_called_at = host_seconds();
        ng_progress = m->progress;
        ng_log_size = 0;
        ng_seed = m->seed;
        ng_party_size = m->party;
        ng_back.wave = m->back_wave;
        ng_back.hero = m->back_hero & (NPLAYERS - 1);
        memcpy(ng_back.pos, m->back, 12);
        g_coop.revive = m->revive;
        g_coop.shared_loot = m->shared_loot;
        g_coop.shared_xp = m->shared_xp;
        g_coop.veteran = m->veteran;
        g_coop.hero_collision = m->hero_collision;
        g_coop.multiplayer = m->multiplayer > 2 ? 0 : m->multiplayer;
        ng_pend_size = 0;
        host_log("online: the host is in level %03X, number %d, hero collision %d, multiplayer mode %d\n", (int)m->wave, ng_target, g_coop.hero_collision, g_coop.multiplayer);
        break;
    }
    case K_HERO:
        if (size < (int)sizeof(MHero) || !net_remote(num) || (!net_guest() && net_owner(num) != peer)) break;
        ng_h[num].hero = *(const MHero*)data;
        ng_h[num].known = 1;
        if (ng_h[num].puppet && !ng_looks_old(num)) {   /* its counts, for the pop-ups */
            const PlayerCharSave* c = &ng_h[num].hero.save.stuff[players[num].character];
            PlayerCharSave* to = &players[num].save.stuff[players[num].character];
            memcpy(to->crystals, c->crystals, sizeof to->crystals);
            memcpy(to->garg_items, c->garg_items, sizeof to->garg_items);
            to->runes = c->runes;
            to->shards = c->shards;
            to->legend_items = c->legend_items;
            memcpy(&players[num].save.atts[players[num].character].fight_add, &ng_h[num].hero.save.atts[players[num].character].fight_add, 4 * sizeof(f32));
            PlayerUpdateAtts(&players[num], players[num].character, NULL);
            players[num].runes = ng_h[num].hero.runes;
            players[num].shards = ng_h[num].hero.shards;
            ng_h[num].stats_new = 1;   /* puppets_frame */
        }
        if (!ng_h[num].greeted) {
            ng_h[num].greeted = 1;
            if (net_guest() && num == 0) ng_note(6.0, "You are in the game of %s", ng_hero_name(num));
            else if (net_guest() && host_seconds() - ng_joined_at < 3.0) ng_note(6.0, "%s is here too", ng_hero_name(num));
            else ng_note(6.0, "%s joined the game", ng_hero_name(num));
        }
        if (!net_guest()) ng_tell_but(peer, data, size);
        if (ng_h[num].puppet && ng_looks_old(num)) ng_puppet_remove(num, "another hero");   /* puppets_frame puts the new one there */
        break;
    case K_GAIN: {
        const MGain* m = (const MGain*)data;
        if (size < (int)sizeof *m || (m->gain != NET_GAIN_WAVE && m->gain > NET_GAIN_LEGEND) || (m->gain != NET_GAIN_WAVE && m->index > 15)) break;
        ng_gain(m->gain, m->index);
        if (!net_guest()) ng_tell_but(peer, data, size);
        break;
    }
    case K_NAME:
    case K_LOBBY:
    case K_SAY:
    case K_READY:
        online_message(peer, data, size);
        break;
    case K_LEFT:
        if (!net_guest() || !net_remote(num)) break;
        ng_note(6.0, "%s left the game", ng_hero_name(num));
        ng_puppet_remove(num, "gone");
        memset(&ng_h[num], 0, sizeof ng_h[num]);
        break;
    case K_SEAT:
        if (size >= (int)sizeof(MSeat)) got_seats(peer, (const MSeat*)data);
        break;
    case K_MOVIE:
        if (size >= (int)sizeof(MMovie)) ng_got_movie(peer, (const MMovie*)data);
        break;
    case K_LOAD:
        if (size >= (int)sizeof(MLoad)) ng_got_load(peer, (const MLoad*)data);
        break;
    case K_SOUND: {
        const MSound* m = (const MSound*)data;
        if (size < (int)sizeof *m || !net_remote(num) || (!net_guest() && net_owner(num) != peer)) break;
        if (!net_guest()) ng_tell_but(peer, data, size);
        if (ng_h[num].puppet && ng_in_level() && h->seq == ng_loaded && m->sound >= 0 && (m->sound >> 16) < (s32)AudioData->numEntries &&
            (m->sound & 0xFFF) < AudioData->entries[m->sound >> 16].numsounds)
            AudioSFX(m->sound, players[num].pos, m->vol, m->pri);
        break;
    }
    case K_STATS:
        if (size < (int)sizeof(MStats) || !net_remote(num) || (!net_guest() && net_owner(num) != peer)) break;
        ng_h[num].hero.s = ((const MStats*)data)->s;
        if (!net_guest()) ng_tell_but(peer, data, size);
        if (ng_h[num].puppet) {
            ng_h[num].stats_new = 1;
            if (players[num].state != 1 && players[num].state != 4) break;   /* the keys of a fallen hero drop here */
            ng_put_stats(&players[num], &ng_h[num].hero.s);
            ng_h[num].stats_new = 0;
            WritePlayerInfo(num);
        }
        break;
    case K_HURT: {
        const MHurt* m = (const MHurt*)data;
        f32 dir[3];
        if (size >= (int)sizeof *m && m->sound == HURT_XP) {
            if (net_guest() && ng_local(num) && ng_in_level() && players[num].state == 1 && m->amount > 0.0f && m->amount < 10.0f) net_drain_xp(num, (int)m->amount);
            break;
        }
        if (size >= (int)sizeof *m && m->sound == HURT_SHARED) {
            if (!trials_on(TR_SHARED_HURT) || !ng_in_level()) break;
            if (ng_local(num)) trials_shared(num, m->amount);
            else if (!net_guest() && net_owner(num) != peer) net_share_hurt(num, m->amount);
            break;
        }
        if (size < (int)sizeof *m || !ng_local(num) || !ng_in_level()) break;
        memcpy(dir, m->dir, 12);
        ng_applying++;
        damage_player(num, m->amount, m->sound, m->type, m->has_dir ? dir : NULL);
        ng_applying--;
        break;
    }
    case K_HEAL:
    case K_XP:
    case K_COINS:
        if (size < (int)sizeof(MAmount)) break;
        if (net_remote(num)) {   /* from one guest to another */
            if (!net_guest()) net_send(net_owner(num), data, size);
            break;
        }
        if (h->kind == K_COINS) {   /* also as the level ends or while the hero falls: they were counted when it was shared */
            if (ng_ready && game_mode == MG_PLAY) coop_net_gold(num, (int)((const MAmount*)data)->amount);
            break;
        }
        if (!ng_in_level() || players[num].state != 1) break;
        if (h->kind == K_XP) coop_net_xp(num, ((const MAmount*)data)->amount);
        else heal_player(&players[num], ((const MAmount*)data)->amount);
        break;
    }
}

void ng_receive(void) {
    static u8 buf[NET_MAX_MESSAGE];
    int peer, size, n = 0;
    while ((size = net_receive_quick(&peer, buf, sizeof buf)) > 0) {
        const Head* h = (const Head*)buf;
        if (!check_quick(buf, size)) continue;
        if (h->kind == Q_HERO && size >= (int)MOVE_BAR_OLD && (net_guest() || net_owner(h->slot) == peer)) {
            ng_got_move((const MMove*)buf, ((const MMoveBar*)buf)->bar, ((const MMoveBar*)buf)->combo,
                     size >= (int)MOVE_BAR_1_0 ? ((const MMoveBar*)buf)->revive : 0);
            if (size >= (int)sizeof(MMoveBar) && ng_loaded != 0 && h->seq == ng_loaded && net_remote(h->slot)) {
                int k;
                coop_net_hits(h->slot, ((const MMoveBar*)buf)->hits);
                for (k = 0; k < NPLAYERS; k++) coop_net_revived(k, ((const MMoveBar*)buf)->revived[k]);
            }
            if (!net_guest()) {
                int p;
                for (p = 1; p < NET_PEERS; p++)
                    if (p != peer && net_connected(p)) net_send_quick(p, buf, size);
            }
        } else if (h->kind == Q_PAGE && size >= (int)sizeof(MPage) && (net_guest() || net_owner(h->slot) == peer)) {
            ng_got_page((const MPage*)buf);
            if (!net_guest()) {
                int p;
                for (p = 1; p < NET_PEERS; p++)
                    if (p != peer && net_connected(p)) net_send_quick(p, buf, size);
            }
        } else if (net_guest() && h->kind == Q_ENEMIES && size >= (int)sizeof(MEnemies)) {
            ng_got_enemies((const MEnemies*)buf, size);
        } else if (net_guest() && h->kind == Q_CRITTERS && size >= (int)sizeof(MCritters)) {
            ng_got_critters((const MCritters*)buf, size);
        } else if (net_guest() && h->kind == Q_ANIMS && size >= (int)sizeof(MAnims)) {
            ng_got_anims((const MAnims*)buf, size);
        } else if (net_guest() && h->kind == Q_BOSS) {
            ng_got_boss(buf, size);
        }
    }
    if (ng_resuming && ng_ready && game_mode == MG_PLAY) {
        int at, k;
        ng_resuming = 0;
        ng_replaying = 1;
        for (at = 0; at < ng_log_size; at += 4 + k) {
            memcpy(&k, ng_log + at, 4);
            apply_level_event(0, (const Head*)(ng_log + at + 4), k);
        }
        ng_replaying = 0;
    }
    if (ng_ready && ng_pend_size > 0 && game_mode == MG_PLAY && ng_loaded == ng_target) {
        int at = 0, end = ng_pend_size;
        u8* pend = ng_pend;
        ng_pend = NULL;
        ng_pend_size = ng_pend_cap = 0;
        while (at < end) {
            int k;
            memcpy(&k, pend + at, 4);
            apply_level_event(net_guest() ? 0 : net_owner(((const Head*)(pend + at + 4))->slot), (const Head*)(pend + at + 4), k);
            at += 4 + k;
        }
        free(pend);
    }
    while (n++ < 2000) {
        peer = -1;
        size = net_peek(&peer, buf, sizeof buf);
        if (size <= 0) break;
        net_take(peer);
        if (check_message(buf, size)) got_message(peer, buf, size);
    }
}
