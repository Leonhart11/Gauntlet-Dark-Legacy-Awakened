/* Online play, the game's side: enemies, golems and the like, and bosses (see net_game.c). */
#include "net_shared.h"

/* ---- enemies ---- */
void net_enemy_made(int slot, int level) {
    if (!net_guest()) {
        ng_e[slot].gen++;
        ng_e[slot].level = (u8)level;
    }
}

/* tells one enemy from the one before it in the same place, alike on every PC */
int net_enemy_gen(int slot) { return net_guest() ? ng_e[slot].i.gen : ng_e[slot].gen; }

void net_enemy_shot(struct Enemy* e, int shot, const float* to, const float* from) {
    MShot m;
    if (!net_on() || net_guest() || !ng_ready) return;
    ng_head(&m.h, K_SHOT, 0);
    m.enemy = (s16)(e - enemies);
    m.gen = ng_e[m.enemy].gen;
    m.shot = (u8)shot;
    memcpy(m.to, to, 12);
    memcpy(m.from, from, 12);
    ng_tell(&m, sizeof m);
}

void net_enemy_fell(struct Enemy* e, int how, int damage_type) {
    MFell m;
    if (!net_on() || net_guest() || !ng_ready) return;
    ng_head(&m.h, K_FELL, 0);
    m.enemy = (s16)(e - enemies);
    m.gen = ng_e[m.enemy].gen;
    m.how = (u8)how;
    m.ai = (u8)e->algorithm;
    m.type = damage_type;
    net_send(-1, &m, sizeof m);
}

/* a guest's enemy falls because the host's did */
static void falls(int slot, int how, int ai, int type) {
    if (g_host.headless) host_log("online test: enemy %d type %d falls, how %d ai %d damage %X\n", slot, (int)enemies[slot].type, how, ai, type);
    ng_applying++;
    pc_enemy_falls(&enemies[slot], how, ai, type);
    ng_applying--;
}

void ng_got_fell(const MFell* m) {
    Slot* s;
    Enemy* e;
    if (m->enemy < 0 || m->enemy >= ENEMY_SLOTS) return;
    s = &ng_e[m->enemy];
    e = &enemies[m->enemy];
    if (s->mine == m->gen) {
        if (e->state == 1 || e->state == 7) falls(m->enemy, m->how, m->ai, m->type);   /* else it fell here before, by a hit of ours */
    } else if (s->mine < 0 && e->state == 0) {   /* it had no time to appear here */
        s->killed_gen = m->gen;
        s->killed_at = host_seconds();
    }
}

/* nobody said how this one went (a lost message, or a host before beta7): did it fall? */
static int fell_unseen(const Enemy* e) {
    int i;
    if (e->type == E_IT || e->algorithm == 11) return 0;   /* 11: it was part of what bred it */
    if (e->type == E_DEATH) return 1;
    for (i = 0; i < NPLAYERS; i++)
        if (ng_local(i) && players[i].state == 1 && ng_dist2(players[i].pos, e->objgrp.worldmat[3]) < GONE_NEAR * GONE_NEAR) return 1;
    return 0;
}

