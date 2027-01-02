/* The saved heroes (saves.h). The game (port/sdk/card.c, src/code/game/memcard.c) keeps each in a file of its own,
 * save\heroes\hero_NNNN.gdlhero, with that hero's own controls beside it (.gdlctl; up to 1.0.0 .gdlbinds):
 *   0x00 "GDLH", 0x04 u32 version (1; 2: in a colour of players 5 to 8), 0x08 SavedFileInfo (16), 0x18 PlayerSave (0x1434).
 * PlayerSave (include/code/game/player.h): 0x00 name[8], 0x08 s16 class played last, 0x0A s8 colour,
 *   0x10 atts[16] of 0x18 (s32 experience first), 0x350 stuff[16] of 0xF0 (s32 gold at 0x30). All little-endian.
 *
 * Backups are folders in save\backups, named by their date, with plain copies of those files under the same names (and dates).
 * A backup of everything also holds the settings: the files in s_sets under their own names, and launcher.ini with the launcher's
 * settings (s_keys; not its folders, which belong to this PC). An empty file there means there was none, so the defaults counted:
 * restoring it removes the one there now. A settings file a backup doesn't have at all is left alone. New settings files of the
 * game go in s_sets, new settings of the launcher in s_keys.
 * A hero deleted here (saves_delete) or in the game (port/sdk/card.c pc_hero_remove) is moved to a "... deleted" folder there.
 * Backups from elsewhere (saves_import) are checked and copied to a "... imported" folder there. They can be somebody else's: only the
 * file names above are taken, each with its own limits, and settings that name a folder or a server stay this PC's.
 * A restore first copies what it replaces to a "... replaced" folder there. The game reads its list of heroes once, at its
 * start, and writes heroes back as it goes on, so nothing is restored, deleted or renamed while it runs. */
#include "saves.h"
#include "../../port/host/prices.h"      /* PRESTIGE_MOST */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define HERO_SIZE 5196
#define HERO "gdlhero"
#define BINDS "gdlbinds"
#define CONTROLS "gdlctl"
#define ENDGAME "gdlend"      /* what the end-game keeps for the hero, since 1.1.0 */

static const char *const classes[16] = { "Warrior", "Valkyrie", "Wizard", "Archer", "Dwarf", "Knight", "Sorceress", "Jester",
                                         "Minotaur", "Falconess", "Jackal", "Tigress", "Ogre", "Unicorn", "Medusa", "Hyena" };
static const char *const colors[8] = { "Yellow", "Blue", "Red", "Green", "Teal", "Purple", "Orange", "White" };
const char *saves_class(int c) { return c >= 0 && c < 16 ? classes[c] : "Hero"; }
const char *saves_color(int c) { return c >= 0 && c < 8 ? colors[c] : ""; }

static const struct { const char *file, *live, *what; } s_sets[SV_NSETS] = {   /* live: where it is in the game folder */
    { "controls.ini", "controls.ini", "controls" }, { "graphics.ini", "graphics.ini", "graphics" }, { "game.ini", "game.ini", "sound and game options" },
    { "options.gdlopts", "save/heroes/options.gdlopts", "sound and game options" },   /* the original game's own options (memcard.c) */
    { "coop.ini", "coop.ini", "coop rules" }, { "online.ini", "online.ini", "online" }, { "launcher.ini", NULL, "launcher" } };
static const struct { const char *sec, *key; int def; } s_keys[] = { { "Launcher", "Logs", 1 }, { "Launcher", "TextSize", 1 }, { "Launcher", "CheckUpdates", 1 },
    { "Launcher", "BetaVersions", -1 },   /* -1: never chosen (ui.c betas_def) */
    { "Music", "Play", 1 }, { "Music", "Volume", 50 }, { "Music", "Mute", 0 } };
#define NKEYS (int)(sizeof s_keys / sizeof s_keys[0])
static char g_ini[PATHMAX]; static unsigned g_set[SV_NSETS];
void saves_init(const char *launcher_ini) { snprintf(g_ini, sizeof g_ini, "%s", launcher_ini); }

static char g_at[PATHMAX];   /* the game folder of the last look */
static SaveHero *g_h; static int g_n; static SaveBackup *g_b; static int g_nb, g_running, g_rev;

static int s32_at(const unsigned char *p) { return (int)((unsigned)p[0] | (unsigned)p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24); }
static unsigned sum_of(const unsigned char *d, int n) { unsigned h = 2166136261u; for (int i = 0; i < n; i++) h = (h ^ d[i]) * 16777619u; return h; }
static int level_of(int exp) {                               /* player.c ExpToLevel */
    for (int l = 99; l > 1; l--) if (exp >= (l <= 60 ? (l - 1) * (l * 30 + 1000) : 165200 + (l - 60) * 4600)) return l;
    return 1;
}
static void others(SaveHero *h) {                           /* a character that started over (prestige) counts also at level 1 */
    size_t o = 0; h->others[0] = 0;
    for (int i = 0; i < 16; i++) { char st[16] = ""; if (i == h->cls || (h->levels[i] < 2 && !h->stars[i])) continue;
        if (h->stars[i]) snprintf(st, sizeof st, " (%d star%s)", h->stars[i], h->stars[i] == 1 ? "" : "s");
        o += snprintf(h->others + o, sizeof h->others - o, "%s%s %d%s", o ? ", " : "", classes[i], h->levels[i], st); }
}
static void parse(SaveHero *h, const unsigned char *d, int n) {
    h->state = SV_DAMAGED; h->sum = d ? sum_of(d, n) : 0; if (!d || n < 8 || memcmp(d, "GDLH", 4)) return;
    unsigned ver = (unsigned)s32_at(d + 4); if (ver > 2) { if (ver < 100) h->state = SV_NEWER; return; }
    const unsigned char *s = d + 0x18; if (n != HERO_SIZE || !ver) return;
    int cls = (short)(s[8] | s[9] << 8), col = (signed char)s[10]; if (cls < 0 || cls > 15 || col < 0 || col > 7) return;
    int k = 0; for (int i = 0; i < 8 && s[i]; i++) h->name[k++] = s[i] >= 32 && s[i] < 127 ? (char)s[i] : '?';
    h->name[k] = 0; if (!k) strcpy(h->name, "NoName");       /* as the game lists it */
    h->cls = cls; h->color = col; h->state = SV_OK; h->gold = s32_at(s + 0x350 + 0xF0 * cls + 0x30);
    for (int i = 0; i < 16; i++) h->levels[i] = level_of(s32_at(s + 0x10 + 0x18 * i));
    h->level = h->levels[cls]; others(h);
}

