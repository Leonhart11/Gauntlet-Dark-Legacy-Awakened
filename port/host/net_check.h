/* What another PC sends is looked at here before the game uses it or the host passes it on. Included by net_receive.c alone, after
 * its messages. A message whose numbers would point at something that is not there is dropped (0); numbers without bounds of
 * their own (places, amounts, times) are kept within bounds. What versions since 1.0.0 send goes through unchanged.
 * What depends on the level in play is looked at in net_receive.c, item_message_ok. */
#include "hero_check.h"

#define CHECK_PLACE 1.0e5f
#define CHECK_ANGLE 1.0e3f    /* wrap() goes round once for every turn */
#define CHECK_WAVE(w) ((w) >= 0x100 && (w) < 0xE00)   /* world 1-13, level */
#define FIX(field, limit) check_floats(&(field), sizeof(field) / 4, limit)

static void check_stats(Stats* s) {
    int i;
    FIX(s->health, CHECK_BIG);
    s->potions = check_range(s->potions, 0, 9);
    s->npowerups = check_range(s->npowerups, 0, 11);
    s->level = check_range(s->level, 0, 99);
    s->exp = check_range(s->exp, 0, 1000000000);
    for (i = 0; i < 9; i++) s->potion_type[i] = check_range(s->potion_type[i], 0, 4);
    check_powerups(s->powerup, 11);
}

/* the messages that may get lost: heroes, enemies... */
static int check_quick(void* data, int size) {
    Head* h = (Head*)data;
    int i;
    if (size < (int)sizeof *h || h->slot >= NPLAYERS) return 0;
    switch (h->kind) {
    case Q_HERO: {
        MMove* m = (MMove*)data;
        if (size < (int)sizeof *m || m->action < -1 || m->action >= P_NACTIONS) return 0;
        FIX(m->health, CHECK_BIG);
        FIX(m->power, CHECK_BIG);
        FIX(m->pos, CHECK_PLACE);
        FIX(m->yaw, CHECK_ANGLE);
        FIX(m->joyang, CHECK_ANGLE);
        FIX(m->joymag, CHECK_ANGLE);
        FIX(m->fireang, CHECK_ANGLE);
        FIX(m->firemag, CHECK_ANGLE);
        FIX(m->camyaw, CHECK_ANGLE);
        FIX(m->mouseyaw, CHECK_ANGLE);
        return 1;
    }
    case Q_PAGE: {
        MPage* m = (MPage*)data;
        if (size < (int)sizeof *m || m->character < 0 || m->character > 15 || m->class_id < 0 || m->class_id >= NUM_COLORS ||
            m->page < 0 || m->page > 0x64) return 0;
        m->level = check_range(m->level, 0, 99);
        m->exp = check_range(m->exp, 0, 1000000000);
        m->potions = check_range(m->potions, 0, 9);
        FIX(m->health, CHECK_BIG);
        FIX(m->shown, CHECK_BIG);
        check_atts(&m->atts);
        check_atts(&m->atts_before);
        check_float((char*)&m->stats + offsetof(PlayerCharStats, total_playtime), 1.0e12f);
        check_float((char*)&m->stats_before + offsetof(PlayerCharStats, total_playtime), 1.0e12f);
        return 1;
    }
    case Q_ENEMIES: {
        MEnemies* m = (MEnemies*)data;
        EnemyInfo* e = (EnemyInfo*)(m + 1);
        if (size < (int)sizeof *m || size < (int)(sizeof *m + m->n * sizeof *e)) return 0;
        for (i = 0; i < m->n; i++) {
            if (e[i].action >= 33) e[i].action = 0;   /* (a slot or type that is not there is passed over later) */
            FIX(e[i].pos, CHECK_PLACE);
        }
        return 1;
    }
    case Q_CRITTERS: {
        MCritters* m = (MCritters*)data;
        CritterInfo* c = (CritterInfo*)(m + 1);
        if (size < (int)sizeof *m || size < (int)(sizeof *m + m->n * sizeof *c)) return 0;
        for (i = 0; i < m->n; i++) {
            if (c[i].move < -1) c[i].move = -1;
            FIX(c[i].health, CHECK_BIG);
            FIX(c[i].pos, CHECK_PLACE);
        }
        return 1;
    }
    case Q_ANIMS: {
        MAnims* m = (MAnims*)data;
        AnimInfo* a = (AnimInfo*)(m + 1);
        if (size < (int)sizeof *m || size < (int)(sizeof *m + m->n * sizeof *a)) return 0;
        for (i = 0; i < m->n; i++) FIX(a[i].frame, CHECK_BIG);
        return 1;
    }
    case Q_BOSS: {
        MBoss* m = (MBoss*)data;
        if (size < (int)offsetof(MBoss, part) || m->nparts > PARTS || size < (int)(offsetof(MBoss, part) + m->nparts * sizeof m->part[0])) return 0;
        FIX(m->fireball, CHECK_BIG);
        FIX(m->pos, CHECK_PLACE);
        for (i = 0; i < m->nparts; i++) {
            if (m->part[i].move < -1) m->part[i].move = -1;
            FIX(m->part[i].health, CHECK_BIG);
        }
        return 1;
    }
    }
    return 1;   /* from a later version: nobody here reads it */
}

