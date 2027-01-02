/* Windows: the launcher's downloader (launcher/src/hdpack.c) in the game, for download.c. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#undef sprintf
#undef round
#define HD_IN_GAME
#define DL_AGENT "GauntletDL"
#include "launcher/src/app.h"
#include "launcher/src/plat_dl.h"

static DWORD WINAPI t_run(LPVOID fn) { ((void (*)(void))fn)(); return 0; }
int plat_thread(void (*fn)(void)) {
    HANDLE t = CreateThread(NULL, 0, t_run, (LPVOID)fn, CREATE_SUSPENDED, NULL);
    if (!t) return 0;
    SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL);   /* the game comes first */
    ResumeThread(t);
    CloseHandle(t);
    return 1;
}
void plat_wake(void) {}

/* the launcher runs with UTF-8 names, the game doesn't */
static FILE *u8_fopen(const char *p, const char *mode) {
    wchar_t w[PATHMAX], m[8];
    u8_to_w(p, w, PATHMAX);
    u8_to_w(mode, m, 8);
    return _wfopen(w, m);
}
static int u8_remove(const char *p) {
    wchar_t w[PATHMAX];
    u8_to_w(p, w, PATHMAX);
    return _wremove(w);
}
#define fopen u8_fopen
#define remove u8_remove
#define STB_IMAGE_IMPLEMENTATION      /* only its unzipping is used */
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "launcher/src/hdpack.c"
#endif
