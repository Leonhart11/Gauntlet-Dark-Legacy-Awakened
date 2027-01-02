/* Recomp online lobby client (recomp-online/client; copy it into a game unchanged): HTTP(S) requests to the lobby, each on
 * its own thread (see lobby.h). Windows: WinHTTP, which comes with Windows (link -lwinhttp). Elsewhere: the curl program.
 * The lobby only ever gets what the game sends: its game id, match name, players, a short info text, build, edition and
 * the public address the players connect to.
 * Each game supplies lobby_game.h beside this file:
 *   #define LOBBY_GAME "mohf"                  the game's id in the lobby's games.js
 *   #define LOBBY_DEFAULT "https://..."         the lobby players use ("" = none)
 *   #define LOBBY_AGENT "MOHF-Native"           (optional) the User-Agent
 *   #define LOBBY_URL_GAME() my_lobby_url()      (optional) the game's own setting, e.g. from its ini; NULL or "" = none
 *   #define LOBBY_KEY(k) my_key(k)              (optional) fills k with the game's 32-byte access key and answers its number, 0 =
 *                                              none. Requests are then signed with it (server/src/key.js); it is never sent
 * RECOMP_LOBBY in the environment overrides both (tests). */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif
#else
#include <pthread.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "lobby.h"
#include "lobby_game.h"

#ifndef LOBBY_GAME
#error "lobby_game.h must define LOBBY_GAME"
#endif
#ifndef LOBBY_DEFAULT
#define LOBBY_DEFAULT ""
#endif
#ifndef LOBBY_AGENT
#define LOBBY_AGENT "Recomp"
#endif
#define STALL_MS 30000                              /* a game without a frame for this long hangs */
#define CAP 16384                                   /* the longest answer read */

