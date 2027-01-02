/* The optional downloads (hdpack.h). The HQ interface art: the game reads every pack (.pak, "GDHD") in the folder and its subfolders, the first copy
 * of a picture counting (port/host/hdart.c), so this looks in the same places in the same order.
 *
 * Check: each file of the download is compared with its SHA-256. A checksum is remembered with the file's size and date in
 * gldata\hdart-check.txt, so an unchanged file is read only once. Other or changed packs are never refused: a player may
 * use art of their own.
 * Download: everything happens in "<folder>\.download" (the game skips names with a dot in front). The zip must match its
 * SHA-256 before it is opened, every file in it again after unpacking, and only then are the files renamed into place; a
 * rename that fails takes the others back. Names inside the zip only pick a line of the table below, they are never used
 * as paths. A player's changed file is kept beside the new one as "<name>.old".
 * It comes from MEGA (mega.h), which is faster. When nothing comes from there, or the wrong file, the Internet Archive takes over, in the middle
 * of the zip too. When that doesn't have it, or has another one by that name, "HQ Assets.zip" with the same art is taken from there instead.
 * The scenes are "Scenes/arcade.pak" and "Scenes/home.pak". The game takes the first good one of each from the art's folder, the game folder's
 * "HQ Assets" and "HD Assets", and beside the program (pak_open in port/host/arcade_gl.c), so this looks there too.
 * It may run while the game does. Files the game doesn't have yet go in at once: it made its list of the art when it started. A file that
 * is to be replaced may be open in the game, or be read again by its old list, so that waits until the game is closed (HD_WAITING).
 * The game has the same downloads in its menus and runs this file too (HD_IN_GAME, port/host/download.c). "lock" in ".download" keeps the two
 * apart: whoever comes second shows how far the other one is, and goes on from there when that one was closed.
 * What is there of the zip stays when the launcher closes or the connection breaks off, and the next download goes on
 * from it; Cancel, a full drive and a wrong checksum take it away. */
#include "app.h"
#include "hdpack.h"
#include "mega.h"
#include "../third_party/stb_image.h"
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* a new version of the art: change these and the table together. The download is tried in this order; both zips hold
 * the same files. The first is the one launchers up to 1.0.1 need too; its part keeps the name they gave it, so theirs goes on.
 * MEGA has copies of the first and of the scenes, byte for byte the same as the Archive's */
#ifndef HD_URL
#define HD_URL "https://archive.org/download/gauntlet-dl-native-hd-assets-v-1.0/HQ%20Assets.zip"
#define HD_URL_OLD "https://archive.org/download/gauntlet-dl-native-hd-assets-v-1.0/GauntletDL-Native-HD-Assets-v1.0.zip"
#endif
#ifndef HD_MEGA
#define HD_MEGA "UdoVCb6C#cDWbaMi0g0yAe8cH_tsWDJFByBq54V0YUqBV3VA3HEg"
#define SCENES_MEGA "BYRjBKJY#2HIDd9ClBq2juhtY4qS6aXLQidYjmyBm4y3zyeZorB4"
#endif
#ifndef SCENES_URL
#define SCENES_URL "https://archive.org/download/gauntlet-dl-arcade-add-on-3/GauntletDL-Scenes-v1.0.zip"
#endif
typedef struct { const char *mega, *url, *dir, *part; long long size; const char *sha; } Zip;   /* mega: NULL when it isn't there; dir: the folder in that zip, whatever the folder here is called */
static const Zip zips[] = {
    { HD_MEGA, HD_URL_OLD, "HD Assets", "pack.zip", 82598134, "5e5dccfcefe0d3f8669aeb507b2f070c6246b296065b41334884477281794cd9" },
    { NULL, HD_URL, "HQ Assets", "hq.zip", 82627145, "56490e850841172e478bd51643d69bbf8f89fa6c0e0ccf345b62c372fc9de62b" },
};
#define NZIPS (int)(sizeof zips / sizeof zips[0])
static const Zip scene_zips[] = {
    { SCENES_MEGA, SCENES_URL, "HQ Assets", "scenes.zip", 114034738, "d7deada5ab98cc8a981112dd0aa9bdbae8ace430970de25528815e0b2b74126d" },
};
static const Zip *zp = zips;              /* the one being downloaded */
typedef struct { const char *dir, *name; long long size; const char *sha; } Item;
static const Item items[] = {
    { "Hero Select", "ui_hd_hero_select.pak", 3152214, "cd2d83172b75dde3eb94bc95343ce3ef534eb9b717011998c9b77b3f34fbd038" },
    { "Interface", "ui_hd_interface.pak", 10874734, "238750276404fa96802a48d24069cc6d483f410f3b2b8bb134dfcf59dc2fe908" },
    { "Maps and Loading Pictures", "ui_hd_maps_castle_desert_mountain.pak", 23202884, "165ef9137bba3d4416008cf74012bb3ae074db79690d7f7e6e547767058c45da" },
    { "Maps and Loading Pictures", "ui_hd_maps_dream_ice.pak", 15984493, "2afcd8f068f268c4ff690328228e547043658516e0f3ff52dc7df28a6f81e058" },
    { "Maps and Loading Pictures", "ui_hd_maps_forest_temple_underworld.pak", 12464999, "37829e2764bd779fc16e1fd74d466f920d82492382674aa2e1e20e4903affbde" },
    { "Maps and Loading Pictures", "ui_hd_maps_province_battlefields.pak", 12598416, "8ebe6b04b8e3d7051e26b1aa0459ed6475e602d0063ebfabe5fd753812730b83" },
    { "Maps and Loading Pictures", "ui_hd_maps_sky.pak", 7053696, "a1214e20c03cd1c3d7c81ad9e39c35f24328a0d78b2aee1ae59a31373e6848c4" },
};
#define NITEMS (int)(sizeof items / sizeof items[0])                            /* the most files a set has */
static const Item scene_items[] = {      /* a new one needs a new zip */
    { "Scenes", "arcade.pak", 88373573, "16b1bbe5898fd8d75068d73dbcac50953a04fddfb00fdd8891c5deb0484ddfe8" },
    { "Scenes", "home.pak", 26772595, "ccaa89ffa7a480929f8be6a94d935e018feb6c8d6aa5f179e530522752dda984" },
};
#define NSCENES (int)(sizeof scene_items / sizeof scene_items[0])
static const char *const scene_tags[] = { "GDLARC3", "GDLHOM2" };               /* how the packs this game takes begin: s_paks in port/host/arcade_gl.c */
typedef struct { const Item *it; int n; const Zip *zip; int nz; } Set;
static const Set sets[HD_SETS] = { { items, NITEMS, zips, NZIPS }, { scene_items, NSCENES, scene_zips, 1 } };
static const Set *st = sets;              /* the one being downloaded */
#define P2 (PATHMAX + 320)
#ifdef _WIN32
#define SEP "\\"
#else
#define SEP "/"
#endif