void ng_send_enemies(void) {
    static double next;
    double now = host_seconds();
    u8 buf[NET_MAX_QUICK];
    MEnemies* m = (MEnemies*)buf;
    EnemyInfo* out = (EnemyInfo*)(m + 1);
    int i, n = 0, max = (int)((sizeof buf - sizeof *m) / sizeof *out);
    if (!ng_in_level() || now < next) return;
    next = now + SNAPSHOT_TIME;
    memset(m, 0, sizeof *m);
    ng_head(&m->h, Q_ENEMIES, 0);
    m->clock = (u32)(now * 1000.0);
    for (i = 0; i < ENEMY_SLOTS; i++)
        if (enemies[i].state != 0 && enemies[i].state != 6 && enemies[i].type != BossType) m->used[i >> 3] |= 1 << (i & 7);
    for (i = 0; i < ENEMY_SLOTS; i++) {
        const Enemy* e = &enemies[i];
        if (!(m->used[i >> 3] & (1 << (i & 7)))) continue;
        if (n == max) {
            m->n = (u8)n;
            net_send_quick(-1, buf, sizeof *m + n * sizeof *out);
            n = 0;
        }
        out[n].slot = (u8)i;
        out[n].gen = ng_e[i].gen;
        out[n].type = (u8)e->type;
        out[n].level = ng_e[i].level;
        out[n].state = (u8)e->state;
        out[n].action = (u8)e->action;
        out[n].ai = (u8)e->algorithm;
        out[n].alpha = (u8)(e->objgrp.node != NULL ? MBTreeGetAlpha(e->objgrp.node) : 0);
        out[n].yaw = (u16)(s32)(ng_wrap(e->pyr[1]) * (32767.0f / PI));
        out[n].health = (u16)(e->health < 0.0f ? 0.0f : e->health > 6500.0f ? 65000.0f : e->health * 10.0f);
        memcpy(out[n].pos, e->objgrp.worldmat[3], 12);
        n++;
    }
    m->n = (u8)n;
    net_send_quick(-1, buf, sizeof *m + n * sizeof *out);
}

void ng_got_enemies(const MEnemies* m, int size) {
    const EnemyInfo* in = (const EnemyInfo*)(m + 1);
    double now = host_seconds();
    int i, k;
    if (m->h.seq != ng_loaded || !ng_ready || size < (int)(sizeof *m + m->n * sizeof *in)) return;
    if (ng_snap_time_known && (s32)(m->clock - ng_snap_clock) < 0) return;   /* late: a newer one is here */
    ng_snap_clock = m->clock;
    ng_snap_time_known = 1;
    ng_snap_at = now;
    for (i = 0; i < ENEMY_SLOTS; i++)
        if (!(m->used[i >> 3] & (1 << (i & 7)))) ng_e[i].have = 0;
    for (i = 0; i < m->n; i++) {
        Slot* s;
        f32 dt;
        if (in[i].slot >= ENEMY_SLOTS) continue;
        s = &ng_e[in[i].slot];
        dt = (f32)(now - s->at);
        for (k = 0; k < 3; k++) {
            f32 v = s->have && s->i.gen == in[i].gen && dt > 0.02f && dt < 0.5f ? (in[i].pos[k] - s->i.pos[k]) / dt : 0.0f;
            s->vel[k] = v > 40.0f || v < -40.0f ? 0.0f : v;
        }
        s->i = in[i];
        s->have = 1;
        s->at = now;
        s->gone_at = 0;
    }
}

/* a guest's enemy, instead of its own thinking. 0: go on as usual (it is dying, or nothing is there) */
int net_enemy_vel(int slot, float* vel) {
    if (!net_guest() || !ng_e[slot].have) return 0;
    memcpy(vel, ng_e[slot].vel, 12);
    return 1;
}

