/* Updates from inside the game (see updater.h). The look for a newer release is made here, on a thread of its own; the rules (which versions
 * count, what the files are called) are those of launcher/setup/update.ps1 and update.py: keep the three alike. Putting an update in is that
 * script's work, the same one the launcher uses, with its checks of the address and the SHA-256 and its way back when something fails:
 *   -Install   while the game runs: downloads, checks and swaps the release's files. The game's own folder is not touched
 *   -Finish    waits until the game has ended, has the setup put the new program into the game folder, and starts it
 * Where it can be done: a game with a launcher (its folder is given with -launcher, or is the one above the game's), and the Linux package
 * without one, which has update.py beside the game. Everywhere else, a Mac too, only the message is shown.
 * Nothing about this PC or its user is sent. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifndef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif
#include "game_version.h"       /* made by build_pc.py from port/version.txt */
#include "host.h"
#include "download.h"
#include "updater.h"
#include "notes_text.h"

int plat_http_get(const char* url, long long from, int* status, int (*sink)(const void*, int));   /* launcher/src/plat_dl.h */

#if defined(__APPLE__)
static const char* const s_files[] = {"GauntletDL-Native-v%s-macos.zip", "GauntletDL-Awakened-v%s-macos.zip"};
#elif defined(__linux__)
static const char* const s_files[] = {"GauntletDL-Native-v%s-linux-x64.tar.gz", "GauntletDL-Awakened-v%s-linux-x64.tar.gz"};
static const char* const s_files_alone[] = {"GauntletDL-Native-v%s-linux-x64-no-launcher.tar.gz", "GauntletDL-Awakened-v%s-linux-x64-no-launcher.tar.gz"};
#else
static const char* const s_files[] = {"GauntletDL-Native-v%s-windows-x64.zip", "GauntletDL-Awakened-v%s-windows-x64.zip"};
#endif
/* the repository by its number (it stays the same when the project is renamed), then by name */
static const char* const s_feeds[] = {"https://api.github.com/repositories/1505071794/releases?per_page=30",
                                      "https://api.github.com/repos/Leonhart11/Gauntlet-Dark-Legacy-Awakened/releases?per_page=30"};
#define FEED_MAX (4 << 20)

enum { AT_NONE, AT_LAUNCHER, AT_ALONE };
static int s_at;                 /* what this copy is */
static char s_root[MAX_PATH];    /* the folder a release is unpacked in */
static char s_ini[MAX_PATH + 40];     /* where BetaVersions and CheckUpdates are: the launcher's own file, or game.ini without one */
static volatile LONG s_state, s_pct, s_stop, s_again, s_working;
static char s_ver[40], s_error[300];   /* written by the worker before s_state changes, read after it */
static char s_want[40];
static int s_betas;

static int there(const char* p) { return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }

/* "1.2.3-beta4" as a number that sorts; a finished version comes after its betas, a "-test" copy just before its own version; -1 for anything else */
static long long rank(const char* v) {
    long long r = 0, beta = 9999;
    int i, test = 0;
    for (i = 0; i < 4; i++) {
        int n = 0, k = 0;
        if (i == 3) {
            if (strncmp(v, "-beta", 5) != 0) break;
            v += 5;
        }
        while (*v >= '0' && *v <= '9' && k < 5) n = n * 10 + (*v++ - '0'), k++;
        if (k < 1 || k > 4) return -1;
        if (i == 3) beta = n;
        else r = r * 10000 + n;
        if (i < 2 && *v++ != '.') return -1;
    }
    if (strcmp(v, "-test") == 0) test = 1;
    else if (*v != 0) return -1;
    return (r * 10000 + beta) * 2 + !test;
}

int updater_compare(const char* a, const char* b) {
    long long x = rank(a), y = rank(b);
    return x < 0 || y < 0 || x == y ? 0 : x < y ? -1 : 1;
}

