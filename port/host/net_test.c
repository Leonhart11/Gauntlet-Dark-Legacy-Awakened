/* Online play, the game's side: the headless tests (see net_game.c). */
#include "net_shared.h"

void ng_test_own(const char* when) {
    int i, k;
    if (!g_host.headless) return;
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        const PlayerCharSave* c = &p->save.stuff[p->character];
        u32 w = 0;
        if (!ng_local(i) || !(active_players & (1 << i)) || p->state == 0) continue;
        for (k = 0; k < 14; k++) w = w * 31 + p->save.waves[p->character][k];
        host_log("online test: own hero %d %s: crystals %d %d %d %d garg %d runes %X shards %X legend %X level1 %X waves sum %X exp %d gold %d\n", i + 1, when,
                 c->crystals[0], c->crystals[1], c->crystals[2], c->crystals[3], c->garg_items[0], c->runes, c->shards, c->legend_items,
                 p->save.waves[p->character][1], w, (int)p->exp, (int)p->gold);
    }
}
void ng_test_log(void) {
    static double next;
    int i, n = 0, dying = 0;
    f32 health = 0.0f;
    if (!g_host.headless || host_seconds() < next) return;
    next = host_seconds() + 1.0;
    for (i = 0; i < ENEMY_SLOTS; i++) {
        n += enemies[i].state != 0;
        dying += enemies[i].state == 8;
        if (enemies[i].state != 0) health += enemies[i].health;
    }
/* 0: nothing heard, 1: of another level, 2: of this one, 3: with their hero */
#define H(i) (!(ng_h[i].at > 0 && host_seconds() - ng_h[i].at < HERO_LOST) ? 0 : ng_h[i].m.h.seq != ng_loaded ? 1 : ng_h[i].known ? 3 : 2)
    host_log("online test: clock %u frame %d wave %03X level %d/%d enemies %d (%d falling) health %.0f ping %d items %d stage %d ready %d mode %X loading %d fresh %d%d%d%d%d%d%d%d\n",
             (unsigned)(GetTickCount() / 1000 % 1000), host_frame_number(), (int)game_wave, ng_loaded, ng_target, n, dying, health,
             net_ping(net_guest() ? 0 : 1), (int)NumItems, (int)start_of_stage, ng_ready, (int)game_mode, (int)MBBackgroundLoading(),
             H(0), H(1), H(2), H(3), H(4), H(5), H(6), H(7));
#undef H
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        if (p->state != 0)
            host_log("online test:   hero %d%s state %d action %d health %.0f exp %d gold %d keys %d at %.1f %.1f %.1f yaw %.2f\n", i + 1,
                     net_remote(i) ? " (theirs)" : "", (int)p->state, (int)p->action, p->health, (int)p->exp, (int)p->gold, (int)p->keys,
                     p->pos[0], p->pos[1], p->pos[2], p->move_yaw);
    }
    for (i = n = 0; i < ENEMY_SLOTS && n < 3; i++)
        if (enemies[i].state != 0) {
            n++;
            host_log("online test:   enemy %d type %d state %d action %d health %.0f at %.1f %.1f %.1f\n", i, (int)enemies[i].type,
                     (int)enemies[i].state, (int)enemies[i].action, enemies[i].health, enemies[i].objgrp.worldmat[3][0],
                     enemies[i].objgrp.worldmat[3][1], enemies[i].objgrp.worldmat[3][2]);
        }
    for (i = 0; i < CRITTERS; i++) {
        const Critter* c = &CritterInsts[i];
        if (ng_critter_counts(c))
            host_log("online test:   critter %d kind %d state %d move %d health %.0f at %.1f %.1f %.1f\n", i, (int)c->hdr->desc->etype,
                     (int)c->state, (int)c->move, c->health, c->worldpos[0], c->worldpos[1], c->worldpos[2]);
    }
}

/* headless test, -coop "TestTour=1": each hero calls at every other item of the level, hitting all the time, for a minute
 * or two; then both PCs write down what became of each item, to be compared */
static int toured(int i, int me) {
    int t = Items[i].info != NULL ? Items[i].info->type : 0;
    return i % 2 == me && Items[i].active != -1 && (t == 1 || t == 2 || t == 4 || t == 5 || t == 7 || t == 10);
}

/* headless test, -coop "TestExit=300": that many frames into each level the hero stands in an exit (from the tower the one
 * to TestWave) until the level is over */
