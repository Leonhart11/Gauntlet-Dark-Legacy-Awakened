/* The bind screen (bindview.c); options.c opens it and answers what it returns. */
#ifndef PORT_BINDVIEW_H
#define PORT_BINDVIEW_H
#ifdef __cplusplus
extern "C" {
#endif

enum { BINDVIEW_STAY, BINDVIEW_BACK };
enum { BINDVIEW_NONE, BINDVIEW_UP, BINDVIEW_DOWN, BINDVIEW_LEFT, BINDVIEW_RIGHT, BINDVIEW_SELECT, BINDVIEW_LEAVE };

void bind_view_open(int pidx, int who);              /* who: whose binds (pad.c), -1 everyone's */
int bind_view_frame(int key, float in);              /* one press of the menu's; in: 0-1, how far the page has faded in */
int bind_view_busy(void);                            /* it listens for a button: the menu hears nothing */
int bind_view_changed(void);                         /* a bind was changed since the last call */

#ifdef __cplusplus
}
#endif
#endif