static void first_line(const char* path, char* out, int size) {
    FILE* f = fopen(path, "rb");
    out[0] = 0;
    if (!f) return;
    if (!fgets(out, size, f)) out[0] = 0;
    fclose(f);
    out[strcspn(out, "\r\n ")] = 0;
}

static int is_root(const char* dir) {
    char p[MAX_PATH + 40];
    snprintf(p, sizeof p, "%s/program/version.txt", dir);
    if (!there(p)) return 0;
#ifdef _WIN32
    snprintf(p, sizeof p, "%s/setup/update.ps1", dir);
#else
    snprintf(p, sizeof p, "%s/setup/update.py", dir);
#endif
    if (!there(p)) return 0;
    snprintf(p, sizeof p, "%s/.git", dir);
    return !there(p);
}

static void game_dir(char* out, int size) {      /* without the slash at its end */
    size_t n;
    host_exe_dir(out, size);
#ifndef _WIN32
    { char* p; for (p = out; *p; p++) if (*p == '\\') *p = '/'; }
#endif
    n = strlen(out);
    if (n > 1 && (out[n - 1] == '/' || out[n - 1] == '\\')) out[n - 1] = 0;
}

static void find_place(void) {
    static int done;
    char dir[MAX_PATH], p[MAX_PATH + 40], v[40];
    char* cut;
    if (done) return;
    done = 1;
    game_dir(dir, sizeof dir);
#ifndef __APPLE__      /* its launcher has no update script yet */
    snprintf(s_root, sizeof s_root, "%s", g_host.launcher);
    if (!s_root[0] || !is_root(s_root)) {
        snprintf(s_root, sizeof s_root, "%s", dir);
        cut = strrchr(s_root, '/');
        if (!cut || (strrchr(s_root, '\\') && strrchr(s_root, '\\') > cut)) cut = strrchr(s_root, '\\');
        if (cut) *cut = 0;
        if (!cut || !is_root(s_root)) s_root[0] = 0;
    }
    if (s_root[0]) s_at = AT_LAUNCHER;
#ifndef _WIN32
    if (!s_at) {
        snprintf(p, sizeof p, "%s/update.py", dir);
        if (there(p)) {
            s_at = AT_ALONE;
            snprintf(s_root, sizeof s_root, "%s", dir);
        }
    }
#endif
#endif
    if (s_at == AT_LAUNCHER) snprintf(s_ini, sizeof s_ini, "%s/gldata/gauntlet.ini", s_root);
    else snprintf(s_ini, sizeof s_ini, "%s/game.ini", dir);
#ifdef _WIN32
    for (cut = s_ini; *cut; cut++) if (*cut == '/') *cut = '\\';
#endif
    {   /* until the player chooses, a beta copy is offered the next beta and a finished version only finished ones (ui.c betas_on) */
        int b = (int)GetPrivateProfileIntA("Launcher", "BetaVersions", -1, s_ini);
        s_betas = b < 0 ? strchr(GAME_VERSION, '-') != NULL : b != 0;
    }
    /* the release's files are newer than this program: an update was put in, and only its last step is missing */
    if (s_at == AT_LAUNCHER) {
        snprintf(p, sizeof p, "%s/program/version.txt", s_root);
        first_line(p, v, sizeof v);
        if (rank(v) > rank(GAME_VERSION)) {
            snprintf(s_ver, sizeof s_ver, "%s", v);
            s_state = UP_READY;
        }
    }
    host_log("updates: %s, betas %d%s%s\n", s_at == AT_LAUNCHER ? "with the launcher" : s_at == AT_ALONE ? "without a launcher" : "message only",
             s_betas, s_state == UP_READY ? ", waiting for a restart: " : "", s_ver);
}

