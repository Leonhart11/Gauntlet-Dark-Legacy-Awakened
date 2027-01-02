/* Bind Controls: one list, an action on every line with the buttons it is on, and nothing else on it moves. It is a page of the game's
 * menus (options.c mode 56), but draws and steers itself; everything to pick on it is an Item on a line: up and down go from line to
 * line, left and right along it. */
#include "common.h"
#include "code/game/btext.h"
#include "code/game/sounds.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_model.h"
#include "game/mbobject.h"
#include "bindview.h"
#include "gamepad.h"
#include "gfx.h"
#include "host.h"
#include "items_pc.h"
#include "menu_pc.h"
#include "padart.h"
#include "settings.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* pad.c */
int pc_pad_bind_count(int kind);
const char* pc_pad_bind_name(int port, int kind, int row);
int pc_pad_bind_slots(int kind);
unsigned pc_pad_bind_id(int who, int kind, int row, int slot);
void pc_pad_bind_capture(int port, int who, int kind, int row, int slot);
int pc_pad_bind_capturing(int port);
int pc_pad_bind_result(int* moved);
void pc_pad_bind_cancel(int port);
void pc_pad_bind_clear(int port);
void pc_pad_bind_reset(int who, int kind);
int pc_pad_bind_device(int port);
int pc_pad_layout(int who);
void pc_pad_set_layout(int who, int layout);
unsigned pc_pad_try_buttons(int port, float axes[4]);
#include "settings.h"
int pc_pad_try_key(int vk);
int pc_pad_family(int port);
void pc_vk_name(int vk, char* out, int n);
int prompt_picture(int family, unsigned id, const char* text, int w, int h);   /* prompts.c */
s32 pc_font_has(s32 c);              /* options.c: the menu font has this letter */
int pc_menulog(void);

#define FONT 6
#define INK 0xF0E2BE                 /* light parchment */
#define DIM 0xA89A80
#define GOLD 0xE8B64C
#define PURPLE 0x6D34C4

/* ---- the rows, by action; the numbers are pad.c's ---- */
enum { ROW_END = -1 };
static const signed char s_pad_rows[] = {0, 3, 2, 1, 5, 4, 6, 8, 9, 10, 11, 7, ROW_END};
static const signed char s_key_rows[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, 16, 17, 11, ROW_END};

enum { I_TAB, I_SLOT, I_BACK, I_LAYOUT, I_RESET, I_REMOVE, I_CANCEL };
typedef struct { f32 x, y, w, h; int what, a, b, line; } Item;   /* a, b: the row and its box, or which tab or layout */
#define ITEMS 90

static struct {
    int pidx, who;
    int family;            /* padart.h: whose picture */
    int busy;              /* it listened for a button the frame before */
    int changed;
    int row, slot;         /* the box that is being set */
    int what, a, b;        /* where the player is, as in Item */
    int line;              /* the line that is being put on the page */
    int col;               /* the box in its row the player was on last: up and down stay in that column */
    Item item[ITEMS];
    int items;
    char note[96];
    double noted;
    f32 in;
    unsigned press;        /* the buttons and arrow keys that were held the frame before */
    int pressed;           /* the frame one of them was held last */
    int repeat;            /* the frame a held direction moves on again */
    int late, due;         /* what a button asked for, and the frame it is done: the next menu must not hear that press too */
} v;

static int kind(void) { return v.family != PADART_KEYS; }

