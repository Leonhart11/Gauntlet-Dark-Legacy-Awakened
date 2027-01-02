/* Button prompts for the device in use. The game draws its button pictures (BUTTON_X, _TRI, _O, _SQ, _L, _R, _U, _D) in the menu hint
 * bars and in text; on PC those textures show the buttons of the controller the player used last or, on keyboard and mouse, the key or
 * mouse button bound to it. padart.c draws them all. The mouse pointer comes from prompts.png beside the program. */
#define COBJMACROS
#include <windows.h>
#include <wincodec.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gamepad.h"
#include "host.h"
#include "items_pc.h"
#include "menu_pc.h"
#include "padart.h"
#include "prompts.h"
#include "recolor.h"
extern const unsigned char pc_base_color[8];   /* player.c */

int pc_prompt_vk(int which);           /* port/sdk/pad.c: the key that presses this GameCube button (0 A .. 3 Y) on this screen */
int pc_player_style(int player);       /* port/sdk/pad.c: the device this player (1-8) plays with; 0: the one player 1 used last */
int pc_pad_on_deck(int port);          /* port/sdk/pad.c: this player's controller is a Steam Deck's own */
unsigned pc_prompt_pad(int which, int player);     /* ... and the controller button, a GP_ mask */
void pc_vk_name(int vk, char* out, int n);

#define CELL PROMPT_SIZE
#define ATLAS_W (CELL * 8)
#define ATLAS_H (CELL * 8)
#define IC_POINTER 24
static unsigned char* s_atlas;   /* RGBA */
static int s_tried;

static void load_atlas(void) {
    IWICImagingFactory* f = NULL;
    IWICBitmapDecoder* dec = NULL;
    IWICBitmapFrameDecode* fr = NULL;
    IWICFormatConverter* cv = NULL;
    char path[MAX_PATH];
    WCHAR wpath[MAX_PATH];
    UINT w = 0, h = 0;
    if (s_tried) return;
    s_tried = 1;
    host_exe_dir(path, sizeof path - 16);
    strcat(path, "prompts.png");
    MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, MAX_PATH);
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory,
                                (void**)&f)) ||
        FAILED(IWICImagingFactory_CreateDecoderFromFilename(f, wpath, NULL, GENERIC_READ,
                                                            WICDecodeMetadataCacheOnDemand, &dec)) ||
        FAILED(IWICBitmapDecoder_GetFrame(dec, 0, &fr)) || FAILED(IWICImagingFactory_CreateFormatConverter(f, &cv)) ||
        FAILED(IWICFormatConverter_Initialize(cv, (IWICBitmapSource*)fr, &GUID_WICPixelFormat32bppRGBA,
                                              WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(IWICBitmapSource_GetSize((IWICBitmapSource*)cv, &w, &h)) || w != ATLAS_W || h != ATLAS_H) {
        host_log("prompts: no prompts.png beside the program; Windows' own mouse pointer is used\n");
    } else {
        s_atlas = (unsigned char*)malloc(ATLAS_W * ATLAS_H * 4);
        if (s_atlas && FAILED(IWICBitmapSource_CopyPixels((IWICBitmapSource*)cv, NULL, ATLAS_W * 4,
                                                          ATLAS_W * ATLAS_H * 4, s_atlas))) {
            free(s_atlas);
            s_atlas = NULL;
        }
    }
    if (cv) IWICFormatConverter_Release(cv);
    if (fr) IWICBitmapFrameDecode_Release(fr);
    if (dec) IWICBitmapDecoder_Release(dec);
    if (f) IWICImagingFactory_Release(f);
}

int prompt_family(int player) {
    switch (pc_player_style(player)) {
    case PAD_STYLE_KEYBOARD: return PADART_KEYS;
    case PAD_STYLE_PLAYSTATION: return PADART_PS;
    case PAD_STYLE_NINTENDO: return PADART_SWITCH;
    }
    return pc_pad_on_deck(player > 0 ? player - 1 : 0) ? PADART_DECK : PADART_XBOX;
}
const char* prompt_label(int family, unsigned id, char* room, int n) {
    const char* t = padart_label(family, id);
    if (family != PADART_KEYS || (*t && id >= 8 && id < 256)) return t;
    pc_vk_name((int)id, room, n);
    return room;
}

/* the button a prompt stands for on this player's device */
static unsigned prompt_id(int which, int player, int family) {
    static const unsigned pad[4] = {GP_DLEFT, GP_DRIGHT, GP_DUP, GP_DDOWN}, key[4] = {VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN};
    if (which >= PROMPT_LEFT) return (family == PADART_KEYS ? key : pad)[which - PROMPT_LEFT];
    return family == PADART_KEYS ? (unsigned)pc_prompt_vk(which) : pc_prompt_pad(which, player);
}
int prompt_key(int which, int player) {
    int family = prompt_family(player);
    if (pc_player_style(player) == PAD_STYLE_GAMECUBE) return 0;
    return (family + 1) << 24 | (int)prompt_id(which, player, family);
}