/* ---- the list of releases: just enough JSON ---- */
static const char* js_space(const char* p) { while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++; return p; }
static void js_put(char* out, int size, int* n, unsigned c) {      /* as UTF-8; *n counts on past the end */
    char b[4];
    int k = 0, i;
    if (c < 0x80) b[k++] = (char)c;
    else if (c < 0x800) b[k++] = (char)(0xC0 | c >> 6), b[k++] = (char)(0x80 | (c & 63));
    else if (c < 0x10000) b[k++] = (char)(0xE0 | c >> 12), b[k++] = (char)(0x80 | (c >> 6 & 63)), b[k++] = (char)(0x80 | (c & 63));
    else b[k++] = (char)(0xF0 | c >> 18), b[k++] = (char)(0x80 | (c >> 12 & 63)), b[k++] = (char)(0x80 | (c >> 6 & 63)), b[k++] = (char)(0x80 | (c & 63));
    for (i = 0; i < k; i++, (*n)++)
        if (*n < size - 1) out[*n] = b[i];
}
static int js_hex(const char* p) {
    int i, v = 0;
    for (i = 0; i < 4; i++) {
        int c = p[i], d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return -1;
        v = v << 4 | d;
    }
    return v;
}
/* a string into out (NULL: only passed over); *len: its whole length, which may be more than fits. NULL when it is broken */
static const char* js_string(const char* p, char* out, int size, int* len) {
    int n = 0;
    if (*p++ != '"') return NULL;
    while (*p != '"') {
        int c = (unsigned char)*p++;
        if (c == 0) return NULL;
        if (c == '\\') {
            c = (unsigned char)*p++;
            if (c == 0) return NULL;
            if (c == 'u') {
                int u = js_hex(p), w;
                if (u < 0) return NULL;
                p += 4;
                if (u >= 0xD800 && u < 0xDC00 && p[0] == '\\' && p[1] == 'u' && (w = js_hex(p + 2)) >= 0xDC00 && w < 0xE000) {
                    u = 0x10000 + ((u - 0xD800) << 10) + (w - 0xDC00);
                    p += 6;
                }
                js_put(out, out ? size : 0, &n, (unsigned)u);
                continue;
            }
            c = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' || c == 'f' ? ' ' : c;
        }
        if (out && n < size - 1) out[n] = (char)c;
        n++;
    }
    if (out && size > 0) out[n < size - 1 ? n : size - 1] = 0;
    if (len) *len = n;
    return p + 1;
}
static const char* js_skip(const char* p) {      /* past one value */
    int deep = 0;
    p = js_space(p);
    do {
        if (*p == 0) return NULL;
        if (*p == '"') {
            p = js_string(p, NULL, 0, NULL);
            if (!p) return NULL;
        } else if (*p == '{' || *p == '[') deep++, p++;
        else if (*p == '}' || *p == ']') deep--, p++;
        else if (deep) p++;
        else while (*p && !strchr(",}] \t\r\n", *p)) p++;
    } while (deep > 0);
    return deep < 0 ? NULL : p;
}
/* the next member of an object: its name into key, *value where the value begins. p: after the '{' or the last value. NULL at the end */
static const char* js_member(const char* p, char* key, int size, const char** value) {
    p = js_space(p);
    if (*p == ',') p = js_space(p + 1);
    if (*p != '"' || !(p = js_string(p, key, size, NULL))) return NULL;
    p = js_space(p);
    if (*p != ':') return NULL;
    *value = js_space(p + 1);
    return js_skip(*value);
}

typedef struct Release {
    char v[40];
    long long rank;
    const char* body;
} Release;

static int has_file(const char* p, const char* version) {        /* p: the release's assets */
    const char* const* names = s_files;
    char want[2][120], key[40], name[120], state[24];
    const char* value;
    int i;
#ifdef __linux__
    if (s_at == AT_ALONE) names = s_files_alone;
#endif
    for (i = 0; i < 2; i++) snprintf(want[i], sizeof want[i], names[i], version);
    if (!p || *p != '[') return 0;
    for (p = js_space(p + 1); *p == '{';) {
        const char* m = p + 1;
        name[0] = state[0] = 0;
        while ((m = js_member(m, key, sizeof key, &value)) != NULL) {
            if (strcmp(key, "name") == 0 && *value == '"') js_string(value, name, sizeof name, NULL);
            if (strcmp(key, "state") == 0 && *value == '"') js_string(value, state, sizeof state, NULL);
        }
        if (strcmp(state, "uploaded") == 0 && (strcmp(name, want[0]) == 0 || strcmp(name, want[1]) == 0)) return 1;
        p = js_skip(p);
        if (!p) return 0;
        p = js_space(p);
        if (*p == ',') p = js_space(p + 1);
    }
    return 0;
}