int net_mirror_enemy(int slot) {
    Slot* s = &ng_e[slot];
    Enemy* e = &enemies[slot];
    f32 k, age, to[3], m[16];
    double now = host_seconds();
    int i;
    if (!net_guest() || ng_loaded == 0) return 0;
    if (e->state == 8) {   /* falling here; it falls to the end */
        if (s->mine >= 0) {
            s->killed_gen = (u8)s->mine;
            s->killed_at = now;
            s->mine = -1;
        }
        return 0;
    }
    if (e->state != 0 && (!s->have || s->mine != s->i.gen)) {   /* the host has no such enemy (any more) */
        if (!s->have && s->mine >= 0) {
            if (s->gone_at == 0) s->gone_at = now;
            if (now - s->gone_at < GONE_TIME) return 1;
        }
        s->gone_at = 0;
        if (s->mine >= 0 && fell_unseen(e)) {
            falls(slot, NET_FELL_SHOWN | NET_FELL_HEARD, e->algorithm, 0);
            return 0;
        }
        kill_enemy(slot);
        s->mine = -1;
        return 1;
    }
    if (!s->have) return 1;
    if (e->state == 0) {
        if (s->mine >= 0) {   /* it went without falling, by a hit of ours */
            s->killed_gen = (u8)s->mine;
            s->killed_at = now;
            s->mine = -1;
        }
        if (s->i.state == 8 || (s->killed_at > 0 && s->killed_gen == s->i.gen && now - s->killed_at < KILL_TIME)) return 1;
        if (s->i.type >= 34 || enemy_model[s->i.type] < 0) return 1;
        ng_applying++;
        init_enemy(slot, s->i.pos, s->i.type, s->i.level, s->i.ai);
        ng_applying--;
        if (e->objgrp.node == NULL) {
            e->state = 0;
            return 1;
        }
        s->mine = s->i.gen;
        s->killed_at = 0;
        e->pyr[1] = (s16)s->i.yaw * (PI / 32767.0f);
        add_target(&e->objgrp.worldmat[0][0]);
    }
    if (s->i.state == 8) {   /* it fell on the host's PC */
        falls(slot, NET_FELL_SHOWN | NET_FELL_HEARD, e->algorithm, 0);
        return 0;
    }
    if (now - s->hit_at > 0.2 + net_ping(0) * 0.001) e->health = s->i.health * 0.1f;
    if (e->state != s->i.state && (s->i.state == 1 || s->i.state == 7)) e->state = s->i.state;
    GetObjWorldMat(&e->objgrp, e->coll_offset, e->attn_offset);
    age = (f32)(now - s->at);
    age = age > 0.1f ? 0.1f : age;
    for (i = 0; i < 3; i++) to[i] = s->i.pos[i] + s->vel[i] * age;
    k = ng_dist2(to, e->objgrp.worldmat[3]) > SNAP_DIST * SNAP_DIST ? 1.0f : 1.0f - __builtin_expf(-12.0f * SPF);
    for (i = 0; i < 3; i++) e->objgrp.worldmat[3][i] += k * (to[i] - e->objgrp.worldmat[3][i]);
    e->floory = e->objgrp.worldmat[3][1];
    e->pyr[1] = ng_wrap(e->pyr[1] + k * ng_wrap((s16)s->i.yaw * (PI / 32767.0f) - e->pyr[1]));
    CreateYPRMatrix(m, e->pyr);
    CopyMat3(m, &e->objgrp.worldmat[0][0]);
    if (e->atree.root != 0) {
        e->daction = s->i.action;
        e->action = DoEnemyAction(e);
        e->anim_done = e->action == e->daction ? -1 : 0;
    }
    e->attack_flag = 0;
    e->attack_index = -1;
    e->damage = 0.0f;
    e->damagetype = 0;
    e->damagedir[0] = e->damagedir[1] = e->damagedir[2] = 0.0f;
    if (e->type == 24) MBTreeSetAlpha(e->objgrp.node, s->i.alpha, 1);
    if (e->type == E_DEATH) pc_death_drains(e, s->i.action == E_ATTACK);
    ProcessSkinFX(&e->skinfx, e->objgrp.node, 0);
    UpdateObjWorldMat(&e->objgrp);
    if (e->shadow != NULL) {
        e->shadow->mat[3][0] = e->objgrp.worldmat[3][0];
        e->shadow->mat[3][1] = e->objgrp.worldmat[3][1];
        e->shadow->mat[3][2] = e->objgrp.worldmat[3][2];
        MBTreeClearFlags(e->shadow, 2, 0);
    }
    return 1;
}

/* ---- golems, gargoyles and generals (critter.c), and the level's moving parts ----
 * Bosses go their own way, below. */
static int s_hitting;            /* a guest's hit on the boss is being shown */
static int part_index(const Critter* c) {
    int n = 0;
    const Critter* p = c;
    if (p->parent == NULL) return 0;
    for (p = p->parent; p != NULL && p != c; p = p->child) n++;
    return n;
}
int ng_critter_counts(const Critter* c) {
    return c->hdr != NULL && c->parent == NULL && c->hdr->desc->etype != 4;
}

