/* What hdpack.c needs from the system: files, a lock and the download itself. Included by the launcher's plat_win32.c and plat_linux.c,
 * and by the game, which has the same downloads in its own menus (port/host/download_win.c, port/unix/unix_download.c).
 * The file that includes it has app.h and the system's headers. */
#ifndef DL_AGENT
#define DL_AGENT "GauntletLauncher"
#endif
#ifdef _WIN32
static void u8_to_w(const char *s, wchar_t *w, int cap) { MultiByteToWideChar(CP_UTF8, 0, s, -1, w, cap); }
static void w_to_u8(const wchar_t *w, char *s, int cap) { WideCharToMultiByte(CP_UTF8, 0, w, -1, s, cap, NULL, NULL); }

int plat_mkdir(const char *p) { wchar_t w[PATHMAX]; u8_to_w(p, w, PATHMAX); return CreateDirectoryW(w, NULL) || GetLastError() == ERROR_ALREADY_EXISTS; }
int plat_exists(const char *p) { wchar_t w[PATHMAX]; u8_to_w(p, w, PATHMAX); return GetFileAttributesW(w) != INVALID_FILE_ATTRIBUTES; }
void plat_sleep(int ms) { Sleep(ms); }
int plat_list(const char *dir, PlatFile **out) {
    wchar_t w[PATHMAX + 4]; u8_to_w(dir, w, PATHMAX); wcscat(w, L"\\*"); *out = NULL;
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(w, &fd); int n = 0, cap = 0; if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (n == cap) { PlatFile *g = realloc(*out, (cap = cap ? cap * 2 : 32) * sizeof *g); if (!g) break; *out = g; }
        PlatFile *e = &(*out)[n]; w_to_u8(fd.cFileName, e->name, sizeof e->name); if (!strcmp(e->name, ".") || !strcmp(e->name, "..")) continue;
        e->dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0; e->size = (long long)fd.nFileSizeHigh << 32 | fd.nFileSizeLow;
        e->time = (long long)fd.ftLastWriteTime.dwHighDateTime << 32 | fd.ftLastWriteTime.dwLowDateTime; n++;
    } while (FindNextFileW(h, &fd));
    FindClose(h); return n;
}
int plat_rename(const char *a, const char *b) { wchar_t wa[PATHMAX], wb[PATHMAX]; u8_to_w(a, wa, PATHMAX); u8_to_w(b, wb, PATHMAX); return MoveFileExW(wa, wb, 0) != 0; }
int plat_rmdir(const char *p) { wchar_t w[PATHMAX]; u8_to_w(p, w, PATHMAX); return RemoveDirectoryW(w) != 0; }
long long plat_free_space(const char *p) { wchar_t w[PATHMAX]; ULARGE_INTEGER n; u8_to_w(p, w, PATHMAX); return GetDiskFreeSpaceExW(w, &n, NULL, NULL) ? (long long)n.QuadPart : -1; }

