/* savefiles.h. The launcher's saves.c and ini.c are compiled in here; plat_mkdir, plat_list and the like are already in the game
 * (download_win.c, port/unix/unix_download.c), the others it needs are below. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#undef sprintf
#undef round
#include "launcher/src/app.h"

static void to_w(const char *s, wchar_t *w) { if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, w, PATHMAX)) w[0] = 0; }
unsigned char *plat_read_file(const char *p, int max, int *n) {
    wchar_t w[PATHMAX]; LARGE_INTEGER z; DWORD got = 0; unsigned char *d = NULL; HANDLE h; to_w(p, w); *n = 0;
    h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return NULL;
    if (GetFileSizeEx(h, &z) && z.QuadPart <= max && (d = malloc((size_t)z.QuadPart + 1)) && (!ReadFile(h, d, (DWORD)z.QuadPart, &got, NULL) || got != (DWORD)z.QuadPart)) { free(d); d = NULL; }
    CloseHandle(h); if (d) *n = (int)got; return d;
}
int plat_write_file(const char *p, const void *data, int n, long long time) {
    char t8[PATHMAX + 8]; wchar_t w[PATHMAX], t[PATHMAX]; DWORD put = 0; int back, ok; FILETIME ft = { (DWORD)time, (DWORD)(time >> 32) }; unsigned char *d; HANDLE h;
    snprintf(t8, sizeof t8, "%s.tmp", p); to_w(p, w); to_w(t8, t);
    h = CreateFileW(t, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    ok = WriteFile(h, data, (DWORD)n, &put, NULL) && put == (DWORD)n && (!time || SetFileTime(h, NULL, NULL, &ft)) && FlushFileBuffers(h); CloseHandle(h);
    d = ok ? plat_read_file(t8, n, &back) : NULL; ok = d && back == n && !memcmp(d, data, n); free(d);
    if (ok && MoveFileExW(t, w, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 1;
    DeleteFileW(t); return 0;
}
void plat_local_time(long long time, int v[6]) {
    FILETIME f = { (DWORD)time, (DWORD)(time >> 32) }; SYSTEMTIME u, s; if (!time) GetSystemTimeAsFileTime(&f);
    if (!FileTimeToSystemTime(&f, &u) || !SystemTimeToTzSpecificLocalTime(NULL, &u, &s)) memset(&s, 0, sizeof s);
    v[0] = s.wYear; v[1] = s.wMonth; v[2] = s.wDay; v[3] = s.wHour; v[4] = s.wMinute; v[5] = s.wSecond;
}
static void from_game(const char *s, char *out) {            /* the game's paths are in Windows' own code page, the launcher's code wants UTF-8 */
    wchar_t w[PATHMAX]; if (!MultiByteToWideChar(CP_ACP, 0, s, -1, w, PATHMAX) || !WideCharToMultiByte(CP_UTF8, 0, w, -1, out, PATHMAX, NULL, NULL)) out[0] = 0;
}
static FILE *u8_fopen(const char *p, const char *mode) { wchar_t w[PATHMAX], m[8]; to_w(p, w); MultiByteToWideChar(CP_UTF8, 0, mode, -1, m, 8); return _wfopen(w, m); }
static int u8_remove(const char *p) { wchar_t w[PATHMAX]; to_w(p, w); return _wremove(w); }
#define fopen u8_fopen
#define remove u8_remove
#include "launcher/src/ini.c"
#include "launcher/src/saves.c"
#else
#define _GNU_SOURCE
#include <ctype.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#pragma clang diagnostic ignored "-Wunknown-warning-option"
#pragma clang diagnostic ignored "-Wmisleading-indentation"
#pragma clang diagnostic ignored "-Wparentheses"
#pragma clang diagnostic ignored "-Wformat-truncation"
#ifndef LAUNCHER_LINUX
#define LAUNCHER_LINUX
#endif
#include "launcher/src/app.h"
unsigned char *plat_read_file(const char *p, int max, int *n) {
    struct stat st; unsigned char *d = NULL; FILE *f = fopen(p, "rb"); *n = 0; if (!f) return NULL;
    if (!fstat(fileno(f), &st) && S_ISREG(st.st_mode) && st.st_size <= max && (d = malloc((size_t)st.st_size + 1)) && fread(d, 1, (size_t)st.st_size, f) != (size_t)st.st_size) { free(d); d = NULL; }
    fclose(f); if (d) *n = (int)st.st_size; return d;
}
int plat_write_file(const char *p, const void *data, int n, long long t) {
    char tmp[PATHMAX + 8]; int back, ok; struct timespec ts[2] = { { t, 0 }, { t, 0 } }; unsigned char *d; FILE *f;
    snprintf(tmp, sizeof tmp, "%s.tmp", p); if (!(f = fopen(tmp, "wb"))) return 0;
    ok = fwrite(data, 1, (size_t)n, f) == (size_t)n && !fflush(f) && !fsync(fileno(f)); ok = fclose(f) == 0 && ok;
    if (ok && t) ok = !utimensat(AT_FDCWD, tmp, ts, 0);
    d = ok ? plat_read_file(tmp, n, &back) : NULL; ok = d && back == n && !memcmp(d, data, (size_t)n); free(d);
    if (ok && !rename(tmp, p)) return 1;
    unlink(tmp); return 0;
}
void plat_local_time(long long t, int v[6]) {
    time_t s = t ? (time_t)t : time(NULL); struct tm m; localtime_r(&s, &m);
    v[0] = m.tm_year + 1900; v[1] = m.tm_mon + 1; v[2] = m.tm_mday; v[3] = m.tm_hour; v[4] = m.tm_min; v[5] = m.tm_sec;
}
static void from_game(const char *s, char *out) { char *p; snprintf(out, PATHMAX, "%s", s); for (p = out; *p; p++) if (*p == '\\') *p = '/'; }
#include "launcher/src/ini.c"
#include "launcher/src/saves.c"
#endif
#include "host.h"
#include "updater.h"
#include "savefiles.h"
void game_settings_save(void);         /* settings.c */

