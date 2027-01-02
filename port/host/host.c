/* The PC host: settings, the log, the per-frame hook and crash reports. Runs before the game's main(). */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <malloc.h>
#include <shellapi.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "settings.h"
#include "online.h"
#include "net.h"
#include "lobby.h"
#include "gamepad.h"
#include "report.h"

HostConfig g_host;

void* host_alloc(size_t size) {
    void* p = _aligned_malloc(size ? size : 1, 32);
    if (p) memset(p, 0, size);
    return p;
}
void host_free(void* p) { _aligned_free(p); }

static FILE* s_log;
static LARGE_INTEGER s_freq, s_start;
static int s_frame;
static int s_last_mode = -1;
static char s_crash_note[1200];   /* on_crash: what gdl_error.txt says besides the message, also without a log */
extern int CurWorld, CurLevel;   /* gauntworld.c */
extern int game_mode;   /* include/code/game/gamedefs.h */
/* game state shown in the periodic headless status line */
extern unsigned pbLoad, vb_elapsed;
extern int load_model_state, exit_attract, screen2d_timer, screen2dloaddone, screen2dloaddelay, screen2dtimeleft, start_game;

static void exe_dir(char* out, int n) {
    char* p;
    GetModuleFileNameA(NULL, out, n);
    p = strrchr(out, '\\');
    if (p) p[1] = 0;
}

int host_frame_number(void) { return s_frame; }

/* ---- the logs beside the program (the launcher starts the game with -log unless they are switched off) ----
   gdl.log, and gdl_game.log for the game's own messages; at the next start they become gdl_previous.log and
   gdl_previous_game.log. A log that gets too long keeps its beginning: what follows goes to gdl_more.log, which starts again
   whenever it is full, so it holds the latest. */
#define LOG_MAX (8 << 20)

static void log_open(const char* dir) {
    static const char* const old[3][2] = {{"gdl.log", "gdl_previous.log"}, {"gdl_game.log", "gdl_previous_game.log"}, {"gdl_more.log", "gdl_previous_more.log"}};
    char path[MAX_PATH], to[MAX_PATH];
    int i;
    for (i = 0; i < 3; i++) {
        snprintf(path, sizeof path, "%s%s", dir, old[i][0]);
        snprintf(to, sizeof to, "%s%s", dir, old[i][1]);
        DeleteFileA(to);        /* also when there is no newer one: the three are of one session */
        MoveFileExA(path, to, MOVEFILE_REPLACE_EXISTING);
    }
    snprintf(path, sizeof path, "%sgdl.log", dir);
    s_log = fopen(path, "w");
    /* the game's own messages (printf from LogfilePrintf and friends) */
    snprintf(path, sizeof path, "%sgdl_game.log", dir);
    freopen(path, "w", stdout);
    setvbuf(stdout, NULL, _IONBF, 0);
}

/* freopen keeps the same FILE, which other threads may be writing to */
static void log_limit(void) {
    char path[MAX_PATH];
    int n;
    if (!s_log || g_host.headless || s_frame % 256) return;
    exe_dir(path, sizeof path);
    n = (int)strlen(path);
    if (ftell(s_log) > LOG_MAX) {
        host_log("this log is full: it goes on in gdl_more.log\n");
        snprintf(path + n, sizeof path - n, "gdl_more.log");
        s_log = freopen(path, "w", s_log);
    }
    if (ftell(stdout) > LOG_MAX) {
        snprintf(path + n, sizeof path - n, "gdl_game.log");
        if (freopen(path, "w", stdout)) setvbuf(stdout, NULL, _IONBF, 0);
    }
}

double host_seconds(void) {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (double)(t.QuadPart - s_start.QuadPart) / (double)s_freq.QuadPart;
}

void host_log(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    report_log(host_seconds(), fmt, ap);
    va_end(ap);
    if (!s_log) return;
    fprintf(s_log, "[%8.3f] ", host_seconds());
    va_start(ap, fmt);
    vfprintf(s_log, fmt, ap);
    va_end(ap);
    fflush(s_log);
}

/* the game gives up (ml_error.c). On the GameCube it shows the reason and stands still for good; here that would be a frozen
 * window without a word, so it says why, writes gdl_error.txt and ends */