void net_critter_made(struct Critter* c) {
    if (net_on() && !net_guest()) ng_c[c - CritterInsts].gen++;
}

static Crit* mirrored(const Critter* c) {   /* a guest's critter that is the host's */
    int i;
    if (!net_follows()) return NULL;
    while (c->parent != NULL) c = c->parent;
    for (i = 0; i < CRITTERS; i++)
        if (ng_c[i].c == c) return &ng_c[i];
    return NULL;
}

int net_damage_critter(struct Critter* c, float amount, int num, unsigned type, float* pos, float* dir, int audio) {
    MCHit m;
    Crit* s = NULL;
    int boss = c->hdr != NULL && c->hdr->desc->etype == 4;
    if (!net_on() || ng_applying || s_hitting || c->hdr == NULL) return -2;
    if (!ng_decides(num)) return c->state >= 2 ? 0 : -1;
    if (!net_guest()) return -2;
    if (boss ? !ng_host_boss.have : (s = mirrored(c)) == NULL) return -1;
    memset(&m, 0, sizeof m);
    ng_head(&m.h, K_CHIT, num);
    m.part = (u8)part_index(c);
    m.critter = boss ? BOSS : (u8)(s - ng_c);
    m.gen = boss ? 0 : s->mine;
    m.hitnode = c->hitnodeidx;
    m.amount = amount;
    m.type = type;
    m.audio = (u8)audio;
    if (dir != NULL) {
        memcpy(m.dir, dir, 12);
        m.has_dir = 1;
    }
    ng_tell(&m, sizeof m);
    if (boss) {   /* all of the hit shows here, but its health is the host's */
        f32 health[PARTS];
        Critter* p;
        int i, result;
        for (p = BossCritInst, i = 0; p != NULL && i < PARTS; p = p->child, i++) {
            health[i] = p->health;
            p->health = p->health + 1000000.0f;
        }
        s_hitting = 1;
        result = CritterDamage(c, amount, num, type, pos, dir, audio);
        s_hitting = 0;
        for (p = BossCritInst, i = 0; p != NULL && i < PARTS; p = p->child, i++) p->health = health[i];
        return result;
    }
    s->hit_at = host_seconds();
    return -2;
}

void ng_hit_critter(const MCHit* m) {
    Critter* c = m->critter == BOSS ? BossCritInst : &CritterInsts[m->critter];
    f32 dir[3];
    s16 node;
    int i;
    if (c == NULL || c->hdr == NULL) return;
    if (m->critter == BOSS)
        for (i = 0; i < m->part && c != NULL; i++) c = c->child;
    else if (!ng_critter_counts(c) || ng_c[m->critter].gen != m->gen) return;
    if (c == NULL || c->hdr == NULL) return;
    node = c->hitnodeidx;
    memcpy(dir, m->dir, 12);
    c->hitnodeidx = m->hitnode < c->hdr->ncolnodes ? m->hitnode : -1;
    CritterDamage(c, m->amount, m->h.slot, m->type, NULL, m->has_dir ? dir : NULL, m->audio);
    c->hitnodeidx = node;
}

void ng_send_critters(void) {
    static double next;
    double now = host_seconds();
    u8 buf[NET_MAX_QUICK];
    MCritters* m = (MCritters*)buf;
    CritterInfo* out = (CritterInfo*)(m + 1);
    int i, n = 0;
    if (!ng_in_level() || now < next) return;
    next = now + SNAPSHOT_TIME;
    ng_head(&m->h, Q_CRITTERS, 0);
    m->clock = (u32)(now * 1000.0);
    for (i = 0; i < CRITTERS; i++) {
        const Critter* c = &CritterInsts[i];
        if (!ng_critter_counts(c)) continue;
        out[n].slot = (u8)i;
        out[n].gen = ng_c[i].gen;
        out[n].etype = (u8)c->hdr->desc->etype;
        out[n].state = (u8)c->state;
        out[n].move = c->move;
        out[n].yaw = (s16)(ng_wrap(c->curyaw) * (32767.0f / PI));
        out[n].health = c->health;
        memcpy(out[n].pos, c->worldpos, 12);
        n++;
    }
    m->n = (u8)n;
    net_send_quick(-1, buf, sizeof *m + n * sizeof *out);
}