static void path(char *out, const char *install, const char *rest) { snprintf(out, PATHMAX, "%s/save%s%s", install, rest[0] ? "/" : "", rest); }
static void file_at(char *out, const char *dir, int num, const char *ext) { snprintf(out, PATHMAX, "%s/hero_%04d.%s", dir, num, ext); }

static int by_num(const void *a, const void *b) { const SaveHero *x = a, *y = b; return x->num < y->num ? -1 : x->num > y->num; }
static int by_new(const void *a, const void *b) { return strcmp(((const SaveBackup *)b)->id, ((const SaveBackup *)a)->id); }
static int end_ok(const unsigned char *d, int n, const unsigned char *name);
/* Garm's Seals, achievements and prestige stars, to show them. Formats: port/host/trials.c trials_hero_save, achieve.c, prestige.c, rewards.c */
static void read_end(SaveHero *h, const unsigned char *d, int n, const unsigned char *name) {
    const char *t = (const char *)d, *at; unsigned long long has = 0; int xp, gold, paid;
    if (h->state != SV_OK || end_ok(d, n, name) != 1) return;
    h->known = 1; sscanf(strstr(t, "\nSeals=") + 7, "%d", &h->seals);
    if ((at = strstr(t, "\nParts=")) && sscanf(at + 7, "%d,%d,%d", &xp, &gold, &paid) == 3 && paid > 0) h->seals -= paid;   /* already spent on a part of a reward */
    if (h->seals < 0) h->seals = 0;
    if ((at = strstr(t, "\nAchievements="))) sscanf(at + 14, "%16llX", &has);
    for (int i = 0; i < SV_MEDALS; i++) h->medals += (int)(has >> i & 1);
    if ((at = strstr(t, "\nPrestige=")) && strspn(at + 10, "0123456789") == 16) for (int i = 0; i < 16; i++) { int k = at[10 + i] - '0'; h->stars[i] = k > PRESTIGE_MOST ? PRESTIGE_MOST : k; }
    others(h);
}
static int read_heroes(const char *dir, SaveHero **out) {
    PlatFile *f; int nf = plat_list(dir, &f), n = 0; *out = calloc(nf + 1, sizeof **out); if (!*out) { free(f); return 0; }
    for (int i = 0; i < nf; i++) {
        int num, used = 0; char p[PATHMAX], want[32];
        if (f[i].dir || sscanf(f[i].name, "hero_%d.gdlhero%n", &num, &used) != 1 || !used || f[i].name[used] || num < 0) continue;
        snprintf(want, sizeof want, "hero_%04d." HERO, num); if (strcmp(f[i].name, want)) continue;   /* the only name the game opens */
        SaveHero *h = &(*out)[n++]; int len = 0; h->num = num; h->time = f[i].time; file_at(p, dir, num, HERO);
        unsigned char *d = plat_read_file(p, 1 << 20, &len), name[8] = { 0 }; parse(h, d, len); if (h->state == SV_OK) memcpy(name, d + 0x18, 8); free(d);
        file_at(p, dir, num, CONTROLS); if (plat_exists(p)) { d = plat_read_file(p, 1 << 20, &len); if (d) h->sum = h->sum * 31 ^ sum_of(d, len); free(d); }   /* other controls make another state of the hero */
        file_at(p, dir, num, ENDGAME); if (plat_exists(p)) { d = plat_read_file(p, 1 << 20, &len); if (d) { h->sum = h->sum * 31 ^ sum_of(d, len); d[len] = 0; read_end(h, d, len, name); } free(d); h->end = 1; }
    }
    free(f); qsort(*out, n, sizeof **out, by_num); return n;
}

/* a folder's entries in one number, to see that something changed */
static unsigned mark_of(const char *dir) {
    PlatFile *f; int n = plat_list(dir, &f); unsigned m = (unsigned)n;
    for (int i = 0; i < n; i++) { size_t L = strlen(f[i].name); if (L > 4 && !strcmp(f[i].name + L - 4, ".tmp")) continue;   /* the game is writing it */
        m = m * 31 + (sum_of((const unsigned char *)f[i].name, (int)L) ^ sum_of((const unsigned char *)&f[i].size, 8) ^ sum_of((const unsigned char *)&f[i].time, 8)); }
    free(f); return m;
}

