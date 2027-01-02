/* Button prompts that match the device in use (port/host/prompts.c). */
#ifndef PORT_PROMPTS_H
#define PORT_PROMPTS_H
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { PROMPT_A, PROMPT_B, PROMPT_X, PROMPT_Y, PROMPT_LEFT, PROMPT_RIGHT, PROMPT_UP, PROMPT_DOWN, PROMPT_COUNT };

/* which picture the prompt for this GameCube button should show now: 0 = the game's own (GameCube), else a key
   that changes whenever the picture does. player: 1-8, whose device it is about; 0: the device player 1 used last */
int prompt_key(int which, int player);
/* that picture, PROMPT_SIZE square RGBA; 0 if the game's own should be drawn */
#define PROMPT_SIZE 128
int prompt_image(int which, int player, unsigned char* rgba);
/* the mouse pointer, or NULL; style = the Cursor setting; colour 0 no hero yet, 1-4 yellow, blue, red, green
   (class_id + 1); px = its size */
HCURSOR prompt_cursor(int style, int colour, int px);

/* A button inside a text: PROMPT_CHAR and one more character, drawn by mb_font.c as high as the letters. All button pictures of the game
   come from padart_draw_button (padart.h), so the same button looks the same on every screen */
#define PROMPT_CHAR 1
int prompt_family(int player);                               /* whose buttons (PADART_...) this player's prompts show; player as above */
const char* prompt_text(int family, unsigned id);            /* this button for a text; good until 8 more are asked for */
const char* prompt_start_text(int player);                   /* the Start button, or NULL (GameCube) */
const char* prompt_start_word(int player);                   /* its name as a word, for the title's glowing letters */
float prompt_char_wide(int c);                               /* the character after PROMPT_CHAR: its width for a height of 1, 0: none */
int prompt_char_picture(int c);                              /* its number for MBBlit.prompt_player */
const char* prompt_label(int family, unsigned id, char* room, int n);   /* what is written on it */
int prompt_picture(int family, unsigned id, const char* text, int w, int h);   /* ICON_ number (items_pc.h) of its picture in this shape */

#ifdef __cplusplus
}
#endif
#endif