void ng_got_critters(const MCritters* m, int size) {
    const CritterInfo* in = (const CritterInfo*)(m + 1);
    double now = host_seconds();
    int i, k;
    if (m->h.seq != ng_loaded || !ng_ready || size < (int)(sizeof *m + m->n * sizeof *in)) return;
    if (ng_crit_time_known && (s32)(m->clock - ng_crit_clock) < 0) return;
    ng_crit_clock = m->clock;
    ng_crit_time_known = 1;
    for (i = 0; i < CRITTERS; i++) ng_c[i].seen = 0;
    for (i = 0; i < m->n; i++) {
        Crit* s;
        f32 dt;
        if (in[i].slot >= CRITTERS) continue;
        s = &ng_c[in[i].slot];
        dt = (f32)(now - s->at);
        for (k = 0; k < 3; k++) {
            f32 v = s->have && s->i.gen == in[i].gen && dt > 0.02f && dt < 0.5f ? (in[i].pos[k] - s->i.pos[k]) / dt : 0.0f;
            s->vel[k] = v > 40.0f || v < -40.0f ? 0.0f : v;
        }
        s->i = in[i];
        s->have = s->seen = 1;
        s->at = now;
    }
    for (i = 0; i < CRITTERS; i++) ng_c[i].have = ng_c[i].seen;
}

/* a guest: the host's critters come and go here too (before they are processed) */
void net_critters_frame(void) {
    double now = host_seconds();
    int i;
    if (!net_follows() || !ng_ready) return;
    for (i = 0; i < CRITTERS; i++) {
        Crit* s = &ng_c[i];
        Critter* c = s->c;
        if (c != NULL && c->hdr == NULL) {   /* it fell here to the end */
            s->killed_gen = s->mine;
            s->killed_at = now;
            c = s->c = NULL;
        }
        if (c != NULL && c->state != 1 && (!s->have || s->i.gen != s->mine)) {
            CritterDelInst(c);
            c = s->c = NULL;
        }
        if (c == NULL && s->have && s->i.state != 1 &&
            !(s->killed_at > 0 && s->killed_gen == s->i.gen && now - s->killed_at < KILL_TIME)) {
            f32 mat[4][4], pyr[3] = {0.0f, 0.0f, 0.0f};
            if (s->i.etype >= 9 || CritterETypes[s->i.etype][0] == NULL) continue;
            CopyMat4(unitmat, &mat[0][0]);
            pyr[1] = s->i.yaw * (PI / 32767.0f);
            CreateYPRMatrix(&mat[0][0], pyr);
            mat[0][3] = mat[1][3] = mat[2][3] = 0.0f;
            mat[3][3] = 1.0f;
            memcpy(mat[3], s->i.pos, 12);
            c = CritterNewInst(s->i.etype, 0, mat);
            if (c == NULL) continue;
            c->waypoint = NULL;
            s->c = c;
            s->mine = s->i.gen;
            s->killed_at = 0;
        }
    }
}

/* the move the host's critter is doing. 0: go on as usual (it is falling, or this PC runs it) */
int net_critter_move(struct Critter* c, int* move) {
    Crit* s = mirrored(c);
    if (s == NULL || c->state == 1) return 0;
    if (s->i.state == 1) {   /* it fell on the host's PC */
        ng_applying++;
        c->health = 0.0f;
        CritterDamage(c, 99999.0f, -1, 0x01000000, NULL, NULL, 0);
        ng_applying--;
        return 0;
    }
    if (host_seconds() - s->hit_at > 0.2 + net_ping(0) * 0.001) c->health = s->i.health;
    if (c->state < s->i.state && s->i.state <= 3) c->state = s->i.state;
    c->dmgtaken = 0.0f;
    c->kbvel[0] = c->kbvel[1] = c->kbvel[2] = 0.0f;
    if (s->i.move < 0 || s->i.move >= c->hdr->nmoves) return 0;
    *move = s->i.move;
    return 1;
}