/* ---- the settings files ---- */
static void set_path(char *out, const char *install, const char *dir, int i) { snprintf(out, PATHMAX, "%s/%s", dir ? dir : install, dir ? s_sets[i].file : s_sets[i].live); }
static unsigned char *read_text(const char *p, int max, int *n) { unsigned char *d = plat_read_file(p, max, n); if (d) d[*n] = 0; return d; }
/* one settings file's contents, in the backup folder dir, or with dir NULL the one that counts now. *n 0: there is none. NULL: it can't be read */
static unsigned char *set_read(const char *install, const char *dir, int i, int *n) {
    char p[PATHMAX]; *n = 0;
    if (!s_sets[i].live) {                                   /* the launcher's: always written out in full */
        char *t = calloc(1, 1024); if (!t) return NULL;
        if (dir) set_path(p, install, dir, i); else snprintf(p, sizeof p, "%s", g_ini);
        for (int k = 0; k < NKEYS; k++) *n += snprintf(t + *n, 1024 - *n, "%s%s%s%s=%d\r\n", !k || strcmp(s_keys[k].sec, s_keys[k - 1].sec) ? "[" : "",
            !k || strcmp(s_keys[k].sec, s_keys[k - 1].sec) ? s_keys[k].sec : "", !k || strcmp(s_keys[k].sec, s_keys[k - 1].sec) ? "]\r\n" : "", s_keys[k].key, ini_geti(p, s_keys[k].sec, s_keys[k].key, s_keys[k].def));
        return (unsigned char *)t;
    }
    set_path(p, install, dir, i); if (!plat_exists(p)) return calloc(1, 1);
    return plat_read_file(p, 1 << 20, n);
}
static unsigned set_sum(const char *install, const char *dir, int i) { int n; unsigned char *d = set_read(install, dir, i, &n); unsigned s = d ? sum_of(d, n) : 0; free(d); return s; }
static int set_put(const char *install, const char *dir, int i) {     /* a backup's file becomes the one that counts */
    char p[PATHMAX]; int n, ok = 1;
    if (!s_sets[i].live) { set_path(p, install, dir, i);
        for (int k = 0; k < NKEYS; k++) { int v = ini_geti(p, s_keys[k].sec, s_keys[k].key, s_keys[k].def);
            if (ini_geti(g_ini, s_keys[k].sec, s_keys[k].key, s_keys[k].def) != v) ok = ini_seti(g_ini, s_keys[k].sec, s_keys[k].key, v) && ok; }
        return ok; }
    unsigned char *d = set_read(install, dir, i, &n); if (!d) return 0;
    set_path(p, install, NULL, i);
    ok = n ? plat_write_file(p, d, n, 0) : !plat_exists(p) || !remove(p); free(d); return ok;
}
static int set_keep(const char *install, const char *dir, int i) {    /* the one that counts now, into a backup */
    char p[PATHMAX]; int n; unsigned char *d = set_read(install, NULL, i, &n); set_path(p, install, dir, i);
    int ok = d && plat_write_file(p, d, n, 0); free(d); return ok;
}
static int set_any(int i) { return s_sets[i].live || g_ini[0]; }     /* a game without a launcher has none of its settings (port/host/savefiles.c) */
static int differs(const SaveBackup *b, int i) { return (b->has >> i & 1) && b->set[i] != g_set[i]; }
int saves_settings_differ(const SaveBackup *b, char *what, int cap) {
    const char *w[SV_NSETS]; int n = 0, k = 0, o = 0; what[0] = 0;
    for (int i = 0; i < SV_NSETS; i++) if (differs(b, i)) { n++; if (!k || strcmp(w[k - 1], s_sets[i].what)) w[k++] = s_sets[i].what; }
    for (int i = 0; i < k && o < cap; i++) o += snprintf(what + o, cap - o, "%s%s", !i ? "" : i == k - 1 ? " and " : ", ", w[i]);
    return n;
}

int saves_look(const char *install, int force) {
    static char was[PATHMAX]; static unsigned mh, mb; char dh[PATHMAX], db[PATHMAX], exe[PATHMAX];
    path(dh, install, "heroes"); path(db, install, "backups"); snprintf(exe, sizeof exe, "%s/" GAME_EXE, install); g_running = plat_in_use(exe);
    unsigned h = mark_of(dh), b = mark_of(db); int other = strcmp(was, install) != 0; snprintf(was, sizeof was, "%s", install); snprintf(g_at, sizeof g_at, "%s", install);
    if (force || other || h != mh) { mh = h; free(g_h); g_n = read_heroes(dh, &g_h); g_rev++; }
    for (int i = 0; i < SV_NSETS; i++) { unsigned s = set_any(i) ? set_sum(install, NULL, i) : 0; if (s != g_set[i]) { g_set[i] = s; g_rev++; } }
    if (force || other || b != mb) {
        for (int i = 0; i < g_nb; i++) free(g_b[i].h);
        free(g_b); g_b = NULL; g_nb = 0; mb = b; g_rev++;
        PlatFile *f; int nf = plat_list(db, &f); g_b = calloc(nf + 1, sizeof *g_b);
        for (int i = 0; i < nf && g_b; i++) {
            SaveBackup *k = &g_b[g_nb]; int *w = k->when; char p[PATHMAX];
            if (!f[i].dir || strlen(f[i].name) >= sizeof k->id || sscanf(f[i].name, "%4d-%2d-%2d %2d.%2d.%2d", w, w + 1, w + 2, w + 3, w + 4, w + 5) != 6) continue;
            strcpy(k->id, f[i].name); k->kept = strstr(k->id, " replaced") ? SV_REPLACED : strstr(k->id, " deleted") ? SV_DELETED : strstr(k->id, " imported") ? SV_IMPORTED : 0; snprintf(p, sizeof p, "%s/%s", db, k->id);
            k->n = read_heroes(p, &k->h);
            for (int j = 0; j < SV_NSETS; j++) { char q[PATHMAX]; set_path(q, install, p, j); if (set_any(j) && plat_exists(q)) { k->has |= 1u << j; k->set[j] = set_sum(install, p, j); } }
            if (k->n || k->has) g_nb++; else { free(k->h); memset(k, 0, sizeof *k); }
        }
        free(f); if (g_b) qsort(g_b, g_nb, sizeof *g_b, by_new);
    }
    return g_rev;
}
const SaveHero *saves_heroes(int *n) { *n = g_n; return g_h; }
const SaveBackup *saves_backups(int *n) { *n = g_nb; return g_b; }
int saves_game_running(void) { return g_running; }

static const SaveHero *hero_at(int num) { for (int i = 0; i < g_n; i++) if (g_h[i].num == num) return &g_h[i]; return NULL; }
/* no hero has this number, and no file of one that is gone lies there: writing a hero there loses nothing */
static int is_free(int num) {
    static const char *const ext[3] = { ENDGAME, CONTROLS, BINDS }; char d[PATHMAX], p[PATHMAX]; if (hero_at(num)) return 0;
    path(d, g_at, "heroes"); for (int i = 0; i < 3; i++) { file_at(p, d, num, ext[i]); if (plat_exists(p)) return 0; }
    return 1;
}
/* a free number that none of these heroes has either: one that is restored later would replace this one */
static int free_num(const SaveHero *h, int n) {
    for (int num = 0; ; num++) { int i = 0; while (i < n && h[i].num != num) i++; if (i == n && is_free(num)) return num; }
}
int saves_target(const SaveHero *b, const SaveHero **now) {
    *now = NULL;
    for (int i = 0; i < g_n; i++) if (g_h[i].state == SV_OK && g_h[i].sum == b->sum) return -1;
    const SaveHero *h = hero_at(b->num);
    if ((!h && is_free(b->num)) || (h && (h->state == SV_DAMAGED || (h->state == SV_OK && !strcmp(h->name, b->name))))) { *now = h; return b->num; }
    return free_num(NULL, 0);
}

