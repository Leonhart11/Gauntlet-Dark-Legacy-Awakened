/* Crash reports (report.h). The rule that keeps names, addresses, codes, chat and folders out: a text that was put together
 * while the game ran is never taken. Only numbers go into a report, in sentences that stand in the source, and the few texts
 * named here (the version, and what the graphics driver calls itself). */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "report.h"
#include "settings.h"
#include "lobby.h"
#include "lobby_game.h"
#include "game_version.h"

#define REPORT_MAX 3900               /* the server takes 4000 characters and 40 lines */
#define KEPT 12
#define KEPT_LEN 150

static char s_kept[KEPT][KEPT_LEN], s_gl[180];
static volatile LONG s_nkept;

/* Lines of the log that may go into a report, by how they begin in the source. Only game and graphics matters: no address,
 * port, code or name, also not as a number. One with a text in it (%s) is left out even if it is named here. */
static const char* const s_kinds[] = {
    "frame %d: game_mode ", "gfx: the screen shows ", "gfx: frame buffer ", "gfx: %dx MSAA frame buffer ", "gfx settings applied",
    "gfx: the marker shader ", "gfx: the meter shader ", "gfx: the shader for ", "arcade: the shaders ", "speed: a frame of ",
    "sound: no audio device", "sound: waveOut ", "OSAllocFromHeap: ", "gx: ", "ARQPostRequest: ",
    "controllers: SDL2", "controllers: none found", "controllers: slot %d disconnected",
    "coop: %d heroes", "coop: player %d ", "join: player %d got place ", "spectate: hero %d ",
    "online: level %03X", "online: back in level ", "online: the host is gone ", "online: the level is given up", "online: following the host ",
    "online: player %d is connected", "online: player %d is gone", "online: the movie ",
    "trials: level %03X", "trials: enemy %d ", "trials: the bomb",
};

/* 1: the sentence holds only numbers */
static int only_numbers(const char* fmt) {
    for (; *fmt; fmt++) {
        if (*fmt != '%') continue;
        fmt++;
        if (*fmt == '%') continue;
        fmt += strspn(fmt, "-+ #0123456789.lhzjtI");
        if (!*fmt || !strchr("dioxXufeEgG", *fmt)) return 0;
    }
    return 1;
}

void report_log(double seconds, const char* fmt, va_list ap) {
    unsigned i;
    char* to;
    int n;
    for (i = 0; i < sizeof s_kinds / sizeof s_kinds[0]; i++)
        if (!strncmp(fmt, s_kinds[i], strlen(s_kinds[i]))) break;
    if (i == sizeof s_kinds / sizeof s_kinds[0] || !only_numbers(fmt)) return;
    to = s_kept[(unsigned)(InterlockedIncrement(&s_nkept) - 1) % KEPT];
    n = snprintf(to, KEPT_LEN, "[%.1f] ", seconds);
    vsnprintf(to + n, KEPT_LEN - n, fmt, ap);
    to[KEPT_LEN - 1] = 0;
}

void report_graphics(const char* version, const char* renderer) {
    snprintf(s_gl, sizeof s_gl, "%s, OpenGL %s", renderer ? renderer : "?", version ? version : "?");
}

#if defined(__linux__) || defined(__APPLE__)
int report_offer(const char* fmt, const char* msg, const char* note, const char* moment) { return 0; }
void report_ask(void) {}
#else

/* read from the file each time: after a crash the memory may be damaged, and without a readable yes nothing is done */
static int switched_on(void) {
    char path[MAX_PATH + 16];
    host_exe_dir(path, MAX_PATH);
    strcat(path, "game.ini");
    return GetPrivateProfileIntA("Game", "CrashReports", 0, path) == 1;
}

/* the server; "" when this build has none. A test's own (RECOMP_REPORTS) can only be on this PC */
static const char* server(int* test) {
    const char* e = getenv("RECOMP_REPORTS");
    *test = 0;
    if (e && !strncmp(e, "http://127.0.0.1:", 17) && strspn(e + 17, "0123456789") == strlen(e + 17)) {
        *test = 1;
        return e;
    }
#ifdef LOBBY_SECRET_N
    return lobby_secret_reports();
#else
    return "";
#endif
}

/* adds "key: text" for each line of the text; only plain letters, no \ and no @ */
static void add(char* out, const char* key, const char* text) {
    size_t n = strlen(out);
    int c, used;
    while (*text) {
        if (*text == '\n' || *text == ' ') { text++; continue; }
        if (n + strlen(key) + 8 > REPORT_MAX) return;
        n += snprintf(out + n, 40, "%s: ", key);
        for (used = 0; *text && *text != '\n'; text++) {
            c = (unsigned char)*text;
            if (used >= 390 || n + 3 > REPORT_MAX) continue;
            out[n++] = c < 32 || c > 126 || c == '\\' || c == '@' ? '?' : (char)c;
            used++;
        }
        out[n++] = '\n';
        out[n] = 0;
    }
}