int prompt_image(int which, int player, unsigned char* rgba) {
    int family = prompt_family(player), w = CELL, h = CELL, x, y;
    unsigned id;
    float wide;
    char room[48];
    const char* text;
    unsigned char* px;
    if (which < 0 || which >= PROMPT_COUNT || pc_player_style(player) == PAD_STYLE_GAMECUBE) return 0;
    id = prompt_id(which, player, family);
    if (family == PADART_KEYS && which <= PROMPT_Y)
        host_log("prompts: frame %d button %c shows key %d%s\n", host_frame_number(), "ABXY"[which], (int)id, pc_menu_mouse_owned() ? " (menu)" : "");
    text = prompt_label(family, id, room, sizeof room);
    wide = padart_button_wide(family, id, text);   /* these places are square: a wide one is a little lower, its letters narrower */
    if (wide > 1.3f) wide = 1.3f;
    if (wide > 1) h = (int)(CELL / wide);
    else w = (int)(CELL * wide);
    px = (unsigned char*)malloc(w * h * 4);
    if (!px) return 0;
    padart_draw_button(family, id, text, w, h, px);
    memset(rgba, 0, CELL * CELL * 4);
    x = (CELL - w) / 2;
    for (y = 0; y < h; y++) memcpy(rgba + ((y + (CELL - h) / 2) * CELL + x) * 4, px + y * w * 4, w * 4);
    free(px);
    return 1;
}

/* the picture of a button, drawn when it is first shown; w and h: its shape */
int prompt_picture(int family, unsigned id, const char* text, int w, int h) {
    static struct { int family, w, h, used; unsigned id; } made[ICON_BUTTONS];   /* used: the frame it was shown last, 0: free */
    int i, old = 0, pw = ICON_SIZE * w / h, now = host_frame_number() + 1;
    unsigned char* px;
    for (i = 0; i < ICON_BUTTONS; i++) {
        if (made[i].used && made[i].family == family && made[i].id == id && made[i].w == w && made[i].h == h) {
            made[i].used = now;
            return ICON_BUTTON + i;
        }
        if (made[i].used < made[old].used) old = i;
    }
    if (pw < 1 || (px = (unsigned char*)malloc(pw * ICON_SIZE * 4)) == NULL) return ICON_WHITE;
    padart_draw_button(family, id, text, pw, ICON_SIZE, px);
    gfx_icon_picture_size(ICON_BUTTON + old, pw, ICON_SIZE, px);
    free(px);
    made[old].family = family;
    made[old].id = id;
    made[old].w = w;
    made[old].h = h;
    made[old].used = now;
    return ICON_BUTTON + old;
}

/* ---- buttons inside texts ---- */
#define CHAR_FIRST 0x21   /* never a space: texts are parted there */
#define CHARS 94
static struct { int family; unsigned id; float wide; } s_char[CHARS];
static int s_chars;
const char* prompt_text(int family, unsigned id) {
    static char out[8][48];
    static int next;
    char room[48], *t = out[next++ & 7];
    int i;
    for (i = 0; i < s_chars && (s_char[i].family != family || s_char[i].id != id); i++) {}
    if (i == CHARS) {   /* more than anybody has: its name */
        snprintf(t, 48, "%s", prompt_label(family, id, room, sizeof room));
        return t;
    }
    if (i == s_chars) {
        s_char[i].family = family;
        s_char[i].id = id;
        s_char[i].wide = padart_button_wide(family, id, prompt_label(family, id, room, sizeof room));
        s_chars++;
    }
    t[0] = PROMPT_CHAR;
    t[1] = (char)(CHAR_FIRST + i);
    t[2] = 0;
    return t;
}
float prompt_char_wide(int c) { return c >= CHAR_FIRST && c < CHAR_FIRST + s_chars ? s_char[c - CHAR_FIRST].wide : 0; }
int prompt_char_picture(int c) {
    char room[48];
    int i = c - CHAR_FIRST;
    if (i < 0 || i >= s_chars) return 0;
    return ICON_BASE + prompt_picture(s_char[i].family, s_char[i].id, prompt_label(s_char[i].family, s_char[i].id, room, sizeof room),
                                      (int)(s_char[i].wide * 100), 100);
}
const char* prompt_start_text(int player) {
    int family = prompt_family(player);
    if (pc_player_style(player) == PAD_STYLE_GAMECUBE) return NULL;
    return prompt_text(family, family == PADART_KEYS ? VK_RETURN : GP_START);
}
/* "Start" for Xbox: that is also every controller of an unknown make */
const char* prompt_start_word(int player) {
    int family = prompt_family(player);
    if (family == PADART_XBOX || pc_player_style(player) == PAD_STYLE_GAMECUBE) return "Start";
    return padart_label(family, family == PADART_KEYS ? VK_RETURN : GP_START);
}