/* Windows closes and deletes it, however the program ends */
static HANDLE k_file = INVALID_HANDLE_VALUE;
int plat_lock(const char *p) {
    wchar_t w[PATHMAX]; u8_to_w(p, w, PATHMAX);
    k_file = CreateFileW(w, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    return k_file != INVALID_HANDLE_VALUE ? 1 : GetLastError() == ERROR_SHARING_VIOLATION ? 0 : -1;
}
void plat_unlock(const char *p) { (void)p; if (k_file != INVALID_HANDLE_VALUE) CloseHandle(k_file); k_file = INVALID_HANDLE_VALUE; }

static SRWLOCK n_lock = SRWLOCK_INIT; static HINTERNET n_req;   /* the request being read; closing it ends a waiting read */
static void n_close(HINTERNET r) { AcquireSRWLockExclusive(&n_lock); if (n_req && (!r || n_req == r)) { WinHttpCloseHandle(n_req); n_req = NULL; } ReleaseSRWLockExclusive(&n_lock); }
void plat_http_cancel(void) { n_close(NULL); }
static int n_request(const char *url, const char *body, long long from, int *status, int (*sink)(const void *, int)) {   /* body: NULL for a plain get */
    wchar_t w[PATHMAX], host[256], range[64]; URL_COMPONENTS u = { sizeof u }; int ok = 0; static char b[65536]; DWORD n, code = 0, len = sizeof code;
    u8_to_w(url, w, PATHMAX); u.lpszHostName = host; u.dwHostNameLength = 256; u.dwUrlPathLength = (DWORD)-1; *status = 0;
    if (!WinHttpCrackUrl(w, 0, 0, &u)) return 0;
    HINTERNET s = WinHttpOpen(L"" DL_AGENT, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0), c = NULL, r = NULL;
    if (s) { WinHttpSetTimeouts(s, 10000, 15000, 15000, 30000); c = WinHttpConnect(s, host, u.nPort, 0); }
    if (c) r = WinHttpOpenRequest(c, body ? L"POST" : L"GET", u.lpszUrlPath, NULL, NULL, NULL, u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (r) {
        AcquireSRWLockExclusive(&n_lock); n_req = r; ReleaseSRWLockExclusive(&n_lock);
        if (from > 0) { swprintf(range, 64, L"Range: bytes=%lld-", from); WinHttpAddRequestHeaders(r, range, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD); }
        DWORD size = body ? (DWORD)strlen(body) : 0;
        if (body) WinHttpAddRequestHeaders(r, L"Content-Type: application/json", (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD);
        if (WinHttpSendRequest(r, NULL, 0, (void *)body, size, size, 0) && WinHttpReceiveResponse(r, NULL) &&
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &code, &len, NULL)) {
            *status = (int)code;
            if (code == 200 || code == 206) for (;;) {
                if (!WinHttpReadData(r, b, sizeof b, &n)) break;
                if (!n) { ok = 1; break; }
                if (!sink(b, (int)n)) break; }
        }
        n_close(r);
    }
    if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s);
    return ok;
}
int plat_http_get(const char *url, long long from, int *status, int (*sink)(const void *, int)) { return n_request(url, NULL, from, status, sink); }
int plat_http_post(const char *url, const char *body, int *status, int (*sink)(const void *, int)) { return n_request(url, body, 0, status, sink); }
#else
int plat_mkdir(const char *p) { return mkdir(p, 0755) == 0 || errno == EEXIST; }
int plat_exists(const char *p) { struct stat st; return stat(p, &st) == 0; }
void plat_sleep(int ms) { usleep((useconds_t)ms * 1000); }
int plat_list(const char *dir, PlatFile **out) {
    DIR *d = opendir(dir); struct dirent *e; int n = 0, cap = 0; *out = NULL; if (!d) return 0;
    while ((e = readdir(d))) {
        char p[PATHMAX + 300]; struct stat st; if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name); if (stat(p, &st)) continue;
        if (n == cap) { PlatFile *g = realloc(*out, (cap = cap ? cap * 2 : 32) * sizeof *g); if (!g) break; *out = g; }
        PlatFile *f = &(*out)[n++]; snprintf(f->name, sizeof f->name, "%s", e->d_name);
        f->dir = S_ISDIR(st.st_mode); f->size = st.st_size; f->time = st.st_mtime;
    }
    closedir(d); return n;
}
int plat_rename(const char *a, const char *b) { return !plat_exists(b) && rename(a, b) == 0; }
int plat_rmdir(const char *p) { return rmdir(p) == 0; }
long long plat_free_space(const char *p) { struct statvfs s; return statvfs(p, &s) ? -1 : (long long)s.f_bavail * (long long)s.f_frsize; }