/* a new folder in save\backups, named by the time (when, or NULL: now); its path goes to dir */
static int make_dir_at(const char *install, const int *when, const char *tail, char *dir) {
    int v[6]; char p[PATHMAX], name[64]; path(p, install, ""); plat_mkdir(p); path(p, install, "backups"); plat_mkdir(p); if (when) memcpy(v, when, sizeof v); else plat_local_time(0, v);
    for (int i = 1; i < 100; i++) {
        int n = snprintf(name, sizeof name, "%04d-%02d-%02d %02d.%02d.%02d%s", v[0], v[1], v[2], v[3], v[4], v[5], tail);
        if (i > 1) snprintf(name + n, sizeof name - n, " (%d)", i);
        snprintf(dir, PATHMAX, "%s/%s", p, name); if (!plat_exists(dir)) return plat_mkdir(dir);
    }
    return 0;
}
static int make_dir(const char *install, const char *tail, char *dir) { return make_dir_at(install, NULL, tail, dir); }
/* copies one file with its date. Returns 1, 0 when that failed, 2 when there is none */
static int copy(const char *from, const char *to, long long time) {
    int n; if (!plat_exists(from)) return 2;
    unsigned char *d = plat_read_file(from, 1 << 20, &n); int ok = d && plat_write_file(to, d, n, time);
    free(d); return ok;
}
/* a file beside the hero's: when there is none, the one another hero left at the new place must not count either */
static int copy_beside(const char *from, int num, const char *to, int num2, const char *ext, long long time) {
    char a[PATHMAX], b[PATHMAX]; file_at(a, from, num, ext); file_at(b, to, num2, ext); int r = copy(a, b, time);
    if (r == 2) return !plat_exists(b) || !remove(b);
    return r;
}
static int copy_hero(const char *from, int num, const char *to, int num2, long long time) {
    char a[PATHMAX], b[PATHMAX]; file_at(a, from, num, HERO); file_at(b, to, num2, HERO); if (copy(a, b, time) != 1) return 0;
    return copy_beside(from, num, to, num2, BINDS, time) && copy_beside(from, num, to, num2, CONTROLS, time) && copy_beside(from, num, to, num2, ENDGAME, time);
}
/* after a failed restore: a hero's files are again those kept in dir from, or none when from is NULL. 0: some couldn't be */
static int put_back(const char *from, const char *to, int num, long long time) {
    static const char *const ext[4] = { ENDGAME, CONTROLS, BINDS, HERO }; char a[PATHMAX], b[PATHMAX]; int ok = 1;
    for (int i = 0; i < 4; i++) {
        file_at(b, to, num, ext[i]); if (from) file_at(a, from, num, ext[i]);
        if (!from || !plat_exists(a)) { if (plat_exists(b) && remove(b)) ok = 0; continue; }
        int na, nb; unsigned char *x = plat_read_file(a, 1 << 20, &na), *y = plat_read_file(b, 1 << 20, &nb);
        if (!x || ((!y || na != nb || memcmp(x, y, na)) && !plat_write_file(b, x, na, time))) ok = 0;
        free(x); free(y);
    }
    return ok;
}
static void drop(const char *dir) {                          /* a backup that didn't finish: only a folder make_dir just made */
    PlatFile *f; int n = plat_list(dir, &f); char p[PATHMAX];
    for (int i = 0; i < n; i++) if (!f[i].dir) { snprintf(p, sizeof p, "%s/%s", dir, f[i].name); remove(p); }
    free(f); plat_rmdir(dir);
}

static int said(char *msg, int cap, int heroes, const char *who, int settings, const char *what) {   /* "2 heroes and your settings are restored." */
    char h[48] = ""; if (heroes == 1) snprintf(h, sizeof h, "%s", who); else if (heroes) snprintf(h, sizeof h, "%d heroes", heroes);
    return snprintf(msg, cap, "%s%s %s %s.", h, !settings ? "" : heroes ? " and your settings" : "Your settings", heroes == 1 && !settings ? "is" : "are", what);
}

int saves_backup(const char *install, int num, char *msg, int cap) {
    char from[PATHMAX], dir[PATHMAX]; int done = 0, left = 0, all = num < 0; const char *who = "";
    saves_look(install, 1); path(from, install, "heroes");
    for (int i = 0; i < g_n; i++) if (num < 0 || g_h[i].num == num) { if (g_h[i].state == SV_OK) { done++; who = g_h[i].name; } else left++; }
    if (!done && !all) { snprintf(msg, cap, left ? "There is nothing readable to back up." : "That hero isn't there any more."); return 0; }
    if (!make_dir(install, "", dir)) { snprintf(msg, cap, "Couldn't make a folder in save\\backups."); return 0; }
    for (int i = 0; i < g_n; i++) if ((num < 0 || g_h[i].num == num) && g_h[i].state == SV_OK && !copy_hero(from, g_h[i].num, dir, g_h[i].num, g_h[i].time)) {
        drop(dir); snprintf(msg, cap, "Couldn't write the backup. Is the disk full?"); saves_look(install, 1); return 0; }
    for (int i = 0; i < SV_NSETS && all; i++) if (set_any(i) && !set_keep(install, dir, i)) {
        drop(dir); snprintf(msg, cap, "Couldn't back up the settings (%s), so no backup was made.", s_sets[i].file); saves_look(install, 1); return 0; }
    said(msg, cap, done, who, all, "backed up");
    if (left) { size_t n = strlen(msg); snprintf(msg + n, cap - n, " %d that can't be read left out.", left); }
    saves_look(install, 1); return 1;
}

int saves_delete(const char *install, int num, int rev, char *msg, int cap) {
    static const char *const ext[4] = { ENDGAME, CONTROLS, BINDS, HERO };   /* the hero last: it only counts as gone when the others are */
    char from[PATHMAX], dir[PATHMAX], a[PATHMAX], b[PATHMAX], who[32]; const SaveHero *h;
    if (saves_look(install, 0) != rev) { snprintf(msg, cap, "The saves or settings just changed. Look at the list again first."); return 0; }
    if (g_running) { snprintf(msg, cap, "Close the game first: it would save the hero again."); return 0; }
    if (!(h = hero_at(num))) { snprintf(msg, cap, "That hero isn't there any more."); return 0; }
    if (h->state == SV_OK) snprintf(who, sizeof who, "%s", h->name); else snprintf(who, sizeof who, "Hero file %d", num);
    if (!make_dir(install, " deleted", dir)) { snprintf(msg, cap, "Couldn't make a folder in save\\backups, so %s wasn't deleted.", who); return 0; }
    path(from, install, "heroes");
    for (int i = 0; i < 4; i++) {
        file_at(a, from, num, ext[i]); file_at(b, dir, num, ext[i]); if (!plat_exists(a) || plat_rename(a, b)) continue;
        while (i--) { file_at(a, from, num, ext[i]); file_at(b, dir, num, ext[i]); if (plat_exists(b)) plat_rename(b, a); }   /* one is stuck: all go back */
        plat_rmdir(dir); saves_look(install, 1); snprintf(msg, cap, "Couldn't move %s's files, so nothing was deleted. Is another program using them?", who); return 0;
    }
    saves_look(install, 1); snprintf(msg, cap, "%s is deleted. The files are in the list of backups.", who); return 1;
}