void ng_test_exit(void) {
    static int frames, level;
    int i, me = net_first_slot();
    Player* p = &players[me];
    int here = net_on() ? ng_loaded : game_wave;   /* it works alone too */
    if (!g_coop_test_exit || game_mode != MG_PLAY || start_of_stage != 0 || end_of_stage != 0 || (net_on() && !ng_in_level())) return;
    if (level != here) {
        level = here;
        frames = 0;
    }
    if (++frames < g_coop_test_exit || p->state != 1) return;
    for (i = 0; i < NumItems; i++)
        if (Items[i].info != NULL && Items[i].active != -1 && Items[i].info->type == 9 && Items[i].info->info.subtype != 0x32 &&
            (game_wave != TowerWave || Items[i].data.exit.wave == g_coop_test_wave))
            break;
    if (i == NumItems) {
        if (frames % 100 == 0) host_log("online test: no exit here\n");
        return;
    }
    if (frames % 100 == 0 || frames == g_coop_test_exit) {
        f32 pos[3];
        memcpy(pos, Items[i].objgrp.worldmat[3], 12);
        host_log("online test: hero %d to the exit at %.1f %.1f %.1f (state %d)\n", me + 1, pos[0], pos[1], pos[2], (int)p->state);
        for (i = 0; i < NPLAYERS; i++)
            if (ng_local(i) && players[i].state == 1 && (i == me || !(g_coop_test_exit & 1))) ng_place(&players[i], pos, PI);
    }
}

/* headless test, -coop "TestBoss=100": see coop.h */
void ng_test_boss(void) {
    static int frames, level;
    static double said;
    int me = net_first_slot(), i;
    Player* p = &players[me];
    Critter* c = ng_boss();
    char line[400];
    int n;
    if (g_coop_test_weak && ng_in_level() && game_wave == TowerWave)
        p->save.stuff[p->character].legend_items |= 1 << (g_coop_test_wave >> 8 & 15);
    if (!g_coop_test_boss || BossType < 0 || !ng_in_level()) return;
    if (level != ng_loaded) {
        level = ng_loaded;
        frames = 0;
        host_log("online test: boss level %03X, boss %d, weakener with hero %d\n", (int)game_wave, (int)BossType, ng_quest + 1);
    }
    frames++;
    if (host_seconds() - said > 1.0) {
        said = host_seconds();
        n = snprintf(line, sizeof line, "boss: active %d dying %d dead %d quest %d (hero %d) thrown %d wizard %d", (int)BossActive, (int)BossIsDying,
                     (int)BossIsDead, (int)QuestItemState, players[0].quest_state * 10 + players[1].quest_state, (int)NumSpewItems, (int)GoodWizard);
        if (c != NULL) n += snprintf(line + n, sizeof line - n, " freeze %d blind %d ball %.1f at %.1f %.1f %.1f yaw %.2f", c->freezetime, c->blindtime,
                                     c->maxfballtime, c->worldpos[0], c->worldpos[1], c->worldpos[2], c->curyaw);
        for (; c != NULL && n < (int)sizeof line - 60; c = c->child)
            n += snprintf(line + n, sizeof line - n, " | s%d m%d t%d g%d h%.0f f%.0f", (int)c->state, c->move, c->tgtpidx, c->grabpidx, c->health, c->atree.animinfo.frame);
        host_log("online test: %s\n", line);
    }
    c = ng_boss();
    if (c == NULL || p->state != 1) return;
    if (frames == g_coop_test_boss && !BossActive) {
        f32 pos[3];
        for (i = 0; i < 3; i++) pos[i] = p->pos[i] + (i == 1 ? 0.0f : 0.5f * (c->worldpos[i] - p->pos[i]));
        ng_place(p, pos, 0.0f);
    }
    if (frames == 120 && !net_guest() && !BossActive) {
        host_log("online test: the boss is woken\n");
        c->hdr->activedist = 0.0f;
        BossActivateTime = Time;
    }
    if (frames > g_coop_test_boss && frames % 15 == 0 && c->state == 3) {
        Critter* k = c;
        for (i = frames / 15 % (c->nkids + 1); i > 0 && k->child != NULL; i--) k = k->child;
        if (k->state < 2) k = c;
        k->hitnodeidx = k->hdr->ncolnodes > 0 && frames % 2 == 0 ? (s16)(frames / 60 % k->hdr->ncolnodes) : -1;
        i = CritterDamage(k, c->hdr->health * level_data->ene_health * (NumActivePlayers > 4 ? 1.5f : NumActivePlayers > 2 ? 0.4f : 0.02f), me, 0, NULL, NULL, 0);
        k->hitnodeidx = -1;
        if (i > 0) host_log("online test: hero %d brought the boss or a part of it down\n", me + 1);
    }
}

