/* Online play, the game's side: items, doors and switches (see net_game.c). */
#include "net_shared.h"

/* ---- items ----
 * The items the level starts with have the same place in Items on every PC. What comes later is known by a number of
 * its own: what was in chest N by CHILD + N, what the host added by MADE + a count. */
#define ITEMS 4096
#define CHILD 0x4000
#define MADE 0x8000
#define NO_ID 0xFFFF
static u16 s_item[ITEMS];        /* 0: from the start of the level */
int ng_first_made;         /* Items from here on came later */
static s16 s_fresh[32];          /* the host's new items, told to the others once they are in place */
static int s_nfresh;
static int s_chest_index = -1;

void net_items_loaded(void) {
    memset(s_item, 0, sizeof s_item);
    if (!ng_resuming) ng_made = 0;
    s_nfresh = 0;
    ng_first_made = NumItems;
}
void net_item_slot(int index) {
    if (index >= 0 && index < ITEMS) s_item[index] = NO_ID;
}
void net_chest_child(struct item* chest, struct item* child) {
    int c = chest - Items, i = child - Items;
    if (i < ITEMS && c < ITEMS) s_item[i] = s_item[c] == 0 ? CHILD + c : NO_ID;
}
static u16 item_id(const struct item* item) {
    int i = item - Items;
    return i < 0 || i >= ITEMS ? NO_ID : s_item[i] != 0 ? s_item[i] : (u16)i;
}
struct item* ng_find_item(u16 id) {
    int i;
    if (id == NO_ID) return NULL;
    if (id < CHILD) return id < NumItems && s_item[id] == 0 && Items[id].active != -1 ? &Items[id] : NULL;
    for (i = 0; i < NumItems && i < ITEMS; i++)
        if (s_item[i] == id && Items[i].active != -1) return &Items[i];
    return NULL;
}

/* the host's items that nobody else knows yet */
void ng_tell_fresh(void) {
    int i;
    for (i = 0; i < s_nfresh; i++) {
        struct item* item = &Items[s_fresh[i]];
        MNew m;
        if (item->active == -1) continue;
        ng_head(&m.h, K_NEW, 0);
        m.id = item_id(item);
        m.info = (s16)(item->info - WorldInfo.iteminfo);
        m.active = item->active;
        m.minoff = item->minoff;
        m.opener = item->opener;
        m.nograb = item->info->type == 1 ? item->data.powerup.nograb : 0;
        m.value = item->info->type == 1 ? item->data.powerup.value : 0;
        m.properties = item->info->type == 1 ? item->data.powerup.properties : 0;
        m.duration = item->info->type == 1 ? item->data.powerup.duration : 0.0f;
        memcpy(m.mat, item->objgrp.worldmat, sizeof m.mat);
        ng_tell(&m, sizeof m);
    }
    s_nfresh = 0;
}
void net_item_made(struct item* item) {
    int i = item - Items;
    if (!net_on() || net_guest() || !ng_ready || i >= ITEMS || s_nfresh >= 32) return;
    s_item[i] = MADE + ng_made++ % 0x7F00;
    s_fresh[s_nfresh++] = (s16)i;
}

static void item_message(MItem* m, int kind, int num, const struct item* item) {
    if (!net_guest()) ng_tell_fresh();
    memset(m, 0, sizeof *m);
    ng_head(&m->h, kind, num < 0 ? 0 : num);
    m->id = item_id(item);
}
static int telling(void) { return net_on() && ng_ready && !ng_applying; }

int net_chest_index(int index) { return s_chest_index >= 0 ? s_chest_index : index; }