/* ---- drawing: flat boxes, then pictures, then words (mb_blit.c) ---- */
static void box(f32 x, f32 y, f32 w, f32 h, u32 rgb, f32 alpha) {
    MBBlitLetter* q = MBNewTempQuad();
    int x0 = (int)floorf(x + 0.5f), y0 = (int)floorf(y + 0.5f);
    MBBlitSetPos((MBBlit*)q, x0, y0, 1.0f);
    MBBlitSetSize((MBBlit*)q, (int)floorf(x + w + 0.5f) - x0, (int)floorf(y + h + 0.5f) - y0);
    q->argb[0] = (u32)(128 * alpha * v.in) << 24 | rgb;
    q->tex_idx = PC_QUAD_UNDER_TEXT;
}
static void frame(f32 x, f32 y, f32 w, f32 h, u32 rgb) {
    box(x, y, w, 1, rgb, 1);
    box(x, y + h - 1, w, 1, rgb, 1);
    box(x, y + 1, 1, h - 2, rgb, 1);
    box(x + w - 1, y + 1, 1, h - 2, rgb, 1);
}
static void picture(int which, f32 x, f32 y, f32 w, f32 h, u32 rgb, f32 alpha) {
    int x0 = (int)floorf(x + 0.5f), y0 = (int)floorf(y + 0.5f), x1 = (int)floorf(x + w + 0.5f), y1 = (int)floorf(y + h + 0.5f);
    MBBlit* b;
    if (x1 <= x0 || y1 <= y0) return;
    b = MBNewTempBlit((s32)MBOX_FindTexture("KEY_ICON", 0), x0, y0, x1 - x0, y1 - y0);
    b->prompt_player = ICON_BASE + which;
    MBBlitSetColor(b, rgb);
    MBBlitSetAlpha(b, (u32)(255 - 255 * alpha * v.in));
}
/* side: 0 from x on, 1 in the middle of x */
static void words(f32 x, f32 y, f32 scale, u32 rgb, f32 room, int side, const char* text) {
    char t[100];
    int i;
    f32 wide;
    MBTextMsg* m;
    if (v.in < 0.5f) return;
    snprintf(t, sizeof t, "%s", text);
    for (i = 0; t[i]; i++)
        if (t[i] != ' ' && !pc_font_has((u8)t[i])) t[i] = ' ';
    wide = FontStringWidth(t, FONT, scale);
    if (wide > room) scale *= room / wide, wide = room;
    m = DrawTextScaled(1, (s32)(y + 0.5f), FONT, rgb, scale, t);
    if (m != NULL) m->x = (s16)floorf((side ? x - wide / 2 : x) + 0.5f);
}
static f32 middle(f32 y, f32 h, f32 scale) { return y + (h - FontHeight(FONT, scale)) / 2; }   /* where words stand in the middle */

/* what is written on a button; for the keyboard also keys that are not in the picture */
static const char* label(unsigned id, char* room, int n) {
    const char* t = padart_label(v.family, id);
    if (v.family == PADART_KEYS && (*t == 0 || (*t != 0 && t[1] == 0 && !pc_font_has((u8)*t)) || id < 8 || id > 255)) {
        pc_vk_name((int)id, room, n);
        return room;
    }
    return t;
}
/* a button in the middle of a box of this size */
static void button_of(int family, unsigned id, const char* text, f32 x, f32 y, f32 w, f32 h) {
    int ih = (int)(h + 0.5f), iw = (int)(ih * padart_button_wide(family, id, text) + 0.5f);
    if (iw > w) iw = (int)w;
    picture(prompt_picture(family, id, text, iw, ih), x + (w - iw) / 2, y + (h - ih) / 2, iw, ih, 0xFFFFFF, 1);
}
static void button(unsigned id, f32 x, f32 y, f32 w, f32 h) {
    char room[48];
    box(x, y, w, h, 0x2A2018, 1);
    button_of(v.family, id, label(id, room, sizeof room), x, y - 1, w, h + 2);   /* as high as its row */
}

/* ---- the items ---- */
static Item* put(int what, int a, int b, f32 x, f32 y, f32 w, f32 h) {
    Item* t = &v.item[v.items < ITEMS - 1 ? v.items++ : ITEMS - 1];
    t->what = what; t->a = a; t->b = b;
    t->x = x; t->y = y; t->w = w; t->h = h;
    t->line = v.line;
    return t;
}
static int at(const Item* t) { return t->what == v.what && t->a == v.a && t->b == v.b; }
static void go(const Item* t) {
    v.what = t->what; v.a = t->a; v.b = t->b;
    if (t->what == I_SLOT) v.col = t->b;
}
static void go_to(int what, int a, int b) { v.what = what; v.a = a; v.b = b; }
static void plate(const Item* t, int chosen, const char* text) {   /* a button of the page */
    int on = at(t);
    box(t->x, t->y, t->w, t->h, on ? 0x5A2BA8 : chosen ? 0x4A3A22 : 0x2A1A10, 1);
    frame(t->x, t->y, t->w, t->h, on ? 0xD8BEFF : chosen ? GOLD : 0x6A5030);
    words(t->x + t->w / 2, middle(t->y, t->h, 0.44f), 0.44f, on || chosen ? 0xFFFFFF : INK, t->w - 6, 1, text);
}
/* where the player comes to on a line: the same box as on the last row, what is chosen now, or the first one */
static int first_choice(const Item* t) {
    switch (t->what) {
    case I_SLOT: return t->b == v.col ? 100 : t->b < v.col ? t->b : -1;
    case I_TAB: return t->a == v.family;
    case I_LAYOUT: return t->a == pc_pad_layout(v.who);
    }
    return 0;
}
static void move(int dx, int dy) {
    int i, from = 0, best = -1, line, last = 0;
    for (i = 0; i < v.items; i++) {
        if (at(&v.item[i])) from = i;
        if (v.item[i].line > last) last = v.item[i].line;
    }
    if (dx) {
        i = from + dx;   /* they were put from left to right */
        if (i >= 0 && i < v.items && v.item[i].line == v.item[from].line) go(&v.item[i]);
        return;
    }
    line = (v.item[from].line + dy + last + 1) % (last + 1);   /* from the last line on to the first */
    if (line == v.item[from].line) return;
    for (i = 0; i < v.items; i++)
        if (v.item[i].line == line && (best < 0 || first_choice(&v.item[i]) > first_choice(&v.item[best]))) best = i;
    if (best >= 0) {
        int col = v.col;
        go(&v.item[best]);
        v.col = col;
    }
}