/* headless test, -coop "TestSecret=600": that many frames into its first level the host takes the way to a secret level */
static void tour_items(void);
void ng_test_secret(void) {
    static int frames, level, was, sent;
    int i, me = net_first_slot();
    if (!g_coop_test_secret || !ng_in_level()) return;
    if (level != ng_loaded) {
        was = SECRET(ng_target_wave) ? 1 : was == 1 ? 2 : 0;   /* 2: back again */
        level = ng_loaded;
        frames = 0;
    }
    frames++;
    if (SECRET(game_wave) && frames == 1) {
        MaxLevelCoins = 40;
        if (WaveTimer > 12.0f) WaveTimer = 12.0f;
    }
    if (SECRET(game_wave) && frames % 30 == 0)
        host_log("online test: secret level %03X: coins %d %d of %d, time %.1f, classes %X\n", (int)game_wave, (int)players[0].got_count,
                 (int)players[1].got_count, (int)MaxLevelCoins, WaveTimer, (int)players[me].save.class_unlock);
    if ((was == 2 && frames == 30) || (was == 0 && frames == g_coop_test_secret - 1)) {
        host_log("online test: %s the secret level, hero at %.1f %.1f %.1f\n", was ? "after" : "before", players[me].pos[0], players[me].pos[1], players[me].pos[2]);
        tour_items();
    }
    if (net_guest() || sent || was || game_wave == TowerWave || frames != g_coop_test_secret) return;
    sent = 1;
    for (i = 0; i < NumItems; i++)
        if (Items[i].info != NULL && Items[i].active != -1 && Items[i].info->type == 9 && Items[i].info->info.subtype == 0x32) break;
    host_log("online test: %s\n", i < NumItems ? "into the secret exit" : "no secret exit here: gone as by one");
    if (i < NumItems) {
        Items[i].data.exit.onexit |= 1 << me;
    } else {
        skip_wave = 3;
        SaveStage(-1, me, players[me].pos, 0);
    }
}

int pc_items_open(int num);   /* player.c */
const char* pc_items_label(int num);
/* headless test, -coop "TestFall=90": the host lets enemies fall by its hero, and each PC writes down those it sees fall */
void ng_test_fall(void) {
    static int frames, count, slot = -1, seen[ENEMY_SLOTS];
    static const struct { int type, ai, num, damage; } ways[5] = {{E_DEATH, 3, -1, 0x200}, {E_GRUNT, 18, -2, 1}, {E_GRUNT, 7, -2, 0}, {E_GRUNT, 7, -1, 1}, {E_GRUNT, 18, -1, 2}};
    const Player* p = &players[net_first_slot()];
    int i;
    if (!g_coop_test_fall || !ng_in_level()) return;
    for (i = 0; i < ENEMY_SLOTS; i++) {
        if (enemies[i].state == 8 && !seen[i]) host_log("online test: enemy %d type %d is seen falling, ai %d\n", i, (int)enemies[i].type, (int)enemies[i].algorithm);
        seen[i] = enemies[i].state == 8;
    }
    if (net_guest() || p->state != 1) return;
    frames++;
    if (frames % g_coop_test_fall == g_coop_test_fall / 3) {
        f32 pos[3];
        for (slot = 0; slot < ENEMY_SLOTS && enemies[slot].state != 0; slot++) ;
        if (slot == ENEMY_SLOTS) { slot = -1; return; }
        memcpy(pos, p->pos, 12);
        pos[0] += 12.0f;
        init_enemy(slot, pos, ways[count % 5].type, 1, ways[count % 5].ai);
        host_log("online test: enemy %d type %d made (%d)\n", slot, (int)enemies[slot].type, (int)enemies[slot].state);
    }
    if (frames % g_coop_test_fall == 0 && slot >= 0) {
        host_log("online test: enemy %d type %d state %d struck, way %d\n", slot, (int)enemies[slot].type, (int)enemies[slot].state, count % 5);
        damage_enemy(&enemies[slot], 9999.0f, ways[count % 5].num, ways[count % 5].damage, NULL, NULL, ways[count % 5].num == -1);
        count++;
        slot = -1;
    }
}

