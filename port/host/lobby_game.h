/* Gauntlet's settings for the shared lobby client (lobby.c, lobby.h and stun.h are recomp-online/client, unchanged) */
#define LOBBY_GAME "gdl"
#define LOBBY_AGENT "Gauntlet-Native"
const char* online_lobby_url(void);                /* online.c: online.ini [Online] LobbyUrl; test runs only use RECOMP_LOBBY */
#define LOBBY_URL_GAME() online_lobby_url()

/* The lobby's address and this game's access key are not in the source: build_pc.py writes lobby_secret.h from a file outside
 * the repository. Without that file the game has no match list; matches by address work, and so does a lobby of your own
 * (LobbyUrl). In the program both are masked: whoever takes it apart can still find them, but a search for text can't. */
#if __has_include("lobby_secret.h")
#include "lobby_secret.h"
#endif
#ifdef LOBBY_SECRET_N                              /* the key's 32 bytes, the address and its 0, the crash reports' address and its 0 */
static void lobby_secret(unsigned char out[LOBBY_SECRET_N]) {
    volatile unsigned x = LOBBY_SECRET_SEED;       /* volatile: not worked out while compiling */
    int i;
    for (i = 0; i < LOBBY_SECRET_N; i++) {
        unsigned y = x;
        y ^= y << 13; y ^= y >> 17; y ^= y << 5;
        x = y;
        out[i] = (unsigned char)(s_lobby_secret[i] ^ y >> 11);
    }
}
static const char* lobby_secret_url(void) {
    static unsigned char s[LOBBY_SECRET_N];
    lobby_secret(s);
    memset(s, 0, 32);
    return (const char*)s + 32;
}
static inline const char* lobby_secret_reports(void) {     /* report.c; "" while there is no server for them */
    const char* s = lobby_secret_url();
    return s + strlen(s) + 1;
}
static inline int lobby_secret_key(unsigned char key[32]) {
    unsigned char s[LOBBY_SECRET_N];
    lobby_secret(s);
    memcpy(key, s, 32);
    memset(s, 0, sizeof s);
    return LOBBY_SECRET_ID;
}
#define LOBBY_DEFAULT lobby_secret_url()
#define LOBBY_KEY(k) lobby_secret_key(k)
#endif