/* ... and where it stands */
void net_critter_place(struct Critter* c) {
    Crit* s = mirrored(c);
    f32 k, age, to[3];
    int i;
    if (s == NULL || c->state == 1) return;
    age = (f32)(host_seconds() - s->at);
    age = age > 0.1f ? 0.1f : age;
    for (i = 0; i < 3; i++) to[i] = s->i.pos[i] + s->vel[i] * age;
    k = ng_dist2(to, c->worldpos) > SNAP_DIST * SNAP_DIST ? 1.0f : 1.0f - __builtin_expf(-12.0f * SPF);
    for (i = 0; i < 3; i++) c->worldpos[i] += k * (to[i] - c->worldpos[i]);
    c->curyaw = ng_wrap(c->curyaw + k * ng_wrap(s->i.yaw * (PI / 32767.0f) - c->curyaw));
    CopyMat3(unitmat, &c->mtx[0][0]);
    YawMat3(c->mtx[0], c->curyaw);
}

/* ---- bosses ----
 * The level brings its boss on every PC. A guest's does the moves of the host's, aims at the same hero and stands where it
 * stands; its health, its broken parts, its fall and what it throws are the host's to say. */
void pc_critter_kill(Critter* c);                       /* critter.c */
void pc_critter_node(Critter* c, s32 idx, f32 part);

Critter* ng_boss(void) { return BossCritInst != NULL && BossCritInst->hdr != NULL && BossCritInst->hdr->desc->etype == 4 ? BossCritInst : NULL; }

void ng_send_boss(void) {
    static double next;
    double now = host_seconds();
    const Critter* c = ng_boss();
    MBoss m;
    int i;
    if (BossType < 0 || !ng_in_level() || now < next) return;
    next = now + SNAPSHOT_TIME;
    memset(&m, 0, sizeof m);
    ng_head(&m.h, Q_BOSS, 0);
    m.clock = (u32)(now * 1000.0);
    m.active = BossActive != 0;
    m.dead = c == NULL;
    m.quest = (u8)QuestItemState;
    if (c != NULL) {
        m.freeze = c->freezetime;
        m.blind = c->blindtime;
        m.fireball = c->maxfballtime;
        m.yaw = (s16)(ng_wrap(c->curyaw) * (32767.0f / PI));
        memcpy(m.pos, c->worldpos, 12);
        for (; c != NULL && m.nparts < PARTS; c = c->child) {
            BossPart* p = &m.part[m.nparts++];
            p->state = (u8)c->state;
            p->target = (s8)c->tgtpidx;
            p->grabs = (s8)c->grabpidx;
            p->move = c->move;
            p->health = c->health;
            for (i = 0; i < NODES && i < c->hdr->ncolnodes; i++) {
                const CritterHitNode* n = &c->colnodes[i];
                f32 part = n->maxdamage > 0.0f ? n->damage / n->maxdamage : 0.0f;
                p->node[i] = part >= 1.0f ? 255 : part <= 0.0f ? 0 : (u8)(part * 254.0f);
            }
        }
    }
    net_send_quick(-1, &m, sizeof m - (PARTS - m.nparts) * sizeof m.part[0]);
}

