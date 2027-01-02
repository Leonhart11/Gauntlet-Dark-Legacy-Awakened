/* High-resolution copies of the interface's fonts, symbols and pictures (hdart.c). */
#ifndef HDART_H
#define HDART_H
#include <wchar.h>
/* the copy of a decoded texture (RGBA, w x h), or -1; the size check comes first, so other textures cost nothing */
int hdart_find(const unsigned char* rgba, int w, int h);
int hdart_there(void);                 /* there are packs */
int hdart_look_again(void);            /* there were none: a download may have brought them. 1: there are some now (then gfx_art_came) */
/* the places the optional files can be in, in the order they are looked at: 0 the folder set in graphics.ini, 1 "HQ Assets",
 * 2 "HD Assets", 3 the program's own folder. out: ending with a backslash; 0 when there is no such place */
int hdart_place(int i, wchar_t out[], int size);
int hdart_is_text(int index);          /* 1: letters (shape only), 0: a picture */
/* reads and decodes one copy; call from one thread only. *channels: 1 (shape) or 4 (RGBA). Free the result. */
unsigned char* hdart_load(int index, int* w, int* h, int* channels);
#endif