void pc_fatal_error(const char* text) {
    host_fatal("The game gave up: %s", text);
}

void host_fatal(const char* fmt, ...) {
    char msg[1024], path[MAX_PATH];
    FILE* f;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    host_log("FATAL: %s\n", msg);
    lobby_crashed();   /* a host's match leaves the list now, not when somebody closes the message below */
    net_crashed();
    if (net_state() != NET_OFF) Sleep(50);   /* the goodbye goes out from the wire's own thread */
    {   /* who gave up: exe offsets */
        void* bt[16];
        int i, n = RtlCaptureStackBackTrace(1, 16, bt, NULL), noted = s_crash_note[0] != 0;   /* on_crash has said where */
        size_t at = 0;
        for (i = 0; i < n; i++) {
            unsigned from = (unsigned)((size_t)bt[i] - (size_t)GetModuleHandleA(NULL));
            host_log("  from 0x%X\n", from);
            if (!noted && at < sizeof s_crash_note - 32)
                at += snprintf(s_crash_note + at, sizeof s_crash_note - at, "%s 0x%X", i ? "" : "called from (exe offsets):", from);
        }
    }
    exe_dir(path, sizeof path);
    strcat(path, "gdl_error.txt");
    if ((f = fopen(path, "w")) != NULL) {
        fprintf(f, "%s\n", msg);
        if (s_crash_note[0]) fprintf(f, "%s\n", s_crash_note);
        fclose(f);
    }
    /* may run before the command line is read (a start-up check in a constructor) */
    if (!g_host.headless && strstr(GetCommandLineA(), "-headless")) g_host.headless = 1;
    gamepad_rumble_all_off();
    gfx_desktop_back();
    snprintf(path, sizeof path, "frame %d, %.0f s, game_mode 0x%04X, world %d level %d, online %d", s_frame, host_seconds(), game_mode & 0xFFFF, CurWorld, CurLevel, net_state());
    if (!report_offer(fmt, msg, s_crash_note, path) && !g_host.headless) MessageBoxA(NULL, msg, "Gauntlet: Dark Legacy Awakened", MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
    ExitProcess(1);
}

void host_frame(void) {
    s_frame++;
    lobby_alive();
    net_alive();
    log_limit();
    if (game_mode != s_last_mode) {
        host_log("frame %d: game_mode 0x%04X\n", s_frame, game_mode & 0xFFFF);
        s_last_mode = game_mode;
    }
    if (g_host.headless && g_host.input[0]) { /* log the input path while a scripted press is active */
        extern void pc_controls_probe(unsigned out[8]);
        extern struct PADStatus* G3DGetPadStatusBuffer(void);
        unsigned c[8];
        unsigned short btn = *(unsigned short*)G3DGetPadStatusBuffer(); /* PADStatus.button is its first field */
        pc_controls_probe(c);
        if (btn || c[0] || c[1])
            host_log("frame %d input: pad %04X levels %08X accum %08X phase %d type %d busy %d init %d upd %d open %d\n",
                     s_frame, btn, c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7]);
    }
    if (g_host.stack_at && s_frame == g_host.stack_at) { /* where the game loop is: return addresses as exe offsets */
        void* bt[24];
        char line[400];
        int n = RtlCaptureStackBackTrace(0, 24, bt, NULL), i, len = 0;
        char* base = (char*)GetModuleHandleA(NULL);
        for (i = 0; i < n && len < 360; i++)
            len += snprintf(line + len, sizeof(line) - len, " %llX", (unsigned long long)((char*)bt[i] - base));
        host_log("frame %d call stack (exe offsets):%s\n", s_frame, line);
    }
    if (g_host.headless && s_frame % 120 == 0)
        host_log("frame %d: mode 0x%04X pbLoad %u vb %u load_state %d s2d done %d delay %d left %d timer %d exit %d start %d\n",
                 s_frame, game_mode & 0xFFFF, pbLoad, vb_elapsed, load_model_state, screen2dloaddone,
                 screen2dloaddelay, screen2dtimeleft, screen2d_timer, exit_attract, start_game);
    if (g_host.frames && s_frame >= g_host.frames) {
        host_log("frame limit %d reached, quitting\n", g_host.frames);
        if (s_log) fclose(s_log);
        ExitProcess(0);
    }
}