int plat_in_use(const char *exe) { (void)exe; return 0; }    /* it is this game that runs: it starts again right after a restore */
int plat_trash(const char *p) { (void)p; return 0; }         /* the game deletes no backups */

static char s_game[PATHMAX];
static int s_rev;
static void find_game(void) {
    char d[PATHMAX], ini[PATHMAX]; size_t n;
    if (s_game[0]) return;
    host_exe_dir(d, sizeof d); from_game(d, s_game);
    n = strlen(s_game); if (n > 1 && (s_game[n - 1] == '/' || s_game[n - 1] == '\\')) s_game[n - 1] = 0;
    from_game(updater_launcher_ini(), ini); saves_init(ini);
}
int savefiles_look(void) { int n; find_game(); s_rev = saves_look(s_game, 1); saves_heroes(&n); return n; }
int savefiles_backups(void) { int n; saves_backups(&n); return n; }

static const SaveBackup *nth(int i) { int n; const SaveBackup *b = saves_backups(&n); return i >= 0 && i < n ? &b[i] : NULL; }
void savefiles_backup(int i, char *when, int wsize, char *what, int size) {
    static const char *const month[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    const SaveBackup *b = nth(i); int o, k; when[0] = what[0] = 0; if (!b) return;
    k = b->when[1] < 1 || b->when[1] > 12 ? 0 : b->when[1] - 1;
    snprintf(when, wsize, "%s %d %d, %d:%02d %s", month[k], b->when[2], b->when[0], b->when[3] % 12 ? b->when[3] % 12 : 12, b->when[4], b->when[3] < 12 ? "AM" : "PM");
    o = snprintf(what, size, "%s", b->kept == SV_REPLACED ? "Replaced: " : b->kept == SV_DELETED ? "Deleted: " : b->kept == SV_IMPORTED ? "Imported: " : "");
    if (b->n > 2) o += snprintf(what + o, size - o, "%d heroes", b->n);
    else for (k = 0; k < b->n && o < size; k++) o += snprintf(what + o, size - o, "%s%s", k ? ", " : "", b->h[k].state == SV_OK ? b->h[k].name : "damaged");
    if (b->has && o < size) snprintf(what + o, size - o, "%s", b->n ? ", settings" : "settings");
}
int savefiles_rows(int i) { const SaveBackup *b = nth(i); return b ? b->n + (b->has != 0) : 0; }
int savefiles_row(int i, int row, char *name, int nsize, char *about, int asize, char *help, int hsize) {
    const SaveBackup *b = nth(i); const SaveHero *h, *now; char what[160]; int num, k, can = 0;
    name[0] = about[0] = help[0] = 0; if (!b) return 0;
    if (row == SAVEFILES_ALL) {
        char a[40], c[80], e[120];
        for (k = 0; k < savefiles_rows(i); k++) can |= savefiles_row(i, k, a, sizeof a, c, sizeof c, e, sizeof e);
        snprintf(name, nsize, "Everything"); snprintf(about, asize, can ? "Restore" : "Same as now");
        snprintf(help, hsize, "All heroes and settings of this backup. Copies of what they replace are kept"); return can;
    }
    if (row >= b->n) {
        if (row > b->n || !b->has) return 0;
        can = saves_settings_differ(b, what, sizeof what) > 0;
        snprintf(name, nsize, "Settings"); snprintf(about, asize, can ? "Restore" : "Same as now");
        snprintf(help, hsize, "Changes back: %s. A copy of yours is kept", what); return can;
    }
    h = &b->h[row];
    if (h->state != SV_OK) { snprintf(name, nsize, "Hero file %d", h->num); snprintf(about, asize, h->state == SV_NEWER ? "Newer version" : "Damaged"); return 0; }
    num = saves_target(h, &now); snprintf(name, nsize, "%s", h->name);
    if (num < 0) { snprintf(about, asize, "Same as now"); return 0; }
    snprintf(about, asize, "%s, Level %d", saves_class(h->cls), h->level);
    if (now && now->state == SV_OK) snprintf(help, hsize, "Replaces %s, level %d%s. A copy of that is kept", now->name, now->level, now->time > h->time ? ", which is newer" : "");
    else if (now) snprintf(help, hsize, "Replaces a file that can't be read. A copy of that is kept");
    else snprintf(help, hsize, num == h->num ? "This hero isn't in your saves now" : "Comes back as one more hero. Nothing is replaced");
    return 1;
}

int savefiles_make(char *msg, int size) {
    int ok; find_game(); game_settings_save(); ok = saves_backup(s_game, SV_ALL, msg, size); host_log("save files: %s\n", msg); savefiles_look(); return ok;
}
int savefiles_import(char *msg, int size) {
    char dir[PATHMAX], id[64]; PlatFile *f = NULL; int n, ok; find_game();
    snprintf(dir, sizeof dir, "%s/save", s_game); plat_mkdir(dir); snprintf(dir, sizeof dir, "%s/save/import", s_game); plat_mkdir(dir);
    n = plat_list(dir, &f); free(f);
    if (!n) { snprintf(msg, size, "Copy a backup into the folder named import, which is in the game's save folder, then choose this again."); return 0; }
    ok = saves_import(s_game, dir, id, msg, size); host_log("save files: %s\n", msg); savefiles_look(); return ok;
}
int savefiles_restore(int i, int row, char *msg, int size) {
    const SaveBackup *b = nth(i); char id[64]; int hero, ok; if (!b) { snprintf(msg, size, "That backup isn't there any more."); return 0; }
    game_settings_save(); if (saves_look(s_game, 0) != s_rev) { snprintf(msg, size, "The saves or settings just changed. Look at the list again first."); savefiles_look(); return 0; }
    b = nth(i); snprintf(id, sizeof id, "%s", b->id); hero = row == SAVEFILES_ALL ? SV_ALL : row >= b->n ? SV_SETTINGS : b->h[row].num;
    ok = saves_restore(s_game, id, hero, 0, s_rev, msg, size); host_log("save files: %s\n", msg); if (!ok) savefiles_look(); return ok;
}