static void note(const char* fmt, const char* a, const char* b, const char* c) {
    snprintf(v.note, sizeof v.note, fmt, a, b, c);
    v.noted = host_seconds();
}
static const char* row_name(int row) {
    return pc_pad_bind_name(v.pidx, kind(), row);
}

/* the actions, one on a line, with their boxes */
#define LIST_X 72.0f
#define LIST_W 368.0f
static void list(const signed char* rows, f32 y, f32 pitch) {
    int k, i, n = pc_pad_bind_slots(kind());
    f32 h = pitch - 2, room = kind() ? 184 : 232, bw = room / n;
    for (i = 0; *rows != ROW_END; rows++, y += pitch, i++) {
        int row = *rows, asked = v.busy && v.row == row, mine = asked || (!v.busy && v.what == I_SLOT && v.a == row);
        box(LIST_X, y, LIST_W, h, mine ? 0x4A2390 : i % 2 ? 0x17100C : 0x211711, 1);
        words(LIST_X + 8, middle(y, h, 0.46f), 0.46f, mine ? 0xFFFFFF : v.busy ? DIM : INK, LIST_W - room - 14, 0, row_name(row));
        for (k = 0; k < n; k++) {
            unsigned id = pc_pad_bind_id(v.who, kind(), row, k);
            int asks = asked && v.slot == k;
            Item* t;
            if (!id && k > 0 && !pc_pad_bind_id(v.who, kind(), row, k - 1) && !asks) break;   /* one empty box is enough */
            t = put(I_SLOT, row, k, LIST_X + LIST_W - room + k * bw, y + 1, bw - 4, h - 2);
            if (asks) {
                box(t->x, t->y, t->w, t->h, host_frame_number() / 12 % 2 ? PURPLE : 0x8A4CF0, 1);
                words(t->x + t->w / 2, middle(t->y, t->h, 0.44f), 0.44f, 0xFFFFFF, t->w, 1, "...");
            } else if (id) {
                button(id, t->x, t->y, t->w, t->h);
            } else {
                box(t->x, t->y, t->w, t->h, 0x34281E, 1);
                words(t->x + t->w / 2, middle(t->y, t->h, 0.44f), 0.44f, DIM, t->w, 1, "+");
            }
            if (!v.busy && at(t)) {
                frame(t->x - 1, t->y - 1, t->w + 2, t->h + 2, 0xFFFFFF);
                frame(t->x - 2, t->y - 2, t->w + 4, t->h + 4, 0xE2CCFF);
            }
        }
        v.line++;
    }
}

/* ---- what happens ---- */
static void set_family(int f) {
    v.family = f;
    v.note[0] = 0;
    if (pc_menulog()) host_log("bind screen: %s\n", padart_family(f));
}
void bind_view_open(int pidx, int who) {
    int was = v.changed;
    memset(&v, 0, sizeof v);
    v.changed = was;
    v.pidx = pidx < 0 ? 0 : pidx;
    v.who = who;
    v.press = ~0u;         /* what opened the page is let go first */
    v.row = v.slot = -1;
    set_family(pc_pad_bind_device(v.pidx) == 1 ? pc_pad_family(v.pidx) : PADART_KEYS);
    go_to(I_SLOT, kind() ? 0 : 4, 0);
}
int bind_view_busy(void) { return v.busy; }
int bind_view_changed(void) {
    int c = v.changed;
    v.changed = 0;
    return c;
}