/* into the crash note and the log */
static void crash_note(const char* fmt, ...) {
    size_t n = strlen(s_crash_note);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_crash_note + n, sizeof s_crash_note - n, fmt, ap);
    va_end(ap);
    host_log("%s", s_crash_note + n);
}

/* the callers' offsets, from the tables Windows itself unwinds with (rbp is no frame chain in 64-bit code) */
static void log_stack(CONTEXT* c, DWORD base) {
    int i;
    for (i = 0; i < 16 && c->Rip; i++) {
        DWORD64 image, frame;
        PVOID data;
        PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c->Rip, &image, NULL);
        if (f) RtlVirtualUnwind(UNW_FLAG_NHANDLER, image, c->Rip, f, c, &data, &frame, NULL);
        else if (IsBadReadPtr((void*)c->Rsp, 8)) break;
        else { c->Rip = *(DWORD64*)c->Rsp; c->Rsp += 8; }
        if (c->Rip) crash_note(" 0x%lX", (DWORD)c->Rip - base);
    }
}

/* a thread that waits inside a system DLL can't always be unwound: everything on its stack that points into the
   program's code (more than the real callers, in their order) */
static void log_stack_words(DWORD64 rsp, DWORD base) {
    BYTE* exe = (BYTE*)GetModuleHandleA(NULL);
    DWORD64 code = (DWORD64)exe + 0x1000, end = code + ((IMAGE_NT_HEADERS*)(exe + ((IMAGE_DOS_HEADER*)exe)->e_lfanew))->OptionalHeader.SizeOfCode;
    DWORD64* p = (DWORD64*)rsp;
    int n = 0, i;
    host_log("\non the stack:");
    for (i = 0; i < 4096 && n < 40 && !IsBadReadPtr(p + i, 8); i++)
        if (p[i] > code && p[i] < end) {
            host_log(" 0x%lX", (DWORD)p[i] - base);
            n++;
        }
}

/* A crash: the address (and its offset in the program, for llvm-addr2line on the .exe) and a short stack walk */
static LONG WINAPI on_crash(EXCEPTION_POINTERS* e) {
    DWORD code = e->ExceptionRecord->ExceptionCode;
    DWORD_PTR eip = e->ContextRecord->Rip;
    DWORD_PTR base = (DWORD_PTR)GetModuleHandleA(NULL);
    s_crash_note[0] = 0;
    host_log("CRASH: exception 0x%08lX at 0x%08llX (exe+0x%llX)", code, (unsigned long long)eip, (unsigned long long)(eip - base));
    if (code == EXCEPTION_ACCESS_VIOLATION)
        crash_note(" %s 0x%08llX", e->ExceptionRecord->ExceptionInformation[0] ? "writing" : "reading",
                 (unsigned long long)e->ExceptionRecord->ExceptionInformation[1]);
    crash_note("\nstack (exe offsets):");
    { CONTEXT c = *e->ContextRecord; log_stack(&c, base); }
    crash_note("\nframe %d, %.0f s, game_mode 0x%04X, world %d level %d, built " __DATE__ " " __TIME__ "\n", s_frame, host_seconds(), game_mode & 0xFFFF, CurWorld, CurLevel);
    host_fatal("The game stopped because of an error (exception 0x%08lX at exe+0x%llX).", code, (unsigned long long)(eip - base));
    return EXCEPTION_EXECUTE_HANDLER;
}

/* Headless runs must end: if no frame finishes for 15 seconds, log where the game thread is and quit */
static HANDLE s_main_thread;
static DWORD WINAPI watchdog(LPVOID unused) {
    int last = -1, still = 0;
    for (;;) {
        Sleep(1000);
        if (s_frame != last) { last = s_frame; still = 0; continue; }
        if (++still < 15) continue;
        {
            CONTEXT c;
            DWORD_PTR base = (DWORD_PTR)GetModuleHandleA(NULL);
            SuspendThread(s_main_thread);
            c.ContextFlags = CONTEXT_FULL;
            GetThreadContext(s_main_thread, &c);
            host_log("HANG: no frame for 15 s at frame %d, game_mode 0x%04X; game thread at 0x%08llX (exe+0x%llX)\nstack (exe offsets):",
                     s_frame, game_mode & 0xFFFF, (unsigned long long)c.Rip, (unsigned long long)(c.Rip - base));
            { DWORD64 rsp = c.Rsp; log_stack(&c, base); log_stack_words(rsp, base); }
            host_log("\n");
            if (s_log) fclose(s_log);
            gamepad_rumble_all_off();
            ExitProcess(2);
        }
    }
    return 0;
}