/* the lock ends with the program; a file left behind by one that was killed is taken over */
static int k_file = -1;
int plat_lock(const char *p) {
    struct stat a, b; k_file = open(p, O_RDWR | O_CREAT | O_CLOEXEC, 0644); if (k_file < 0) return -1;
    if (flock(k_file, LOCK_EX | LOCK_NB)) { int held = errno == EWOULDBLOCK; close(k_file); k_file = -1; return held ? 0 : -1; }
    if (!fstat(k_file, &a) && !stat(p, &b) && a.st_ino == b.st_ino && a.st_dev == b.st_dev) return 1;
    close(k_file); k_file = -1; return 0;                                       /* the other program has just deleted it: again */
}
void plat_unlock(const char *p) { if (k_file < 0) return; unlink(p); close(k_file); k_file = -1; }

/* ---- downloads, with the system's libcurl ---- */
static atomic_int n_stop; static int (*n_sink)(const void *, int); static void *n_c; static long (*n_info)(void *, int, ...);
static size_t n_write(char *d, size_t a, size_t b, void *u) {
    long code = 0; int n = (int)(a * b); (void)u; n_info(n_c, 0x200002 /* CURLINFO_RESPONSE_CODE */, &code);
    return (code == 200 || code == 206) && n && !n_sink(d, n) ? 0 : (size_t)n;
}
static int n_progress(void *u, long long a, long long b, long long c, long long d) { (void)u; (void)a; (void)b; (void)c; (void)d; return atomic_load(&n_stop); }
void plat_http_cancel(void) { atomic_store(&n_stop, 1); }
static int n_request(const char *url, const char *body, long long from, int *status, int (*sink)(const void *, int)) {
    static void *l; static void *(*init)(void); static int (*set)(void *, int, ...), (*run)(void *); static void (*end)(void *);
    static const char *const names[] = { "libcurl.so.4", "libcurl-gnutls.so.4", "libcurl.so", "/usr/lib/libcurl.4.dylib" }; long code = 0; char range[40]; int ok;
    *status = 0; atomic_store(&n_stop, 0);
    for (int i = 0; !l && i < 4; i++) l = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
    if (!l) return 0;
    init = (void *(*)(void))dlsym(l, "curl_easy_init"); set = (int (*)(void *, int, ...))dlsym(l, "curl_easy_setopt"); run = (int (*)(void *))dlsym(l, "curl_easy_perform");
    end = (void (*)(void *))dlsym(l, "curl_easy_cleanup"); n_info = (long (*)(void *, int, ...))dlsym(l, "curl_easy_getinfo");
    if (!init || !set || !run || !end || !n_info || !(n_c = init())) return 0;
    n_sink = sink;
    set(n_c, 10002 /* URL */, url); set(n_c, 10018 /* USERAGENT */, DL_AGENT); set(n_c, 52 /* FOLLOWLOCATION */, 1L); set(n_c, 68 /* MAXREDIRS */, 10L);
    set(n_c, 181 /* PROTOCOLS */, 2L /* https */); set(n_c, 182 /* REDIR_PROTOCOLS */, 2L); set(n_c, 99 /* NOSIGNAL */, 1L);
    set(n_c, 78 /* CONNECTTIMEOUT */, 15L); set(n_c, 19 /* LOW_SPEED_LIMIT */, 1L); set(n_c, 20 /* LOW_SPEED_TIME */, 30L);
    set(n_c, 20011 /* WRITEFUNCTION */, n_write); set(n_c, 20219 /* XFERINFOFUNCTION */, n_progress); set(n_c, 43 /* NOPROGRESS */, 0L);
    if (body) set(n_c, 10015 /* POSTFIELDS */, body);
    if (from > 0) { snprintf(range, sizeof range, "%lld-", from); set(n_c, 10007 /* RANGE */, range); }
    ok = run(n_c) == 0; n_info(n_c, 0x200002, &code); *status = (int)code; end(n_c); n_c = NULL;
    return ok && (code == 200 || code == 206);
}
int plat_http_get(const char *url, long long from, int *status, int (*sink)(const void *, int)) { return n_request(url, NULL, from, status, sink); }
int plat_http_post(const char *url, const char *body, int *status, int (*sink)(const void *, int)) { return n_request(url, body, 0, status, sink); }
#endif