/* the highest version there is a file of, and the notes of every version since this one. 0: this was no list of releases */
static int read_releases(const char* p, int betas) {
    static Release r[100];
    static char body[16001];
    long long mine = rank(GAME_VERSION), best = mine;
    int n = 0, i, k, room = 36000, shown = 0;
    s_ver[0] = 0;
    news_clear();
    p = js_space(p);
    if (*p != '[') return 0;
    for (p = js_space(p + 1); *p == '{';) {
        char key[40], tag[48];
        const char *m = p + 1, *value, *assets = NULL, *text = NULL;
        int draft = 0, pre = 0;
        tag[0] = 0;
        while ((m = js_member(m, key, sizeof key, &value)) != NULL) {
            if (strcmp(key, "tag_name") == 0 && *value == '"') js_string(value, tag, sizeof tag, NULL);
            else if (strcmp(key, "draft") == 0) draft = *value == 't';
            else if (strcmp(key, "prerelease") == 0) pre = *value == 't';
            else if (strcmp(key, "body") == 0 && *value == '"') text = value;
            else if (strcmp(key, "assets") == 0) assets = value;
        }
        p = js_skip(p);
        if (!p) return 0;
        p = js_space(p);
        if (*p == ',') p = js_space(p + 1);
        {
            const char* v = tag[0] == 'v' ? tag + 1 : tag;
            long long at = rank(v);
            if (draft || at < 0 || (!betas && (pre || strchr(v, '-')))) continue;
            if (at > mine && n < 100) {
                snprintf(r[n].v, sizeof r[n].v, "%s", v);
                r[n].rank = at;
                r[n++].body = text;
            }
            if (at > best && has_file(assets, v)) {
                best = at;
                snprintf(s_ver, sizeof s_ver, "%s", v);
            }
        }
    }
    if (*p != ']') return 0;
    if (!s_ver[0]) return 1;
    for (i = 1; i < n; i++) {                    /* newest first */
        Release x = r[i];
        for (k = i; k > 0 && r[k - 1].rank < x.rank; k--) r[k] = r[k - 1];
        r[k] = x;
    }
    for (i = 0; i < n && shown < 20; i++) {
        int len = 0, most = room < 16000 ? room : 16000;
        if (r[i].rank > best) continue;
        shown++;
        news_version(r[i].v);
        body[0] = 0;
        if (r[i].body) js_string(r[i].body, body, sizeof body, &len);
        news_text(body, len < most ? len : most);
        room -= len < most ? len : most;
        if (len > most) news_cut();
    }
    news_make();
    return 1;
}

/* the notes in the signs the game's letters have */
static void plain_notes(void) {
    static const char* const latin = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    int i;
    for (i = 0; i < nw.n; i++) {
        const char *s = nw.text + nw.l[i].at, *end = s + strlen(s);
        char* o = nw.text + nw.l[i].at;          /* never longer than it was */
        while (s < end) {
            int u, c = news_cp(s, end, &u);
            s += u;
            if (c < 0) continue;
            if (c >= 0xC0 && c < 0x100) c = latin[c - 0xC0];
            else if (c == 0x2018 || c == 0x2019 || c == 0xB4) c = '\'';
            else if (c == 0x2013 || c == 0x2014 || c == 0xB7) c = '-';
            else if (c == 0x2022) c = '*';
            else if (c == 0x2026) { *o++ = '.'; *o++ = '.'; c = '.'; }
            else if (c == 0x2192) { *o++ = '-'; c = '>'; }
            else if (c == 0xAB || c == 0xBB) c = '"';
            else if (c < 32 || c > 126) c = ' ';
            *o++ = (char)c;
        }
        *o = 0;
    }
}