void host_exe_dir(char* out, int size) { exe_dir(out, size); }
unsigned host_seed(void) { return g_host.seed; }
/* a -seed run at full speed: the game's clock counts frames, so that it goes the same way on every machine, and waits as
   many frames as it should; two copies that play together run in real time (-pace) */
int host_test_clock(void) { return g_host.seed && (g_host.headless || getenv("GDL_TEST_CLOCK")) && !g_host.pace && !g_host.net_join[0]; }
extern int g_coop_test_movies, game_mode;
int pc_skip_movies(void) { return g_host.nomovies && !(g_coop_test_movies && game_mode == 0x400E); }

static int file_exists(const char* p) {
    DWORD a = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES;
}

#if !defined(__linux__) && !defined(__APPLE__)     /* there unix_setup.c does it */
/* The static model, its animations and the 8x8 font are inside the disc's main.dol. The program does not hold them (it can be
 * in a release that way), so they are read from the player's own copy at each start: beside the disc's files (sys\main.dol of an
 * extracted disc) or where the setup keeps it. Addresses and sizes: config/GUNE5D/symbols.txt */
extern unsigned char gStaticModelData[], gStaticAnimData[], gDefaultFontData[];
static unsigned dol_be32(const unsigned char* p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }
static void read_main_dol(void) {
    static const struct { unsigned char* to; unsigned addr, size; } want[] = {
        {gStaticModelData, 0x80129740, 0x10E460}, {gStaticAnimData, 0x80237BA0, 0xC0}, {gDefaultFontData, 0x80237C60, 0x630}
    };
    static const char* const at[] = {"..\\sys\\main.dol", "..\\..\\setup-files\\main.dol"};   /* from the folder with the disc's files */
    char path[MAX_PATH + 40];
    unsigned char head[0x100];
    FILE* f = NULL;
    int i, k, got = 0;
    for (i = 0; i < 2 && !f; i++) {
        snprintf(path, sizeof path, "%s\\%s", g_host.game_dir, at[i]);
        f = fopen(path, "rb");
    }
    if (f && fread(head, 1, sizeof head, f) == sizeof head)
        for (k = 0; k < 3; k++)
            for (i = 0; i < 18; i++) {             /* 7 text and 11 data sections */
                unsigned off = dol_be32(head + i * 4), start = dol_be32(head + 0x48 + i * 4), len = dol_be32(head + 0x90 + i * 4), in = want[k].addr - start;
                if (want[k].addr < start || in >= len || want[k].size > len - in) continue;
                if (!fseek(f, (long)(off + in), SEEK_SET) && fread(want[k].to, 1, want[k].size, f) == want[k].size) got++;
                break;
            }
    if (f) fclose(f);
    if (got != 3)
        host_fatal("%s main.dol, a part of your disc that the game needs. Run Set up in the launcher again.", f ? "Could not read" : "Could not find");
}
#endif

