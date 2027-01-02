/* Prestige (prestige.c): a character of level 99 starts over at level 1 with its first stats, up to PRESTIGE_MOST times. Each time
 * brings a purple star, and PRESTIGE_PAY percent more of Garm's Seals for everything this hero (all 16 characters) wins. Kept with the Seals (trials.c). */
#ifndef PORT_PRESTIGE_H
#define PORT_PRESTIGE_H
#ifdef __cplusplus
extern "C" {
#endif
#define PRESTIGE_CHARACTERS 16
#define PRESTIGE_BYTES (PRESTIGE_CHARACTERS / 2)     /* online: 4 bits for each character */

int prestige_stars(int num, int character);
int prestige_all(int num);                 /* the stars of all characters together */
int prestige_percent(int num);             /* how much more they bring */
int prestige_pay(int num, int seals);      /* Seals from a level or a boss, with it */
enum { PRESTIGE_NOT = 0, PRESTIGE_CAN, PRESTIGE_FULL, PRESTIGE_LOW };
int prestige_can(int num);                 /* the character being played. NOT: outside the tower, a secret one, or a file that can't be read */
int prestige_do(int num);                  /* 1: done and saved */

void prestige_draw(int stars, float cx, float cy, float size, float z);   /* a row of glowing stars about that middle; z 0: before everything */
float prestige_width(int stars, float size);

void prestige_clear(int num);
void prestige_read(int num, const char* text);        /* the hero's file, a line "Prestige=": a digit for each character */
int prestige_write(int num, char* out, int size);
void prestige_get(int num, unsigned char out[PRESTIGE_BYTES]);
void prestige_set(int num, const unsigned char in[PRESTIGE_BYTES]);
#ifdef __cplusplus
}
#endif
#endif
