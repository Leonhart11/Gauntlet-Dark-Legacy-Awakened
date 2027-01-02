/* The mouse for the game's menus (port/host/menu_pc.c). Coordinates are the game's 512x384 2D screen. */
#ifndef PORT_MENU_PC_H
#define PORT_MENU_PC_H
#ifdef __cplusplus
extern "C" {
#endif

typedef struct PcMouse {
    int x, y;
    int inside;          /* over the game picture */
    int moved;           /* moved this frame */
    int lclick, rclick;  /* pressed this frame */
    int ldown;           /* the left button is held */
    int wheel;           /* notches this frame, + = up */
} PcMouse;

const PcMouse* pc_mouse(void);   /* this frame's mouse (read once per frame) */
int pc_wheel_notches(void);      /* notches since the last call, once per frame (pad.c: actions bound to the wheel) */
void pc_menu_owns_mouse(void);   /* a menu is on screen this frame: mouse buttons go to it, not to bound actions */
int pc_menu_mouse_owned(void);
void pc_mouse_clickable(void);   /* something outside the menus can be clicked this frame: the pointer shows also without cursor aim */
void pc_mouse_note_pad(void);
void pc_mouse_note_controller(void);   /* a controller (not keys) was used: hides the play pointer */    /* a pad or key was used (hides the pointer) */
int pc_mouse_active(void);
int pc_mouse_in_use(void);         /* moved, clicked or turned in the last half minute: the player's hand is on it */
int pc_mouse_hand(void);           /* the menus' button pictures show the mouse: from its use until a key or controller is pressed in a menu. Never by where the pointer is, so they stay steady */
void pc_menu_click_closes(int on);   /* this frame the button picture for B is the left mouse button instead of Esc (keyboard and mouse only) */
int pc_menu_click_hint(void);
void pc_menu_click_accepts(int on);  /* the same for A: a left click does what Enter does. Said every frame, by the screen of the keyboard's player */
int pc_menu_accept_hint(void);
void pc_menu_click_backs(int on);    /* ... and for B: a right click goes back, as Esc does */
int pc_menu_back_hint(void);
void pc_menu_click_sells(int button);   /* ... and for X, the shop's "Sell": 1 a left click does it, 2 a right click, 0 neither */
int pc_menu_sell_hint(void);
int pc_mouse_play_pointer(void);   /* the mouse was used after any controller: cursor aim follows it */
void pc_text_begin(void);        /* a text field is up this frame: keys type into it instead of pressing buttons */
int pc_text_active(void);
int pc_text_char(void);          /* next character typed this frame (8 = backspace), 0 when none */

#ifdef __cplusplus
}
#endif
#endif