/* ---- SHA-256 ---- */
typedef struct { uint32_t h[8]; uint64_t n; unsigned char b[64]; } Sha;
static const uint32_t K256[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
static void sha_init(Sha *s) {
    static const uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    memcpy(s->h, h, sizeof h); s->n = 0;
}
#define ROR(x, n) ((x) >> (n) | (x) << (32 - (n)))
static void sha_block(Sha *s, const unsigned char *p) {
    uint32_t w[64], v[8]; int i;
    for (i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (; i < 64; i++) w[i] = w[i - 16] + w[i - 7] + (ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ w[i - 15] >> 3) + (ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ w[i - 2] >> 10);
    memcpy(v, s->h, sizeof v);
    for (i = 0; i < 64; i++) {
        uint32_t a = v[7] + (ROR(v[4], 6) ^ ROR(v[4], 11) ^ ROR(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K256[i] + w[i];
        uint32_t b = (ROR(v[0], 2) ^ ROR(v[0], 13) ^ ROR(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 7 * sizeof v[0]); v[4] += a; v[0] = a + b;
    }
    for (i = 0; i < 8; i++) s->h[i] += v[i];
}
static void sha_add(Sha *s, const void *d, size_t n) {
    const unsigned char *p = d; size_t at = s->n & 63; s->n += n;
    if (at) { size_t k = 64 - at < n ? 64 - at : n; memcpy(s->b + at, p, k); p += k; n -= k; if (at + k < 64) return; sha_block(s, s->b); }
    for (; n >= 64; p += 64, n -= 64) sha_block(s, p);
    memcpy(s->b, p, n);
}
static void sha_hex(Sha *s, char out[65]) {
    uint64_t bits = s->n * 8; unsigned char pad[72] = { 0x80 }; int n = 64 - (int)((s->n + 8) & 63);
    for (int i = 0; i < 8; i++) pad[n + i] = (unsigned char)(bits >> (56 - 8 * i));
    sha_add(s, pad, n + 8);
    for (int i = 0; i < 8; i++) snprintf(out + i * 8, 9, "%08x", (unsigned)s->h[i]);
}

/* ---- the worker: one thread at a time. Its own fields until `running` is 0 again, then hd_poll takes them over ---- */
static struct {
    atomic_int running, cancel, phase, at; atomic_llong done, total;
    int started, download, again, set;
    char folder[PATHMAX], install[PATHMAX];
    HdInfo info[HD_SETS]; char note[400]; int bad, why;
} w;
static struct { int on, again; char folder[PATHMAX], install[PATHMAX]; } next;   /* the check to make after the running one */
static HdInfo g_info[HD_SETS]; static char g_note[400]; static int g_bad, g_noted, g_why; static char g_cache[PATHMAX + 32];

static int same(const char *a, const char *b) {                                 /* names, whatever their case (ASCII) */
    for (; *a && *b; a++, b++) { int x = *a, y = *b; if (x >= 'A' && x <= 'Z') x += 32; if (y >= 'A' && y <= 'Z') y += 32; if (x != y) return 0; }
    return *a == *b;
}
static int item_of(const char *name) { for (int i = 0; i < NITEMS; i++) if (same(items[i].name, name)) return i; return -1; }

typedef struct { char path[NITEMS][P2]; long long size[NITEMS], time[NITEMS]; int extra; } Found;
static int is_pack(const char *path) { char h[4] = { 0 }; FILE *f = fopen(path, "rb"); if (!f) return 0; int ok = fread(h, 1, 4, f) == 4 && !memcmp(h, "GDHD", 4); fclose(f); return ok; }
/* depth levels of subfolders, in the game's order; only: a name's beginning, or NULL; stop: gives up once it is set */
static void scan(const char *dir, int depth, const char *only, Found *f, atomic_int *stop) {
    PlatFile *e = NULL; int n = plat_list(dir, &e);
    for (int sub = 0; sub <= (depth > 0); sub++) for (int i = 0; i < n && !*stop; i++) {
        char p[P2]; size_t L = strlen(e[i].name);
        if (e[i].dir != sub || e[i].name[0] == '.' || (size_t)snprintf(p, sizeof p, "%s" SEP "%s", dir, e[i].name) >= sizeof p) continue;
        if (sub) { scan(p, depth - 1, only, f, stop); continue; }
        if (L < 5 || !same(e[i].name + L - 4, ".pak") || (only && strncmp(e[i].name, only, strlen(only)))) continue;
        int k = item_of(e[i].name);
        if (k < 0) f->extra += is_pack(p);
        else if (!f->path[k][0]) { snprintf(f->path[k], P2, "%s", p); f->size[k] = e[i].size; f->time[k] = e[i].time; }
    }
    free(e);
}
/* the scenes' files in this folder; r gets 1 for each that is there, 2 for one this game takes, and keeps what is better already */
static void scan_scenes(const char *dir, Found *f, int r[NSCENES], int *where, int here) {
    PlatFile *e = NULL; int n = plat_list(dir, &e); char p[P2];
    for (int i = 0; i < n; i++) for (int k = 0; k < NSCENES; k++) {
        if (e[i].dir || !same(e[i].name, scene_items[k].name) || (size_t)snprintf(p, sizeof p, "%s" SEP "%s", dir, e[i].name) >= sizeof p) continue;
        char h[8] = { 0 }; FILE *z = fopen(p, "rb"); int is = 1; if (z) { if (fread(h, 1, 7, z) == 7 && !memcmp(h, scene_tags[k], 7)) is = 2; fclose(z); }
        if (is > r[k]) { r[k] = is; snprintf(f->path[k], P2, "%s", p); f->size[k] = e[i].size; f->time[k] = e[i].time; if (here > *where) *where = here; } }
    free(e);
}
static int found_any(const Found *f) { if (f->extra) return 1; for (int i = 0; i < NITEMS; i++) if (f->path[i][0]) return 1; return 0; }
static int has_packs(const char *dir) {                                         /* where the game looks: in it and three folders down */
    atomic_int never = 0; Found *f = calloc(1, sizeof *f); if (!f) return 0;
    scan(dir, 3, NULL, f, &never); int any = found_any(f); free(f); return any;
}
/* the art's folder in this one: the old name where just that is there, or where the art is in it and the new one has none (the
 * setup makes "HQ Assets" for the pictures of the scenes, "Scenes" in it, which are not counted here: they are no "GDHD" packs) */
static void named(const char *in, char *out, int cap) {
    char o[P2]; snprintf(o, sizeof o, "%s" SEP HD_OLD, in); snprintf(out, cap, "%s" SEP HD_DIR, in);
    if (plat_exists(o) && (!plat_exists(out) || (!has_packs(out) && has_packs(o)))) snprintf(out, cap, "%s", o);
}

static int sha_file(const char *path, char out[65]) {
    static unsigned char b[1 << 18]; Sha s; size_t n; FILE *f = fopen(path, "rb"); if (!f) return 0;
    sha_init(&s); while (!w.cancel && (n = fread(b, 1, sizeof b, f)) > 0) { sha_add(&s, b, n); w.done += (long long)n; }
    int ok = !ferror(f) && !w.cancel; fclose(f); sha_hex(&s, out); return ok;
}
/* the remembered checksums: "<size> <date> <sha> <path>" lines */
typedef struct { long long size, time; char sha[65], path[P2]; } Known;
static int cache_read(Known *k, int max) {
    char l[P2 + 160]; int n = 0, at; FILE *f = fopen(g_cache, "rb"); if (!f) return 0;
    while (n < max && fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; at = 0;
        if (sscanf(l, "%lld %lld %64s %n", &k[n].size, &k[n].time, k[n].sha, &at) == 3 && at && l[at]) snprintf(k[n++].path, P2, "%s", l + at); }
    fclose(f); return n;
}
#define NKNOWN (NITEMS + NSCENES)
static Known old[NKNOWN], now[NKNOWN]; static int nold, nnow, fresh;            /* of one check, both sets */
static void judge(int set, const Found *f, HdInfo *r) {
    const Item *it = sets[set].it; int N = sets[set].n; const char *sha[NITEMS] = { 0 };
    long long total = 0; r->extra = f->extra; w.at = set;
    for (int i = 0; i < N; i++) if (f->path[i][0] && f->size[i] == it[i].size) {        /* another size: changed, no need to read it */
        for (int k = 0; k < nold; k++) if (old[k].size == f->size[i] && old[k].time == f->time[i] && !strcmp(old[k].path, f->path[i])) sha[i] = old[k].sha;
        if (!sha[i]) total += f->size[i]; }
    w.done = 0; w.total = total;
    for (int i = 0; i < N && !w.cancel; i++) {
        if (!f->path[i][0]) { r->missing++; r->lack |= 1u << i; continue; }
        if (f->size[i] != it[i].size) { r->changed++; continue; }
        Known *k = &now[nnow]; k->size = f->size[i]; k->time = f->time[i]; snprintf(k->path, P2, "%s", f->path[i]);
        if (sha[i]) snprintf(k->sha, 65, "%s", sha[i]);
        else if (!sha_file(f->path[i], k->sha)) { r->changed++; continue; }                     /* can't be read: the game can't either */
        else fresh = 1;
        nnow++; if (!strcmp(k->sha, it[i].sha)) r->ok++; else r->changed++;
    }
    r->state = r->changed ? HD_CHANGED : r->ok == N ? HD_VALID : r->ok ? HD_PARTIAL : r->extra ? HD_OWN : HD_NONE;
}
static void remember(void) {
    if (fresh && !w.cancel) { FILE *o = fopen(g_cache, "wb"); if (o) { for (int i = 0; i < nnow; i++) fprintf(o, "%lld %lld %s %s\n", now[i].size, now[i].time, now[i].sha, now[i].path); fclose(o); } }
}
static long long part_size(const Set *s, const char *tmp, int i) {                            /* what is there of a zip, or 0 */
    char p[P2]; long long n = 0; snprintf(p, sizeof p, "%s" SEP "%s", tmp, s->zip[i].part); FILE *z = fopen(p, "rb");
    if (z) { if (!fseek(z, 0, SEEK_END)) n = ftell(z); fclose(z); }
    return n;
}
static int first_zip(const Set *s, const char *tmp) { for (int i = 0; i < s->nz; i++) if (part_size(s, tmp, i) > 0) return i; return 0; }   /* one that was begun goes on */
static void check(int again) {
    static Found f, a; HdInfo r = { HD_NONE }, ra = { HD_NONE }; char d[P2]; memset(&f, 0, sizeof f); memset(&a, 0, sizeof a);
    nold = again ? 0 : cache_read(old, NKNOWN); nnow = fresh = 0;
    w.phase = HD_CHECKING; w.done = w.total = 0;
    r.gone = !plat_exists(w.folder); if (!r.gone) scan(w.folder, 3, NULL, &f, &w.cancel);
    for (int i = 0; i < 2 && !found_any(&f); i++) {
        snprintf(d, sizeof d, "%s" SEP "%s", w.install, i ? HD_OLD : HD_DIR);
        if (strcmp(d, w.folder)) { scan(d, 3, NULL, &f, &w.cancel); if (found_any(&f)) r.where = HD_DEFAULT; } }
    if (!found_any(&f)) { scan(w.install, 0, "ui_hd", &f, &w.cancel); if (found_any(&f)) r.where = HD_LOOSE; }
    judge(HD_ART, &f, &r);
    ra.gone = r.gone;
    int got[NSCENES] = { 0 };                                                   /* of each file the first good one, else the first */
    for (int i = 0; i < 4; i++) {
        if (i == 3) snprintf(d, sizeof d, "%s", w.install); else if (i) snprintf(d, sizeof d, "%s" SEP "%s" SEP "Scenes", w.install, i == 1 ? HD_DIR : HD_OLD); else snprintf(d, sizeof d, "%s" SEP "Scenes", w.folder);
        scan_scenes(d, &a, got, &ra.where, i == 3 ? HD_LOOSE : i ? HD_DEFAULT : HD_THERE); }
    judge(HD_SCENES, &a, &ra); remember();
    snprintf(d, sizeof d, "%s" SEP ".download", w.folder); r.part = part_size(&sets[HD_ART], d, first_zip(&sets[HD_ART], d)); ra.part = part_size(&sets[HD_SCENES], d, 0);
    w.info[HD_ART] = r; w.info[HD_SCENES] = ra;
}

/* ---- download ---- */
static struct { FILE *f; Sha sha; long long got; int status, wrote, came, old, keep; } dl;  /* came: something arrived this time; old: a part from an earlier time is in it; keep: the zip stays for the next time */
static atomic_int closing;                                                      /* cancelled because the launcher closes */
static int dl_sink(const void *d, int n) {
    if (w.cancel) return 0;
#ifdef HD_IN_GAME
    hd_pace(n);
#endif
    if (dl.status != 206 && dl.got && !dl.wrote) {                              /* the server starts over instead of going on */
        if (fseek(dl.f, 0, SEEK_SET)) return 0;
        dl.got = 0; dl.old = 0; sha_init(&dl.sha); }
    dl.wrote = dl.came = 1;
    if (dl.got + n > zp->size) { dl.got = zp->size + 1; return 0; }              /* not the file we want: stop */
    if (fwrite(d, 1, n, dl.f) != (size_t)n) { dl.wrote = -1; return 0; }
    sha_add(&dl.sha, d, n); dl.got += n; w.done = dl.got; return 1;
}
static int fail(int why, const char *text) { if (!w.note[0]) { snprintf(w.note, sizeof w.note, "%s", text); w.why = why; } w.bad = 1; return 0; }
#define NOTHING " Nothing was installed."
#define GOES_ON " Nothing was installed yet. The next download goes on from here."
static int mega_off;                                                            /* a file didn't match: this download takes no more from MEGA */
static int fetch_one(const char *zip) {
    int from_mega = zp->mega && !mega_off;
    static unsigned char b[1 << 16]; size_t n;
    memset(&dl, 0, sizeof dl); sha_init(&dl.sha); w.done = 0; w.total = zp->size;
    if ((dl.f = fopen(zip, "r+b"))) {                                           /* the part that is there already counts for the checksum too */
        while (!w.cancel && dl.got <= zp->size && (n = fread(b, 1, sizeof b, dl.f)) > 0) { sha_add(&dl.sha, b, n); dl.got += (long long)n; }
        if (w.cancel) { fclose(dl.f); dl.keep = closing; return 0; }
        if (ferror(dl.f) || dl.got > zp->size || fseek(dl.f, 0, SEEK_END)) { fclose(dl.f); dl.f = NULL; }
        else { dl.old = dl.got > 0; w.done = dl.got; } }
    if (!dl.f) { dl.got = 0; w.done = 0; sha_init(&dl.sha); dl.f = fopen(zip, "wb"); }
    if (!dl.f) return fail(HD_E_FOLDER, "This folder can't be written to. Choose another one.");
    for (int tries = 0; dl.got < zp->size && !w.cancel; ) {                      /* a connection that breaks off is taken up where it was */
        long long had = dl.got; dl.status = dl.wrote = 0;
        if (from_mega) mega_get(zp->mega, dl.got, &dl.status, dl_sink); else plat_http_get(zp->url, dl.got, &dl.status, dl_sink);
        if (w.cancel || dl.wrote < 0 || dl.got > zp->size) break;
        if (dl.got > had) tries = 0;
        if (dl.got >= zp->size) break;
        if (from_mega && dl.got <= had) { from_mega = 0; dl.old |= dl.got > 0; continue; }             /* nothing came (MEGA is away, or its limit is reached): the Archive goes on from here */
        if (++tries >= 3 || (dl.status >= 400 && dl.status < 500)) break;
        for (int i = 0; i < tries * 20 && !w.cancel; i++) plat_sleep(100);
    }
    int full = dl.wrote < 0; if (fclose(dl.f)) full = 1;
    if (w.cancel) { dl.keep = closing && !full; return 0; }
    char sha[65]; sha_hex(&dl.sha, sha);
    if (full) return fail(HD_E_FULL, "The download couldn't be saved: the drive may be full." NOTHING);
    if (dl.got < zp->size) {
        char t[300]; const char *so = dl.got ? GOES_ON : NOTHING; dl.keep = dl.got > 0;
        if (dl.status >= 400) snprintf(t, sizeof t, "The Internet Archive answered with error %d. It may be busy: try again later.%s", dl.status, so);
        else snprintf(t, sizeof t, "%s%s", dl.came ? "The connection broke off and didn't come back. Try again later."
                                                   : "MEGA and the Internet Archive can't be reached. They may be down, or this PC is offline. Try again later.", so);
        return fail(dl.status >= 400 ? HD_E_SERVER : dl.came ? HD_E_BROKE_OFF : HD_E_OFFLINE, t); }
    if ((dl.got > zp->size || strcmp(sha, zp->sha)) && (dl.old || from_mega)) {  /* the older part may be the bad one, or MEGA's file: once more, from the start */
        mega_off = 1; remove(zip); return fetch_one(zip); }
    if (dl.got > zp->size || strcmp(sha, zp->sha)) return fail(HD_E_WRONG, "The download isn't the expected file (its checksum is different)." NOTHING);
    dl.keep = 1; return 1;                                                      /* a good zip stays until it is installed */
}
/* zp: the zip that came. Another one is tried only when this one isn't there or isn't the right file, not for a bad connection */
static int fetch(const char *tmp, char *zip, int cap) {
    int first = first_zip(st, tmp); mega_off = 0;
    for (int k = 0; ; k++) {
        zp = &st->zip[(first + k) % st->nz]; snprintf(zip, cap, "%s" SEP "%s", tmp, zp->part);
        if (fetch_one(zip)) return 1;
        int gone = dl.status >= 400 && (dl.status < 500 || !dl.got), other = dl.wrote >= 0 && dl.got >= zp->size;
        if (w.cancel || k + 1 >= st->nz || !dl.f || !(gone || other)) return 0;
        remove(zip); w.note[0] = 0; w.bad = w.why = 0;
    }
}
static unsigned le(const unsigned char *p, int n) { unsigned v = 0; while (n--) v = v << 8 | p[n]; return v; }
static void part_name(char *out, const char *tmp, int i) { snprintf(out, P2, "%s" SEP "%d.new", tmp, i); }
/* one file of the zip (method 0 stored or 8 deflate) into tmp\<i>.new */
static int unpack_one(FILE *z, unsigned at, int method, unsigned csize, unsigned size, const char *out, char sha[65]) {
    unsigned char h[30]; int ok = 0; char *c = malloc(csize + 1), *d = malloc(size + 1);
    if (c && d && !fseek(z, (long)at, SEEK_SET) && fread(h, 1, 30, z) == 30 && !memcmp(h, "PK\3\4", 4) && !fseek(z, (long)(le(h + 26, 2) + le(h + 28, 2)), SEEK_CUR) && fread(c, 1, csize, z) == csize) {
        if (method == 0 && csize == size) { memcpy(d, c, size); ok = 1; }
        else if (method == 8) ok = stbi_zlib_decode_noheader_buffer(d, (int)size, c, (int)csize) == (int)size; }
    if (ok) { Sha s; sha_init(&s); sha_add(&s, d, size); sha_hex(&s, sha);
        FILE *f = fopen(out, "wb"); ok = f && fwrite(d, 1, size, f) == size; if (f && fclose(f)) ok = 0; }
    free(c); free(d); return ok;
}
static int unpack(const char *zip, const char *tmp) {                           /* the set's files 0.., and NITEMS: the art's README.txt */
    static unsigned char dir[65536]; unsigned char e[22]; char want[P2], name[256], p[P2], sha[65]; int have[NITEMS + 1] = { 0 };
    FILE *z = fopen(zip, "rb"); int ok = z && !fseek(z, -22, SEEK_END) && fread(e, 1, 22, z) == 22 && !memcmp(e, "PK\5\6", 4);
    unsigned n = 0, size = 0, at = 0;
    if (ok) { n = le(e + 10, 2); size = le(e + 12, 4); ok = size <= sizeof dir && !fseek(z, (long)le(e + 16, 4), SEEK_SET) && fread(dir, 1, size, z) == size; }
    w.done = 0; w.total = n;
    for (unsigned k = 0; ok && k < n && !w.cancel; k++) {
        const unsigned char *c = dir + at; if (at + 46 > size || memcmp(c, "PK\1\2", 4)) { ok = 0; break; }
        unsigned L = le(c + 28, 2); if (at + 46 + L > size) { ok = 0; break; }
        snprintf(name, sizeof name, "%.*s", (int)L, (const char *)c + 46); at += 46 + L + le(c + 30, 2) + le(c + 32, 2);
        for (int i = 0; i <= NITEMS; i++) {
            if (i >= st->n && (i < NITEMS || st != sets)) continue;
            if (i < NITEMS) snprintf(want, sizeof want, "%s/%s/%s", zp->dir, st->it[i].dir, st->it[i].name); else snprintf(want, sizeof want, "%s/README.txt", zp->dir);
            if (strcmp(name, want) || le(c + 24, 4) > 128u << 20 || le(c + 20, 4) > 128u << 20) continue;
            part_name(p, tmp, i);
            ok = unpack_one(z, le(c + 42, 4), (int)le(c + 10, 2), le(c + 20, 4), le(c + 24, 4), p, sha) && (i == NITEMS || !strcmp(sha, st->it[i].sha));
            have[i] = ok; break; }
        w.done++;
    }
    if (z) fclose(z);
    if (w.cancel) return 0;
    for (int i = 0; i < st->n; i++) if (!have[i]) ok = 0;
    return ok ? 1 : fail(HD_E_FULL, "The download couldn't be unpacked: the drive may be full." NOTHING);
}
#ifdef HD_IN_GAME
static int game_open(void) { return 0; }                                        /* it is this program: it has none of the files open that hd_leave doesn't name */
#else
static int game_open(void) { char p[P2]; snprintf(p, sizeof p, "%s" SEP GAME_EXE, w.install); return plat_in_use(p); }
#endif
static unsigned leave;                                                          /* files of the set that stay as they are, bit 0 the first */
void hd_leave(unsigned files) { leave = files; }
/* where the set's files are now, in the folder of the download */
static void present(Found *f) {
    memset(f, 0, sizeof *f);
    if (st == sets) { scan(w.folder, 3, NULL, f, &w.cancel); return; }
    char p[P2]; int got[NSCENES] = { 0 }, at = 0; snprintf(p, sizeof p, "%s" SEP "%s", w.folder, st->it[0].dir); scan_scenes(p, f, got, &at, 0);
}
static int replaces(const Found *f) {                                           /* a file that is there is another one than the download's */
    char sha[65]; for (int i = 0; i < st->n && !w.cancel; i++) if (!(leave >> i & 1) && f->path[i][0] && !(f->size[i] == st->it[i].size && sha_file(f->path[i], sha) && !strcmp(sha, st->it[i].sha))) return 1;
    return 0;
}
static int put_in_place(const char *tmp, int *kept) {
    static Found f; static char to[NITEMS][P2], old[NITEMS][P2]; char p[P2], sha[65]; int state[NITEMS] = { 0 }, ok = 1, i;   /* 1: the old one is aside, 2: the new one is in */
    memset(old, 0, sizeof old); w.done = w.total = 0; present(&f);
    if (game_open() && replaces(&f)) {
        if (!w.cancel) w.phase = HD_WAITING;
        for (int t = 0; !w.cancel && (t % 10 || game_open()); t++) plat_sleep(100);
        if (!w.cancel) { w.phase = HD_VERIFYING; present(&f); } }
    if (w.cancel) return 0;
    for (i = 0; i < st->n && ok; i++) {                                        /* a file of the same name is replaced where the game finds it */
        if (leave >> i & 1) continue;
        if (f.path[i][0]) {
            snprintf(to[i], P2, "%s", f.path[i]);
            if (f.size[i] == st->it[i].size && sha_file(to[i], sha) && !strcmp(sha, st->it[i].sha)) continue;
            if (w.cancel) { ok = 0; break; }
            for (int k = 1; k < 100; k++) { snprintf(old[i], P2, k == 1 ? "%.*s.old" : "%.*s.old%d", P2 - 12, to[i], k); if (!plat_exists(old[i])) break; }
            if (!plat_rename(to[i], old[i])) { ok = 0; break; }
            state[i] = 1;
        } else { snprintf(p, sizeof p, "%s" SEP "%s", w.folder, st->it[i].dir); plat_mkdir(p); snprintf(to[i], P2, "%.*s" SEP "%s", P2 - 80, p, st->it[i].name); }
        part_name(p, tmp, i); if (!plat_rename(p, to[i])) { ok = 0; break; }
        state[i] |= 2;
    }
    for (i = 0; i < st->n; i++) {
        if (!ok) { if (state[i] & 2) remove(to[i]); if (state[i] & 1) plat_rename(old[i], to[i]); }
        else if (state[i] & 1) ++*kept; }
    if (!ok) { for (i = 0; i < st->n; i++) { snprintf(p, sizeof p, "%s" SEP "%s", w.folder, st->it[i].dir); plat_rmdir(p); }   /* (empty ones only) */
        return fail(HD_E_FILES, "The files in the folder can't be replaced. Close the game and try again." NOTHING); }
    char readme[P2]; snprintf(readme, sizeof readme, "%s" SEP "README.txt", w.folder); part_name(p, tmp, NITEMS);
    if (st == sets && !plat_exists(readme)) plat_rename(p, readme);
    return 1;
}
/* makes the folder and those above it; made: how many were new */
static int make_dirs(const char *dir, int *made) {
    char up[PATHMAX]; if (plat_exists(dir)) return 1;
    snprintf(up, sizeof up, "%s", dir); char *a = strrchr(up, '/'), *b = strrchr(up, '\\'); if (b > a) a = b;
    if (a && a > up && a[-1] != ':') { *a = 0; if (!make_dirs(up, made)) return 0; }
    if (!plat_mkdir(dir)) return 0;
    ++*made; return 1;
}
static void clean(const char *tmp, int keep) {                                  /* keep: the zip stays, and with it the folder */
    char p[P2]; for (int i = 0; i < st->nz && !keep; i++) { snprintf(p, sizeof p, "%s" SEP "%s", tmp, st->zip[i].part); remove(p); }
    for (int i = 0; i <= NITEMS; i++) { part_name(p, tmp, i); remove(p); }
    plat_rmdir(tmp);
}
/* everything of the set that is wanted is in the folder of the download, whole */
static int complete(void) {
    static Found f; char sha[65]; present(&f);
    for (int i = 0; i < st->n; i++) if (!(leave >> i & 1) && !(f.path[i][0] && f.size[i] == st->it[i].size && sha_file(f.path[i], sha) && !strcmp(sha, st->it[i].sha))) return 0;
    return 1;
}
/* makes ".download" and takes its lock; while the launcher or the game has it, shows how far that one is. 1: it is ours (*did: the other one has
 * installed the set meanwhile), 0: cancelled, -1: the folder can't be written to, -2: the other one stopped its download of this set */
static int take(const char *tmp, const char *lock, int *made, int *did) {
    int waited = 0, seen = 0, full = 0, bad = 0;
    for (; !w.cancel; plat_sleep(200)) {
        int r = make_dirs(w.folder, made) && plat_mkdir(tmp) ? plat_lock(lock) : -1;   /* (the other one takes the folders it made away again) */
        if (r > 0) {
            if (!waited) return 1;
            w.done = 0; w.phase = HD_VERIFYING; *did = complete();
            if (!*did && !w.cancel && seen && !part_size(st, tmp, first_zip(st, tmp))) return -2;
            if (*did) w.done = w.total; else { w.done = 0; w.phase = HD_DOWNLOADING; }
            return 1; }
        if (r < 0) { if (++bad > 10) return -1; continue; }
        int k = first_zip(st, tmp); long long n = part_size(st, tmp, k); waited = 1; bad = 0; if (n > 0) seen = 1;
        w.done = n; w.total = st->zip[k].size; full = n >= st->zip[k].size ? full + 1 : 0;
        if (full == 100 && !w.cancel) w.phase = HD_WAITING;                     /* (20 s) the launcher waits for the game to be closed */
    }
    return 0;
}
static void download(void) {
    char tmp[PATHMAX + 32], zip[PATHMAX + 64], lock[PATHMAX + 64]; int made = 0, ok, kept = 0, ours = 0, did = 0;
    st = &sets[w.set]; zp = st->zip; w.at = w.set;
    long long need = zp->size + (8 << 20); for (int i = 0; i < st->n; i++) need += st->it[i].size;
    snprintf(tmp, sizeof tmp, "%s" SEP ".download", w.folder);
    w.phase = HD_DOWNLOADING;
    memset(&dl, 0, sizeof dl); snprintf(lock, sizeof lock, "%s" SEP "lock", tmp); ok = make_dirs(w.folder, &made);
    if (ok) { ours = take(tmp, lock, &made, &did); ok = ours > 0; }
    if (ok) clean(tmp, 1);
    if (!ours && w.cancel) {}
    else if (ours == -2) fail(HD_E_STOPPED, "The other download of these files, in the launcher or the game, was stopped." NOTHING);
    else if (!ok) fail(HD_E_FOLDER, "This folder can't be made or written to. Is its drive there? Choose another one.");
    else if (!did) { long long room = plat_free_space(tmp), part = part_size(st, tmp, first_zip(st, tmp));
        if (part > 0) { if (part <= zp->size) need -= part; dl.keep = 1; }
        if (room >= 0 && room < need) { char t[120]; snprintf(t, sizeof t, "Not enough room on that drive: it needs %lld MB free." NOTHING, need / 1000000 + 1); ok = fail(HD_E_ROOM, t); } }
    if (ok && !did) {
    ok = fetch(tmp, zip, sizeof zip);
    if (ok) { w.phase = HD_UNPACKING; ok = unpack(zip, tmp); }
    if (ok && !w.cancel) { w.phase = HD_VERIFYING; ok = put_in_place(tmp, &kept); }
    }
    if (ours) { if (ours > 0) clean(tmp, dl.keep && !ok); plat_unlock(lock); plat_rmdir(tmp); }   /* (an empty one only) */
    if (!ok) { char d[PATHMAX]; snprintf(d, sizeof d, "%s", w.folder);          /* the folders made for it go again */
        while (made-- > 0 && plat_rmdir(d)) { char *a = strrchr(d, '/'), *b = strrchr(d, '\\'); if (b > a) a = b; if (!a) break; *a = 0; } }
    if (ok && !w.bad) snprintf(w.note, sizeof w.note, kept ? "Installed. The files that were different (%d) are kept beside the new ones, with .old at the end of their names."
        : game_open() ? "Installed. The game has it from its next start." : "Installed.", kept);
    else if (w.cancel && !w.bad) w.why = HD_E_CANCELLED, snprintf(w.note, sizeof w.note, "Download cancelled." NOTHING);
}
static void work(void) {
    if (w.download) { download(); w.cancel = 0; }
#ifndef HD_IN_GAME
    check(w.again);                                                             /* (the game opens the files itself) */
#endif
    w.running = 0; plat_wake();
}

/* ---- the UI's side ---- */
void hd_init(const char *datadir) { snprintf(g_cache, sizeof g_cache, "%s/hdart-check.txt", datadir); }
static int start(int dl_, int set, int again, const char *folder, const char *install) {
    w.download = dl_; w.set = w.at = set; w.again = again; w.note[0] = 0; w.bad = w.why = 0; w.cancel = 0; w.done = w.total = 0; w.phase = dl_ ? HD_DOWNLOADING : HD_CHECKING; memset(w.info, 0, sizeof w.info);
    snprintf(w.folder, sizeof w.folder, "%s", folder); snprintf(w.install, sizeof w.install, "%s", install);
    w.running = 1; w.started = 1;
    if (!plat_thread(work)) { w.running = 0; w.started = 0; w.phase = HD_IDLE; return 0; }
    return 1;
}
void hd_check(const char *folder, const char *install, int again) {
    if (!w.started) { start(0, 0, again, folder, install); return; }
    if (!w.download && !again && !strcmp(folder, w.folder) && !strcmp(install, w.install)) return;   /* that one is being checked */
    next.on = 1; next.again = again; snprintf(next.folder, sizeof next.folder, "%s", folder); snprintf(next.install, sizeof next.install, "%s", install);
    if (!w.download) w.cancel = 1;
}
int hd_download(const char *folder, const char *install, int set) {
    if (w.started && w.download) return 0;
    if (w.started) { w.cancel = 1; while (w.running) plat_sleep(5); w.started = 0; }
    next.on = 0; g_note[0] = 0; g_bad = 0; closing = 0; return start(1, set, 0, folder, install);
}
void hd_cancel(void) { if (w.started && w.download && (w.phase == HD_DOWNLOADING || w.phase == HD_WAITING)) { w.cancel = 1; w.phase = HD_STOPPING; plat_http_cancel(); } }
void hd_stop(void) { next.on = 0; if (!w.started) return; closing = 1; w.cancel = 1; plat_http_cancel(); for (int i = 0; i < 400 && w.running; i++) { plat_sleep(20); if (w.phase == HD_CHECKING) w.cancel = 1; } }
void hd_poll(void) {
    if (!w.started || w.running) return;
    w.started = 0; w.phase = HD_IDLE;
    if (!w.cancel) memcpy(g_info, w.info, sizeof g_info);
    if (w.download) { snprintf(g_note, sizeof g_note, "%s", w.note); g_bad = w.bad; g_why = w.why; g_noted = w.set; }
    if (next.on) { next.on = 0; start(0, 0, next.again, next.folder, next.install); }
}
int hd_phase(void) { return w.started ? w.phase : HD_IDLE; }
int hd_which(void) { return w.at; }
int hd_last(void) { return w.started && w.download ? w.set : g_noted; }
int hd_downloading(void) { return w.started && w.download && w.phase != HD_CHECKING; }
void hd_progress(long long *done, long long *total) { *done = w.done; *total = w.total; }
long long hd_size(int set) { return sets[set].zip[0].size; }
int hd_error(void) { return g_why; }
int hd_begun(const char *folder, int set) { char d[PATHMAX + 32]; snprintf(d, sizeof d, "%s" SEP ".download", folder); return part_size(&sets[set], d, first_zip(&sets[set], d)) > 0; }
int hd_locked(const char *folder) {
    char p[PATHMAX + 32]; snprintf(p, sizeof p, "%s" SEP ".download" SEP "lock", folder); if (!plat_exists(p)) return 0;
    int r = plat_lock(p); if (r > 0) plat_unlock(p);
    return r == 0;
}
int hd_files(void) { return NITEMS; }
const HdInfo *hd_info(int set) { return &g_info[set]; }
const char *hd_note(int set, int *bad) { int is = set == g_noted; *bad = is && g_note[0] && g_bad; return is ? g_note : ""; }
void hd_note_clear(void) { g_note[0] = 0; }

static int has_art(const char *dir) {                                           /* right in it or one folder down */
    atomic_int never = 0; Found *f = calloc(1, sizeof *f); if (!f) return 0;
    scan(dir, 1, NULL, f, &never); int any = found_any(f); free(f); return any;
}
void hd_default(const char *install, char *out, int cap) { named(install, out, cap); }
void hd_renamed(char *dir) {
    size_t L = strlen(dir), k = strlen(HD_OLD); if (L <= k || (dir[L - k - 1] != '/' && dir[L - k - 1] != '\\') || strcmp(dir + L - k, HD_OLD) || plat_exists(dir)) return;
    memcpy(dir + L - k, HD_DIR, k); if (!plat_exists(dir)) memcpy(dir + L - k, HD_OLD, k);      /* (the names are equally long) */
}
/* the picked folder when it holds the art or has its name, else "HQ Assets" in it: where the art is, or where it will go */
void hd_resolve(const char *picked, char *out, int cap) {
    char d[PATHMAX]; snprintf(d, sizeof d, "%s", picked); size_t L = strlen(d);
    while (L > 1 && (d[L - 1] == '\\' || d[L - 1] == '/')) d[--L] = 0;          /* "D:\" becomes "D:": the rest is always joined to it */
    char *a = strrchr(d, '/'), *b = strrchr(d, '\\'); if (b > a) a = b;
    if (a && (same(a + 1, HD_DIR) || same(a + 1, HD_OLD))) { snprintf(out, cap, "%s", d); return; }
    char in[P2]; named(d, in, sizeof in);
    int own = !plat_exists(in) && d[L - 1] != ':' && has_art(d);
    snprintf(out, cap, "%s", own ? d : in);
}