static char* s_feed;
static int s_feed_n;
static int feed_sink(const void* d, int n) {
    if (s_feed_n + n >= FEED_MAX) return 0;
    memcpy(s_feed + s_feed_n, d, (size_t)n);
    s_feed_n += n;
    return 1;
}

/* The last list that came is kept: switching the betas on and off asks it, not GitHub (which answers 60 times an hour).
 * Only for whoever has s_working. */
static char* s_kept;
static time_t s_when;            /* when GitHub was last asked, whatever came of it */
#define SHOWN_FOR 1000           /* ms a look takes at least, so that it can be read */

static int judge(void) {         /* the kept list, with the betas as they are now: the state it makes */
    if (!read_releases(s_kept, s_betas)) return UP_UNKNOWN;
    plain_notes();
    host_log("updates: %s%s\n", s_ver[0] ? "there is " : "this is the newest version", s_ver);
    return s_ver[0] ? UP_NEW : UP_NEWEST;
}

static int look(void) {
    const char* test = getenv("GDL_UPDATE_FEED");      /* tests: a stand-in for GitHub's list; the script has its own address */
    int i, status, state = UP_UNKNOWN;
    DWORD began = GetTickCount(), took;
    free(s_kept);
    s_kept = NULL;
    s_feed = (char*)malloc(FEED_MAX);
    for (i = 0; s_feed && i < (test ? 1 : 2) && state == UP_UNKNOWN; i++) {
        s_feed_n = 0;
        if (!plat_http_get(test ? test : s_feeds[i], 0, &status, feed_sink)) continue;
        s_feed[s_feed_n] = 0;
        s_kept = s_feed;
        state = judge();
    }
    if (state == UP_UNKNOWN) {
        free(s_feed);
        s_kept = NULL;
        s_ver[0] = 0;
        host_log("updates: GitHub was not reached\n");
    } else {
        char* less = (char*)realloc(s_feed, (size_t)s_feed_n + 1);
        s_kept = less ? less : s_feed;
    }
    s_feed = NULL;
    took = GetTickCount() - began;
    if (took < SHOWN_FOR) Sleep(SHOWN_FOR - took);
    return state;
}

/* ---- the script ---- */
static void script_line(char* l) {
    int p;
    char* b;
    l[strcspn(l, "\r\n")] = 0;
    if (strncmp(l, "error:", 6) == 0) {
        if (!s_error[0]) snprintf(s_error, sizeof s_error, "%s", l + 6 + (l[6] == ' '));
    } else if (l[0] == '[' && sscanf(l + 1, "%d%%", &p) == 1) {
        InterlockedExchange(&s_pct, p < 0 ? 0 : p > 100 ? 100 : p);
    }
    for (b = l; *b; b++) if ((unsigned char)*b < 32) *b = ' ';
    if (l[0]) host_log("update: %s\n", l);
}