/* The mouse pointer: a gauntlet with the hero's colour, atlas cells 24-63 (port/tools/gen_cursor_art.py): 4 styles, each
   5 colours simplified for small sizes, then 5 in full detail. Reduced to px x px. The fingertip, at POINT, POINT of the
   128x128 cell, is the spot that clicks and aims. */
#define POINT 6
#define SMALL_PX 80
static HCURSOR make_cursor(int style, int colour, int px) {
    ICONINFO ii;
    BITMAPV5HEADER bh;
    void* bits = NULL;
    HDC dc;
    HBITMAP color, mask;
    HCURSOR cur;
    /* colours 5 to 8 (players 5 to 8) are recoloured from one of 1 to 4, as the heroes are */
    int x, y, cell = IC_POINTER + style * 10 + (px > SMALL_PX) * 5 + (colour > 4 ? pc_base_color[colour - 1] + 1 : colour), ax = (cell % 8) * CELL, ay = (cell / 8) * CELL;
    memset(&bh, 0, sizeof bh);
    bh.bV5Size = sizeof bh;
    bh.bV5Width = px;
    bh.bV5Height = -px;
    bh.bV5Planes = 1;
    bh.bV5BitCount = 32;
    bh.bV5Compression = BI_BITFIELDS;
    bh.bV5RedMask = 0x00FF0000;
    bh.bV5GreenMask = 0x0000FF00;
    bh.bV5BlueMask = 0x000000FF;
    bh.bV5AlphaMask = 0xFF000000;
    dc = GetDC(NULL);
    color = CreateDIBSection(dc, (BITMAPINFO*)&bh, DIB_RGB_COLORS, &bits, NULL, 0);
    ReleaseDC(NULL, dc);
    if (!color || !bits) return NULL;
    for (y = 0; y < px; y++)
        for (x = 0; x < px; x++) { /* the average of the cell's pixels under this one, weighted by their overlap */
            float sum[4] = {0, 0, 0, 0}, step = (float)CELL / px, area = step * step;
            float x0 = x * step, x1 = x0 + step, y0 = y * step, y1 = y0 + step;
            unsigned char* d = (unsigned char*)bits + (y * px + x) * 4;
            int sx, sy, c;
            for (sy = (int)y0; sy < CELL && sy < y1; sy++)
                for (sx = (int)x0; sx < CELL && sx < x1; sx++) {
                    const unsigned char* s = s_atlas + ((ay + sy) * ATLAS_W + ax + sx) * 4;
                    float wx = (x1 < sx + 1 ? x1 : sx + 1) - (x0 > sx ? x0 : sx);
                    float w = wx * ((y1 < sy + 1 ? y1 : sy + 1) - (y0 > sy ? y0 : sy)) * s[3];
                    unsigned char rgb[3] = {s[0], s[1], s[2]};
                    if (colour > 4) recolor_rgb(colour - 1, rgb);
                    for (c = 0; c < 3; c++) sum[c] += rgb[c] * w;
                    sum[3] += w;
                }
            for (c = 0; c < 3; c++) d[2 - c] = (unsigned char)(sum[3] > 0 ? sum[c] / sum[3] + 0.5f : 0); /* BGRA */
            d[3] = (unsigned char)(sum[3] / area + 0.5f);
        }
    mask = CreateBitmap(px, px, 1, 1, NULL);
    memset(&ii, 0, sizeof ii);
    ii.fIcon = FALSE;
    ii.xHotspot = ii.yHotspot = POINT * px / CELL;
    ii.hbmMask = mask;
    ii.hbmColor = color;
    cur = (HCURSOR)CreateIconIndirect(&ii);
    DeleteObject(mask);
    DeleteObject(color);
    return cur;
}

HCURSOR prompt_cursor(int style, int colour, int px) {
    static HCURSOR made[9];
    static int made_as[9];   /* size and style */
    HCURSOR old;
    load_atlas();
    if (!s_atlas) return NULL;
    if (colour < 0 || colour > 8) colour = 0;
    if (px < 32) px = 32;
    if (px > CELL) px = CELL;
    if (style < 0 || style > 3) style = 0;
    if (made[colour] && made_as[colour] == px * 4 + style) return made[colour];
    old = made[colour];
    made[colour] = make_cursor(style, colour, px);
    made_as[colour] = px * 4 + style;
    if (old) { /* the window was resized, or another style picked */
        if (GetCursor() == old) SetCursor(made[colour]);
        DestroyCursor(old);
    }
    return made[colour];
}
