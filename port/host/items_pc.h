/* How special items are picked on the PC ([Player1] to [Player8] ItemsKeyboard and ItemsController in game.ini): 1 a bar above the hero's
 * panel, or 2 a grid for the D-pad. The GameCube's way (0, one name at a time) is gone; an old 0 counts as the bar. */
#ifndef PORT_ITEMS_PC_H
#define PORT_ITEMS_PC_H
#include "types.h"
#ifdef __cplusplus
extern "C" {
#endif
struct Player;

/* itemicon.c: small pictures of the game's own item models, made while playing */
#define ICON_BASE 100   /* MBBlit.prompt_player from here on: one of these pictures instead of the blit's own */
enum { ICON_BOX, ICON_BOX_ON, ICON_PICK, ICON_DISC, ICON_WHITE, ICON_FIRST };
#define ICON_BADGE 56   /* the six symbols of badges.c, up to 61; the items end before them */
#define ICON_VETERAN 80  /* the three of vetshow.c */
#define ICON_AWAKENED 83 /* the two of awakened.c */
#define ICON_TRIALS 85   /* the eleven of trialshow.c */
#define ICON_BUTTON 96   /* the glossy buttons of the bind screen and in texts (prompts.c), as many as a page can show */
#define ICON_BUTTONS 80
#define ICON_MODS (ICON_BUTTON + ICON_BUTTONS)   /* the symbols of a random level's modifiers (modart.h) */
#define ICON_SPRITES (ICON_MODS + 33)            /* what stands in the world in a random level (trialshow.h SPRITE_) */
#define ICON_ACHIEVE (ICON_SPRITES + 21)         /* the achievements' medals and the plate of their pop-up (achieve.c) */
#define ICON_PRESTIGE (ICON_ACHIEVE + 65)        /* a star and its light (prestige.c) */
#define ICON_MAX (ICON_PRESTIGE + 2)
int item_icon(int type, u32 flags);              /* its picture's number, 0: none (yet) */
const char* item_name(int type, u32 flags);      /* NULL: not in the list */
int item_id(int type, u32 flags);                /* its number in the list, from 1; 0: not in it */
const char* item_id_name(int id);
int item_id_icon(int id);
int item_ids(const unsigned char** ids);         /* all numbers by name; how many */
void item_icons_render(void);                    /* mb_main.cpp: at the end of a frame, makes one that was asked for */
void pc_tree_draw_alone(void* node);             /* pb_tree.cpp */

/* itembar.c */
#define ITEM_BOXES 12
void pc_items_frame(int num, int style);         /* player.c: every frame the panels are drawn */
void pc_items_input(int num);                    /* controls.c: takes the buttons an open grid uses */
void pc_items_active(int num);                   /* player.c, after it, for every hero: the items in use, above their panel */
float pc_items_lift(void);
float pc_items_row_lift(void);
void pc_items_preview(const int* slots, int chosen, float cx, float cy, float size, float alpha);   /* the grid on the slots page */
void pc_items_preview_bar(const int* slots, int mid, int chosen, float cx, float cy, float size, float alpha);   /* the same for the bar: slot mid and two on each side */
int pc_items_preview_bar_at(int mid, float x, float y, float cx, float cy, float size);
int pc_items_preview_at(float x, float y, float cx, float cy, float size);   /* the box there, -1 none */
const int* pc_items_slots(int num);              /* options.c: the item kept in each box, 0 any */
int pc_items_style(int num);                     /* options.c: 1 bar, 2 grid */
int pc_items_style_on(int num, int pad);         /* ... with a controller, or with the keyboard */
int pc_exit_offered(int num);                    /* exitjump.c: Close Items takes this hero to the exit now */

/* gfx_gl.c */
#define ICON_PX 512                              /* a model is drawn this large, then made smaller */
#define ICON_SIZE 128
int gfx_icon_begin(int white);                   /* what is drawn until gfx_icon_end goes into a picture of its own */
void gfx_icon_end(unsigned char* rgba);          /* ICON_PX square, the bottom line first */
void gfx_icon_picture(int which, const unsigned char* rgba);   /* ICON_SIZE square */
void gfx_icon_picture_size(int which, int w, int h, const unsigned char* rgba);
#ifdef __cplusplus
}
#endif
#endif
