/* Names nobody wants to see from a stranger. Online each PC checks the names the other PCs send and shows "Player 2" for a bad
 * one (online.c online_name, net_game.c net_shown_name). Saves, heroes and this PC's own names are never touched.
 *
 * Only what would certainly get a streamer banned: slurs and Nazi slogans. Swear words may pass.
 *
 * TO CHANGE THE LIST, edit the two tables: lower case, letters and digits only. A hero's name has at most 6 letters, A to Z,
 * 0 to 9 and spaces. The lobby has its own, longer list for match names: recomp-online\server\src\names.js. */
#ifndef PORT_NAME_WORDS_H
#define PORT_NAME_WORDS_H
#include <string.h>

/* refused anywhere in a name, also inside another word and with spaces in between */
static const char* const s_bad_anywhere[] = {
    "nigger", "nigga", "faggot", "wetback", "tranny", "siegheil", "heilhitler", "whitepower",
};
/* refused only as a word of its own, so "Spicy" or "Pakistan" pass */
static const char* const s_bad_words[] = {
    "fag", "fags", "kike", "spic", "chink", "gook", "beaner", "paki", "kkk", "1488",
};

static int name_is_bad(const char* name) {
    int swap;
    for (swap = 0; swap < 2; swap++) {   /* as it is, then with the digits read as the letters they look like */
        char joined[32], words[34];      /* words: a space before and after each */
        int i, j = 0, w = 0;
        words[w++] = ' ';
        for (i = 0; name[i] != 0 && i < 31; i++) {
            char c = name[i];
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            if (swap) {
                static const char from[] = "0134578@$!", to[] = "oieastbasi";
                const char* at = strchr(from, c);
                if (at != NULL) c = to[at - from];
            }
            if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) joined[j++] = words[w++] = c;
            else if (words[w - 1] != ' ') words[w++] = ' ';
        }
        if (words[w - 1] != ' ') words[w++] = ' ';
        joined[j] = words[w] = 0;
        for (i = 0; i < (int)(sizeof s_bad_anywhere / sizeof s_bad_anywhere[0]); i++)
            if (strstr(joined, s_bad_anywhere[i]) != NULL) return 1;
        for (i = 0; i < (int)(sizeof s_bad_words / sizeof s_bad_words[0]); i++) {
            const char* at = words;
            size_t n = strlen(s_bad_words[i]);
            while ((at = strstr(at, s_bad_words[i])) != NULL) {
                if (at[-1] == ' ' && at[n] == ' ') return 1;
                at++;
            }
        }
    }
    return 0;
}
#endif
