/* Release notes from GitHub (Markdown) as lines of plain text. Shared by the launcher's "What's new" page (launcher/src/ui_updates.c) and the
 * game's Updates page (updater.c). They are only ever shown as text: no links, no pictures, no HTML; the Markdown marks are taken out, and
 * so is the table of downloads, because the launcher and the game pick the file themselves.
 * news_clear, then news_version and the text (news_base64 or news_text) for each version, then news_make. */
enum { N_VERSION, N_HEAD, N_SUB, N_PARA, N_BULLET };
typedef struct { unsigned char kind, level; int at; float h; } NewsLine;
#define NEWS_RAW 48000        /* the scripts send 36000 bytes at most */
#define NEWS_LINES 1500
static struct { char raw[NEWS_RAW], text[NEWS_RAW + 8000]; int nraw, ntext, n, versions, focus; NewsLine l[NEWS_LINES]; float scale, grow, total; unsigned pad; int held; long long t; } nw = { .pad = ~0u };

static void news_clear(void) { nw.nraw = nw.ntext = nw.n = nw.versions = 0; nw.scale = 0; }
static void news_raw(const char *s, int n) { for (int i = 0; i < n && nw.nraw < NEWS_RAW - 1; i++) nw.raw[nw.nraw++] = s[i]; }
static void news_version(const char *v) { news_raw("\n\1", 2); news_raw(v, (int)strlen(v)); news_raw("\n", 1); }   /* \1: only this makes one, the two below take it out of the notes */
static void news_cut(void) { news_raw("\n\2\n", 3); }
static __attribute__((unused)) void news_text(const char *s, int n) { for (int i = 0; i < n; i++) { char b = s[i] == 0 || s[i] == 1 || s[i] == 2 ? ' ' : s[i]; news_raw(&b, 1); } }
__attribute__((unused)) static void news_base64(const char *s) {
    unsigned v = 0; int k = 0;
    for (; *s; s++) {
        int c = *s, d = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
        if (d < 0) break;
        v = v << 6 | (unsigned)d; k += 6;
        if (k >= 8) { k -= 8; char b = (char)(v >> k & 255); if (b == 0 || b == 1 || b == 2) b = ' '; news_raw(&b, 1); }
    }
}

