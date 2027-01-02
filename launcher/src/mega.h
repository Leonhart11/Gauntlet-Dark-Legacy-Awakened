/* Downloads from MEGA (mega.nz), for hdpack.c. A shared file there is encrypted: its link is "<handle>#<key>". MEGA's server is asked for the
 * file's address, which counts for a few hours, and what comes from there is decrypted here (AES-128 in counter mode, so a
 * download can go on from any byte). Whether it is the right file is for hdpack.c to check, with its SHA-256.
 * MEGA limits how much one connection may download in some hours and answers with an error then. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifndef MEGA_API
#define MEGA_API "https://g.api.mega.co.nz/cs?id=1"
#endif

enum { AES_BLOCK = 16, AES_ROUNDS = 10, MEGA_KEY = 32 };
typedef struct { unsigned char round[AES_ROUNDS + 1][AES_BLOCK], nonce[AES_BLOCK / 2]; } MegaKey;

static unsigned char aes_sbox[256];
static unsigned char aes_double(unsigned char x) { return (unsigned char)(x << 1 ^ (x >> 7) * 0x1b); }
static void aes_make_sbox(void) {                   /* p runs through the field by 3, q is always its inverse */
    unsigned char p = 1, q = 1;
    do {
        p ^= aes_double(p);
        q ^= q << 1; q ^= q << 2; q ^= q << 4; if (q & 0x80) q ^= 9;
        unsigned v = q * 0x101u; aes_sbox[p] = (unsigned char)(0x63 ^ q ^ v >> 7 ^ v >> 6 ^ v >> 5 ^ v >> 4);
    } while (p != 1);
    aes_sbox[0] = 0x63;
}
static void aes_expand(MegaKey *k, const unsigned char key[AES_BLOCK]) {
    unsigned char *b = k->round[0], rcon = 1;
    memcpy(b, key, AES_BLOCK);
    for (int i = AES_BLOCK; i < (AES_ROUNDS + 1) * AES_BLOCK; i += 4) {
        unsigned char t[4]; memcpy(t, b + i - 4, 4);
        if (i % AES_BLOCK == 0) {
            unsigned char first = t[0];
            t[0] = aes_sbox[t[1]] ^ rcon; t[1] = aes_sbox[t[2]]; t[2] = aes_sbox[t[3]]; t[3] = aes_sbox[first];
            rcon = aes_double(rcon); }
        for (int j = 0; j < 4; j++) b[i + j] = b[i + j - AES_BLOCK] ^ t[j];
    }
}
static void aes_encrypt(const MegaKey *k, unsigned char s[AES_BLOCK]) {
    unsigned char t[AES_BLOCK];
    for (int i = 0; i < AES_BLOCK; i++) s[i] ^= k->round[0][i];
    for (int r = 1; r <= AES_ROUNDS; r++) {
        for (int i = 0; i < AES_BLOCK; i++) t[i] = aes_sbox[s[(i + i % 4 * 4) % AES_BLOCK]];   /* row n moves n columns */
        for (int c = 0; c < AES_BLOCK && r < AES_ROUNDS; c += 4) {
            unsigned char *m = t + c, first = m[0], all = m[0] ^ m[1] ^ m[2] ^ m[3];
            for (int j = 0; j < 4; j++) m[j] ^= all ^ aes_double(m[j] ^ (j < 3 ? m[j + 1] : first)); }
        for (int i = 0; i < AES_BLOCK; i++) s[i] = t[i] ^ k->round[r][i];
    }
}

/* the part of the link behind the #: base64 with - and _ */
static int mega_key(const char *text, MegaKey *k) {
    unsigned char b[MEGA_KEY], key[AES_BLOCK]; unsigned bits = 0; int have = 0, n = 0;
    for (; *text && n < MEGA_KEY; text++) {
        int c = *text, v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '-' ? 62 : c == '_' ? 63 : -1;
        if (v < 0) return 0;
        bits = bits << 6 | (unsigned)v; have += 6;
        if (have >= 8) { have -= 8; b[n++] = (unsigned char)(bits >> have); } }
    if (n < MEGA_KEY) return 0;
    for (int i = 0; i < AES_BLOCK; i++) key[i] = b[i] ^ b[i + AES_BLOCK];
    memcpy(k->nonce, b + AES_BLOCK, sizeof k->nonce);
    if (!aes_sbox[0]) aes_make_sbox();
    aes_expand(k, key); return 1;
}
/* decrypts n bytes that stand at byte `at` of the file */
static void mega_decrypt(const MegaKey *k, long long at, unsigned char *d, int n) {
    unsigned char s[AES_BLOCK];
    for (int i = 0; i < n; i++, at++) {
        int in = (int)(at % AES_BLOCK);
        if (!i || !in) {
            unsigned long long block = (unsigned long long)at / AES_BLOCK; memcpy(s, k->nonce, sizeof k->nonce);
            for (int j = AES_BLOCK - 1; j >= AES_BLOCK / 2; j--, block >>= 8) s[j] = (unsigned char)block;
            aes_encrypt(k, s); }
        d[i] ^= s[in]; }
}

/* ---- the download: one at a time ---- */
static struct { MegaKey key; long long at; const int *status; int (*sink)(const void *, int); char answer[4096]; int got, going; } mega;
static int mega_answer(const void *d, int n) {
    if (mega.got + n >= (int)sizeof mega.answer) return 0;
    memcpy(mega.answer + mega.got, d, (size_t)n); mega.got += n; mega.answer[mega.got] = 0; return 1;
}
static int mega_sink(const void *d, int n) {
    static unsigned char b[1 << 14];
    if (*mega.status != 206 && !mega.going) mega.at = 0;                        /* the server starts over instead of going on */
    mega.going = 1;
    for (const unsigned char *p = d; n > 0; ) {
        int k = n < (int)sizeof b ? n : (int)sizeof b; memcpy(b, p, (size_t)k);
        mega_decrypt(&mega.key, mega.at, b, k);
        if (!mega.sink(b, k)) return 0;
        mega.at += k; p += k; n -= k; }
    return 1;
}
/* as plat_http_get, with the link's "<handle>#<key>" in place of the address */
static int mega_get(const char *link, long long from, int *status, int (*sink)(const void *, int)) {
    char ask[128], url[1024]; const char *hash = strchr(link, '#'), *a; int asked = 0; size_t n;
    *status = 0; if (!hash || !mega_key(hash + 1, &mega.key)) return 0;
    snprintf(ask, sizeof ask, "[{\"a\":\"g\",\"g\":1,\"ssl\":2,\"p\":\"%.*s\"}]", (int)(hash - link), link);   /* ssl 2: an https address */
    mega.got = 0; mega.answer[0] = 0;
    if (!plat_http_post(MEGA_API, ask, &asked, mega_answer) || !(a = strstr(mega.answer, "\"g\":\"https://"))) return 0;   /* (an error is a bare number) */
    a += 5; n = strcspn(a, "\"\\"); if (a[n] != '"' || n >= sizeof url) return 0;
    memcpy(url, a, n); url[n] = 0;
    mega.at = from; mega.going = 0; mega.status = status; mega.sink = sink;
    return plat_http_get(url, from, status, mega_sink);
}