void net_chest_opened(struct item* chest, int num) {
    MItem m;
    if (!telling()) return;
    item_message(&m, K_OPEN, num, chest);
    m.index = chest->data.container.index;
    ng_tell(&m, sizeof m);
}
void net_door_opened(struct item* door, int num) {
    MItem m;
    if (!telling()) return;
    item_message(&m, K_DOOR, num, door);
    ng_tell(&m, sizeof m);
}
void net_gold_taken(struct item* chest, int num) {
    MItem m;
    if (!telling()) return;
    item_message(&m, K_GOLD, num, chest);
    ng_tell(&m, sizeof m);
}
void net_grabbed(struct item* item, int num, int before) {
    MItem m;
    int gone;
    if (!telling() || net_remote(num) || item->info->type != 1) return;
    gone = (item->active & 0x100) != 0;
    if (!gone && item->data.powerup.value == before) return;
    item_message(&m, K_GRAB, num, item);
    m.index = (s16)gone;
    m.type = item->data.powerup.value;
    ng_tell(&m, sizeof m);
}
int net_damage_item(struct item* item, float amount, unsigned type, int num, float* result) {
    MItem m;
    if (!net_on() || ng_applying || (net_guest() && ng_loaded == 0)) return 0;
    if (!ng_decides(num)) {
        *result = item->armor == -1 ? -1.0f : item->health > 0 ? (f32)item->health : 1.0f;
        return 1;
    }
    item_message(&m, K_DAMAGE, num, item);
    m.value = (s16)(num < 0 ? -1 : num);
    m.amount = amount;
    m.type = (s32)type;
    ng_applying++;
    *result = DamageItem(item, amount, type, num);
    ng_applying--;
    m.index = item->info->type == 2 ? item->data.container.index : -1;
    if (ng_ready) ng_tell(&m, sizeof m);
    return 1;
}
void net_item_woke(struct item* item) {
    MItem m;
    if (net_guest() || !telling()) return;
    item_message(&m, K_WAKE, 0, item);
    ng_tell(&m, sizeof m);
}
void net_item_gone(struct item* item) {
    MItem m;
    if (net_guest() || !telling()) return;
    item_message(&m, K_GONE, 0, item);
    ng_tell(&m, sizeof m);
}
void net_item_bag(struct item* item, const float* pos) {
    MItem m;
    if (!net_on() || net_guest() || !ng_ready || item == NULL) return;
    item_message(&m, K_BAG, 0, item);
    memcpy(m.pos, pos, 12);
    ng_tell(&m, sizeof m);
}
void net_item_thrown(struct item* item, const float* vel) {
    MThrown m;
    if (!net_on() || net_guest() || !ng_ready || item == NULL) return;
    ng_tell_fresh();
    ng_head(&m.h, K_THROWN, 0);
    m.id = item_id(item);
    memcpy(m.vel, vel, 12);
    ng_tell(&m, sizeof m);
}
void net_lava(const float* from, const float* to, float flight) {
    MLava m;
    if (!net_on() || net_guest() || !ng_ready) return;
    ng_head(&m.h, K_LAVA, 0);
    memcpy(m.from, from, 12);
    memcpy(m.to, to, 12);
    m.flight = flight;
    net_send(-1, &m, sizeof m);
}
void net_trigger(struct item* item, int daction, int state, int flags, int camera) {
    struct worldobj* t = item->data.trigger.target;
    MTrigger m;
    if (net_guest() || !telling()) return;
    if (item->daction == daction && !camera && (t == NULL || (t->triggerstate == state && t->flags == flags))) return;
    ng_head(&m.h, K_TRIGGER, 0);
    m.id = item_id(item);
    m.daction = item->daction;
    m.state = t != NULL ? t->triggerstate : 0;
    m.flag = t != NULL && (t->flags & 0x04000000) != 0;
    m.camera = (u8)camera;
    if (camera == 2 && item->data.trigger.camid >= 0) host_log("online: the camera shows what switch %d does\n", item->data.trigger.id);
    ng_tell(&m, sizeof m);
}

void pc_secret_coin(void);         /* items.c */
void net_coin_found(void) {
    if (net_on() && ng_save_at == 0.0) ng_save_at = host_seconds() + 2.0;
}

static void expire(struct item* item, int time) {
    item->activetime = (s16)time;
    item->active |= 0x100;
}

/* takes the host's word on the level: a guest, or the host doing its own again */
static int follows(void) { return net_guest() || ng_replaying; }

/* what another PC's hero took, above that hero's panel; gold that is shared above everybody's who got a part */
static void show_find(int num, int kind, int value, int split) {
    int i, part;
    for (i = 0; i < NPLAYERS; i++) {
        if (!ng_h[i].puppet || players[i].state != 1) continue;
        if (kind != 1 || value < 0 || !split) {
            if (i == num) add_got_it(i, kind, value);
        } else if ((part = coop_gold_shown(num, i, value)) > 0) add_got_it(i, 1, part);
    }
}