static int select_item(const Item* t) {
    switch (t->what) {
    case I_TAB:
        set_family(t->a);
        break;
    case I_SLOT:
        v.row = t->a;
        v.slot = t->b;
        v.note[0] = 0;
        pc_pad_bind_capture(v.pidx, v.who, kind(), t->a, t->b);
        v.busy = pc_pad_bind_capturing(v.pidx);
        break;
    case I_LAYOUT:
        pc_pad_set_layout(v.who, t->a);
        v.changed = 1;
        note(t->a ? "Attack and block without leaving the sticks%s%s%s" : "The buttons the game came with%s%s%s", "", "", "");
        break;
    case I_RESET:
        pc_pad_bind_reset(v.who, kind());
        v.changed = 1;
        note(v.who < 0 ? "Back to the controls the game came with%s%s%s" : "Back to the controls set in the main menu%s%s%s", "", "", "");
        break;
    case I_BACK:
        return BINDVIEW_BACK;
    }
    return BINDVIEW_STAY;
}

static void listen(void) {   /* the press that was waited for is over */
    int moved, set = pc_pad_bind_result(&moved);
    char room[48], a[64], b[64], c[64];
    unsigned id = pc_pad_bind_id(v.who, kind(), v.row, v.slot);
    if (set == 1) {
        snprintf(a, sizeof a, "%s", row_name(v.row));
        snprintf(b, sizeof b, "%s", id && padart_sign(v.family, id) < 0 ? label(id, room, sizeof room) : "");
        if (moved >= 0) {
            snprintf(c, sizeof c, "%s", row_name(moved));
            if (pc_pad_bind_id(v.who, kind(), moved, 0)) note("%s is set. %s has the other button now%s", a, c, "");
            else note(kind() ? "%s is set. %s has no button now%s" : "%s is set. %s has no key now%s", a, c, "");
        } else {
            note(b[0] ? "%s is on %s now%s" : "%s is set%s%s", a, b, "");
        }
        v.changed = 1;
    } else if (set == 2) {
        note("%s has one button less now%s%s", row_name(v.row), "", "");
        v.changed = 1;
    }
    v.row = v.slot = -1;
}

static void bind_page(void) {
    static const char* const layouts[2] = {"Original", "Thumbs on Sticks"};
    f32 x, w;
    int i, busy = pc_pad_bind_capturing(v.pidx);
    char t[96];
    words(256, 4, 0.72f, GOLD, 300, 1, "Bind Controls");
    for (i = 0, x = 60; i < PADART_FAMILIES; i++, x += 79) {
        if (!busy) plate(put(I_TAB, i, 0, x, 28, 76, 16), i == v.family, padart_family(i));   /* nothing else can be picked now */
    }
    v.line++;
    if (kind()) {
        int now = pc_pad_layout(v.who);
        if (!busy) {
            words(LIST_X + 8, middle(50, 16, 0.46f), 0.46f, INK, 160, 0, "Layout");
            for (i = 0, x = LIST_X + LIST_W - 184, w = 70; i < 2; i++, x += w + 4, w = 106) plate(put(I_LAYOUT, i, 0, x, 50, w, 16), now == i, layouts[i]);
        }
        v.line++;
    }
    list(kind() ? s_pad_rows : s_key_rows, kind() ? 72 : 50, kind() ? 20 : 14.6f);
    if (busy) {
        v.items = 0;
        snprintf(t, sizeof t, kind() ? "Press a button for %s" : "Press a key or mouse button for %s", row_name(v.row));
        words(256, 317, 0.52f, 0xFFFFFF, 480, 1, t);
        plate(put(I_REMOVE, 0, 0, 176, 336, 76, 18), 0, "Remove");
        plate(put(I_CANCEL, 0, 0, 260, 336, 76, 18), 0, "Cancel");
        return;
    }
    words(256, 318, 0.42f, INK, 480, 1,
          v.note[0] && host_seconds() - v.noted < 6 ? v.note : v.who < 0 ? "Pick a box to change it. Kept for the first hero you make" : "Pick a box to change it. Kept with this hero");
    plate(put(I_BACK, 0, 0, LIST_X, 336, 80, 18), 0, "Back");
    plate(put(I_RESET, 0, 0, LIST_X + LIST_W - 80, 336, 80, 18), 0, "Reset");
}