#ifdef _WIN32
static HANDLE script_start(const char* where, const char* what, HANDLE* out) {
    char cmd[MAX_PATH * 3 + 400];
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    HANDLE in = NULL, to = NULL;
    BOOL ok;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    if (out) {
        if (!CreatePipe(&in, &to, &sa, 0)) return NULL;
        SetHandleInformation(in, HANDLE_FLAG_INHERIT, 0);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdOutput = si.hStdError = to;
    }
    snprintf(cmd, sizeof cmd, "powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"%s\\%s\\update.ps1\" -Root \"%s\" %s", s_root, where, s_root, what);
    ok = CreateProcessA(NULL, cmd, NULL, NULL, out != NULL, CREATE_NO_WINDOW, NULL, s_root, &si, &pi);
    if (to) CloseHandle(to);
    if (!ok) {
        if (in) CloseHandle(in);
        return NULL;
    }
    CloseHandle(pi.hThread);
    if (out) *out = in;
    return pi.hProcess;
}
/* 0: it ended well */
static int script_run(const char* where, const char* what) {
    char line[600], b[512];
    HANDLE in, p = script_start(where, what, &in);
    DWORD n, i, code = 1;
    int k = 0;
    if (!p) return -1;
    for (;;) {
        DWORD there_is = 0;
        if (!PeekNamedPipe(in, NULL, 0, NULL, &there_is, NULL)) break;      /* it has ended, and everything is read */
        if (!there_is) {
            if (s_stop && s_pct < 80) TerminateProcess(p, 1);
            Sleep(50);
            continue;
        }
        if (!ReadFile(in, b, there_is < sizeof b ? there_is : sizeof b, &n, NULL)) break;
        for (i = 0; i < n; i++) {
            if (b[i] != '\n' && k < (int)sizeof line - 1) { line[k++] = b[i]; continue; }
            line[k] = 0;
            k = 0;
            script_line(line);
        }
    }
    CloseHandle(in);
    WaitForSingleObject(p, 10000);
    GetExitCodeProcess(p, &code);
    CloseHandle(p);
    return (int)code;
}
#else
static pid_t script_start(const char* where, char* const* what, int* out) {
    char script[MAX_PATH + 40];
    char* av[24];
    int io[2] = {-1, -1}, n = 0, e;
    pid_t p = 0;
    posix_spawn_file_actions_t fa;
    snprintf(script, sizeof script, "%s%s%s/update.py", s_root, where[0] ? "/" : "", where);
    av[n++] = "python3";
    av[n++] = "-I";
    av[n++] = script;
    av[n++] = "--root";
    av[n++] = s_root;
    if (s_at == AT_ALONE) av[n++] = "--alone";
    while (*what && n < 23) av[n++] = *what++;
    av[n] = NULL;
    if (out && pipe(io)) return 0;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    if (out) {
        fcntl(io[0], F_SETFD, FD_CLOEXEC);
        posix_spawn_file_actions_adddup2(&fa, io[1], 1);
        posix_spawn_file_actions_adddup2(&fa, io[1], 2);
        posix_spawn_file_actions_addclose(&fa, io[1]);
    } else {
        posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
    }
    e = posix_spawnp(&p, "python3", &fa, NULL, av, environ);
    posix_spawn_file_actions_destroy(&fa);
    if (out) close(io[1]);
    if (e) {
        if (out) close(io[0]);
        return 0;
    }
    if (out) *out = io[0];
    return p;
}
static int script_run(const char* where, char* const* what) {
    char line[600], b[512];
    int fd, st = 0, k = 0, i;
    pid_t p = script_start(where, what, &fd);
    if (p <= 0) return -1;
    fcntl(fd, F_SETFL, O_NONBLOCK);
    for (;;) {
        int n = (int)read(fd, b, sizeof b);
        if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) break;
        if (n < 0) {
            if (s_stop && s_pct < 80) kill(p, SIGKILL);
            Sleep(50);
            continue;
        }
        for (i = 0; i < n; i++) {
            if (b[i] != '\n' && k < (int)sizeof line - 1) { line[k++] = b[i]; continue; }
            line[k] = 0;
            k = 0;
            script_line(line);
        }
    }
    close(fd);
    while (waitpid(p, &st, 0) < 0 && errno == EINTR) {}
    return WIFEXITED(st) ? WEXITSTATUS(st) : 1;
}
#endif