#ifdef _WIN32
static void wait_before(void);
#endif
__attribute__((constructor)) static void host_init(void) {
    int argc, i, no_log = 0;
    LPWSTR* wargv = CommandLineToArgvW(GetCommandLineW(), &argc);
    char dir[MAX_PATH], arg[1024], probe[MAX_PATH + 32];

    QueryPerformanceFrequency(&s_freq);
    QueryPerformanceCounter(&s_start);
    exe_dir(dir, sizeof dir);
    for (i = 1; wargv && i < argc; i++) {
        WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, arg, sizeof arg, NULL, NULL);
        if (!strcmp(arg, "-headless")) g_host.headless = 1;
        else if (!strcmp(arg, "-nogl")) g_host.nogl = 1;
        else if (!strcmp(arg, "-perf")) g_host.perf = 1;
        else if (!strcmp(arg, "-oneshader")) g_host.oneshader = 1;
        else if (!strcmp(arg, "-seed") && i + 1 < argc) g_host.seed = (unsigned)_wtoi(wargv[++i]);
        else if (!strcmp(arg, "-handheld")) g_host.handheld = 1;
        else if (!strcmp(arg, "-report")) {             /* not a game: a crashed one asks its player (report.h) */
            report_ask();
            ExitProcess(0);
        }
        else if (!strcmp(arg, "-log")) g_host.log = 1;
        else if (!strcmp(arg, "-nolog")) no_log = 1;     /* switched off in the launcher */
        else if (!strcmp(arg, "-launcher") && i + 1 < argc)
            WideCharToMultiByte(CP_ACP, 0, wargv[++i], -1, g_host.launcher, sizeof g_host.launcher, NULL, NULL);
        else if (!strcmp(arg, "-wav")) g_host.wav = 1;
        else if (!strcmp(arg, "-nomovies")) g_host.nomovies = 1;
        else if (!strcmp(arg, "-pace")) g_host.pace = 1;
        else if (!strcmp(arg, "-padtest")) g_host.padtest = 1;
        else if (!strcmp(arg, "-fxlog")) g_host.fxlog = 1;
        else if (!strcmp(arg, "-menulog")) g_host.menulog = 1;
        else if (!strcmp(arg, "-textoriginal")) g_host.text_original = 1;
        else if (!strcmp(arg, "-style") && i + 1 < argc) {
            static const char* const names[] = {"gamecube", "xbox", "playstation", "nintendo", "keyboard"};
            int n;
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, arg, sizeof arg, NULL, NULL);
            for (n = 0; n < 5; n++)
                if (!_stricmp(arg, names[n])) g_host.style = n + 1;
        }
        else if (!strcmp(arg, "-res") && i + 1 < argc) {
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, arg, sizeof arg, NULL, NULL);
            sscanf(arg, "%dx%d", &g_host.res_w, &g_host.res_h);
        }
        else if (!strcmp(arg, "-interp")) g_host.interp_test = 1;
        else if (!strcmp(arg, "-gfx") && i + 1 < argc)
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, g_host.gfx, sizeof g_host.gfx, NULL, NULL);
        else if (!strcmp(arg, "-devsim") && i + 1 < argc)
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, g_host.devsim, sizeof g_host.devsim, NULL, NULL);
        else if (!strcmp(arg, "-keysim") && i + 1 < argc)
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, g_host.keysim, sizeof g_host.keysim, NULL, NULL);
        else if (!strcmp(arg, "-mouse") && i + 1 < argc)
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, g_host.mouse, sizeof g_host.mouse, NULL, NULL);
        else if (!strcmp(arg, "-frames") && i + 1 < argc) {
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, arg, sizeof arg, NULL, NULL);
            g_host.frames = atoi(arg);
        } else if (!strcmp(arg, "-game") && i + 1 < argc) {
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, g_host.game_dir, sizeof g_host.game_dir, NULL, NULL);
        } else if (!strcmp(arg, "-input") && i + 1 < argc) {
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, g_host.input, sizeof g_host.input, NULL, NULL);
        } else if (!strncmp(arg, "-input", 6) && arg[6] >= '3' && arg[6] <= '8' && !arg[7] && i + 1 < argc) {
            char* to = g_host.input3[arg[6] - '3'];
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, to, sizeof g_host.input3[0], NULL, NULL);
        } else if (!strcmp(arg, "-input2") && i + 1 < argc) {
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, g_host.input2, sizeof g_host.input2, NULL, NULL);
        } else if (!strcmp(arg, "-coop") && i + 1 < argc) {
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, g_host.coop, sizeof g_host.coop, NULL, NULL);
        } else if (!strcmp(arg, "-join") && i + 1 < argc) {
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, g_host.net_join, sizeof g_host.net_join, NULL, NULL);
        } else if (!strcmp(arg, "-netsim") && i + 1 < argc) {
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, g_host.netsim, sizeof g_host.netsim, NULL, NULL);
        } else if (!strcmp(arg, "-host")) {
            g_host.net_host = i + 1 < argc && _wtoi(wargv[i + 1]) > 0 ? _wtoi(wargv[++i]) : NET_PORT;
        } else if (!strcmp(arg, "-gfxlog") && i + 1 < argc) {
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, arg, sizeof arg, NULL, NULL);
            g_host.gfxlog = atoi(arg);
        } else if (!strcmp(arg, "-shots") && i + 1 < argc) {
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, g_host.shots, sizeof g_host.shots, NULL, NULL);
        } else if (!strcmp(arg, "-stackat") && i + 1 < argc) {
            WideCharToMultiByte(CP_UTF8, 0, wargv[++i], -1, arg, sizeof arg, NULL, NULL);
            g_host.stack_at = atoi(arg);
        }
    }
    if (g_host.headless && !g_host.stack_at) g_host.stack_at = 150;
    if (getenv("GDL_LOG") && !no_log) g_host.log = 1;