static void system_text(char* out, int size) {
    typedef LONG(WINAPI * Version_t)(OSVERSIONINFOW*);
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    Version_t version = nt ? (Version_t)(void*)GetProcAddress(nt, "RtlGetVersion") : NULL;
    OSVERSIONINFOW v = {sizeof v};
    if (version) version(&v);
    snprintf(out, size, "Windows %lu.%lu.%lu%s", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber,
             nt && GetProcAddress(nt, "wine_get_version") ? " (Wine or Proton)" : "");
}

static void file_path(char* out) {
    host_exe_dir(out, MAX_PATH);
    strcat(out, "gdl_report.txt");
}

int report_offer(const char* fmt, const char* msg, const char* note, const char* moment) {
    static char text[REPORT_MAX + 64], line[600], path[MAX_PATH + 32];
    static wchar_t exe[MAX_PATH], cmd[MAX_PATH + 32];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    unsigned i, n = (unsigned)s_nkept;
    FILE* f;
    if (g_host.headless || !switched_on()) return 0;
    text[0] = 0;
    add(text, "version", GAME_VERSION " (" __DATE__ ", 64-bit)");
    add(text, "problem", only_numbers(fmt) ? msg : fmt);     /* a folder may be in the message itself */
    add(text, "crash", note);
    add(text, "moment", moment);
    system_text(line, sizeof line);
    add(text, "system", line);
    add(text, "graphics", s_gl[0] ? s_gl : "not started yet");
    gfx_settings_text(line, sizeof line);
    add(text, "settings", line);
    for (i = n > KEPT ? n - KEPT : 0; i < n; i++) add(text, "log", s_kept[i % KEPT]);
    file_path(path);
    f = fopen(path, "wb");
    if (!f) return 0;
    i = fputs(text, f) >= 0;
    if (fclose(f) || !i) return 0;
    if (!GetModuleFileNameW(NULL, exe, MAX_PATH)) return 0;
    _snwprintf(cmd, MAX_PATH + 32, L"\"%ls\" -report", exe);
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 0;
    AllowSetForegroundWindow(pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}

#define TITLE "Gauntlet: Dark Legacy Awakened"
/* a test says yes or no itself, but only to a server on this PC */
static int box(int test, const char* text, UINT type) {
    const char* say = test ? getenv("GDL_TEST_REPORT") : NULL;
    if (!say) return MessageBoxA(NULL, text, TITLE, type | MB_SETFOREGROUND | MB_TOPMOST);
    printf("%s\n", text);
    fflush(stdout);
    return !strcmp(say, "yes") ? IDYES : IDNO;
}

void report_ask(void) {
    static char text[REPORT_MAX + 64], show[REPORT_MAX + 1000], body[REPORT_MAX * 3 + 64];
    char path[MAX_PATH + 32];
    const char* to;
    LobbyReq* r;
    FILE* f;
    int test, i, status = 0;
    size_t n;
    if (!switched_on()) return;
    file_path(path);
    f = fopen(path, "rb");
    if (!f) return;
    n = fread(text, 1, REPORT_MAX, f);
    text[n] = 0;
    fclose(f);
    remove(path);                          /* asked once, whatever the answer */
    if (!n) return;
    to = server(&test);
    if (!to[0]) {
        snprintf(show, sizeof show, "The game stopped because of an error.\n\nThis version can't send crash reports yet, so nothing was sent. The report would have been:\n\n%s", text);
        box(test, show, MB_OK | MB_ICONERROR);
        return;
    }
    snprintf(show, sizeof show,
             "The game stopped because of an error.\n\nSend a report, so that it can be fixed? This is all of it:\n\n%s\n"
             "It has no names, no chat, no match codes and no internet addresses in it. It is deleted within 30 days.", text);
    if (box(test, show, MB_YESNO | MB_DEFBUTTON2 | MB_ICONERROR) != IDYES) return;
    body[0] = 0;
    lobby_enc(body, sizeof body, "report", text);
    r = lobby_send_to(to, "POST", "/v1/report", body);
    for (i = 0; i < 300 && !lobby_check(r); i++) Sleep(50);
    if (r) {
        status = lobby_status(r);
        lobby_drop(r);
    }
    box(test, status == 200 ? "Thank you. The report was sent." : "The report could not be sent right now. That is all right: nothing else needs to be done.",
        MB_OK | MB_ICONINFORMATION);
}
#endif