/* the messages that always arrive */
static int check_message(void* data, int size) {
    Head* h = (Head*)data;
    if (size < (int)sizeof *h || h->slot >= NPLAYERS) return 0;
    switch (h->kind) {
    case K_LEVEL: {
        MLevel* m = (MLevel*)data;
        if (size < (int)sizeof *m || !CHECK_WAVE(m->wave)) return 0;
        if (m->quest < -1 || m->quest >= NPLAYERS) m->quest = -1;
        if (!CHECK_WAVE(m->back_wave)) m->back_wave = -1;
        if (m->party > NPLAYERS) m->party = NPLAYERS;
        FIX(m->back, CHECK_PLACE);
        return 1;
    }
    case K_HERO: {
        MHero* m = (MHero*)data;
        if (size < (int)sizeof *m || m->character < 0 || m->character > 15 || m->class_id < 0 || m->class_id >= NUM_COLORS) return 0;
        check_stats(&m->s);
        {
            static PlayerSave save;   /* (in the message it lies at an odd address) */
            memcpy(&save, &m->save, sizeof save);
            check_save(&save);
            memcpy(&m->save, &save, sizeof save);
        }
        return 1;
    }
    case K_STATS:
        if (size < (int)sizeof(MStats)) return 0;
        check_stats(&((MStats*)data)->s);
        return 1;
    case K_HURT: {
        MHurt* m = (MHurt*)data;
        if (size < (int)sizeof *m) return 0;
        FIX(m->amount, CHECK_BIG);
        FIX(m->dir, CHECK_PLACE);
        return 1;
    }
    case K_HEAL:
    case K_XP:
    case K_COINS:
        if (size < (int)sizeof(MAmount)) return 0;
        FIX(((MAmount*)data)->amount, CHECK_BIG);
        return 1;
    case K_GAIN: {
        const MGain* m = (const MGain*)data;
        if (size < (int)sizeof *m || m->gain > NET_GAIN_WAVE) return 0;
        return m->gain == NET_GAIN_WAVE ? m->index >> 8 < 14 && (m->index & 0xFF) < 8 : m->index <= 15;
    }
    case K_HIT: {
        MHit* m = (MHit*)data;
        if (size < (int)sizeof *m || m->enemy < 0 || m->enemy >= ENEMY_SLOTS) return 0;
        FIX(m->amount, CHECK_BIG);
        FIX(m->dir, CHECK_PLACE);
        return 1;
    }
    case K_CHIT: {
        MCHit* m = (MCHit*)data;
        if (size < (int)sizeof *m) return 0;
        if (m->hitnode < -1) m->hitnode = -1;
        FIX(m->amount, CHECK_BIG);
        FIX(m->dir, CHECK_PLACE);
        return 1;
    }
    case K_SHOT: {
        MShot* m = (MShot*)data;
        if (size < (int)sizeof *m || m->enemy < 0 || m->enemy >= ENEMY_SLOTS || m->shot > 2) return 0;
        FIX(m->to, CHECK_PLACE);
        FIX(m->from, CHECK_PLACE);
        return 1;
    }
    case K_FELL:
        return size >= (int)sizeof(MFell) && ((const MFell*)data)->enemy >= 0 && ((const MFell*)data)->enemy < ENEMY_SLOTS;
    case K_LAVA: {
        MLava* m = (MLava*)data;
        if (size < (int)sizeof *m) return 0;
        FIX(m->from, CHECK_PLACE);
        FIX(m->to, CHECK_PLACE);
        FIX(m->flight, CHECK_ANGLE);
        return 1;
    }
    case K_THROWN:
        if (size < (int)sizeof(MThrown)) return 0;
        FIX(((MThrown*)data)->vel, CHECK_PLACE);
        return 1;
    case K_NEW: {
        MNew* m = (MNew*)data;
        if (size < (int)sizeof *m || m->info < 0) return 0;
        m->opener = (s8)check_range(m->opener, -2, NPLAYERS - 1);
        FIX(m->duration, CHECK_BIG);
        check_floats(m->mat, 12, CHECK_ANGLE);
        check_floats(&m->mat[12], 4, CHECK_PLACE);
        return 1;
    }
    case K_TRIGGER:
        return size >= (int)sizeof(MTrigger);
    case K_OPEN: case K_DOOR: case K_GOLD: case K_GRAB: case K_DAMAGE: case K_GONE: case K_WAKE: case K_BAG: {
        MItem* m = (MItem*)data;
        if (size < (int)sizeof *m || m->index < -1) return 0;
        if (h->kind == K_DAMAGE && (m->value < -1 || m->value >= NPLAYERS)) return 0;
        FIX(m->amount, CHECK_BIG);
        FIX(m->pos, CHECK_PLACE);
        return 1;
    }
    case NET_K_TRIALS: {
        MTrials* m = (MTrials*)data;
        int w = m->wave >> 8, l = m->wave & 0xFF, i;
        if (size < (int)sizeof *m) return 0;
        if (!net_guest()) return 1;
        if (m->wave != 0 && (w < 1 || w > 11 || (m->rush ? l != trials_levels(w) - 1 : w == 5 || w == 6 || l >= trials_levels(w) - 1))) return 0;
        if (m->rush > 11 || m->gate > m->rush || (m->rush && m->count > 11)) return 0;
        for (i = 0; i < 3; i++)
            if (!(m->at[i] > -100000.0f && m->at[i] < 100000.0f)) return 0;
        m->open &= 31;   /* trials_state */
        {
            TrialMods known = trials_known() & ((1ull << TRIALS) - 1);
            m->all[0] &= (u32)known;
            m->all[1] &= (u32)(known >> 32);
            m->forced[0] &= m->all[0];
            m->forced[1] &= m->all[1];
            m->broken &= (1 << SUPER_GENS) - 1;
            for (i = 0; i < SUPER_GENS; i++)
                if (m->super[i] < -1) m->super[i] = -1;
            for (i = 0; i < POTATOES; i++) {
                TrialPotato* p = &m->pot[i];
                if (p->kind > POT_ENEMY || (p->kind == POT_HERO && p->who >= NPLAYERS) || (p->kind == POT_ENEMY && p->who >= ENEMY_SLOTS)) p->kind = POT_NONE;
                FIX(p->at, CHECK_PLACE);
                if (!(p->secs >= 0 && p->secs < 100)) p->secs = 0;
            }
        }
        if (m->it < -1 || m->it >= NPLAYERS) m->it = -1;
        for (i = 0; i < 3; i++)
            if (m->slot[i] < -1 || m->slot[i] >= ENEMY_SLOTS) m->slot[i] = -1;
        if (m->thief < -1 || m->thief >= ENEMY_SLOTS) m->thief = -1;
        if (m->tier < 1 || m->tier > trials_tiers()) m->tier = 1;
        if (m->heroes > NPLAYERS) m->heroes = NPLAYERS;
        return 1;
    }
    case NET_K_TRIAL_EVENT: {
        MTrialEvent* m = (MTrialEvent*)data;
        if (size < (int)sizeof *m || m->what < 1 || m->what >= TE_LAST || m->who < 0 || m->who >= NPLAYERS || m->slot < 0 || m->slot >= ENEMY_SLOTS + 16) return 0;
        FIX(m->a, CHECK_BIG);
        FIX(m->at, CHECK_PLACE);
        return 1;
    }
    case NET_K_REWARDS:   /* rewards_got keeps the numbers in their bounds */
        return size >= (int)sizeof(MRewards);
    case NET_K_ACHIEVE:
        return size >= (int)sizeof(MAchieve);
    case NET_K_PARTY:
        if (size < (int)sizeof(MParty)) return 0;
        if (((MParty*)data)->heroes > NPLAYERS) ((MParty*)data)->heroes = NPLAYERS;
        return 1;
    }
    return 1;   /* names, chat, seats, movies, sounds, the narrator... look at their own; and what a later version sends */
}