/* The four directions, the button that selects and the one that goes back are always the same ones here, whatever they are bound to in
 * the game, so nobody can lock themselves out of this page. The menu's own answer to a press counts only when none of them is held */
static int steer(int key) {
    static const struct { unsigned button; int vk, key; } steers[] = {
        {GP_DUP, 0x26, BINDVIEW_UP}, {GP_DDOWN, 0x28, BINDVIEW_DOWN}, {GP_DLEFT, 0x25, BINDVIEW_LEFT}, {GP_DRIGHT, 0x27, BINDVIEW_RIGHT},
        {GP_A, 0, BINDVIEW_SELECT}, {GP_B, 0, BINDVIEW_LEAVE}};
    float axes[4];
    unsigned pad = pc_pad_try_buttons(v.pidx, axes), now = pad, fresh;
    int i, frame = host_frame_number();
    for (i = 0; i < 4; i++)
        if (pc_pad_try_key(steers[i].vk)) now |= steers[i].button;
    fresh = now & ~v.press;
    v.press = now;
    if (now) v.pressed = frame;
    if (v.late && frame >= v.due) {
        i = v.late;
        v.late = 0;
        return i;
    }
    for (i = 0; i < 6; i++) {
        if (fresh & steers[i].button) {
            v.repeat = frame + 12;
            if (key == BINDVIEW_NONE && i < 5 && !v.busy) i < 4 ? AudioCursorH() : AudioCursorSelect();   /* else the menu made its own */
            if (i < 4) return steers[i].key;
            v.late = steers[i].key;
            v.due = frame + 2;
            return BINDVIEW_NONE;
        }
        if (i < 4 && (now & steers[i].button) && frame >= v.repeat) {
            v.repeat = frame + 4;
            return steers[i].key;
        }
    }
    return frame - v.pressed > 3 ? key : BINDVIEW_NONE;
}

int bind_view_frame(int key, float in) {
    const PcMouse* m = pc_mouse();
    int i, busy = pc_pad_bind_capturing(v.pidx), out = BINDVIEW_STAY;
    f32 side = 256 * gfx_wide_factor();
    v.in = in < 0 ? 0 : in > 1 ? 1 : in;
    if (v.busy && !busy) listen();
    v.busy = busy;
    if (busy) v.late = 0;
    key = steer(key);
    box(256 - side - 2, -2, 2 * side + 4, 388, 0x0A0705, 0.94f);
    v.items = v.line = 0;
    bind_page();
    if (m->inside && (m->moved || m->lclick))
        for (i = 0; i < v.items; i++) {
            const Item* t = &v.item[i];
            if (m->x < t->x || m->x >= t->x + t->w || m->y < t->y - 1 || m->y >= t->y + t->h + 1) continue;
            if (busy) {
                go(t);
                if (m->lclick && t->what == I_REMOVE) pc_pad_bind_clear(v.pidx);
                if (m->lclick && t->what == I_CANCEL) pc_pad_bind_cancel(v.pidx);
                break;
            }
            go(t);
            if (m->lclick) {
                AudioCursorSelect();
                return select_item(t);
            }
            break;
        }
    if (busy) return out;
    if (v.row < 0 && (v.what == I_REMOVE || v.what == I_CANCEL)) go_to(I_BACK, 0, 0);
    for (i = 0; i < v.items && !at(&v.item[i]); i++) {}
    if (i == v.items) go_to(I_SLOT, kind() ? 0 : 4, 0);   /* the other device has other rows */
    switch (key) {
    case BINDVIEW_UP: move(0, -1); break;
    case BINDVIEW_DOWN: move(0, 1); break;
    case BINDVIEW_LEFT: move(-1, 0); AudioCursorH(); break;
    case BINDVIEW_RIGHT: move(1, 0); AudioCursorH(); break;
    case BINDVIEW_LEAVE: return BINDVIEW_BACK;
    case BINDVIEW_SELECT:
        for (i = 0; i < v.items; i++)
            if (at(&v.item[i])) {
                Item t = v.item[i];
                return select_item(&t);
            }
        break;
    }
    return out;
}