/* the next character of UTF-8 text; -1: not valid, one byte passed over */
static int news_cp(const char *s, const char *end, int *used) {   /* used: how many bytes it took */
    const unsigned char *p = (const unsigned char *)s; int n = p[0] < 0x80 ? 1 : (p[0] & 0xE0) == 0xC0 ? 2 : (p[0] & 0xF0) == 0xE0 ? 3 : (p[0] & 0xF8) == 0xF0 ? 4 : 0; *used = 1;
    static const int low[5] = { 0, 0, 0x80, 0x800, 0x10000 };
    if (n == 1) return p[0];
    if (!n || end - s < n) return -1;
    int c = p[0] & (0xFF >> (n + 1)); for (int i = 1; i < n; i++) { if ((p[i] & 0xC0) != 0x80) return -1; c = c << 6 | (p[i] & 63); }
    if (c < low[n] || c > 0x10FFFF || (c >= 0xD800 && c < 0xE000)) return -1;
    *used = n; return c;
}
static int news_word(int c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c & 0x80); }
static void news_put(const char *s, int n) { if (nw.ntext + n < (int)sizeof nw.text - 1) { memcpy(nw.text + nw.ntext, s, n); nw.ntext += n; } }
/* one character, as the launcher's fonts can show it: Latin-1 and a few marks (next_cp in gfx.c) */
static void news_putc(int c) {
    char b[4];
    if (c == '\t' || c == 0xA0 || (c >= 0x2000 && c <= 0x200A) || c == 0x202F) c = ' ';
    else if (c == 0x201C || c == 0x201D || c == 0x201E) c = '"';
    else if (c == 0x2010 || c == 0x2011 || c == 0x2212) c = '-';
    else if (c < 32 || (c >= 0x7F && c < 0xA0) || c == 0xAD || (c >= 0x200B && c <= 0x200F) || (c >= 0x2028 && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F)
             || (c >= 0x2600 && c <= 0x27BF) || (c >= 0x2B00 && c <= 0x2BFF) || (c >= 0xFE00 && c <= 0xFE0F) || c == 0xFEFF || c > 0xFFFF) return;   /* controls, invisible marks, emoji */
    else if (c > 255 && !(c == 0x2013 || c == 0x2014 || c == 0x2018 || c == 0x2019 || c == 0x2026 || c == 0x2022 || c == 0x2192)) c = '?';
    if (c < 0x80) { b[0] = (char)c; news_put(b, 1); }
    else if (c < 0x800) { b[0] = (char)(0xC0 | c >> 6); b[1] = (char)(0x80 | (c & 63)); news_put(b, 2); }
    else { b[0] = (char)(0xE0 | c >> 12); b[1] = (char)(0x80 | (c >> 6 & 63)); b[2] = (char)(0x80 | (c & 63)); news_put(b, 3); }
}
/* the words of a line without its marks: **bold**, `code`, [text](address), <tags>, &amp; */
static void news_words(const char *s, const char *end, int deep) {
    const char *start = s;
    while (s < end) {
        int c = (unsigned char)*s, prev = s > start ? (unsigned char)s[-1] : ' ', next = s + 1 < end ? (unsigned char)s[1] : ' ';
        if (c == '\\' && next > 32 && next < 127 && !news_word(next)) { news_putc(next); s += 2; continue; }
        if (c == '`') { const char *e = memchr(s + 1, '`', (size_t)(end - s - 1)); if (e) { for (s++; s < e;) { int u, k = news_cp(s, e, &u); s += u; if (k >= 0) news_putc(k); } s = e + 1; } else s++; continue; }
        if (c == '*' || c == '_' || c == '~') {                       /* a run of them; not the one in gdl_error.txt or 3 * 4 */
            const char *m = s; while (m < end && *m == c) m++;
            next = m < end ? (unsigned char)*m : ' ';
            if (c == '_' ? news_word(prev) != news_word(next) : m - s > 1 || (c == '*' && (prev == ' ') != (next == ' '))) { s = m; continue; }
            while (s < m) { news_putc(c); s++; }
            continue; }
        if (c == '[' || (c == '!' && next == '[')) {
            const char *a = s + (c == '!') + 1, *m = a, *e = NULL; int open = 1;
            while (m < end && (open += (*m == '[') - (*m == ']'))) m++;
            if (m + 1 < end && m[1] == '(') { for (e = m + 2, open = 1; e < end && (open += (*e == '(') - (*e == ')')); e++) { } if (e == end) e = NULL; }
            if (e) { if (c == '[' && deep < 3) news_words(a, m, deep + 1); s = e + 1; continue; } }
        if (c == '<') { const char *e = memchr(s, '>', (size_t)(end - s));
            if (e && !strncmp(s + 1, "http", 4)) { s++; while (s < e) { int u, k = news_cp(s, e, &u); s += u; if (k >= 0) news_putc(k); } s = e + 1; continue; }
            if (e && (news_word(next) || next == '/' || next == '!')) { s = e + 1; continue; } }
        if (c == '&') { static const struct { const char *n; char c; } en[] = { { "&amp;", '&' }, { "&lt;", '<' }, { "&gt;", '>' }, { "&quot;", '"' }, { "&#39;", '\'' }, { "&nbsp;", ' ' } }; int i;
            for (i = 0; i < 6; i++) if ((size_t)(end - s) >= strlen(en[i].n) && !strncmp(s, en[i].n, strlen(en[i].n))) break;
            if (i < 6) { news_putc(en[i].c); s += strlen(en[i].n); continue; } }
        { int u; c = news_cp(s, end, &u); s += u; } if (c >= 0) news_putc(c);
    }
}
static NewsLine *news_line(int kind, int level) {
    if (nw.n == NEWS_LINES) return NULL;
    NewsLine *l = &nw.l[nw.n++]; l->kind = (unsigned char)kind; l->level = (unsigned char)level; l->at = nw.ntext; l->h = 0; return l;
}
static void news_end(void) {                                          /* ends the newest line: single spaces, no word wider than the page; an empty one goes */
    if (!nw.n) return;
    char *a = nw.text + nw.l[nw.n - 1].at, *e = nw.text + nw.ntext, *o = a; int run = 0;
    static char t[NEWS_RAW]; int n = (int)(e - a); if (n > (int)sizeof t) n = sizeof t; memcpy(t, a, n);
    for (int i = 0; i < n; i++) {
        if (t[i] == ' ') { if (o > a && o[-1] != ' ') *o++ = ' '; run = 0; continue; }
        if ((t[i] & 0xC0) != 0x80 && ++run > 60 && o - a + 2 < (int)sizeof nw.text - nw.l[nw.n - 1].at - (n - i)) { *o++ = ' '; run = 1; }
        *o++ = t[i]; }
    while (o > a && o[-1] == ' ') o--;
    if (o == a) { nw.n--; nw.ntext = nw.l[nw.n].at; return; }
    *o++ = 0; nw.ntext = (int)(o - nw.text);
}
static void news_say(int kind, const char *s) { if (news_line(kind, 0)) { news_put(s, (int)strlen(s)); news_end(); } }
static void news_trim(int level) { while (nw.n && (nw.l[nw.n - 1].kind == N_HEAD || nw.l[nw.n - 1].kind == N_SUB) && nw.l[nw.n - 1].level >= level) nw.ntext = nw.l[--nw.n].at; }   /* headings with nothing under them */
static void news_row(const char *s, const char *e) {                  /* a table's row as a point: "one: two, three" */
    int cell = 0; if (!news_line(N_BULLET, 0)) return;
    if (s < e && *s == '|') s++;
    while (s < e) { const char *m = s; while (m < e && *m != '|') m += *m == '\\' && m + 1 < e ? 2 : 1;
        const char *a = s, *z = m; while (a < z && *a == ' ') a++; while (z > a && z[-1] == ' ') z--;
        if (a < z) { if (cell) news_put(cell == 1 ? ": " : ", ", 2); news_words(a, z, 0); cell++; } s = m + 1; }
    news_end();
}
/* turns what came from GitHub into lines; the newest version comes first */
static void news_make(void) {
    int table = 0, code = 0, note = 0, first = 0; nw.n = nw.ntext = nw.versions = 0; nw.scale = 0; nw.raw[nw.nraw] = 0;
    for (const char *s = nw.raw, *all = nw.raw + nw.nraw, *e; s < all; s = e + 1) {
        e = memchr(s, '\n', (size_t)(all - s)); if (!e) e = all;
        const char *a = s, *z = e; int in = 0;
        while (z > a && (z[-1] == '\r' || z[-1] == ' ' || z[-1] == '\t')) z--;
        while (a < z && (*a == ' ' || *a == '\t')) in += *a++ == '\t' ? 4 : 1;
        if (a < z && (*a == 1 || *a == 2)) {
            int v = *a == 1; news_trim(0); if (nw.versions && nw.n == first && v) news_say(N_PARA, "This version has no release notes.");
            if (v) { news_line(N_VERSION, 0); news_words(a + 1, z, 0); news_end(); nw.versions++; first = nw.n; table = code = note = 0; }
            else news_say(N_PARA, "(The rest was left out here. The whole text is on the project's GitHub page.)");
            continue; }
        if (note) { for (; a + 2 < z && strncmp(a, "-->", 3); a++) { } if (a + 2 >= z) continue; a += 3; note = 0; }
        if (z - a >= 4 && !strncmp(a, "<!--", 4)) { const char *k = a + 4; while (k + 2 < z && strncmp(k, "-->", 3)) k++; if (k + 2 >= z) { note = 1; continue; } a = k + 3; }
        while (a < z && *a == ' ') a++;
        if (z - a >= 3 && (!strncmp(a, "```", 3) || !strncmp(a, "~~~", 3))) { code = !code; continue; }
        if (a == z) { table = 0; continue; }
        if (code) { if (news_line(N_PARA, 0)) { for (const char *p = a; p < z;) { int u, c = news_cp(p, z, &u); p += u; if (c >= 0) news_putc(c); } news_end(); } continue; }
        if (*a == '|') {                                              /* 1: the table of downloads, 2: another one */
            const char *c = a + 1; while (c < z && (*c == ' ' || *c == '*')) c++;
            if (!table) table = z - c >= 4 && (!strncmp(c, "File", 4) || !strncmp(c, "file", 4)) && !news_word((unsigned char)c[4]) ? 1 : 2;
            for (c = a; c < z && strchr("|-: ", *c); c++) { }
            if (table == 2 && c < z) news_row(a, z);
            continue; }
        table = 0;
        const char *k = a; int h = 0; while (k < z && *k == '#') k++, h++;
        if (h && h < 7 && (k == z || *k == ' ')) {
            while (z > k && z[-1] == '#') z--;
            news_trim(h); if (news_line(h < 3 ? N_HEAD : N_SUB, h)) { news_words(k, z, 0); news_end(); }
            continue; }
        for (k = a, h = 0; k < z && (*k == *a || *k == ' '); k++) h += *k == *a;
        if (k == z && h >= 3 && strchr("-*_=", *a)) continue;         /* a line across */
        while (a < z && *a == '>') { a++; while (a < z && *a == ' ') a++; }                         /* a quote */
        int dot = z - a > 1 && strchr("-*+", *a) && a[1] == ' ';
        if (news_line(dot ? N_BULLET : N_PARA, in > 5 ? 2 : in > 1 ? 1 : 0)) { news_words(dot ? a + 2 : a, z, 0); news_end(); }
    }
    news_trim(0); if (nw.versions && nw.n == first) news_say(N_PARA, "This version has no release notes.");
}