void ng_got_boss(const void* data, int size) {
    MBoss m;
    double now = host_seconds();
    f32 dt;
    int k;
    if (size < (int)(sizeof m - sizeof m.part)) return;
    memset(&m, 0, sizeof m);
    memcpy(&m, data, size < (int)sizeof m ? size : (int)sizeof m);
    if (m.h.seq != ng_loaded || !ng_ready || m.nparts > PARTS || size < (int)(sizeof m - (PARTS - m.nparts) * sizeof m.part[0])) return;
    if (ng_host_boss.have && (s32)(m.clock - ng_host_boss.m.clock) <= 0) return;
    dt = (f32)(now - ng_host_boss.at);
    for (k = 0; k < 3; k++) {
        f32 v = ng_host_boss.have && dt > 0.02f && dt < 0.5f ? (m.pos[k] - ng_host_boss.m.pos[k]) / dt : 0.0f;
        ng_host_boss.vel[k] = v > 40.0f || v < -40.0f ? 0.0f : v;
    }
    if (!ng_host_boss.have || m.quest != ng_host_boss.m.quest) ng_host_boss.quest_at = now;
    if (m.nparts > 0 && (!ng_host_boss.have || m.part[0].grabs != ng_host_boss.m.part[0].grabs)) ng_host_boss.grab_at = now;
    ng_host_boss.m = m;
    ng_host_boss.have = 1;
    ng_host_boss.at = now;
}

int net_boss_follows(void) { return BossType >= 0 && net_follows(); }
int net_boss_awake(void) { return ng_host_boss.have && !ng_host_boss.m.dead && ng_host_boss.m.part[0].state == 3; }
int net_boss_grabs(const struct Critter* c) {
    int i = part_index(c), num = i < ng_host_boss.m.nparts ? ng_host_boss.m.part[i].grabs : -1;
    return ng_host_boss.have && num >= 0 && num < NPLAYERS && players[num].state == 1 && players[num].node != NULL ? num : -1;
}
int net_quest_hero(void) { return ng_quest; }

/* the boss weakener: every PC plays it by itself; a guest who is behind catches up */
static void follow_quest(Critter* c) {
    int q = ng_host_boss.m.quest, i;
    if (q > 6 || q <= QuestItemState || host_seconds() - ng_host_boss.quest_at < (QuestItemState == 5 ? 2.0 : 0.5)) return;
    host_log("online: boss weakener %d, the host's is at %d\n", (int)QuestItemState, q);
    if (q <= 3) {
        QuestItemState = QuestItemState < 2 ? 2 : 3;
        QuestItemTimer = 0.0f;
        return;
    }
    for (i = 0; i < NPLAYERS; i++)
        if (players[i].quest_state != 0 && QuestItemState < 2) players[i].quest_state = 0;   /* used before this PC came */
    if (q == 6) {
        c->maxfballtime = 0.0f;
        if (QuestWeaponSfx >= 0) QuestWeaponSfx = DeleteEffect(QuestWeaponSfx, 1);
        QuestItemState = 6;
    } else {
        QuestItemState = 4;
    }
}

int net_boss_moves(struct Critter* c) {
    const MBoss* m = &ng_host_boss.m;
    Critter* p;
    int i, k;
    if (!net_boss_follows() || !ng_host_boss.have || c->state == 1) return 0;
    if (m->dead || m->part[0].state == 1) {
        host_log("online: the boss fell on the host's PC\n");
        pc_critter_kill(c);
        return 0;
    }
    follow_quest(c);
    if (m->active && !BossActive) BossActivate(c, 0);
    if (m->freeze - c->freezetime > 60 || c->freezetime - m->freeze > 60) c->freezetime = m->freeze;
    if (c->freezetime > 0 && c->freezetex < 0) c->freezetex = MBOX_FindTexture_Sub("SEETHROUGH", 0, item_model2, item_model2, 1);   /* the weakener has not hit here yet */
    if (m->blind - c->blindtime > 60 || c->blindtime - m->blind > 60) c->blindtime = m->blind;
    if (QuestItemState >= 5) c->maxfballtime = m->fireball;
    for (p = c, i = 0; p != NULL; p = p->child, i++) {
        const BossPart* b = &m->part[i];
        if (i >= m->nparts) {
            p->dmove = -1;
            continue;
        }
        p->pattern = p->patidx = p->dpattern = -1;
        p->dmgtaken = 0.0f;
        p->health = b->health;
        p->dtgtpidx = b->target >= 0 && b->target < NPLAYERS && players[b->target].state == 1 ? b->target : -1;
        if (p->state != 1 && b->state == 1) pc_critter_kill(p);
        for (k = 0; k < NODES && k < p->hdr->ncolnodes; k++)
            if (b->node[k] != 0) pc_critter_node(p, k, b->node[k] == 255 ? 1.0f : b->node[k] / 255.0f);
        p->dmove = b->move < p->hdr->nmoves ? b->move : -1;
        if (p->grabpidx >= 0 && b->grabs < 0 && host_seconds() - ng_host_boss.grab_at > 1.0) {   /* it let go there, and here it will not */
            PlayerUnsetGrabbed(&players[p->grabpidx]);
            p->grabpidx = -1;
        }
    }
    if (c->dmove < 0) c->dmove = c->move < 0 ? 0 : c->move;
    return 1;
}