/* ---- another name ---- */
/* names that are secret codes in the game (src/code/game/player.c pc_name_is_code: Hidden, Cheats and the one more): a new one there goes here too */
static const char codes[][7] = { "ICE600", "NUD069", "STX222", "KJH105", "PNK666", "BAT900", "TAK118", "STG333", "KAO292", "CSS222", "RIZ721", "ARV984", "DIB626", "SJB964",
    "NAK069", "TWN300", "AYA555", "CEL721", "CAS400", "MTN200", "RAT333", "GARM99", "GARM00", "DES700", "SKY100", "SUM224", "DARTHC", "INVULN", "SSHOTS", "EGG911", "1ANGEL",
    "DELTA1", "000000", "PEEKIN", "PURPLE", "XSPEED", "QCKSHT", "MENAGE", "REFLEX", "ALLFUL", "10000K", "NOVATO", "MEBERT", "DBRNKR" };
const char *saves_name_bad(int num, const char *name) {
    const SaveHero *h = hero_at(num); size_t n = strlen(name);
    if (!name[strspn(name, "_")] || (h && !strcmp(h->name, name))) return "";
    if (n > 6 || strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != n) return "A name has up to 6 letters and digits.";
    for (int i = 0; i < g_n; i++) if (g_h[i].num != num && g_h[i].state == SV_OK && !strcmp(g_h[i].name, name)) return "You already have a hero of this name.";
    for (int i = 0; i < (int)(sizeof codes / sizeof codes[0]); i++) if (!strcmp(codes[i], name)) return "This name is a secret code in the game.";
    return NULL;
}
/* The hero's Seals and rewards (.gdlend) name their hero, and the game passes over them when it is another one. So as in the game
 * (port/host/trials.c trials_hero_rename) they first get the new name with the old one in a line "Was=", then the hero is written, then
 * the line goes: wherever this stops, they belong to the hero. d: room for 32 more. Returns the new length */
static int end_rename(char *d, const char *from, const char *to, int done) {
    char *at = strstr(d, "\nName="), *old = strstr(d, "\nWas="), *e, was[24];
    if (!at || strspn(at + 6, "0123456789ABCDEF") != 16) return -1;       /* damaged: it doesn't say whose it is */
    if (strncmp(at + 6, done ? to : from, 16) && (!old || strncmp(old + 5, from, 16))) return -1;   /* another hero's */
    if (old) { e = strchr(old + 1, '\n'); if (e) memmove(old, e, strlen(e) + 1); else *old = 0; if (!(at = strstr(d, "\nName="))) return -1; }
    memcpy(at + 6, to, 16); at += 22;
    if (!done) { snprintf(was, sizeof was, "\nWas=%s", from); memmove(at + 21, at, strlen(at) + 1); memcpy(at, was, 21); }
    return (int)strlen(d);
}
/* online.ini follows when it is this hero who plays online (port/host/online.c online_profile_renamed) */
static void online_rename(const char *install, int num, const char *was, const char *name) {
    char p[PATHMAX], t[PATHMAX + 8], v[64]; int n; unsigned char *d; snprintf(p, sizeof p, "%s/online.ini", install); snprintf(t, sizeof t, "%s.new", p);
    ini_gets(p, "Online", "Name", "", v, sizeof v); if (ini_geti(p, "Online", "Profile", -1) != num || strcmp(v, was)) return;
    if (!(d = plat_read_file(p, 1 << 20, &n))) return;
    if (plat_write_file(t, d, n, 0) && ini_set(t, "Online", "Name", name)) { free(d); d = plat_read_file(t, 1 << 20, &n); if (d && n) plat_write_file(p, d, n, 0); }
    free(d); remove(t);                                      /* (a copy is changed and swapped in: the file is never half written) */
}
int saves_rename(const char *install, int num, int rev, const char *name, char *msg, int cap) {
    char dir[PATHMAX], hp[PATHMAX], ep[PATHMAX], exe[PATHMAX], now[8] = { 0 }, from[17], to[17], was[9]; const SaveHero *h; const char *bad; int n, ne = 0, len;
    if (saves_look(install, 0) != rev) { snprintf(msg, cap, "The saves or settings just changed. Look at the list again first."); return 0; }
    if (g_running) { snprintf(msg, cap, "Close the game first: it would save the hero under the old name again."); return 0; }
    if (!(h = hero_at(num))) { snprintf(msg, cap, "That hero isn't there any more."); return 0; }
    if (h->state != SV_OK) { snprintf(msg, cap, "That file can't be read, so it can't get another name."); return 0; }
    if ((bad = saves_name_bad(num, name))) { snprintf(msg, cap, "%s", bad[0] ? bad : "The name stays as it is."); return 0; }
    snprintf(was, sizeof was, "%s", h->name); memcpy(now, name, strlen(name)); path(dir, install, "heroes"); file_at(hp, dir, num, HERO); file_at(ep, dir, num, ENDGAME);
    unsigned char *d = plat_read_file(hp, HERO_SIZE, &n), *e = NULL; char *w = NULL; SaveHero r = { 0 }; int ok = 0, put = 0; long long time = h->time;
    parse(&r, d, d ? n : 0); if (r.state != SV_OK || strcmp(r.name, was)) goto out;
    for (int i = 0; i < 8; i++) { snprintf(from + 2 * i, 3, "%02X", d[0x18 + i]); snprintf(to + 2 * i, 3, "%02X", (unsigned char)now[i]); }
    if (plat_exists(ep)) {
        if (!(e = read_text(ep, 2047 - 32, &ne)) || !(w = calloc(1, 2048 + 32))) goto out;
        memcpy(w, e, ne);
    }
    snprintf(exe, sizeof exe, "%s/" GAME_EXE, install); if (plat_in_use(exe)) goto out;        /* started this very moment */
    if (w && (len = end_rename(w, from, to, 0)) > 0) { if (!plat_write_file(ep, w, len, 0)) goto out; put = 1; }
    memcpy(d + 0x18, now, 8); memcpy(d + 0x10, now, 8);      /* the hero's own name, and the one in the game's list */
    ok = plat_write_file(hp, d, n, time);                    /* with its date: that is when it was last played */
    if (put && !ok) plat_write_file(ep, e, ne, 0);
    if (put && ok && (len = end_rename(w, from, to, 1)) > 0) plat_write_file(ep, w, len, 0);
    if (ok) online_rename(install, num, was, now);
out:
    free(d); free(e); free(w); saves_look(install, 1);
    if (ok) snprintf(msg, cap, "%s is called %s now.", was, name); else snprintf(msg, cap, "Couldn't rename %s, so nothing was changed. Is another program using the files?", was);
    return ok;
}

