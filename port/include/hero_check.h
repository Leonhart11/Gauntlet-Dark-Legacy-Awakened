/* A hero's save comes from a file or, online, from another PC. Numbers no version of the game writes are put right here,
 * before anything uses them. The rest stays as it is. Included by player.c and net_check.h. */
#ifndef PORT_HERO_CHECK_H
#define PORT_HERO_CHECK_H
#include "code/game/player.h"
#include <string.h>

/* not a number, or endless: 0; else kept within -limit to limit. (By its bits: no compiler option can leave that out) */
static inline void check_float(void* at, f32 limit) {
    u32 bits;
    f32 v;
    memcpy(&bits, at, 4);
    memcpy(&v, at, 4);
    if ((bits & 0x7F800000) == 0x7F800000) v = 0.0f;
    else if (v > limit) v = limit;
    else if (v < -limit) v = -limit;
    else return;
    memcpy(at, &v, 4);
}
static inline void check_floats(void* at, int n, f32 limit) {
    int i;
    for (i = 0; i < n; i++) check_float((char*)at + i * 4, limit);
}
static inline s32 check_range(s32 v, s32 low, s32 high) { return v < low ? low : v > high ? high : v; }

#define CHECK_BIG 1.0e7f
static inline void check_powerups(void* at, int n) {   /* PlayerPowerup, at any address */
    int i;
    for (i = 0; i < n; i++) {
        char* p = (char*)at + i * sizeof(PlayerPowerup);
        check_float(p + offsetof(PlayerPowerup, timeleft), CHECK_BIG);
        check_float(p + offsetof(PlayerPowerup, attributeadd), CHECK_BIG);
    }
}
static inline void check_atts(PlayerSaveAttributes* a) {
    s32 exp;
    memcpy(&exp, &a->exp, 4);
    exp = check_range(exp, 0, 1000000000);
    memcpy(&a->exp, &exp, 4);
    check_floats((char*)a + offsetof(PlayerSaveAttributes, health), 5, CHECK_BIG);
}
static inline void check_save(PlayerSave* save) {
    int i;
    save->last_alttype = (s16)(save->last_alttype < 0 || save->last_alttype > 15 ? 0 : save->last_alttype);
    save->last_color = (s8)(save->last_color < 0 || save->last_color >= NUM_COLORS ? 0 : save->last_color);
    if (save->control_scheme > 3) save->control_scheme = 0;
    for (i = 0; i < 16; i++) {
        PlayerCharSave* c = &save->stuff[i];
        check_atts(&save->atts[i]);
        check_float((char*)&save->stats[i] + offsetof(PlayerCharStats, total_playtime), 1.0e12f);
        c->potions = (s16)check_range(c->potions, 0, 9);
        c->npowerups = (s16)check_range(c->npowerups, 0, 11);
        check_powerups(c->powerups, 11);
    }
}
#endif