static void put_in(void) {
    char p[MAX_PATH + 40];
    int bad;
#ifdef _WIN32
    char what[120];
    snprintf(what, sizeof what, "-Install -Betas %d -Want %s", s_betas, s_want);
    bad = script_run("setup", what);
#else
    char* what[] = {"--install", "--betas", s_betas ? "1" : "0", "--want", s_want, NULL};
    bad = script_run(s_at == AT_ALONE ? "" : "setup", what);
#endif
    if (!bad && s_pct == 100) {
        InterlockedExchange(&s_state, UP_READY);
        return;
    }
    snprintf(p, sizeof p, "%s/update/swap.txt", s_root);        /* cut off while files were being replaced: the old ones go back */
    if (there(p)) {
#ifdef _WIN32
        script_run("update", "-Recover");
#else
        char* back[] = {"--recover", NULL};
        script_run("update", back);
#endif
    }
    if (s_stop) s_error[0] = 0;
    else if (!s_error[0])
        snprintf(s_error, sizeof s_error, "%s", bad == -1 || bad == 127 ?
#ifdef _WIN32
                 "Windows PowerShell could not be started, which updates need." :
#else
                 "Updates need Python 3 (python3), which was not found." :
#endif
                 !bad ? "That version is not there any more. Look for updates again." : "The update was stopped. Nothing was changed.");
    InterlockedExchange(&s_state, UP_NEW);
}

static DWORD WINAPI worker(LPVOID install) {
    if (install) put_in();
    else {
        int state = look();
        while (InterlockedExchange(&s_again, 0)) state = s_kept ? judge() : look();      /* the betas were switched meanwhile */
        s_when = time(NULL);
        InterlockedExchange(&s_state, state);
    }
    InterlockedExchange(&s_working, 0);
    return 0;
}

static int start(int state) {
    HANDLE t;
    int was = s_state, i;
    for (i = 0; InterlockedCompareExchange(&s_working, 1, 0) != 0; i++) {      /* the last one is just ending */
        if (i == 20) return 0;
        Sleep(1);
    }
    InterlockedExchange(&s_stop, 0);
    InterlockedExchange(&s_pct, 0);
    s_error[0] = 0;
    InterlockedExchange(&s_state, state);
    t = CreateThread(NULL, 1 << 20, worker, state == UP_INSTALLING ? (LPVOID)1 : NULL, 0, NULL);
    if (!t) {
        InterlockedExchange(&s_state, was);
        InterlockedExchange(&s_working, 0);
        return 0;
    }
    CloseHandle(t);
    return 1;
}

/* ---- for the title screen and the Updates page ---- */
int updater_state(void) {
    find_place();
    if (s_again && !s_working && InterlockedExchange(&s_again, 0)) updater_betas_set(s_betas);      /* switched just as the look ended */
    return s_state;
}
const char* updater_version(void) { return s_state == UP_NEW || s_state == UP_INSTALLING || s_state == UP_READY ? s_ver : ""; }
const char* updater_error(void) { return s_state == UP_INSTALLING ? "" : s_error; }
int updater_percent(void) { return s_pct; }
int updater_can_cancel(void) { return s_state == UP_INSTALLING && s_pct < 80 && !s_stop; }
int updater_checking(void) { return s_state == UP_CHECKING; }
int updater_betas(void) { find_place(); return s_betas; }

const char* updater_cannot(void) {
    find_place();
    if (s_at != AT_NONE) return NULL;
#ifdef __APPLE__
    return "The new version is on the project's GitHub page";
#else
    return "To update, start the game from its launcher";
#endif
}

void updater_check(void) {
    find_place();
    if (s_state == UP_CHECKING || s_state == UP_INSTALLING || s_state == UP_READY || download_busy()) return;
    start(UP_CHECKING);
}

/* when the answer that is shown came: "just now", "at 9:05 PM" */
const char* updater_when(void) {
    static char t[24];
    time_t now = time(NULL);
    struct tm* l = localtime(&s_when);
    if (!s_when) return "";
    if (now - s_when < 60 || !l) return "just now";
    snprintf(t, sizeof t, "at %d:%02d %s", l->tm_hour % 12 ? l->tm_hour % 12 : 12, l->tm_min, l->tm_hour < 12 ? "AM" : "PM");
    return t;
}