/* ---- signing (LOBBY_KEY): HMAC-SHA256 ---- */
typedef struct { unsigned h[8]; unsigned long long n; unsigned char b[64]; } Sha;
static void sha_block(Sha *s, const unsigned char *p)
{
    static const unsigned K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    unsigned w[64], v[8]; int i;
#define ROR(x, n) ((x) >> (n) | (x) << (32 - (n)))
    for (i = 0; i < 16; i++) w[i] = (unsigned)p[i * 4] << 24 | (unsigned)p[i * 4 + 1] << 16 | (unsigned)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (; i < 64; i++) w[i] = w[i - 16] + w[i - 7] + (ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ w[i - 15] >> 3) + (ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ w[i - 2] >> 10);
    memcpy(v, s->h, sizeof v);
    for (i = 0; i < 64; i++) {
        unsigned a = v[7] + (ROR(v[4], 6) ^ ROR(v[4], 11) ^ ROR(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
        unsigned b = (ROR(v[0], 2) ^ ROR(v[0], 13) ^ ROR(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 28); v[4] += a; v[0] = a + b;
    }
#undef ROR
    for (i = 0; i < 8; i++) s->h[i] += v[i];
}
static void sha_start(Sha *s)
{
    static const unsigned H[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    memcpy(s->h, H, sizeof H); s->n = 0;
}
static void sha_add(Sha *s, const void *data, size_t n) { const unsigned char *p = data; while (n--) { s->b[s->n++ & 63] = *p++; if (!(s->n & 63)) sha_block(s, s->b); } }
static void sha_end(Sha *s, unsigned char out[32])
{
    unsigned long long bits = s->n * 8; unsigned char c = 0x80; int i;
    do { sha_add(s, &c, 1); c = 0; } while ((s->n & 63) != 56);
    for (i = 7; i >= 0; i--) { c = (unsigned char)(bits >> (i * 8)); sha_add(s, &c, 1); }
    for (i = 0; i < 32; i++) out[i] = (unsigned char)(s->h[i / 4] >> (24 - i % 4 * 8));
}
static volatile long long s_skew;                   /* the lobby's clock less this PC's, once the lobby has refused a request for it */
/* "X-Lobby-Sign: ..." for one request, "" without a key */
static void sign(char *out, int cap, const char *method, const char *url, const char *body)
{
    unsigned char k[32], pad[64], d[32]; int i, id = 0; Sha s; char t[24]; const char *path = strstr(url, "://"); out[0] = 0;
#ifdef LOBBY_KEY
    id = LOBBY_KEY(k);
#endif
    if (!id || !path || !(path = strchr(path + 3, '/'))) return;
    snprintf(t, sizeof t, "%lld", (long long)time(NULL) + s_skew);
    for (i = 0; i < 64; i++) pad[i] = (unsigned char)((i < 32 ? k[i] : 0) ^ 0x36);
    sha_start(&s); sha_add(&s, pad, 64); sha_add(&s, t, strlen(t)); sha_add(&s, "\n", 1); sha_add(&s, method, strlen(method)); sha_add(&s, "\n", 1);
    sha_add(&s, path, strlen(path)); sha_add(&s, "\n", 1); if (body) sha_add(&s, body, strlen(body)); sha_end(&s, d);
    for (i = 0; i < 64; i++) pad[i] ^= 0x36 ^ 0x5c;
    sha_start(&s); sha_add(&s, pad, 64); sha_add(&s, d, 32); sha_end(&s, d);
    int n = snprintf(out, (size_t)cap, "X-Lobby-Sign: %d.%s.", id, t);
    for (i = 0; i < 32 && n + 3 <= cap; i++) n += snprintf(out + n, (size_t)(cap - n), "%02x", d[i]);
    memset(k, 0, sizeof k); memset(pad, 0, sizeof pad);
}

struct LobbyReq { volatile int done, refs; int status; char method[8], url[400]; char *body; char text[CAP]; };

const char *lobby_url(void)
{
    static char u[300]; static int got;
    if (got) return u;
    got = 1; const char *e = getenv("RECOMP_LOBBY"), *g = NULL;
#ifdef LOBBY_URL_GAME
    g = LOBBY_URL_GAME();
#endif
    snprintf(u, sizeof u, "%s", e && e[0] ? e : g && g[0] ? g : LOBBY_DEFAULT);
    size_t n = strlen(u); while (n && (u[n - 1] == '/' || u[n - 1] == ' ')) u[--n] = 0;
    if (strncmp(u, "https://", 8) && strncmp(u, "http://", 7)) u[0] = 0;
    return u;
}
static void release(LobbyReq *r) { if (__atomic_sub_fetch(&r->refs, 1, __ATOMIC_ACQ_REL) == 0) { free(r->body); free(r); } }

#ifdef _WIN32
static void run(LobbyReq *r)
{
    wchar_t wurl[400], host[256], path[400]; MultiByteToWideChar(CP_UTF8, 0, r->url, -1, wurl, 400);
    URL_COMPONENTS c; memset(&c, 0, sizeof c); c.dwStructSize = sizeof c;
    c.lpszHostName = host; c.dwHostNameLength = 256; c.lpszUrlPath = path; c.dwUrlPathLength = 400;
    if (!WinHttpCrackUrl(wurl, 0, 0, &c)) return;
    wchar_t ua[64]; MultiByteToWideChar(CP_UTF8, 0, LOBBY_AGENT, -1, ua, 64);
    HINTERNET s = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) s = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);   /* (before Windows 8.1) */
    if (!s) return;
    WinHttpSetTimeouts(s, 5000, 5000, 5000, 6000);
    HINTERNET k = WinHttpConnect(s, host, c.nPort, 0), q = NULL;
    wchar_t m[8]; MultiByteToWideChar(CP_UTF8, 0, r->method, -1, m, 8);
    if (k) q = WinHttpOpenRequest(k, m, path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, c.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    DWORD bl = r->body ? (DWORD)strlen(r->body) : 0;
    char sg[128]; sign(sg, sizeof sg, r->method, r->url, r->body);
    wchar_t hd[256]; swprintf(hd, 256, L"%ls%hs%ls", bl ? L"Content-Type: application/x-www-form-urlencoded\r\n" : L"", sg, sg[0] ? L"\r\n" : L"");
    if (q && WinHttpSendRequest(q, hd[0] ? hd : WINHTTP_NO_ADDITIONAL_HEADERS, hd[0] ? (DWORD)-1L : 0, bl ? r->body : WINHTTP_NO_REQUEST_DATA, bl, bl, 0) && WinHttpReceiveResponse(q, NULL)) {
        DWORD st = 0, sl = sizeof st, got, n = 0;
        WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &st, &sl, WINHTTP_NO_HEADER_INDEX);
        while (n < CAP - 1 && WinHttpReadData(q, r->text + n, CAP - 1 - n, &got) && got) n += got;
        r->text[n] = 0; r->status = (int)st;
    }
    if (q) WinHttpCloseHandle(q); if (k) WinHttpCloseHandle(k); WinHttpCloseHandle(s);
}
static void ask(LobbyReq *r);
/* the live connection. Its WebSocket functions came with Windows 8, so they are looked up: older ones just use heartbeats */
#define PING_MS 40000                               /* the lobby forgets a host after 110 s without one */
#define LIVE_TEXT 1024
struct LobbyLive {
    volatile LONG refs; volatile int state, closing;
    CRITICAL_SECTION lock; HANDLE wake;             /* wake: something to send, or closing */
    HINTERNET ses, con, req, ws; char url[400];
    char out[300]; int out_due; char in[LIVE_TEXT];
};
static struct {
    HINTERNET (WINAPI *upgrade)(HINTERNET, DWORD_PTR);
    DWORD (WINAPI *send)(HINTERNET, int, PVOID, DWORD);
    DWORD (WINAPI *receive)(HINTERNET, PVOID, DWORD, DWORD *, int *);
    DWORD (WINAPI *shut)(HINTERNET, USHORT, PVOID, DWORD);
} s_ws;
static int ws_there(void)
{
    HMODULE h = GetModuleHandleA("winhttp.dll"); if (!h) return 0;
    s_ws.upgrade = (void *)GetProcAddress(h, "WinHttpWebSocketCompleteUpgrade"); s_ws.send = (void *)GetProcAddress(h, "WinHttpWebSocketSend");
    s_ws.receive = (void *)GetProcAddress(h, "WinHttpWebSocketReceive"); s_ws.shut = (void *)GetProcAddress(h, "WinHttpWebSocketShutdown");
    return s_ws.upgrade && s_ws.send && s_ws.receive && s_ws.shut;
}
static void live_release(LobbyLive *l)
{
    if (InterlockedDecrement(&l->refs)) return;
    if (l->ws) WinHttpCloseHandle(l->ws);
    if (l->req) WinHttpCloseHandle(l->req);
    if (l->con) WinHttpCloseHandle(l->con);
    if (l->ses) WinHttpCloseHandle(l->ses);
    CloseHandle(l->wake); DeleteCriticalSection(&l->lock); free(l);
}
static volatile DWORD s_alive; static volatile int s_crashed;
void lobby_alive(void) { DWORD t = GetTickCount(); s_alive = t ? t : 1; }
void lobby_crashed(void) { s_crashed = 1; }
static int stalled(void) { DWORD a = s_alive; return s_crashed || (a && (int)(GetTickCount() - a) > STALL_MS); }
static int live_connect(LobbyLive *l)
{
    wchar_t wurl[400], host[256], path[400]; MultiByteToWideChar(CP_UTF8, 0, l->url, -1, wurl, 400);
    URL_COMPONENTS c; memset(&c, 0, sizeof c); c.dwStructSize = sizeof c;
    c.lpszHostName = host; c.dwHostNameLength = 256; c.lpszUrlPath = path; c.dwUrlPathLength = 400;
    if (!WinHttpCrackUrl(wurl, 0, 0, &c)) return 0;
    wchar_t ua[64]; MultiByteToWideChar(CP_UTF8, 0, LOBBY_AGENT, -1, ua, 64);
    if (!(l->ses = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0))) return 0;
    WinHttpSetTimeouts(l->ses, 5000, 5000, 5000, 6000);
    if (!(l->con = WinHttpConnect(l->ses, host, c.nPort, 0))) return 0;
    if (!(l->req = WinHttpOpenRequest(l->con, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, c.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0))) return 0;
    char sg[128]; wchar_t hd[160]; sign(sg, sizeof sg, "GET", l->url, NULL); swprintf(hd, 160, L"%hs%ls", sg, sg[0] ? L"\r\n" : L"");
    DWORD st = 0, sl = sizeof st, quiet = PING_MS + 20000;   /* every ping is answered, so a longer silence is a dead line */
    if (!WinHttpSetOption(l->req, 114 /* WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET */, NULL, 0) ||
        !WinHttpSendRequest(l->req, hd[0] ? hd : WINHTTP_NO_ADDITIONAL_HEADERS, hd[0] ? (DWORD)-1L : 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(l->req, NULL)) return 0;
    WinHttpQueryHeaders(l->req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &st, &sl, WINHTTP_NO_HEADER_INDEX);
    if (st != 101) return 0;
    WinHttpSetOption(l->req, WINHTTP_OPTION_RECEIVE_TIMEOUT, &quiet, sizeof quiet);
    if (!(l->ws = s_ws.upgrade(l->req, 0))) return 0;
    WinHttpSetOption(l->ws, WINHTTP_OPTION_RECEIVE_TIMEOUT, &quiet, sizeof quiet);
    return 1;
}
static DWORD WINAPI live_sender(LPVOID p)
{
    LobbyLive *l = p; DWORD pinged = GetTickCount();
    while (!l->closing && l->state == LOBBY_LIVE_OPEN) {
        char t[300] = "ping";
        DWORD w = WaitForSingleObject(l->wake, 1000);
        if (l->closing || l->state != LOBBY_LIVE_OPEN || stalled()) break;
        if (w == WAIT_TIMEOUT) {
            if (GetTickCount() - pinged < PING_MS) continue;
            pinged = GetTickCount();
        } else {
            EnterCriticalSection(&l->lock); int due = l->out_due; l->out_due = 0; if (due) strcpy(t, l->out); LeaveCriticalSection(&l->lock);
            if (!due) continue;
        }
        if (s_ws.send(l->ws, 2 /* text */, t, (DWORD)strlen(t)) != NO_ERROR) break;
    }
    if (l->closing || stalled()) s_ws.shut(l->ws, 1000, NULL, 0);   /* the lobby answers, which ends the other thread's wait */
    live_release(l); return 0;
}
static DWORD WINAPI live_thread(LPVOID p)
{
    LobbyLive *l = p; char b[512]; DWORD got; int kind;
    if (!l->closing && live_connect(l) && !l->closing) {
        l->state = LOBBY_LIVE_OPEN; InterlockedIncrement(&l->refs);
        HANDLE h = CreateThread(NULL, 0, live_sender, l, 0, NULL);
        if (h) { CloseHandle(h); SetEvent(l->wake); } else { InterlockedDecrement(&l->refs); l->state = LOBBY_LIVE_ENDED; }
        /* kinds: 2 a whole text, 3 a piece of one, 4 the lobby closes */
        while (l->state == LOBBY_LIVE_OPEN && s_ws.receive(l->ws, b, sizeof b, &got, &kind) == NO_ERROR && (kind == 2 || kind == 3)) {
            EnterCriticalSection(&l->lock);
            size_t n = strlen(l->in);
            if (n + got < LIVE_TEXT) { memcpy(l->in + n, b, got); l->in[n + got] = 0; }
            LeaveCriticalSection(&l->lock);
        }
    }
    l->state = LOBBY_LIVE_ENDED; SetEvent(l->wake); live_release(l); return 0;
}
LobbyLive *lobby_live_open(const char *path)
{
    const char *u = lobby_url(); if (!u[0] || !ws_there()) return NULL;
    LobbyLive *l = calloc(1, sizeof *l); if (!l) return NULL;
    snprintf(l->url, sizeof l->url, "%s%s%sgame=" LOBBY_GAME, u, path, strchr(path, '?') ? "&" : "?");
    InitializeCriticalSection(&l->lock); l->wake = CreateEventA(NULL, FALSE, FALSE, NULL); l->refs = 2;
    HANDLE h = CreateThread(NULL, 0, live_thread, l, 0, NULL);
    if (h) CloseHandle(h); else { l->state = LOBBY_LIVE_ENDED; l->refs = 1; }
    return l;
}
int lobby_live_state(LobbyLive *l) { return l ? l->state : LOBBY_LIVE_ENDED; }
void lobby_live_send(LobbyLive *l, const char *body)
{
    if (!l) return;
    EnterCriticalSection(&l->lock); snprintf(l->out, sizeof l->out, "%s", body[0] == '&' ? body + 1 : body); l->out_due = 1; LeaveCriticalSection(&l->lock);
    SetEvent(l->wake);
}
int lobby_live_read(LobbyLive *l, char *out, int cap)
{
    int ok = 0; if (!l) return 0;
    EnterCriticalSection(&l->lock);
    for (char *e; !ok && (l->in[0]) != 0; ) {
        if (!strncmp(l->in, "pong", 4)) { memmove(l->in, l->in + 4, strlen(l->in + 4) + 1); continue; }
        if (!(e = strchr(l->in, '\n'))) break;
        *e = 0; snprintf(out, (size_t)cap, "%s", l->in); memmove(l->in, e + 1, strlen(e + 1) + 1); ok = out[0] != 0;
    }
    LeaveCriticalSection(&l->lock); return ok;
}
void lobby_live_close(LobbyLive *l) { if (l) { l->closing = 1; SetEvent(l->wake); live_release(l); } }

static DWORD WINAPI thread(LPVOID p) { LobbyReq *r = p; ask(r); __atomic_store_n(&r->done, 1, __ATOMIC_RELEASE); release(r); return 0; }
static int spawn(LobbyReq *r) { HANDLE h = CreateThread(NULL, 0, thread, r, 0, NULL); if (!h) return 0; CloseHandle(h); return 1; }
#else
static void run(LobbyReq *r)                        /* curl -s -m 6 -w '\n%{http_code}' [-X POST --data-binary body] url */
{
    int fd[2]; if (pipe(fd)) return;
    char sg[128]; sign(sg, sizeof sg, r->method, r->url, r->body);
    char *av[16]; int n = 0; av[n++] = "curl"; av[n++] = "-s"; av[n++] = "-m"; av[n++] = "6"; av[n++] = "-w"; av[n++] = "\n%{http_code}";
    if (r->body) { av[n++] = "--data-binary"; av[n++] = r->body; }
    if (sg[0]) { av[n++] = "-H"; av[n++] = sg; }
    av[n++] = r->url; av[n] = NULL;
    posix_spawn_file_actions_t fa; posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, fd[1], 1); posix_spawn_file_actions_addclose(&fa, fd[0]);
    pid_t pid; int ok = posix_spawnp(&pid, "curl", &fa, NULL, av, environ) == 0; posix_spawn_file_actions_destroy(&fa); close(fd[1]);
    size_t k = 0; ssize_t g; while (ok && k < CAP - 1 && (g = read(fd[0], r->text + k, CAP - 1 - k)) > 0) k += (size_t)g;
    close(fd[0]); r->text[k] = 0; if (ok) waitpid(pid, NULL, 0);
    char *nl = strrchr(r->text, '\n'); if (nl) { r->status = atoi(nl + 1); nl[1] = 0; if (r->status == 0) r->text[0] = 0; }
}
static void ask(LobbyReq *r);
static void *thread(void *p) { LobbyReq *r = p; ask(r); __atomic_store_n(&r->done, 1, __ATOMIC_RELEASE); release(r); return NULL; }
static int spawn(LobbyReq *r) { pthread_t t; if (pthread_create(&t, NULL, thread, r)) return 0; pthread_detach(t); return 1; }
LobbyLive *lobby_live_open(const char *path) { (void)path; return NULL; }   /* (heartbeats only) */
int lobby_live_state(LobbyLive *l) { (void)l; return LOBBY_LIVE_ENDED; }
void lobby_live_send(LobbyLive *l, const char *body) { (void)l; (void)body; }
int lobby_live_read(LobbyLive *l, char *out, int cap) { (void)l; (void)out; (void)cap; return 0; }
void lobby_live_close(LobbyLive *l) { (void)l; }
void lobby_alive(void) {}
void lobby_crashed(void) {}
#endif

LobbyReq *lobby_send(const char *method, const char *path, const char *body) { return lobby_send_to(lobby_url(), method, path, body); }
LobbyReq *lobby_send_to(const char *u, const char *method, const char *path, const char *body)
{
    if (!u[0]) return NULL;
    LobbyReq *r = calloc(1, sizeof *r); if (!r) return NULL;
    snprintf(r->method, sizeof r->method, "%s", method);
    int post = !strcmp(method, "POST");                /* the game's id: in the body of a POST, else in the query */
    snprintf(r->url, sizeof r->url, "%s%s%s", u, path, post ? "" : strchr(path, '?') ? "&game=" LOBBY_GAME : "?game=" LOBBY_GAME);
    if (post) { size_t n = (body ? strlen(body) : 0) + 64; r->body = malloc(n); if (r->body) snprintf(r->body, n, "game=%s%s%s", LOBBY_GAME, body && body[0] && body[0] != '&' ? "&" : "", body ? body : ""); }
    r->refs = 2;
    if (!spawn(r)) { r->done = 1; r->refs = 1; }
    return r;
}
int lobby_check(LobbyReq *r) { return !r || __atomic_load_n(&r->done, __ATOMIC_ACQUIRE); }
int lobby_status(LobbyReq *r) { return r && lobby_check(r) ? r->status : 0; }
const char *lobby_text(LobbyReq *r) { return r && lobby_check(r) ? r->text : ""; }
void lobby_drop(LobbyReq *r) { if (r) release(r); }

/* a signature is good for some minutes only. On a PC whose clock is wrong the lobby refuses it and says its own time: once more with that */
static void ask(LobbyReq *r)
{
    char t[24]; run(r);
    if (r->status != 401 || !lobby_get(r->text, "time", t, sizeof t)) return;
    long long d = atoll(t) - (long long)time(NULL), off = d - s_skew;
    if (off > -60 && off < 60) return;               /* the clock is not the reason */
    s_skew = d; r->status = 0; r->text[0] = 0; run(r);
}
static const char *line_of(const char *t, const char *key)
{
    size_t k = strlen(key);
    for (const char *p = t; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL)
        if (!strncmp(p, key, k) && p[k] == '=') return p;
    return NULL;
}
static void copy_val(const char *p, size_t k, char *out, int cap)
{
    p += k + 1; int n = 0;
    while (*p && *p != '\n' && *p != '\r' && n < cap - 1) { unsigned char c = (unsigned char)*p++; out[n++] = (char)(c == '\t' || (c >= 32 && c < 127) ? c : '?'); }
    out[n] = 0;
}
int lobby_get(const char *t, const char *key, char *out, int cap)
{
    const char *p = line_of(t, key); if (!p) { if (cap) out[0] = 0; return 0; }
    copy_val(p, strlen(key), out, cap); return 1;
}
const char *lobby_next(const char *t, const char *key, char *out, int cap)
{
    const char *p = line_of(t, key); if (!p) return NULL;
    copy_val(p, strlen(key), out, cap); const char *e = strchr(p, '\n'); return e ? e + 1 : p + strlen(p);
}
void lobby_enc(char *o, int cap, const char *key, const char *v)
{
    size_t n = strlen(o); static const char hx[] = "0123456789ABCDEF";
    n += (size_t)snprintf(o + n, n < (size_t)cap ? (size_t)cap - n : 0, "&%s=", key);
    for (; *v && n + 4 < (size_t)cap; v++) {
        unsigned char c = (unsigned char)*v;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') o[n++] = (char)c;
        else { o[n++] = '%'; o[n++] = hx[c >> 4]; o[n++] = hx[c & 15]; }
    }
    if (n < (size_t)cap) o[n] = 0;
}