void net_boss_place(struct Critter* c) {
    f32 k, age, to[3];
    int i;
    if (!net_boss_follows() || !ng_host_boss.have || ng_host_boss.m.dead || c->state == 1) return;
    age = (f32)(host_seconds() - ng_host_boss.at);
    age = age > 0.1f ? 0.1f : age;
    for (i = 0; i < 3; i++) to[i] = ng_host_boss.m.pos[i] + ng_host_boss.vel[i] * age;
    k = ng_dist2(to, c->worldpos) > SNAP_DIST * SNAP_DIST ? 1.0f : 1.0f - __builtin_expf(-12.0f * SPF);
    for (i = 0; i < 3; i++) c->worldpos[i] += k * (to[i] - c->worldpos[i]);
    c->curyaw = ng_wrap(c->curyaw + k * ng_wrap(ng_host_boss.m.yaw * (PI / 32767.0f) - c->curyaw));
    CopyMat3(unitmat, &c->mtx[0][0]);
    YawMat3(c->mtx[0], c->curyaw);
}

/* lifts and gates that move all the time keep the host's step */
#define TURNING 0x300
void ng_send_anims(void) {
    static double next;
    u8 buf[NET_MAX_QUICK];
    MAnims* m = (MAnims*)buf;
    AnimInfo* out = (AnimInfo*)(m + 1);
    int i, n = 0, max = (int)((sizeof buf - sizeof *m) / sizeof *out);
    if (!ng_in_level() || host_seconds() < next) return;
    next = host_seconds() + 1.0;
    ng_head(&m->h, Q_ANIMS, 0);
    for (i = 0; i < WorldInfo.nworldanims && n < max; i++) {
        const struct worldanim* w = &WorldInfo.worldanims[i];
        if (w->seqinfo == NULL || !(w->state & TURNING) || !(w->state & 1)) continue;
        out[n].index = (u16)i;
        out[n].back = (w->state & 2) != 0;
        out[n].frame = w->frame;
        n++;
    }
    m->n = (u16)n;
    if (n > 0) net_send_quick(-1, buf, sizeof *m + n * sizeof *out);
}

void ng_got_anims(const MAnims* m, int size) {
    const AnimInfo* in = (const AnimInfo*)(m + 1);
    f32 late = net_ping(0) * 0.0005f * 30.0f;   /* half the way there and back, in animation frames */
    int i;
    if (m->h.seq != ng_loaded || !ng_ready || size < (int)(sizeof *m + m->n * sizeof *in)) return;
    for (i = 0; i < m->n; i++) {
        struct worldanim* w;
        f32 f, d;
        if (in[i].index >= WorldInfo.nworldanims) continue;
        w = &WorldInfo.worldanims[in[i].index];
        if (!(w->state & TURNING) || !(w->state & 1)) continue;
        f = in[i].frame + (in[i].back ? -late : late);
        if (f < 0.0f || f > w->nframes - 1) continue;   /* it turns round about now */
        d = f - w->frame;
        if (((w->state & 2) != 0) == in[i].back && d < 1.5f && d > -1.5f) continue;
        w->frame = f;
        w->state = (s16)((w->state & ~2) | (in[i].back ? 2 : 0));
    }
}