/* the launcher's "Look for updates at start"; read twice a second, as the launcher may be open too */
static int s_at_start;
static DWORD s_at_start_read;
int updater_at_start(void) {
    find_place();
    if (!s_at_start_read || GetTickCount() - s_at_start_read > 500) {
        s_at_start = GetPrivateProfileIntA("Launcher", "CheckUpdates", 1, s_ini) != 0;
        s_at_start_read = GetTickCount() | 1;
    }
    return s_at_start;
}
void updater_at_start_set(int on) {
    find_place();
    if (!g_host.headless || getenv("GDL_TEST_INI")) WritePrivateProfileStringA("Launcher", "CheckUpdates", on ? "1" : "0", s_ini);
    s_at_start = on != 0;
    s_at_start_read = GetTickCount() | 1;
    host_log("updates: look at start %d\n", s_at_start);
}

void updater_title(void) {
    static int done, frames;
    find_place();
    if (done || ++frames < 30 || download_busy()) return;       /* the title screen is up and running first */
    done = 1;
    if (g_host.headless && !getenv("GDL_UPDATE_FEED")) return;
    if (updater_at_start()) updater_check();
}

void updater_betas_set(int on) {
    find_place();
    s_betas = on != 0;
    if (!g_host.headless || getenv("GDL_TEST_INI")) WritePrivateProfileStringA("Launcher", "BetaVersions", on ? "1" : "0", s_ini);
    host_log("updates: betas %d\n", s_betas);
    /* what was found may not count any more. The kept list answers at once; without one, look if it may be done unasked */
    if (s_state == UP_CHECKING) InterlockedExchange(&s_again, 1);
    else if (s_state != UP_INSTALLING && s_state != UP_READY) {
        s_error[0] = 0;
        if (InterlockedCompareExchange(&s_working, 1, 0) == 0) {
            int state = s_kept ? judge() : UP_NONE;
            InterlockedExchange(&s_state, state);
            InterlockedExchange(&s_working, 0);
        }
        if (s_state == UP_NONE && updater_at_start()) updater_check();
    }
}

void updater_install(void) {
    if (s_state != UP_NEW || updater_cannot() || download_busy()) return;
    snprintf(s_want, sizeof s_want, "%s", s_ver);
    start(UP_INSTALLING);
}

void updater_cancel(void) {
    if (updater_can_cancel()) InterlockedExchange(&s_stop, 1);
}

const char* updater_launcher_ini(void) {
    find_place();
    return s_at == AT_LAUNCHER ? s_ini : "";
}

int updater_restart(void) {
    char dir[MAX_PATH], pid[24];
    if (s_state != UP_READY || download_busy()) return 0;
    game_dir(dir, sizeof dir);
    snprintf(pid, sizeof pid, "%lu", (unsigned long)GetCurrentProcessId());
#ifdef _WIN32
    {
        char what[MAX_PATH + 100];
        HANDLE p;
        AllowSetForegroundWindow((DWORD)-1);      /* the new game's window may come to the front */
        snprintf(what, sizeof what, "-Finish -Game \"%s\" -Wait %s%s", dir, pid, g_host.log ? " -Log" : "");
        p = script_start("setup", what, NULL);
        if (p) CloseHandle(p);
        else {
            snprintf(s_error, sizeof s_error, "The update could not be finished. Close the game and open the launcher.");
            return 0;
        }
    }
#else
    {
        char* what[] = {"--finish", "--game", dir, "--wait", pid, g_host.log ? "--log" : NULL, NULL};
        if (script_start(s_at == AT_ALONE ? "" : "setup", what, NULL) <= 0) {
            snprintf(s_error, sizeof s_error, "The update could not be finished. Close the game and start it again.");
            return 0;
        }
    }
#endif
    host_log("updates: restarting as %s\n", s_ver);
    host_quit();
    return 1;
}

int updater_notes(int i, int* kind, int* level, const char* * text) {
    if (s_state != UP_NEW || i < 0 || i >= nw.n) return 0;
    *kind = nw.l[i].kind;
    *level = nw.l[i].level;
    *text = nw.text + nw.l[i].at;
    return 1;
}
