/* "Awakened" on the title screen, under the original logo, whose picture stays as it is (attract.c, do_titlescreen) */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_model.h"
#include "game/mbobject.h"
#include "items_pc.h"
#include "awakened_art.h"

/* on the 512 x 384 screen; the logo's lettering ends at 256 and its middle is at 258 */
#define CAP 19
#define WIDE 320
#define TOP 262
#define MIDDLE 258
#define ROOM 14                 /* for the glow, on every side */
#define FINE 5.625f             /* 2160 lines; smaller pictures use the texture's smaller copies */

extern u32 pbLoad;              /* 60ths of a second */

static void layer(int which, s32 w, s32 h, f32 alpha) {
    MBBlit* b = MBNewTempBlit((s32)MBOX_FindTexture("KEY_ICON", 0), MIDDLE - w / 2, TOP - ROOM, w, h);
    b->prompt_player = ICON_BASE + ICON_AWAKENED + which;
    MBBlitSetColor(b, 0xFFFFFF);
    MBBlitSetAlpha(b, (u32)(255 - 255 * alpha));   /* 0 solid, 255 clear */
    MBBlitSetZ(b, 63900.0f);        /* before the logo, behind the menu's marker: as deep as the other menus' scroll (OPTMENU_SCROLLZ) */
}

void awakened_title(void) {
    static s32 made;            /* 1: there, -1: no memory */
    s32 w = WIDE + 2 * ROOM, h = CAP + 2 * ROOM;
    if (!made) {
        s32 pw = (s32)(w * FINE), ph = (s32)(h * FINE);
        unsigned char* px = (unsigned char*)malloc((size_t)pw * ph * 8);
        made = -1;
        if (px && awakened_draw(pw, ph, ROOM * FINE, ROOM * FINE, CAP * FINE, WIDE * FINE, px, px + (size_t)pw * ph * 4)) {
            gfx_icon_picture_size(ICON_AWAKENED, pw, ph, px);
            gfx_icon_picture_size(ICON_AWAKENED + 1, pw, ph, px + (size_t)pw * ph * 4);
            made = 1;
        }
        free(px);
    }
    if (made < 0) return;
    layer(0, w, h, awakened_pulse(pbLoad));
    layer(1, w, h, 1);
}