int saves_trash(const char *install, const char *id, char *msg, int cap) {
    char rel[96], dir[PATHMAX]; int i = 0; saves_look(install, 0);
    while (i < g_nb && strcmp(g_b[i].id, id)) i++;
    if (i == g_nb) { snprintf(msg, cap, "That backup isn't there any more."); return 0; }   /* (only a folder from the list, never another path) */
    snprintf(rel, sizeof rel, "backups/%s", g_b[i].id); path(dir, install, rel); int ok = plat_trash(dir); saves_look(install, 1);
    snprintf(msg, cap, ok ? "The backup is in the " TRASH_NAME " now." : "Couldn't move the backup to the " TRASH_NAME ", so it was kept."); return ok;
}

/* ---- backups from elsewhere ---- */
#define MOST_HEROES 256
#define MOST_BACKUPS 200
typedef struct { int heroes, left, newer, sets, sets_left; } Took;

/* text and nothing else, as every settings file is */
static int text_ok(const unsigned char *d, int n) { for (int i = 0; i < n; i++) if (d[i] < 32 && d[i] != '\t' && d[i] != '\r' && d[i] != '\n') return 0; return 1; }
/* the game's Seals and rewards (port/host/trials.c trials_hero_save) for the hero with this name: 1, another hero's 0 (the game passes over it), damaged -1 */
static int end_ok(const unsigned char *d, int n, const unsigned char *name) {
    char whose[20] = "", want[20]; const char *t = (const char *)d, *at; int seals;
    if (n < 1 || n >= 2048 || !text_ok(d, n) || d[n - 1] != '\n') return -1;   /* (plat_read_file ends it with room for a 0) */
    if (!(at = strstr(t, "\nName=")) || sscanf(at + 6, "%16[0-9A-F]", whose) != 1 || strlen(whose) != 16) return -1;
    if (!(at = strstr(t, "\nSeals=")) || sscanf(at + 7, "%d", &seals) != 1) return -1;
    for (int i = 0; i < 8; i++) snprintf(want + 2 * i, 3, "%02X", name[i]);
    if (strcmp(whose, want) && (at = strstr(t, "\nWas="))) { whose[0] = 0; sscanf(at + 5, "%16[0-9A-F]", whose); }   /* a rename that was cut off: either name is the hero's */
    return !strcmp(whose, want);
}