/* headless test: see coop.h */
void ng_test_combo(void) {
    static int frames, press;
    static s32 was[NPLAYERS];
    int me = net_first_slot(), i, to = -1, every = g_coop_test_combo;
    Player* p = &players[me];
    if (!every || game_mode != MG_PLAY || game_wave == TowerWave || start_of_stage != 0 || end_of_stage != 0 || (net_on() && !ng_in_level())) return;
    for (i = 0; i < NPLAYERS; i++) {
        const Player* q = &players[i];
        s32 now = q->state != 1 ? -1 : (q->grab_partner != NULL ? q->grab_partner->index + 1 : 0) | (q->hud_flags & 0xF0) << 4 | (q->grab_partner || was[i] > 0 ? q->action << 16 : 0);
        if (now != was[i] || (q->grab_partner != NULL && frames % 20 == 0))
            host_log("combo test: hero %d state %d type %d action %d partner %d flags %02X at %.1f %.1f %.1f power %.0f exp %d\n", i + 1, (int)q->state, (int)q->char_type,
                     (int)q->action, q->grab_partner != NULL ? (int)q->grab_partner->index + 1 : 0, q->hud_flags & 0xF0, q->pos[0], q->pos[1], q->pos[2], q->power_target, (int)q->exp);
        was[i] = now;
        if (i != me && q->state == 1 && (to < 0 || ng_dist2(p->pos, q->pos) < ng_dist2(p->pos, players[to].pos))) to = i;
    }
    for (i = 0; i < NPLAYERS; i++)   /* made-up models have no such node */
        if (players[i].state == 1 && players[i].grab_node == NULL && players[i].atree.root != NULL) players[i].grab_node = (struct mbnode*)players[i].atree.root->node;
    frames++;
    if (p->state == 4 && skip_wave == 0) {   /* the made-up level puts them beside an exit */
        static const f32 away[3] = {60.0f, 0.0f, 100.0f};
        p->state = 1;
        ng_place(p, away, 0.0f);
    }
    if (every < 0 || p->state != 1 || to < 0) return;
    if (p->grab_partner != NULL) press = 0;
    if (frames % every == 0 && press == 0 && p->grab_partner == NULL) press = 200;   /* held until they can */
    if (press > 0 && press % 25 == 0) {
        f32 pos[3];
        memcpy(pos, players[to].pos, 12);
        pos[2] -= 3.0f;
        ng_place(p, pos, 0.0f);
        p->power_target = 100.0f;
        host_log("combo test: hero %d asks hero %d (doing %d)\n", me + 1, to + 1, (int)players[to].action);
    }
    if (press > 0) {
        press--;
        PlayerControl[me].levels |= 0x20000;
    }
}

void ng_test_item(void) {
    static int frames;
    Player* p = &players[net_first_slot()];
    int i;
    if (!g_coop_test_item || !ng_in_level() || p->state != 1) return;
    if (++frames % 60 == 0) {   /* what everybody has, as seen here */
        int k;
        char line[256];
        for (k = 0; k < NPLAYERS; k++) {
            int n = snprintf(line, sizeof line, "online test: hero %d has", k + 1);
            if (players[k].state != 1) continue;
            for (i = 0; i < 11; i++)
                if (players[k].powerup[i].type != 0) n += snprintf(line + n, sizeof line - n, " %d:%X state %d", (int)players[k].powerup[i].type, (int)players[k].powerup[i].specialflags, (int)players[k].powerup_state[i]);
            host_log("%s, shield flags %X, level %d, potions %d, keys %d, item bar %d \"%s\"\n", line, (int)players[k].shield_flags, (int)players[k].level,
                     (int)players[k].numpotions, (int)players[k].keys, pc_items_open(k), pc_items_label(k));
        }
    }
    if (frames != g_coop_test_item) return;
    for (i = 0; i < NPLAYERS; i++)   /* the friends on this PC: two items for their item bars */
        if (i != net_first_slot() && ng_local(i) && players[i].state == 1) {
            PlayerAddPowerup(&players[i], 5, 0x20000000, 0.0f, 100.0f);
            PlayerAddPowerup(&players[i], 9, 1, 0.0f, 60.0f);
        }
    PlayerAddPowerup(p, 6, 0x20000, 0.0f, 300.0f);
    PlayerAddPowerup(p, 9, 0x80, 0.0f, 200.0f);
    PlayerAddPowerup(p, 5, 0x20000000, 0.0f, 100.0f);
    PlayerAddPowerup(p, 9, 1, 0.0f, 60.0f);
    if (g_coop_test_item % 10 == 7) {   /* as many as fit */
        static const u32 more[7][2] = {{5, 1}, {5, 0x10000000}, {6, 0x80000}, {9, 0x200000}, {9, 2}, {9, 0x10}, {9, 0x100}};
        for (i = 0; i < 7; i++) PlayerAddPowerup(p, more[i][0], more[i][1], 0.0f, 45.0f + 30 * i);
    }
    p->numpotions = 5;
    p->keys = 4;
    if (g_coop_test_level) coop_net_xp(net_first_slot(), 30000.0f);
    for (i = 0; i < 11; i++)
        if (p->powerup[i].type == 6 && g_coop_test_item % 2 == 0) p->powerup_state[i] = 2;
    host_log("online test: a shield for hero %d\n", net_first_slot() + 1);
}