void ng_apply_item(const Head* h, int size) {
    const MItem* m = (const MItem*)h;
    struct item* item;
    int num = h->slot, i;
    if (h->kind == K_NEW) {
        const MNew* n = (const MNew*)h;
        f32 mat[16];
        if (!follows() || size < (int)sizeof *n || n->info < 0 || ng_find_item(n->id) != NULL) return;
        memcpy(mat, n->mat, sizeof mat);
        item = AddItemSub(&WorldInfo.iteminfo[n->info], mat);
        i = item - Items;
        if (i < ITEMS) s_item[i] = n->id;
        item->active = n->active & ~0x4000;
        item->minoff = n->minoff;
        item->opener = n->opener;
        if (item->info->type == 1) {
            item->data.powerup.value = n->value;
            item->data.powerup.nograb = n->nograb;
            item->data.powerup.duration = n->duration;
            item->data.powerup.properties = n->properties;
        }
        if (item->minoff == 0) MBTreeClearFlags(item->objgrp.node, 2, 0);
        else MBTreeSetFlags(item->objgrp.node, 2, 0);
        return;
    }
    if (h->kind == K_THROWN) {
        const MThrown* t = (const MThrown*)h;
        f32 vel[3];
        if (!follows() || size < (int)sizeof *t || (item = ng_find_item(t->id)) == NULL) return;
        memcpy(vel, t->vel, 12);
        pc_item_thrown(item, vel);
        return;
    }
    if (h->kind == K_TRIGGER) {
        const MTrigger* t = (const MTrigger*)h;
        struct worldobj* w;
        if (!follows() || size < (int)sizeof *t || (item = ng_find_item(t->id)) == NULL || item->info->type != 5) return;
        item->daction = t->daction;
        w = item->data.trigger.target;
        if (w != NULL) {
            /* let go, but a hero is on the bridge here, which the host may not see yet: it stays until they are off */
            if (!(pc_trigger_held(item) && !(t->state & 0x20) && OnWobj(w, 0))) w->triggerstate = t->state;
            if (t->flag) w->flags |= 0x04000000;
            else w->flags &= ~0x04000000;
        }
        if (t->camera) {
            if (item->data.trigger.flags & 0x1000) ShakeCamera(0, 0, 0xB4, 0x64, 0.1f);
            if (t->camera == 2 && item->data.trigger.camid >= 0) {
                TRANSMITTER* p = &Transmitters[item->data.trigger.camid];
                host_log("online: the camera shows what switch %d does\n", item->data.trigger.id);
                TriggerCameraActivate((u8*)w, p->pos, p->pyr, p->delay, 30, 0);
            }
        }
        return;
    }
    if (size < (int)sizeof *m || (item = ng_find_item(m->id)) == NULL) return;
    switch (h->kind) {
    case K_OPEN:
        if (item->info->type != 2 || item->action != 0 || (item->active & 1)) break;
        AudioOpenChest(item->objgrp.coll_pos);
        item->active |= 1;
        item->opener = (s8)num;
        item->data.container.index = m->index;
        if (m->index >= 0) {
            s32 opener = num;
            OpenChest(item, &opener);
        }
        break;
    case K_DOOR:
        if (item->info->type != 7 || (item->active & 1)) break;
        item->active |= 1;
        AudioDoor(item->objgrp.coll_pos, item->info->info.subtype);
        break;
    case K_GOLD:
        if (item->info->type != 2) break;
        if (!ng_replaying) show_find(num, 1, pc_item_gold(item), 1);
        expire(item, 8);
        break;
    case K_GRAB: {
        int kind = item->info->info.subtype;
        if (item->info->type != 1) break;
        if (!ng_replaying && kind != 10 && kind != 13 && kind != 15 && kind != 16)   /* those came with K_GAIN */
            show_find(num, kind, kind == 1 ? pc_item_gold(item) : item->data.powerup.value, !tm_own_gold(item));
        item->data.powerup.value = m->type;
        if (!m->index) break;
        if (kind == 1 && !ng_replaying) pc_secret_coin();
        if (kind == 14 && !ng_replaying && host_seconds() - ng_ready_at >= 3.0)   /* sooner: it was taken before this PC came */
            pc_scroll_found(m->type - 1);
        if (kind == 10) {   /* what it gives came with K_GAIN */
            if (!ng_replaying) RuneDispTimer = 300;
            RuneItem = 0;
        }
        for (i = 0; i < NPLAYERS; i++)
            if (players[i].speech_req == (s32*)item) players[i].speech_req = NULL;
        expire(item, 8);
        if (item->data.powerup.container != NULL) {
            if (item->objgrp.node != NULL && item->objgrp.node->parent != ItemRootNode) {
                MBNodeSetParent(item->objgrp.node, ItemRootNode);
                UpdateObjWorldMat(&item->objgrp);
            }
            expire(item->data.powerup.container, 8);
        }
        break;
    }
    case K_DAMAGE:
        if (item->info->type == 2 && m->index >= 0 && !(item->active & 1)) s_chest_index = m->index;
        DamageItem(item, m->amount, (u32)m->type, m->value);
        s_chest_index = -1;
        break;
    case K_WAKE:
        if (!follows()) break;
        item->active |= 1;
        item->daction = 1;
        break;
    case K_GONE:
        if (follows()) DeleteItem(item, 0);
        break;
    case K_BAG: {
        f32 pos[3];
        if (!follows()) break;
        memcpy(pos, m->pos, 12);
        if (host_seconds() - ng_ready_at < 3.0) {   /* it lies there long since */
            item->minoff = 0;
            MBTreeClearFlags(item->objgrp.node, 2, 0);
            memcpy(item->objgrp.worldmat[3], pos, 12);
            pc_place_dropped(item);
            break;
        }
        item->minoff = 10;
        StartBagFX(pos, item, 0.0f);
        break;
    }
    }
}