/* takes the lines out that name a folder or a server: those are this PC's, and somebody else's could lead anywhere */
static int is_key(const char *l, const char *e, const char *key) {
    while (l < e && (*l == ' ' || *l == '\t')) l++;
    for (; *key; key++, l++) if (l >= e || tolower((unsigned char)*l) != tolower((unsigned char)*key)) return 0;
    while (l < e && (*l == ' ' || *l == '\t')) l++;
    return l < e && *l == '=';
}
static int cut_lines(char *d, int n) {
    int o = 0;
    for (int i = 0; i < n; ) { int e = i; while (e < n && d[e] != '\n' && d[e] != '\r') e++;
        int next = e; while (next < n && (d[next] == '\n' || d[next] == '\r')) next++;
        if (!is_key(d + i, d + e, "HDAssetsFolder") && !is_key(d + i, d + e, "LobbyUrl")) { memmove(d + o, d + i, next - i); o += next - i; }
        i = next; }
    return o;
}
static int own_line(const char *install, const char *file, const char *to, const char *sec, const char *key) {   /* this PC's own value instead */
    char p[PATHMAX], v[PATHMAX]; snprintf(p, sizeof p, "%s/%s", install, file); ini_gets(p, sec, key, "", v, sizeof v);
    return !v[0] || ini_set(to, sec, key, v);
}
/* one settings file. 1: taken, 0: there is none, -1: not one of the game's, 2: couldn't be written */
static int take_set(const char *install, const char *from, int live, const char *dir, int i) {
    char a[PATHMAX], b[PATHMAX]; int n, ok; if (live && !s_sets[i].live) return 0;
    snprintf(a, sizeof a, "%s/%s", from, live ? s_sets[i].live : s_sets[i].file); if (!plat_exists(a)) return 0;
    unsigned char *d = read_text(a, 1 << 16, &n); if (!d) return -1;
    if (!strcmp(s_sets[i].file, "options.gdlopts") ? n && (n < 8 || n > 4096 || memcmp(d, "GDLO", 4)) : !text_ok(d, n)) { free(d); return -1; }
    if (!s_sets[i].live) { free(d); if (!(d = set_read(install, from, i, &n))) return -1; }      /* only the launcher's own keys, as numbers */
    else if (strcmp(s_sets[i].file, "options.gdlopts")) n = cut_lines((char *)d, n);
    set_path(b, install, dir, i); ok = plat_write_file(b, d, n, 0); free(d);
    if (ok && n && !strcmp(s_sets[i].file, "graphics.ini")) ok = own_line(install, "graphics.ini", b, "Graphics", "HDAssetsFolder");
    if (ok && n && !strcmp(s_sets[i].file, "online.ini")) ok = own_line(install, "online.ini", b, "Online", "LobbyUrl");
    return ok ? 1 : 2;
}
/* one hero with what is beside it, every file checked before any is written. 1: taken, 0: damaged, 2: couldn't be written */
static int take_hero(const char *from, const SaveHero *h, const char *dir) {
    static const struct { const char *ext; int max; } f[4] = { { BINDS, 4096 }, { CONTROLS, 1 << 16 }, { ENDGAME, 2047 }, { HERO, HERO_SIZE } };   /* the hero last */
    unsigned char *d[4] = { 0 }; int n[4] = { 0 }, r = 1; char p[PATHMAX]; SaveHero now = { 0 };
    for (int i = 0; i < 4; i++) { file_at(p, from, h->num, f[i].ext); if (plat_exists(p) && !(d[i] = read_text(p, f[i].max, &n[i]))) r = 0; }
    parse(&now, d[3], n[3]); if (now.state != SV_OK || (d[1] && !text_ok(d[1], n[1]))) r = 0;
    if (r && d[2]) { int e = end_ok(d[2], n[2], d[3] + 0x18); if (e < 0) r = 0; else if (!e) { free(d[2]); d[2] = NULL; } }
    for (int i = 0; i < 4 && r == 1; i++) if (d[i]) { file_at(p, dir, h->num, f[i].ext); if (!plat_write_file(p, d[i], n[i], h->time)) r = 2; }
    for (int i = 0; i < 4; i++) free(d[i]);
    return r;
}
/* one backup: its heroes are in hd, its settings in sd (live: a game folder). 1: it is in dir now, 0: nothing to take, -1: couldn't be written */
static int take(const char *install, const char *hd, const char *sd, int live, const int *when, char *dir, Took *t) {
    SaveHero *h; int n = read_heroes(hd, &h), got = 0, bad = 0; dir[0] = 0;
    if (!make_dir_at(install, when, " imported", dir)) { free(h); dir[0] = 0; return -1; }
    for (int i = 0; i < n && !bad; i++) {
        if (h[i].state == SV_NEWER) { t->newer++; continue; }
        int r = h[i].num > 9999 || got >= MOST_HEROES ? 0 : take_hero(hd, &h[i], dir); if (r == 1) got++, t->heroes++; else if (r) bad = 1; else t->left++; }
    free(h);
    for (int i = 0; i < SV_NSETS && !bad; i++) { int r = take_set(install, sd, live, dir, i); if (r == 1) got++, t->sets++; else if (r == 2) bad = 1; else if (r) t->sets_left++; }
    if (bad || !got) { drop(dir); dir[0] = 0; }
    return bad ? -1 : got > 0;
}
/* the date in a backup folder's name */
static int name_date(const char *name, int v[6]) {
    int used = 0; static const int low[6] = { 1980, 1, 1, 0, 0, 0 }, high[6] = { 2999, 12, 31, 23, 59, 59 };
    if (sscanf(name, "%4d-%2d-%2d %2d.%2d.%2d%n", v, v + 1, v + 2, v + 3, v + 4, v + 5, &used) != 6 || used != 19) return 0;
    for (int i = 0; i < 6; i++) if (v[i] < low[i] || v[i] > high[i]) return 0;
    return 1;
}
static const char *last_part(const char *p) { const char *b = p; for (; *p; p++) if (*p == '/' || *p == '\\') b = p + 1; return b; }
static SaveBackup *backup_at(const char *id) { for (int i = 0; i < g_nb; i++) if (!strcmp(g_b[i].id, id)) return &g_b[i]; return NULL; }
/* another backup with the very same heroes and settings */
static const SaveBackup *twin(const SaveBackup *b) {
    for (int i = 0; i < g_nb; i++) { const SaveBackup *k = &g_b[i]; int same = k != b && k->n == b->n && k->has == b->has;
        for (int j = 0; j < b->n && same; j++) same = k->h[j].num == b->h[j].num && k->h[j].sum == b->h[j].sum;
        for (int j = 0; j < SV_NSETS && same; j++) same = !(b->has >> j & 1) || k->set[j] == b->set[j];
        if (same) return k; }
    return NULL;
}

int saves_import(const char *install, const char *picked, char *id, char *msg, int cap) {
    char p[PATHMAX], hd[PATHMAX], sd[PATHMAX], q[PATHMAX], dir[PATHMAX]; int v[6], live = 0, made = 0, had = 0, r; Took t = { 0 };
    static char ids[MOST_BACKUPS][64]; id[0] = 0; saves_look(install, 1);
    if (g_running) { snprintf(msg, cap, "Close the game first, then import the backup."); return 0; }
    snprintf(p, sizeof p, "%s", picked); for (size_t n = strlen(p); n > 3 && (p[n - 1] == '/' || p[n - 1] == '\\'); ) p[--n] = 0;
    /* what was picked: a game folder (or the one it is in), its save folder, or a backup */
    snprintf(q, sizeof q, "%s/GauntletDL-Native/save", p); snprintf(sd, sizeof sd, "%s/save", p);
    if (plat_exists(sd)) { live = 1; snprintf(sd, sizeof sd, "%s", p); snprintf(hd, sizeof hd, "%s/save/heroes", p); }
    else if (plat_exists(q)) { live = 1; snprintf(sd, sizeof sd, "%s/GauntletDL-Native", p); snprintf(hd, sizeof hd, "%s/save/heroes", sd); }
    else { snprintf(hd, sizeof hd, "%s/heroes", p); if (!plat_exists(hd)) snprintf(hd, sizeof hd, "%s", p); snprintf(sd, sizeof sd, "%s", hd); }
    r = take(install, hd, sd, live, !live && name_date(last_part(p), v) ? v : NULL, dir, &t);
    if (r > 0) snprintf(ids[made++], sizeof ids[0], "%s", last_part(dir));
    else if (!r && !live) {                                  /* a folder of backups */
        snprintf(q, sizeof q, "%s/backups", p); if (!plat_exists(q)) snprintf(q, sizeof q, "%s", p);
        PlatFile *f; int n = plat_list(q, &f);
        for (int i = 0; i < n && r >= 0 && made < MOST_BACKUPS; i++) if (f[i].dir && name_date(f[i].name, v)) {
            snprintf(hd, sizeof hd, "%s/%s", q, f[i].name); r = take(install, hd, hd, 0, v, dir, &t);
            if (r > 0) snprintf(ids[made++], sizeof ids[0], "%s", last_part(dir)); }
        free(f);
    }
    if (r < 0) {                                             /* all or nothing */
        for (int i = 0; i < made; i++) { snprintf(q, sizeof q, "backups/%s", ids[i]); path(dir, install, q); drop(dir); }
        saves_look(install, 1); snprintf(msg, cap, "Couldn't copy the backup, so nothing was imported. Is the disk full?"); return 0;
    }
    saves_look(install, 1); int all = made;
    for (int i = 0; i < all; i++) {                          /* what is in the list already isn't needed twice */
        const SaveBackup *b = backup_at(ids[i]), *k = b ? twin(b) : NULL;
        if (!k) { if (!id[0] || strcmp(ids[i], id) > 0 || had == i) snprintf(id, 64, "%s", ids[i]); continue; }
        if (had == i) snprintf(id, 64, "%s", k->id);         /* (shown only while there is no new one) */
        had++; made--; snprintf(q, sizeof q, "backups/%s", ids[i]); path(dir, install, q); drop(dir); saves_look(install, 1);
    }
    int o;
    if (!all) { o = snprintf(msg, cap, t.newer ? "That backup is from a newer version of the game. Update first." : t.left || t.sets_left ? "The files in that folder are damaged, so nothing was imported." :
        "There is no backup in that folder. A backup is a folder named by its date, in save\\backups."); return 0; }
    if (!made) o = snprintf(msg, cap, had == 1 ? "That backup is in the list already." : "Those backups are in the list already.");
    else if (made == 1) o = snprintf(msg, cap, "The backup is in the list now. Choose what to bring back.");
    else o = snprintf(msg, cap, "%d backups are in the list now. Choose what to bring back.", made);
    if (o < cap && t.left + t.newer) o += snprintf(msg + o, cap - o, " Left out: %d damaged or newer hero%s.", t.left + t.newer, t.left + t.newer == 1 ? "" : "es");
    if (o < cap && t.sets_left) snprintf(msg + o, cap - o, " Damaged settings were left out.");
    return 1;
}