#ifdef _WIN32
    wait_before();
#endif
    if (g_host.log) log_open(dir);
    if (!g_host.game_dir[0]) {
        /* default: game\files beside the program, as the setup will lay it out */
        snprintf(g_host.game_dir, sizeof g_host.game_dir, "%sgame\\files", dir);
    }
    snprintf(probe, sizeof probe, "%s\\check.txt", g_host.game_dir);
    host_log("Gauntlet: Dark Legacy Awakened (PC) starting; game files: %s%s\n", g_host.game_dir,
             file_exists(probe) ? "" : " (check.txt NOT found)");
    host_log("headless %d, frames %d\n", g_host.headless, g_host.frames);
    SetUnhandledExceptionFilter(on_crash);
    if (g_host.headless) {
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &s_main_thread, 0, FALSE,
                        DUPLICATE_SAME_ACCESS);
        CreateThread(NULL, 0, watchdog, NULL, 0, NULL);
    }
    if (!file_exists(probe))
        host_fatal("The game's files were not found in %s (no check.txt there).", g_host.game_dir);
#if !defined(__linux__) && !defined(__APPLE__)
    read_main_dol();
#endif
}

int pc_fxlog(void) { return g_host.fxlog; }
int pc_menulog(void) { return g_host.menulog; }

#define AFTER "GDL_AFTER"    /* the process id of the game this one follows */
#ifndef _WIN32
int unix_restart(void);      /* port/unix/win_core.c */
#endif
void host_restart(void) {
    int ok = 1;
    host_log("restarting\n");
    gamepad_rumble_all_off();
    online_exit();
    gfx_desktop_back();
    if (!g_host.headless) {       /* a test's scripted presses would go round for ever */
#ifdef _WIN32
        WCHAR* line = _wcsdup(GetCommandLineW());
        WCHAR exe[1024];
        STARTUPINFOW si;
        PROCESS_INFORMATION pi;
        char pid[24];
        memset(&si, 0, sizeof si);
        si.cb = sizeof si;
        snprintf(pid, sizeof pid, "%lu", (unsigned long)GetCurrentProcessId());
        SetEnvironmentVariableA(AFTER, pid);
        AllowSetForegroundWindow((DWORD)-1);      /* the new game's window may come to the front */
        ok = GetModuleFileNameW(NULL, exe, 1024) < 1024 && line && CreateProcessW(exe, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
#else
        ok = unix_restart();
#endif
        if (!ok) MessageBoxA(NULL, "Your files are restored. Please start the game again.", "Gauntlet: Dark Legacy Awakened", MB_OK | MB_SETFOREGROUND | MB_TOPMOST);
    }
    host_log(ok ? "the next one is started\n" : "the next one could not be started\n");
    ExitProcess(0);
}
#ifdef _WIN32
/* the game before this one has to be gone: it has the log open, and its window is on the screen */
static void wait_before(void) {
    char pid[24];
    HANDLE p;
    if (!GetEnvironmentVariableA(AFTER, pid, sizeof pid)) return;
    SetEnvironmentVariableA(AFTER, NULL);
    p = OpenProcess(SYNCHRONIZE, FALSE, strtoul(pid, NULL, 10));
    if (!p) return;
    WaitForSingleObject(p, 10000);
    CloseHandle(p);
}
#endif

void host_quit(void) {
    host_log("quit to desktop\n");
    game_settings_save();
    gamepad_rumble_all_off();
    online_exit();
    gfx_desktop_back();   /* before a game the updater has started looks at the monitor */
    ExitProcess(0);
}