void ng_test_tour(void) {
    static int at = -1, frames, sum_level;
    static double done, said;
    int me = net_first_slot(), i;
    Player* p = &players[me];
    if (!g_coop_test_tour || !ng_ready || (ng_loaded < 2 && g_coop_test_tour != 3) || game_mode != MG_PLAY || start_of_stage || end_of_stage || skip_wave != 0 || cam_wait) return;
    if (sum_level != ng_loaded) {
        int n[14] = {0}, kinds[64] = {0};
        sum_level = ng_loaded;
        for (i = 0; i < NumItems; i++)
            if (Items[i].info != NULL && Items[i].active != -1) {
                n[Items[i].info->type < 14 ? Items[i].info->type : 0]++;
                if (Items[i].info->type == 4 && (unsigned)Items[i].data.enemy.etype < 64) kinds[Items[i].data.enemy.etype]++;
            }
        host_log("online tour: powerups %d chests %d generators %d enemies %d (golems %d gargoyles %d generals %d) triggers %d doors %d obstacles %d\n",
                 n[1], n[2], n[3], n[4], kinds[0x1D], kinds[0x20], kinds[0x21], n[5], n[7], n[10]);
        at = -1;
        done = 0.0;
        frames = 0;
    }
    if (p->state == 4) p->state = 1;
    if (p->state != 1 || (!players[1 - me].state && g_coop_test_tour == 1)) return;   /* 2: without waiting for the other */
    if (done == 0.0 && g_coop_test_tour == 3) done = host_seconds();                /* 3: only write down */
    if (done == 0.0) {
        PLAYERCONTROL* c = &PlayerControl[me];
        if (frames == 0) {
            do at++;
            while (at < NumItems && !toured(at, me));
            if (at >= NumItems) {
                done = host_seconds();
                host_log("online tour: over at frame %d\n", host_frame_number());
                return;
            }
            p->keys = 9;
        }
        if (Items[at].active != -1) {
            f32 pos[3];
            f32 away = 3.0f - 0.4f * frames;
            memcpy(pos, Items[at].objgrp.worldmat[3], 12);
            pos[2] += away > 0.0f ? away : 0.0f;
            ng_place(p, pos, PI);
        }
        if (frames % 10 < 5) c->levels |= 0x200;
        if (frames % 10 == 0) c->edges |= 0x200;
        frames = (frames + 1) % (Items[at].info->type == 2 || Items[at].info->type == 10 ? 18 : 10);
        return;
    }
    if (host_seconds() - done > 5.0 && host_seconds() - said > 10.0) {
        said = host_seconds();
        tour_items();
    }
}

static void tour_items(void) {
    char line[101];
    int i, n = 0;
    {
        for (i = 0; i < NumItems && i < ng_first_made; i++) {
            const struct item* it = &Items[i];
            char k = '.';
            if (it->info != NULL && it->active != -1) {
                k = "?pcgetxdfhormn"[it->info->type < 14 ? it->info->type : 0];
                if (it->active & 1) k -= 32;
                if (it->info->type == 5 && it->data.trigger.target != NULL) k = (char)('0' + (it->data.trigger.target->triggerstate & 7));
            }
            line[n++] = k;
            if (n == 100 || i + 1 == NumItems || i + 1 == ng_first_made) {
                line[n] = 0;
                host_log("online tour: items to %4d %s\n", i, line);
                n = 0;
            }
        }
    }
}