int saves_restore(const char *install, const char *id, int hero, int add, int rev, char *msg, int cap) {
    char from[PATHMAX], to[PATHMAX], keep[PATHMAX] = "", rel[96]; int done = 0, kept = 0, set = 0; const SaveHero *now; char who[9] = "";
    if (saves_look(install, 0) != rev) { snprintf(msg, cap, "The saves or settings just changed. Look at the list again first."); return 0; }
    if (g_running) { snprintf(msg, cap, "Close the game first: it would save over what is restored."); return 0; }
    const SaveBackup *b = NULL; for (int i = 0; i < g_nb; i++) if (!strcmp(g_b[i].id, id)) b = &g_b[i];
    if (!b) { snprintf(msg, cap, "That backup isn't there any more."); return 0; }
    snprintf(rel, sizeof rel, "backups/%s", b->id); path(from, install, rel); 
    int want = 0;                                            /* now: looking again replaces the lists */
    for (int i = 0; i < SV_NSETS; i++) if ((hero == SV_ALL || hero == SV_SETTINGS) && differs(b, i)) want |= 1 << i;
    path(to, install, ""); plat_mkdir(to); path(to, install, "heroes"); plat_mkdir(to);
    int n = hero == SV_SETTINGS ? 0 : b->n; SaveHero *list = malloc((n + 1) * sizeof *list);
    struct { int num, had; long long time; } *undo = malloc((n + 1) * sizeof *undo); int nu = 0, tried = 0, failed = 0;
    if (!list || !undo) { free(list); free(undo); snprintf(msg, cap, "Out of memory."); return 0; }
    memcpy(list, b->h, n * sizeof *list);
    msg[0] = 0;
    for (int i = 0; i < n && !msg[0]; i++) {
        if ((hero >= 0 && list[i].num != hero) || list[i].state != SV_OK) continue;
        int num = saves_target(&list[i], &now); if (num < 0) continue;
        if (add) now = NULL;
        if (!now && (add || num != list[i].num)) num = free_num(list, n);
        if (now) {
            if (!keep[0] && !make_dir(install, " replaced", keep)) { keep[0] = 0; snprintf(msg, cap, "Couldn't keep a copy of the hero it replaces, so nothing was changed."); failed = 1; break; }
            if (!copy_hero(to, num, keep, num, now->time)) { if (!kept) drop(keep); snprintf(msg, cap, "Couldn't keep a copy of %s, so nothing was changed. Is the disk full?", now->state == SV_OK ? now->name : "the old file"); failed = 1; break; }
            kept++;
        }
        undo[nu].num = num; undo[nu].had = now != NULL; undo[nu++].time = now ? now->time : 0;
        if (!copy_hero(from, list[i].num, to, num, list[i].time)) { failed = 2; snprintf(msg, cap, "Couldn't restore %s. Is the disk full?", list[i].name); break; }
        snprintf(who, sizeof who, "%s", list[i].name); done++; saves_look(install, 1);
    }
    free(list);
    if (want && !msg[0]) {                                   /* the settings: first a copy of every one that changes */
        if (!keep[0] && !make_dir(install, " replaced", keep)) { keep[0] = 0; snprintf(msg, cap, "Couldn't keep a copy of your settings, so nothing was changed."); failed = 1; }
        for (int i = 0; i < SV_NSETS && !msg[0]; i++) if ((want >> i & 1) && !set_keep(install, keep, i)) {
            if (!kept) drop(keep); failed = 1; snprintf(msg, cap, "Couldn't keep a copy of your settings (%s), so nothing was changed.", s_sets[i].file); }
        for (int i = 0; i < SV_NSETS && !msg[0]; i++) if (want >> i & 1) {
            kept++; tried |= 1 << i; if (set_put(install, from, i)) set++; else { failed = 2; snprintf(msg, cap, "Couldn't restore all settings (%s).", s_sets[i].file); } }
    }
    if (failed) {                                            /* everything as it was; the copies stay in the list */
        int ok = 1; size_t k = strlen(msg);
        while (nu--) ok = put_back(undo[nu].had ? keep : NULL, to, undo[nu].num, undo[nu].time) && ok;
        for (int i = 0; i < SV_NSETS; i++) if ((tried >> i & 1) && set_sum(install, NULL, i) != set_sum(install, keep, i)) ok = set_put(install, keep, i) && ok;
        if (!ok) snprintf(msg + k, cap - k, " Not all could be put back: what was there before is in the list of backups.");
        else if (failed == 2) snprintf(msg + k, cap - k, " Everything is as it was before.");
    }
    free(undo);
    saves_look(install, 1);
    if (msg[0]) return 0;
    if (!done && !set) { snprintf(msg, cap, "Nothing to restore: it is all there already."); return 0; }
    int k = said(msg, cap, done, who, set, "restored");
    if (kept) snprintf(msg + k, cap - k, " What was there before is in the list of backups.");
    return 1;
}
