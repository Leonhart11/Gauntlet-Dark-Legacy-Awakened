/* The arcade mode (arcade.h): what the players and the people in the room do, and the drawing.
 * Lengths are in units of a 1920x1080 picture; the art has 4/3 pixels for each, so that it is exact at 2560x1440. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include "arcade.h"
#include "arcade_trim.h"
#include "hdart.h"
#include "host.h"
#include "settings.h"
/* the system's own, not the game's (pc_prelude.h) */
#undef sinf
#undef cosf
#undef atan2f
#undef tanhf
#define sinf __builtin_sinf
#define cosf __builtin_cosf
#define atan2f __builtin_atan2f
#define tanhf __builtin_tanhf

#ifndef GL_COMPRESSED_RGBA_S3TC_DXT5_EXT
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#endif

#define FUNCS(X) \
    X(PFNGLCREATESHADERPROC, glCreateShader) X(PFNGLSHADERSOURCEPROC, glShaderSource) X(PFNGLCOMPILESHADERPROC, glCompileShader) \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv) X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) X(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
    X(PFNGLATTACHSHADERPROC, glAttachShader) X(PFNGLLINKPROGRAMPROC, glLinkProgram) X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
    X(PFNGLUSEPROGRAMPROC, glUseProgram) X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) X(PFNGLUNIFORM1IPROC, glUniform1i) \
    X(PFNGLUNIFORM4FPROC, glUniform4f) X(PFNGLACTIVETEXTUREPROC, glActiveTexture) X(PFNGLBLENDEQUATIONPROC, glBlendEquation) \
    X(PFNGLCOMPRESSEDTEXIMAGE2DPROC, glCompressedTexImage2D) X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap) \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)
#define DECL(type, name) static type a_##name;
FUNCS(DECL)
#define G(name) a_##name

/* ---- reading zlib data ---- (the game's own zlib takes its memory from the level's and never gives it back) */
typedef struct { const unsigned char *in, *end; unsigned long long bits; int have; } Bits;
typedef struct { unsigned short e[32768]; } Codes;   /* the next 15 bits: symbol * 16 + length */
static unsigned need(Bits* b, int n) {   /* looks at the next n bits */
    while (b->have < n) {
        b->bits |= (unsigned long long)(b->in < b->end ? *b->in : 0) << b->have;
        b->in++;
        b->have += 8;
    }
    return (unsigned)(b->bits & ((1u << n) - 1));
}
static unsigned take(Bits* b, int n) {
    unsigned v = need(b, n);
    b->bits >>= n;
    b->have -= n;
    return v;
}
static void codes(Codes* c, const unsigned char* len, int n) {
    unsigned code = 0;
    int l, i, k;
    memset(c, 0, sizeof *c);
    for (l = 1; l <= 15; l++, code <<= 1)
        for (i = 0; i < n; i++)
            if (len[i] == l) {
                unsigned r = 0;
                for (k = 0; k < l; k++) r |= (code >> k & 1) << (l - 1 - k);
                for (; r < 32768; r += 1u << l) c->e[r] = (unsigned short)(i << 4 | l);
                code++;
            }
}
static int symbol(Bits* b, const Codes* c) {
    unsigned e = c->e[need(b, 15)];
    if (!e) return -1;
    b->bits >>= e & 15;
    b->have -= e & 15;
    return e >> 4;
}
static int unpack(unsigned char* out, int size, const unsigned char* in, int len) {   /* 1: exactly size bytes came out */
    static const unsigned short lbase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const unsigned char lmore[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const unsigned short dbase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const unsigned char order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    static Codes lit, dist;
    Bits b = {in + 2, in + len, 0, 0};
    int n = 0, last = 0, i;
    while (!last) {
        unsigned char l[320] = {0};
        int kind;
        if (b.in > b.end + 8) return 0;
        last = take(&b, 1);
        kind = take(&b, 2);
        if (kind == 0) {
            int c;
            take(&b, b.have & 7);
            c = take(&b, 16);
            take(&b, 16);
            while (c-- > 0) { if (n >= size) return 0; out[n++] = (unsigned char)take(&b, 8); }
            continue;
        }
        if (kind == 3) return 0;
        if (kind == 1) {
            for (i = 0; i < 288; i++) l[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            codes(&lit, l, 288);
            memset(l, 5, 30);
            codes(&dist, l, 30);
        } else {
            int nl = take(&b, 5) + 257, nd = take(&b, 5) + 1, nc = take(&b, 4) + 4;
            for (i = 0; i < nc; i++) l[order[i]] = (unsigned char)take(&b, 3);
            codes(&lit, l, 19);
            for (i = 0; i < nl + nd;) {
                int s = symbol(&b, &lit), rep, v = 0;
                if (s < 0) return 0;
                if (s < 16) { l[i++] = (unsigned char)s; continue; }
                if (s == 16) { if (!i) return 0; v = l[i - 1]; rep = 3 + take(&b, 2); }
                else rep = s == 17 ? 3 + (int)take(&b, 3) : 11 + (int)take(&b, 7);
                while (rep-- > 0 && i < nl + nd) l[i++] = (unsigned char)v;
            }
            codes(&lit, l, nl);
            codes(&dist, l + nl, nd);
        }
        for (;;) {
            int s = symbol(&b, &lit), c, d;
            if (s < 0 || b.in > b.end + 8) return 0;
            if (s == 256) break;
            if (s < 256) { if (n >= size) return 0; out[n++] = (unsigned char)s; continue; }
            if (s > 285) return 0;
            c = lbase[s - 257] + take(&b, lmore[s - 257]);
            s = symbol(&b, &dist);
            if (s < 0 || s > 29) return 0;
            d = dbase[s] + take(&b, s < 2 ? 0 : (s >> 1) - 1);
            if (d > n || n + c > size) return 0;
            for (; c > 0; c--, n++) out[n] = out[n - d];
        }
    }
    return n == size;
}

/* ---- the pictures ---- */
#define ART 0.75f                /* units per pixel of the art */
typedef struct Pic {
    char name[9];
    short x, y, w, h, fx, fy, dist, bc;
    int at, len, raw;
    GLuint a, b;                 /* the light of the room, the light of the tube */
    int bad;
} Pic;
/* the scenes, each with a file of its own (pak_open): the arcade and the friend's room (arcade_home.h). The last sign of a
   tag is its version, the same as in pack.py and pack_home.py: this code and those files belong together */
typedef struct Pak {
    const char* file; const wchar_t* wfile; const char* tag;
    int state, n;                /* state: 0 not looked for, 1 there, -1 not */
    int place, wrong;            /* the next place to look in; a file that is no good was seen */
    FILE* f;
    Pic* pics;
} Pak;
static Pak s_paks[2] = {{"arcade.pak", L"arcade.pak", "GDLARC3"}, {"home.pak", L"home.pak", "GDLHOM2"}}, *s_pak = s_paks;
static int s_at = -1;            /* the scene that is ready to be drawn: 0 the arcade, 1 the friend's room */
#define HOME (g_gfx.arcade == 2)
#define WIDE (HOME && g_gfx.widescreen)   /* the friend has a wide television too */

/* the list of pictures; 0: another version's file, or not a whole one */
static int pak_read(Pak* k) {
    char head[12];
    long size;
    int i;
    if (fseek(k->f, 0, SEEK_END) || (size = ftell(k->f)) < 0 || fseek(k->f, 0, SEEK_SET)) return 0;
    if (fread(head, 1, 12, k->f) != 12 || memcmp(head, k->tag, 8)) return 0;
    memcpy(&k->n, head + 8, 4);
    if (k->n <= 0 || k->n >= 4096 || (k->pics = calloc(k->n, sizeof *k->pics)) == NULL) return 0;
    for (i = 0; i < k->n; i++) {
        unsigned char e[36];
        Pic* p = &k->pics[i];
        if (fread(e, 1, 36, k->f) != 36) return 0;
        memcpy(p->name, e, 8);
        memcpy(&p->x, e + 8, 16);
        memcpy(&p->at, e + 24, 12);
        if (p->at < 0 || p->len < 0 || p->raw < 0 || p->at > size || p->len > size - p->at) return 0;   /* cut off */
    }
    return 1;
}
/* "Scenes" in the HQ art's folder, then beside the program (hdart_place); the first good one counts */
static void pak_open(Pak* k) {
    static const char* const where[4] = {"Scenes in the HQ art's own folder", "HQ Assets\\Scenes", "HD Assets\\Scenes", "the program's folder"};
    wchar_t path[MAX_PATH + 40];
    UINT mode;
    if (k->state) return;
    mode = SetErrorMode(SEM_FAILCRITICALERRORS);   /* no "insert a disk" window for a drive that is gone */
    while (!k->state && k->place < 4) {
        int at = k->place++;
        if (!hdart_place(at, path, MAX_PATH)) continue;
        if (at < 3) wcscat(path, L"Scenes\\");
        wcscat(path, k->wfile);
        k->f = _wfopen(path, L"rb");
        if (!k->f) continue;
        if (pak_read(k)) {
            k->state = 1;
            host_log("arcade: %s found in %s\n", k->file, where[at]);
            break;
        }
        host_log("arcade: %s in %s is damaged or does not belong to this version of the game\n", k->file, where[at]);
        k->wrong = 1;
        fclose(k->f);
        k->f = NULL;
        free(k->pics);
        k->pics = NULL;
        k->n = 0;
    }
    if (!k->state) k->state = -1;
    SetErrorMode(mode);
}
int arcade_there(int scene) {
    if (scene < 1 || scene > 2) return 0;
    pak_open(&s_paks[scene - 1]);
    return s_paks[scene - 1].state == 1;
}
void arcade_look_again(void) {
    int i;
    for (i = 0; i < 2; i++) {
        if (s_paks[i].state != -1) continue;
        s_paks[i].state = s_paks[i].place = s_paks[i].wrong = 0;
        if (s_at == i) s_at = -1;   /* it could not be shown: from the start */
    }
}
int arcade_wrong(int scene) { return !arcade_there(scene) && scene > 0 && scene < 3 && s_paks[scene - 1].wrong; }

static void tex_new(GLuint* t, int filter) {
    glGenTextures(1, t);
    glBindTexture(GL_TEXTURE_2D, *t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}
static Pic* pic(const char* name) {
    int i;
    for (i = 0; i < s_pak->n; i++)
        if (!strcmp(s_pak->pics[i].name, name)) return &s_pak->pics[i];
    return NULL;
}
static int s_loaded_now;         /* pictures read for this frame */
/* a picture's bytes as they are in the pak, to be freed; NULL: they can't be read */
static unsigned char* pic_bytes(const Pic* p) {
    unsigned char *z = malloc(p->len), *raw = malloc(p->raw + 16);
    if (z && raw && !fseek(s_pak->f, p->at, SEEK_SET) && fread(z, 1, p->len, s_pak->f) == (size_t)p->len && unpack(raw, p->raw, z, p->len)) {
        free(z);
        return raw;
    }
    free(z);
    free(raw);
    return NULL;
}
static void trim_fur(const Pic* p, unsigned char* raw) {   /* arcade_trim.h */
    char name[9];
    const Pic* like = arcade_trim_like(p->name, name) ? pic(name) : NULL;
    unsigned char* outline = like && p->bc == 1 && like->bc == 1 ? pic_bytes(like) : NULL;
    if (outline) {
        TrimPic to = {raw, p->x, p->y, p->w, p->h}, from = {outline, like->x, like->y, like->w, like->h};
        arcade_trim(&to, &from);
    }
    free(outline);
}
static int load(Pic* p) {
    unsigned char* raw;
    int n, k;
    if (!p || p->bad) return 0;
    if (p->a) return 1;
    n = p->raw;
    raw = pic_bytes(p);
    p->bad = 1;
    if (raw) {
        trim_fur(p, raw);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        for (k = 0; k < 2 && p->bc == 3; k++) {    /* a wide view without alpha: every byte is the step from the pixel on its left */
            unsigned char* o = raw + k * (n / 2);
            int i, m = p->w * 3;
            for (i = 0; i < n / 2; i++)
                if (i % m > 2) o[i] = (unsigned char)(o[i] + o[i - 3]);
            tex_new(k ? &p->b : &p->a, GL_LINEAR_MIPMAP_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, p->w, p->h, 0, GL_RGB, GL_UNSIGNED_BYTE, o);
            G(glGenerateMipmap)(GL_TEXTURE_2D);
        }
        for (k = 0; k < 2 && p->bc != 3; k++) {
            tex_new(k ? &p->b : &p->a, GL_LINEAR);
            if (p->bc) G(glCompressedTexImage2D)(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, p->w, p->h, 0, n / 2, raw + k * (n / 2));
            else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, p->w, p->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, raw + k * (n / 2));
        }
        p->bad = 0;
    } else host_log("arcade: picture %s cannot be read\n", p->name);
    free(raw);
    s_loaded_now++;
    return !p->bad;
}

/* ---- shaders ---- */
static const char* VS =
    "#version 330 core\n"
    "uniform vec4 uAt;\n"    /* corners in clip space */
    "uniform vec4 uUv;\n"
    "out vec2 vUv;\n"
    "void main() {\n"
    "  vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1);\n"
    "  vUv = mix(uUv.xy, uUv.zw, q);\n"
    "  gl_Position = vec4(mix(uAt.xy, uAt.zw, q), 0.0, 1.0);\n"
    "}\n";
#define COMMON \
    "#version 330 core\n" \
    "in vec2 vUv; out vec4 oCol;\n" \
    "uniform sampler2D uA, uB, uPic, uLit;\n" \
    "vec3 lin(vec3 c) { return pow(max(c, 0.0), vec3(2.2)); }\n" \
    "vec3 enc(vec3 c) { return pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2)); }\n"
/* a picture of the pak: both lights, then the sleeve's and the skin's color */
static const char* PIC_FS = COMMON
    "uniform vec4 uShirt, uSkin;\n"      /* w: how strong the room's light is; how strong the tube's */
    "uniform vec4 uTube;\n"              /* the tube's light: its own color, or w > 0: from the game's picture, as far apart as w */
    "uniform vec4 uOut;\n"               /* alpha, darker all over, 0, 0 */
    "void main() {\n"
    "  vec4 a = texture(uA, vUv), b = texture(uB, vUv);\n"
    "  vec3 g = uTube.rgb;\n"
    "  if (uTube.w > 0.0) {\n"           /* what is on the left of the picture lights the left of the cabinet more */
    "    float x = clamp(0.5 + (vUv.x * uTube.y + uTube.x - 0.5) * 0.7, 0.05, 0.95);\n"
    "    g = texture(uLit, vec2(x, 0.32)).rgb * 0.6 + (texture(uLit, vec2(0.25)).rgb + texture(uLit, vec2(0.75)).rgb + texture(uLit, vec2(0.25, 0.75)).rgb + texture(uLit, vec2(0.75, 0.25)).rgb) * 0.1;\n"
    "    g = g * uTube.w; g = g / (1.0 + 0.45 * max(g.r, max(g.g, g.b)));\n"
    "  }\n"
    "  vec3 t = b.a < 0.5 ? mix(uShirt.rgb, uSkin.rgb, b.a * 2.0) : mix(uSkin.rgb, vec3(1.0), b.a * 2.0 - 1.0);\n"
    "  vec3 c = (lin(a.rgb) * uShirt.w + lin(b.rgb) * uSkin.w * g) * t * uOut.y;\n"
    "  c = c / (1.0 + 0.18 * c);\n"
    "  oCol = vec4(enc(c) * a.a, a.a) * uOut.x;\n"
    "}\n";
/* the tube and the moulded frame around it, seen from the front. vUv: units from the tube's middle, y down */
static const char* CRT_FS = COMMON
    "uniform vec4 uTube;\n"              /* half size of the glass, half size of the frame's opening */
    "uniform vec4 uShirt;\n"             /* pixels per unit, lines, time, curved */
    "uniform vec4 uSkin;\n"              /* lines shown, how far the frame reaches down, how dark the picture still is (just turned on), 0 */
    "float box(vec2 p, vec2 h, float r) { vec2 q = abs(p) - h + r; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r; }\n"
    "vec3 pic(vec2 u, float l) { return lin(textureLod(uPic, vec2(u.x * 0.5 + 0.5, 0.5 - u.y * 0.5), l).rgb); }\n"
    "void main() {\n"
    "  vec2 h = uTube.xy, p = vUv, q = p / h;\n"
    "  vec2 c = uShirt.w > 0.5 ? q * (1.0 + vec2(0.040, 0.056) * q.yx * q.yx + 0.014 * dot(q, q) - 0.014) : q;\n"   /* the glass bulges toward us */
    "  float d = box(c * h, h, uShirt.w > 0.5 ? 17.0 : 5.0);\n"
    "  vec3 o;\n"
    "  vec3 room = lin(textureLod(uA, vec2(0.5 - q.x * 0.20, 0.42 + q.y * 0.26), 4.6).rgb);\n"
    /* the picture: the electron beam, the color stripes, light spreading in the glass */
    "  vec2 e = vec2(0.0011, 0.0) * (0.4 + dot(c, c));\n"
    "  vec3 s = vec3(pic(c + e, 0.0).r, pic(c, 0.0).g, pic(c - e, 0.0).b);\n"
    "  s = mix(s, 0.5 * (pic(c + vec2(0.0022, 0.0), 0.0) + pic(c - vec2(0.0022, 0.0), 0.0)), 0.35);\n"
    "  float lum = max(s.r, max(s.g, s.b));\n"
    "  if (uSkin.x > 0.5) {\n"
    "    float f = fract((c.y * 0.5 + 0.5) * uShirt.y) - 0.5, w = mix(0.23, 0.40, sqrt(clamp(lum, 0.0, 1.0)));\n"
    "    float beam = exp(-f * f / (2.0 * w * w)); beam += exp(-(1.0 - abs(f)) * (1.0 - abs(f)) / (2.0 * w * w));\n"
    "    s *= mix(1.0, beam * 1.36, 0.88);\n"
    "    float px = gl_FragCoord.x, m = mod(floor(px), 3.0);\n"     /* red, green and blue stripes, offset every few lines */
    "    vec3 k = m < 0.5 ? vec3(1.0, 0.66, 0.66) : m < 1.5 ? vec3(0.66, 1.0, 0.66) : vec3(0.66, 0.66, 1.0);\n"
    "    s *= k * 1.28;\n"
    "  }\n"
    "  s = (s * 1.85 + pic(c, 3.5) * 0.10 + pic(c, 5.5) * 0.09) * (1.0 - uSkin.z);\n"
    "  s *= 1.0 - 0.30 * pow(clamp(dot(c, c) * 0.5, 0.0, 1.0), 1.6);\n"
    "  s += vec3(0.0030, 0.0032, 0.0040);\n"                         /* gray glass, never quite black */
    "  s = 1.0 - exp(-s * 1.30);\n"
    /* the frame stands in front of the glass: it shades its edge, most at the top */
    "  float up = clamp(-c.y, 0.0, 1.0) * step(abs(c.x) * h.x - h.x, abs(c.y) * h.y - h.y + 4.0);\n"
    "  s *= mix(1.0, smoothstep(-1.0, 20.0 + 20.0 * up, -d), 0.55 + 0.27 * up);\n"
    /* the room in the curved glass, and one lamp */
    "  float rim = pow(clamp(length(c) * 0.72, 0.0, 1.0), 3.0);\n"
    "  s += room * (0.004 + 0.045 * rim);\n"
    "  vec2 g = (c - vec2(-0.56, -0.73)) * mat2(0.95, 0.30, -0.30, 0.95) / vec2(0.26, 0.060);\n"
    "  s += vec3(1.0, 0.72, 0.85) * 0.022 * exp(-pow(dot(g, g), 1.4));\n"
    "  g = (c - vec2(0.66, -0.80)) / vec2(0.13, 0.030); s += vec3(0.5, 0.8, 1.0) * 0.012 * exp(-pow(dot(g, g), 1.4));\n"
    /* the frame: four slopes of dark plastic, going back to the glass, with the picture mirrored in them */
    "  vec2 lo = -uTube.zw, hi = vec2(uTube.z, uSkin.y);\n"
    "  vec4 r4 = vec4((-h.x - p.x) / (-h.x - lo.x), (p.x - h.x) / (hi.x - h.x), (-h.y - p.y) / (-h.y - lo.y), (p.y - h.y) / (hi.y - h.y));\n"
    "  float t = max(max(r4.x, r4.y), max(r4.z, r4.w));\n"
    "  vec4 on = smoothstep(-0.05, 0.05, r4 - vec4(max(r4.y, max(r4.z, r4.w)), max(r4.x, max(r4.z, r4.w)), max(r4.w, max(r4.x, r4.y)), max(r4.z, max(r4.x, r4.y))));\n"
    "  on /= max(dot(on, vec4(1.0)), 0.001); t = clamp(t, 0.0, 1.0);\n"
    "  float face = dot(on, vec4(0.0095, 0.0110, 0.0030, 0.0200));\n"
    "  vec2 mir = clamp(c, -1.0, 1.0) * 2.0 - c * 1.0; mir = clamp(mir * (1.0 - 0.10 * t), -1.0, 1.0);\n"
    "  float grain = fract(sin(dot(floor(p * 1.6), vec2(12.9898, 78.233))) * 43758.5453) - 0.5;\n"
    "  float lip = smoothstep(0.80, 0.88, t), deep = mix(0.10 + 0.75 * t * t, 1.5, lip);\n"      /* a long slope into the dark, and the flat edge around it */
    "  vec3 z = (vec3(0.9, 0.92, 1.0) * face * deep + room * face * 3.0 * t) * (1.0 + 0.25 * grain);\n"
    "  z += (pic(mir, 3.4) * 0.20 * pow(1.0 - t, 3.2) + pic(mir * 0.9, 5.5) * 0.15 * (1.0 - 0.90 * t)) * (1.0 - 0.8 * lip) * dot(on, vec4(1.0, 1.0, 0.85, 1.25)) * (1.0 + 0.3 * grain);\n"
    "  z *= smoothstep(-0.5, 5.0, d) * 0.9 + 0.1;\n"                 /* the gap where the glass meets the plastic */
    "  z *= 1.0 - 0.55 * exp(-pow((t - 0.79) * 26.0, 2.0));\n"
    "  z += vec3(0.022, 0.023, 0.029) * exp(-pow((t - 0.86) * 34.0, 2.0)) * dot(on, vec4(0.8, 0.9, 0.35, 1.3));\n"
    "  float aa = 0.6 / uShirt.x;\n"
    "  o = mix(s, z, smoothstep(-aa, aa, d));\n"
    "  oCol = vec4(enc(o), 1.0);\n"
    "}\n";
/* soft light and shade. vUv: -1 to 1 */
static const char* SOFT_FS = COMMON
    "uniform vec4 uShirt;\n"             /* color, strength */
    "uniform vec4 uTube;\n"              /* 0 a round patch, 1 light from the picture, 2 the room's dark edges and haze, 3 dark downward, 4 a glint, 5 a glow, 6 the picture small (light_tick), 7 snow (vUv: units) */
    "uniform vec4 uSkin;\n"              /* half size of the tube against the patch, time */
    "void main() {\n"
    "  vec2 q = vUv;\n"
    "  if (uTube.x < 0.5) { float a = uShirt.w * smoothstep(1.0, 0.0, length(q)); oCol = vec4(uShirt.rgb * a, a); }\n"
    "  else if (uTube.x > 6.5) {\n"
    "    float a = 0.0;\n"
    "    for (int i = 0; i < 3; i++) {\n"
    "      float k = 34.0 - 9.0 * float(i); vec2 p = q; p.y -= uSkin.z * (46.0 - 11.0 * float(i)); p.x += 9.0 * sin(uSkin.z * 0.5 + q.y * 0.012 + float(i) * 2.0) + 71.0 * float(i);\n"
    "      vec2 n = floor(p / k), f = p / k - n; vec3 h = fract(sin(vec3(dot(n, vec2(127.1, 311.7)), dot(n, vec2(269.5, 183.3)), dot(n, vec2(419.2, 371.9)))) * 43758.5453);\n"
    "      if (h.z < 0.55) a += smoothstep(0.10, 0.03, length(f - 0.2 - 0.6 * h.xy)) * (1.0 - 0.25 * float(i));\n"
    "    }\n"
    "    oCol = vec4(uShirt.rgb * uShirt.w * a, 0.0);\n"
    "  }\n"
    "  else if (uTube.x > 5.5) oCol = vec4(lin(textureLod(uPic, q * 0.5 + 0.5, 7.0).rgb) * uShirt.w, uShirt.w);\n"
    "  else if (uTube.x > 4.5) { float a = uShirt.w * pow(smoothstep(1.0, 0.0, length(q)), 2.0); oCol = vec4(uShirt.rgb * a, 0.0); }\n"
    "  else if (uTube.x > 3.5) {\n"          /* a glint */
    "    vec2 e = abs(q); float f = exp(-e.x * 5.0 - e.y * 60.0) + exp(-e.y * 5.0 - e.x * 60.0) + 0.7 * exp(-length(q) * 14.0);\n"
    "    oCol = vec4(uShirt.rgb * uShirt.w * f * smoothstep(1.0, 0.6, max(e.x, e.y)), 0.0);\n"
    "  } else if (uTube.x < 1.5) {\n"
    "    vec2 n = clamp(q, -uSkin.xy, uSkin.xy), e = (q - n) * vec2(1.25, 1.0);\n"
    "    vec3 c = pow(texture(uLit, vec2(n.x / uSkin.x * 0.42 + 0.5, 0.5 - n.y / uSkin.y * 0.42)).rgb, vec3(1.0 / 2.2));\n"
    "    float f = exp(-length(e) * 6.0) * smoothstep(1.0, 0.75, max(abs(q.x), abs(q.y))) * smoothstep(0.0, 0.03, length(e));\n"
    "    oCol = vec4(c * f * uShirt.w, 0.0);\n"
    "  } else if (uTube.x > 2.5) oCol = vec4(0.0, 0.0, 0.0, smoothstep(-1.0, -0.93, q.y));\n"
    "  else {\n"
    "    float n = fract(sin(dot(gl_FragCoord.xy + uSkin.z, vec2(12.9898, 78.233))) * 43758.5453) - 0.5;\n"
    "    float a = uShirt.w * smoothstep(0.35, 1.55, length(q * vec2(0.95, 1.05)));\n"
    "    vec3 h = uShirt.rgb * (1.0 - 0.6 * abs(q.x)) * smoothstep(1.0, -0.9, abs(q.y + 0.45));\n"
    "    oCol = vec4(max(h * (1.0 - a) + n * 0.012, 0.0), a);\n"
    "  }\n"
    "}\n";
typedef struct Prog { GLuint id; GLint at, uv, shirt, skin, tube, out; } Prog;
static Prog s_pic_p, s_crt_p, s_soft_p;
static GLuint s_vao, s_pic_fbo, s_pic_tex, s_lit_fbo, s_lit_tex;   /* lit: the picture's light, LIT_W x LIT_H, slow */
#define LIT_W 10
#define LIT_H 8
#define PIC_W (WIDE ? 1706 : 1280)
static int s_pic_have;            /* how wide the texture is now */
#define PIC_H 960
static int s_gl;                 /* 0 not tried, 1 ready, -1 no */

static GLuint shader(GLenum kind, const char* text) {
    GLuint s = G(glCreateShader)(kind);
    GLint ok = 0;
    G(glShaderSource)(s, 1, &text, NULL);
    G(glCompileShader)(s);
    G(glGetShaderiv)(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        G(glGetShaderInfoLog)(s, sizeof log, NULL, log);
        host_log("arcade: shader: %s\n", log);
    }
    return s;
}
static int program(Prog* p, const char* fs) {
    GLint ok = 0;
    p->id = G(glCreateProgram)();
    G(glAttachShader)(p->id, shader(GL_VERTEX_SHADER, VS));
    G(glAttachShader)(p->id, shader(GL_FRAGMENT_SHADER, fs));
    G(glLinkProgram)(p->id);
    G(glGetProgramiv)(p->id, GL_LINK_STATUS, &ok);
    if (!ok) return 0;
    G(glUseProgram)(p->id);
    G(glUniform1i)(G(glGetUniformLocation)(p->id, "uA"), 0);
    G(glUniform1i)(G(glGetUniformLocation)(p->id, "uB"), 1);
    G(glUniform1i)(G(glGetUniformLocation)(p->id, "uPic"), 2);
    G(glUniform1i)(G(glGetUniformLocation)(p->id, "uLit"), 3);
    G(glUniform1i)(G(glGetUniformLocation)(p->id, "uX0"), 4);      /* arcade_home.h's */
    G(glUniform1i)(G(glGetUniformLocation)(p->id, "uX1"), 5);
    G(glUniform1i)(G(glGetUniformLocation)(p->id, "uX2"), 6);
    G(glUniform1i)(G(glGetUniformLocation)(p->id, "uX3"), 7);
    p->at = G(glGetUniformLocation)(p->id, "uAt");
    p->uv = G(glGetUniformLocation)(p->id, "uUv");
    p->shirt = G(glGetUniformLocation)(p->id, "uShirt");
    p->skin = G(glGetUniformLocation)(p->id, "uSkin");
    p->tube = G(glGetUniformLocation)(p->id, "uTube");
    p->out = G(glGetUniformLocation)(p->id, "uOut");
    return 1;
}
static void bg_mips(Pic* p) {
    glBindTexture(GL_TEXTURE_2D, p->a);
    G(glGenerateMipmap)(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
}
/* recordings: w channels of 16 bit at 32000 Hz (the game's own rate). They stay in memory */
static void sounds(void) {
    static int have[ARC_RECS];
    static const char* const names[ARC_RECS] = {"sroom", "scoin", "sclap"};
    int i;
    for (i = 0; i < ARC_RECS; i++) {
        Pic* p = pic(names[i]);
        unsigned char* raw;
        if (!p || p->bc != 2 || p->w < 1 || have[i]) continue;
        raw = pic_bytes(p);
        if (raw) { have[i] = 1; arcade_recording(i, (const short*)raw, p->raw / 2 / p->w, p->w); }
    }
}
static void pic_size(void) {      /* s_pic_tex is bound */
    s_pic_have = PIC_W;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, s_pic_have, PIC_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    G(glGenerateMipmap)(GL_TEXTURE_2D);
}
static int gl_ready(void) {
    GLint n = 0;
    if (s_gl) return s_gl > 0;
    s_gl = -1;
#define GET(type, name) a_##name = (type)wglGetProcAddress(#name); if (!a_##name) { host_log("arcade: missing %s\n", #name); return 0; }
    FUNCS(GET)
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &n);
    if (n < 4096) return 0;
    if (!program(&s_pic_p, PIC_FS) || !program(&s_crt_p, CRT_FS) || !program(&s_soft_p, SOFT_FS)) { host_log("arcade: the shaders do not work\n"); return 0; }
    G(glGenVertexArrays)(1, &s_vao);
    tex_new(&s_pic_tex, GL_LINEAR_MIPMAP_LINEAR);
    pic_size();
    G(glGenFramebuffers)(1, &s_pic_fbo);
    G(glBindFramebuffer)(GL_FRAMEBUFFER, s_pic_fbo);
    G(glFramebufferTexture2D)(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_pic_tex, 0);
    tex_new(&s_lit_tex, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, LIT_W, LIT_H, 0, GL_RGBA, GL_FLOAT, NULL);
    G(glGenFramebuffers)(1, &s_lit_fbo);
    G(glBindFramebuffer)(GL_FRAMEBUFFER, s_lit_fbo);
    G(glFramebufferTexture2D)(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_lit_tex, 0);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    return s_gl = 1;
}
static int scene_start(void);
static int gl_start(void) { return arcade_there(g_gfx.arcade) && gl_ready() && scene_start(); }
unsigned arcade_picture(int* w, int* h) {
    if (!gl_start()) return 0;
    if (s_pic_have != PIC_W) {
        glBindTexture(GL_TEXTURE_2D, s_pic_tex);
        pic_size();
    }
    *w = PIC_W;
    *h = PIC_H;
    return s_pic_fbo;
}
unsigned arcade_picture_texture(void) { return s_pic_tex; }
int arcade_wide(void) { return WIDE; }
int arcade_on(void) { return arcade_there(g_gfx.arcade) && s_gl >= 0; }

/* ---- where things are ---- */
/* the glass, in a cabinet's or television's own 1920x1080 picture: middle, half size; the opening it is seen through: half width, top, bottom */
static const struct { float x, y, hw, hh, hole, top, bottom; } s_tube[3] = {{960, 594, 234, 175.5f, 290, 386, 802}, {960, 425, 285, 213.75f, 303, 193.5f, 656.5f}, {960, 425, 380, 213.75f, 391.5f, 193.5f, 656.5f}};
#define TUBE (HOME + WIDE)
#define TUBE_X s_tube[TUBE].x
#define TUBE_Y s_tube[TUBE].y
#define TUBE_HW s_tube[TUBE].hw
#define TUBE_HH s_tube[TUBE].hh
#define HOLE_X s_tube[TUBE].hole
#define HOLE_T s_tube[TUBE].top
#define HOLE_B s_tube[TUBE].bottom
static float s_scale = 1, s_left, s_top;   /* pixels per unit, the picture's corner in the window */
static float s_two;              /* 0 one cabinet, 1 two; in the friend's room 0 up to four players, 1 eight */
static double s_now, s_dt;
static int s_ww, s_wh;
static float ease(float t) { return t <= 0 ? 0 : t >= 1 ? 1 : t * t * (3 - 2 * t); }
static void place(int w, int h) {
    float units;
    s_ww = w;
    s_wh = h;
    if (HOME) {                  /* a camera that goes back a little for more than four, and never past the room's picture */
        float t = ease(s_two);
        units = 1080 + 760 * t;
        s_scale = h / (1080 + 110 * t);
        if (w / s_scale < units) s_scale = w / units;
        if (s_two > 0 && h / s_scale > 1350) s_scale = h / 1350.0f;   /* a narrow window: the players sit closer (home_places) */
        if (w / s_scale > 3590) s_scale = w / 3590.0f;
        s_left = w * 0.5f - 960 * s_scale;
        if (s_left > 400 * s_scale) s_left = 400 * s_scale;
        if (s_left < w - 3200 * s_scale) s_left = w - 3200 * s_scale;
        s_top = h - 1080 * s_scale;
        return;
    }
    s_scale = h / 1080.0f;
    units = 1000 + 980 * ease(s_two);
    if (w / s_scale < units) s_scale = w / units;
    s_left = (w - 1920 * s_scale) / 2;
    s_top = 0;
}
static float cab_x(int cab) {    /* how far a cabinet is from the middle */
    float t = ease(s_two);
    if (HOME) return 0;
    return cab == 0 ? -500 * t : 1500 - 1000 * t;
}
void arcade_rect(int w, int h, int* x, int* y, int* pw, int* ph) {
    place(w, h);
    *x = (int)(s_left + (TUBE_X - TUBE_HW + cab_x(0)) * s_scale + 0.5f);
    *y = (int)(s_top + (TUBE_Y - TUBE_HH) * s_scale + 0.5f);
    *pw = (int)(2 * TUBE_HW * s_scale + 0.5f);
    *ph = (int)(2 * TUBE_HH * s_scale + 0.5f);
}
int arcade_mouse(int w, int h, int mx, int my, float* u, float* v) {
    float x, y, k = 1;
    int cab;
    place(w, h);
    x = (mx - s_left) / s_scale;
    cab = !HOME && s_two > 0.5f && x > 960;
    x = (x - TUBE_X - cab_x(cab)) / TUBE_HW;
    y = ((my - s_top) / s_scale - TUBE_Y) / TUBE_HH;
    if (g_gfx.arcade_curve) k = 1 + 0.014f * (x * x + y * y) - 0.014f;   /* as in CRT_FS */
    *u = 0.5f + 0.5f * x * (k + (g_gfx.arcade_curve ? 0.040f * y * y : 0));
    *v = 0.5f + 0.5f * y * (k + (g_gfx.arcade_curve ? 0.056f * x * x : 0));
    return *u >= 0 && *u <= 1 && *v >= 0 && *v <= 1;
}

/* ---- colors ---- */
typedef struct Rgb { float r, g, b; } Rgb;
static Rgb rgb(int hex, float k) {   /* 0xRRGGBB on the screen to light; k: the clay's own brightness is taken out */
    Rgb c;
    c.r = powf((hex >> 16 & 255) / 255.0f, 2.2f) * k;
    c.g = powf((hex >> 8 & 255) / 255.0f, 2.2f) * k;
    c.b = powf((hex & 255) / 255.0f, 2.2f) * k;
    return c;
}
/* yellow, blue, red, green, teal, purple, orange, white: the player colors */
static const int s_shirts[8] = {0xF0B818, 0x2448DC, 0xD21C1C, 0x1E9A34, 0x18AFA4, 0x7C2CB4, 0xF0601C, 0xE4E2DC};
/* read off the heroes' own faces and hands on the disc, by hero and by the four costumes (yellow, blue, red, green) */
static const int s_skins[17][4] = {
    {0x68442E, 0xB07050, 0xB07050, 0xB07050}, {0x84523A, 0xC88E70, 0xDC9C78, 0xDCA882}, {0x5C3A28, 0xD8A880, 0xC8987A, 0xDEB088}, {0x543422, 0xDCAC88, 0x9A6446, 0xD0A080},
    {0x5A3826, 0xC48E6A, 0xB87C58, 0xC48E6A}, {0x7A4A32, 0xD8AC88, 0xDCB08A, 0xA87A56}, {0x64402C, 0xDCA078, 0xDCA67E, 0xD4A684}, {0x583624, 0xD0A07C, 0xE0AE88, 0xC89C74},
    {0x6C4830, 0x6C4830, 0x6C4830, 0x6C4830}, {0xDAA27C, 0xDAA27C, 0xDAA27C, 0xDAA27C}, {0x3C3C46, 0x3C3C46, 0x3C3C46, 0x3C3C46}, {0xD88434, 0xD88434, 0xD88434, 0xD88434},   /* minotaur, falconess, jackal, tigress */
    {0x8C8E3C, 0x8C8E3C, 0x8C8E3C, 0x8C8E3C}, {0xD4DCD8, 0xD4DCD8, 0xD4DCD8, 0xD4DCD8}, {0x48A488, 0x48A488, 0x48A488, 0x48A488}, {0x7C5838, 0x7C5838, 0x7C5838, 0x7C5838},   /* ogre, unicorn, medusa, hyena */
    {0xDCB08E, 0xDCB08E, 0xDCB08E, 0xDCB08E}};                                                                                                                             /* Sumner */
static const unsigned char s_woman[17] = {0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0};
static const unsigned char s_base[8] = {0, 1, 2, 3, 3, 1, 2, 0};   /* the costume colors 4-7 are made from (pc_base_color) */
/* whose hands: 0 a man's, 1 a woman's, 2-9 minotaur, falconess, jackal, tigress, ogre, unicorn, medusa, hyena */
#define KINDS 10
static int hand_kind(const ArcHero* h) { return h->cls >= 8 && h->cls < 16 ? h->cls - 6 : h->cls >= 0 && h->cls < 17 && s_woman[h->cls]; }
static Rgb hero_shirt(const ArcHero* h) { return rgb(s_shirts[h->colour & 7], 1.5f); }
static Rgb hero_skin(const ArcHero* h) { return rgb(s_skins[h->cls >= 0 && h->cls < 17 ? h->cls : 0][s_base[h->colour & 7]], 1.45f); }

/* ---- drawing ---- */
/* No light flickers here, on purpose: the room's is still, and the picture's light on the cabinet follows the game slowly (light_tick) */
static void quad(const Prog* p, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1) {   /* window pixels, y down */
    G(glUniform4f)(p->at, x0 / s_ww * 2 - 1, 1 - y0 / s_wh * 2, x1 / s_ww * 2 - 1, 1 - y1 / s_wh * 2);
    G(glUniform4f)(p->uv, u0, v0, u1, v1);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
static void bind(int unit, GLuint t) {
    G(glActiveTexture)(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, t);
}
/* a picture of the pak, x and y in units from its place (cabinet art: from the cabinet's own picture) */
static void draw_at(Pic* p, float x0, float y0, float x1, float y1, int flip, Rgb shirt, Rgb skin, float room, float tube, float gx, float gw, float glow, float alpha, float dark) {
    if (!load(p)) return;
    bind(0, p->a);
    bind(1, p->b);
    G(glUniform4f)(s_pic_p.shirt, shirt.r, shirt.g, shirt.b, room);
    G(glUniform4f)(s_pic_p.skin, skin.r, skin.g, skin.b, tube);
    if (glow > 0) G(glUniform4f)(s_pic_p.tube, gx, gw, 0, glow);
    else G(glUniform4f)(s_pic_p.tube, 1, 1, 1, 0);
    G(glUniform4f)(s_pic_p.out, alpha, dark, 0, 0);
    quad(&s_pic_p, x0, y0, x1, y1, flip ? 1.0f : 0.0f, 0, flip ? 0.0f : 1.0f, 1);
}
#define CAB_ROOM 0.55f          /* the lamps on the cabinet and the hands */
#define TUBE_LIGHT 3.0f          /* how much the picture lights the cabinet and the hands */
static void cab_pic(Pic* p, int cab, float dx, float dy, Rgb shirt, Rgb skin) {
    float x, y, w, h;
    if (!p) return;
    x = p->x * ART + cab_x(cab) + dx;
    y = p->y * ART + dy;
    w = p->w * ART;
    h = p->h * ART;
    if (s_left + (x + w) * s_scale < 0 || s_left + x * s_scale > s_ww) return;
    draw_at(p, s_left + x * s_scale, s_top + y * s_scale, s_left + (x + w) * s_scale, s_top + (y + h) * s_scale, 0, shirt, skin, CAB_ROOM, 1.0f,
            (p->x * ART - (TUBE_X - 420)) / 840, w / 840, TUBE_LIGHT, 1, 1);
}
static void soft(int kind, float cx, float cy, float hw, float hh, Rgb c, float a, float sx, float sy) {   /* units */
    G(glUniform4f)(s_soft_p.shirt, c.r, c.g, c.b, a);
    G(glUniform4f)(s_soft_p.tube, (float)kind, 0, 0, 0);
    G(glUniform4f)(s_soft_p.skin, sx, sy, 0, 0);
    quad(&s_soft_p, s_left + (cx - hw) * s_scale, s_top + (cy - hh) * s_scale, s_left + (cx + hw) * s_scale, s_top + (cy + hh) * s_scale, -1, -1, 1, 1);
}

/* ---- the people in the room ---- */
static unsigned s_seed = 4711;
static float rnd(void) {
    s_seed = s_seed * 1664525u + 1013904223u;
    return (float)(s_seed >> 8) / 16777216.0f;
}
static float s_bg_scale, s_bg_left, s_bg_top;
#define BG_W 2560.0f
#define FOCAL 1440.0f            /* the room's camera: 1.72 m up, 5 degrees down */
static void floor_at(float x, float d, float* ux, float* uy, float* z) {   /* a spot on the floor, d in front of the camera, to units */
    float up = d * 0.0871557f - 1.72f * 0.9961947f;
    *z = d * 0.9961947f + 1.72f * 0.0871557f;
    *ux = BG_W / 2 + FOCAL * x / *z;
    *uy = 540 - FOCAL * up / *z;
}
#define FRAMES 12
/* those who stay: at the machines, dancing, talking. The pak has them where they stand */
static const struct { const char* name; int shirt, skin; float fps, dist; } s_stay[] = {
    {"cp6", 0xE8D040, 0xDCB08E, 8, 6.95f}, {"cp8", 0xD8D4C8, 0x5A3826, 9, 8.4f}, {"cp7", 0x3C9CD8, 0xDCA882, 10, 8.0f}, {"cpa", 0xD04878, 0x7A4E36, 7, 6.3f},
    {"cp9", 0x282C30, 0xD0A07C, 7, 7.4f}, {"cp4", 0x48B878, 0x7A4A32, 9, 6.0f}, {"cp3", 0xB83028, 0xDCAC88, 10, 5.78f}, {"cp2", 0x7C50C8, 0xE0AE88, 8, 5.45f},
    {"cp5", 0x487060, 0xD8A880, 7, 5.2f}, {"cp1", 0xE07820, 0x543422, 9, 5.1f}};
typedef struct Walker { int on, kind, hero, seat, to_cab; float x, dir, d, speed, start; Rgb shirt, skin; double t0; const ArcHero* h; } Walker;
#define WALKERS 10               /* 0-7: players on their way, then the passers-by */
static Walker s_walk[WALKERS];
static double s_next_walk;
static Pic *s_stay_pic[16][FRAMES], *s_walk_pic[6][FRAMES];
static const char* const s_walk_name[6] = {"cwm", "cww", "chm", "chw", "cwd", "cwk"};

static void bg_quad(Pic* p, float k, float x0, float y0, float x1, float y1, int flip, Rgb shirt, Rgb skin, float alpha, float dark) {
    draw_at(p, s_bg_left + x0 * s_bg_scale, s_bg_top + y0 * s_bg_scale, s_bg_left + x1 * s_bg_scale, s_bg_top + y1 * s_bg_scale, flip, shirt, skin,
            k * 0.64f, k * 0.74f, 0, 0, 0, alpha, dark);
}
static void shadow_on_floor(float ux, float uy, float z, float a) {
    float hw = 0.42f * FOCAL / z, hh = 0.15f * FOCAL / z;
    Rgb black = {0, 0, 0};
    G(glUseProgram)(s_soft_p.id);
    G(glUniform4f)(s_soft_p.shirt, black.r, black.g, black.b, a);
    G(glUniform4f)(s_soft_p.tube, 0, 0, 0, 0);
    quad(&s_soft_p, s_bg_left + (ux - hw) * s_bg_scale, s_bg_top + (uy - hh) * s_bg_scale, s_bg_left + (ux + hw) * s_bg_scale, s_bg_top + (uy + hh) * s_bg_scale, -1, -1, 1, 1);
    G(glUseProgram)(s_pic_p.id);
}
static void draw_walker(Walker* w) {
    float ux, uy, z, k, x0, y0, bob = 0;
    int f = (int)((s_now - w->t0) * w->speed * FRAMES / (w->kind == 5 ? 0.58 : 0.76)) % FRAMES;   /* the feet stay where they are put down */
    Pic* p = s_walk_pic[w->kind][f < 0 ? 0 : f];
    if (!load(p)) return;
    floor_at(w->x, w->d, &ux, &uy, &z);
    {
        float rx, ry, rz;   /* how large it was made */
        floor_at(0, p->dist / 1000.0f, &rx, &ry, &rz);
        k = rz / z * ART;
    }
    shadow_on_floor(ux, uy, z, 0.55f);
    x0 = w->dir > 0 ? ux + (p->x - p->fx) * k : ux - (p->x + p->w - p->fx) * k;
    y0 = uy + (p->y - p->fy) * k - bob;
    bg_quad(p, 0.33f, x0, y0, x0 + p->w * k, y0 + p->h * k, w->dir < 0, w->shirt, w->skin, 1, 1);
}
static float side_x(float d) { return (s_ww / s_bg_scale / 2 + 140) * d / FOCAL; }   /* just out of sight */
#define STAYS (int)(sizeof s_stay / sizeof s_stay[0])
static double s_stay_t0;
static int s_stay_read;
/* Everybody is there from the first frame on, standing still. The rest of their pictures is read a few at a time, and only
   when all are there they start to move: a person whose picture was not read yet used to be left out, so they blinked */
static int stays_ready(void) {
    if (s_stay_read >= STAYS * FRAMES) return 1;
    for (; s_stay_read < STAYS * FRAMES && (s_stay_read < STAYS || s_loaded_now < 2); s_stay_read++)
        load(s_stay_pic[s_stay_read % STAYS][(s_stay_read / STAYS + s_stay_read % STAYS * 3) % FRAMES]);
    s_stay_t0 = s_now;
    return 0;
}
static void room_people(void) {
    static const int shirts[9] = {0xC03030, 0x3060C0, 0x30A060, 0xD0A020, 0x8040A0, 0xD0D0C8, 0x303438, 0xD07030, 0x409898};
    static const int skins[6] = {0x543422, 0x7A4A32, 0xA87A56, 0xD0A07C, 0xDCB08E, 0xE4B896};
    int order[WALKERS + 16], n = 0, i, j, moving = stays_ready();
    float dist[WALKERS + 16];
    if (s_now > s_next_walk) {
        for (i = 8; i < WALKERS && s_walk[i].on; i++) {}
        if (i < WALKERS) {
            Walker* w = &s_walk[i];
            static const int kinds[8] = {0, 1, 4, 5, 0, 1, 1, 5};
            w->on = 1;
            w->kind = kinds[(int)(rnd() * 8) & 7];
            w->dir = rnd() < 0.5f ? 1.0f : -1.0f;
            w->d = 4.4f + 2.1f * rnd();
            w->x = -w->dir * side_x(w->d);
            w->speed = 0.62f + 0.22f * rnd();
            w->shirt = rgb(shirts[(int)(rnd() * 9) % 9], 1.4f);
            w->skin = rgb(skins[(int)(rnd() * 6) % 6], 1.45f);
            w->t0 = s_now;
        }
        s_next_walk = s_now + 13 + 20 * rnd();
    }
    for (i = 0; i < WALKERS; i++) {
        Walker* w = &s_walk[i];
        if (!w->on) continue;
        w->x += w->dir * w->speed * (float)s_dt;
        if (w->dir * w->x > side_x(w->d)) { w->on = 0; continue; }
        order[n] = 16 + i;
        dist[n++] = w->d;
    }
    for (i = 0; i < (int)(sizeof s_stay / sizeof s_stay[0]); i++) { order[n] = i; dist[n++] = s_stay[i].dist; }
    for (i = 1; i < n; i++)      /* the farthest first */
        for (j = i; j > 0 && dist[j] > dist[j - 1]; j--) {
            int o = order[j]; float d = dist[j];
            order[j] = order[j - 1]; dist[j] = dist[j - 1];
            order[j - 1] = o; dist[j - 1] = d;
        }
    for (i = 0; i < n; i++) {
        if (order[i] >= 16) draw_walker(&s_walk[order[i] - 16]);
        else {
            int k = order[i];
            int f = moving ? (int)((s_now - s_stay_t0) * s_stay[k].fps * 0.8) : 0;
            Pic* p = s_stay_pic[k][(f + k * 3) % FRAMES];
            if (!load(p)) continue;
            shadow_on_floor(p->fx * ART, p->fy * ART, s_stay[k].dist, 0.5f);
            bg_quad(p, 0.33f, p->x * ART, p->y * ART, (p->x + p->w) * ART, (p->y + p->h) * ART, 0, rgb(s_stay[k].shirt, 1.4f), rgb(s_stay[k].skin, 1.45f), 1, 1);
        }
    }
}

/* ---- the players ---- */
enum { GONE, COMING, COIN, PLAYING, SLAMMING, RUDE, BEATEN, GOODBYE };
#define WALK_IN 1.7f
#define COIN_TIME 2.95f         /* the coin: shown and flicked, into the slot, the light */
#define COIN_FLICK 0.50f
#define COIN_SLOT 1.62f
#define COIN_PAID 2.05f
#define START_AT 0.62f          /* then the hand comes down on Start */
#define HANDS_IN 0.30f
#define SLAMS 4
#define SLAM_TIME 0.34f
#define BYE_TIME 1.55f
#define RUDE_TIME 1.9f
#define FIVE_TIME 1.25f
#define FIVE_CLAP 0.50f
typedef struct Seat {
    int st;
    double t0, next_slam;
    ArcHero h;                   /* as last seen: who leaves keeps their looks */
    int loading, done;           /* the hands' pictures read ahead; sounds of this step made */
    int dir, btn, down, slams, bye;
    float lx, ly, rx, ry, lift;  /* the hands slide on from the last picture's place */
    int five;                    /* 1 the right hand is up for a high five, 2 the left */
    int kind;                    /* the hands (hand_kind) */
    float hit;                   /* a slap on Start: how far the hand still is above it */
    unsigned held;
    double since, up_at;
    float jx[2], jy[2];
    int cheer, big;              /* both hands in the air: 1 wants to, 2 does; for a tenth level */
    double cheer_t0, back;       /* since when; the hands are on their way back since */
    float px, gx, gy, lean[2];   /* the friend's room: where they sit, the controller's place from there, which way they lean */
} Seat;
static Seat s_seat[8];
static double s_jitter;
static float s_shake[2];         /* the cabinets */
/* where the buttons and the stick's top are for the pictures (Magic, Fight, Turbo, Start; the stick straight, then right and on round by 45 degrees) */
static const short s_btn_at[4][4][2] = {
    {{715, 928}, {662, 931}, {578, 946}, {756, 880}}, {{933, 939}, {876, 950}, {821, 987}, {886, 879}}, {{1196, 936}, {1160, 956}, {1156, 992}, {1040, 879}}, {{1268, 884}, {1297, 905}, {1376, 929}, {1169, 879}}};
static const short s_stick_at[4][9][2] = {
    {{607, 849}, {628, 851}, {623, 843}, {609, 840}, {594, 843}, {587, 851}, {592, 859}, {605, 862}, {621, 859}}, {{784, 894}, {805, 896}, {800, 888}, {785, 885}, {770, 888}, {763, 896}, {769, 905}, {783, 908}, {798, 905}},
    {{1061, 901}, {1082, 903}, {1076, 895}, {1061, 891}, {1046, 895}, {1040, 903}, {1047, 911}, {1062, 915}, {1077, 911}}, {{1308, 898}, {1329, 900}, {1321, 892}, {1306, 888}, {1292, 892}, {1287, 900}, {1295, 908}, {1310, 912}, {1324, 908}}};
static void stick_step(int k, int from, int to, float* x, float* y) {   /* the hand is still where it was */
    const short *a = s_stick_at[k][from], *b = s_stick_at[k][to];
    if (HOME) return;                                                /* there only the thumb moves, the hand stays on its grip */
    *x += a[0] - b[0];
    *y += a[1] - b[1];
}
static void button_step(int k, int from, int to, float* x, float* y) {
    const short *a = s_btn_at[k][from], *b = s_btn_at[k][to];
    if (HOME) return;
    *x += a[0] - b[0];
    *y += a[1] - b[1];
}
static Pic *s_hand[4][KINDS][32], *s_free[KINDS][8], *s_stick[4], *s_coin[8], *s_box;
enum { H_L = 0, H_R = 9, H_A = 17, HANDS = 19 };                /* left hand by stick, right by button and up or down, fists */
enum { F_UP, F_WAVE, F_WAVE2, F_GUN, F_COIN, F_FIVE, F_RUDE, FREES };   /* raised hands: the same for every place, and always a right one */
static void find_pics(void) {
    static const char* const names[HANDS] = {"L0", "L1", "L2", "L3", "L4", "L5", "L6", "L7", "L8", "M0", "M1", "F0", "F1", "T0", "T1", "S0", "S1", "A0", "A1"};
    static const char* const frees[FREES] = {"G0", "G1", "G2", "G3", "C0", "V0", "X0"};
    char n[16];
    int i, k, s;
    for (k = 0; k < 4; k++) {
        snprintf(n, sizeof n, "stick%d", k);
        s_stick[k] = pic(n);
        for (s = 0; s < KINDS; s++)
            for (i = 0; i < HANDS; i++) {
                if (HOME) snprintf(n, sizeof n, "p%d_%s", s, names[i]);   /* the same for every place */
                else snprintf(n, sizeof n, "h%d%d_%s", k, s, names[i]);
                s_hand[k][s][i] = pic(n);
            }
    }
    for (s = 0; s < KINDS; s++)
        for (i = 0; i < FREES; i++) { snprintf(n, sizeof n, "g%d_%s", s, frees[i]); s_free[s][i] = pic(n); }
    for (i = 0; i < 8; i++) { snprintf(n, sizeof n, "q%d", i); s_coin[i] = pic(n); }
    s_box = pic("box");
    for (i = 0; i < (int)(sizeof s_stay / sizeof s_stay[0]); i++)
        for (k = 0; k < FRAMES; k++) { snprintf(n, sizeof n, "%s%d", s_stay[i].name, k); s_stay_pic[i][k] = pic(n); }
    for (i = 0; i < 6; i++)
        for (k = 0; k < FRAMES; k++) { snprintf(n, sizeof n, "%s%d", s_walk_name[i], k); s_walk_pic[i][k] = pic(n); }
}
static float home_pan(int i) {       /* where they sit */
    float p = s_seat[i].px > 0 ? 0.5f + (s_seat[i].px - 960) / 2400 : 0.5f;
    return p < 0.1f ? 0.1f : p > 0.9f ? 0.9f : p;
}
static float pan_of(int i) {
    float x = 0.30f + 0.133f * (i & 3);
    if (HOME) return home_pan(i);
    return s_two > 0.5f ? (i > 3 ? 0.62f : 0.18f) + 0.06f * (i & 3) : x;
}
static void drop(Pic* p) {
    if (!p || !p->a) return;
    glDeleteTextures(1, &p->a);
    glDeleteTextures(1, &p->b);
    p->a = p->b = 0;
}
/* the hands nobody here has any more are taken off the graphics card */
static void drop_unused(void) {
    int i, k, n;
    for (n = 0; n < KINDS; n++) {
        int any = 0, at[4] = {0, 0, 0, 0};
        for (i = 0; i < 8; i++)
            if (s_seat[i].st != GONE && s_seat[i].kind == n) { any = at[i & 3] = 1; if (HOME) at[0] = at[1] = at[2] = at[3] = 1; }
        for (k = 0; k < 4; k++)
            for (i = 0; !at[k] && i < HANDS; i++) drop(s_hand[k][n][i]);
        for (i = 0; !any && i < FREES; i++) drop(s_free[n][i]);
    }
}
/* the next picture this player will need, a few at most in one frame */
static void read_ahead(int i) {
    Seat* s = &s_seat[i];
    Pic* p;
    if (s_loaded_now > 0 || s->loading >= HANDS + FREES + 9) return;
    p = s->loading < HANDS ? s_hand[i & 3][s->kind][s->loading] : s->loading < HANDS + FREES ? s_free[s->kind][s->loading - HANDS] : s->loading < HANDS + FREES + 8 ? s_coin[s->loading - HANDS - FREES] : s_box;
    s->loading++;
    load(p);
}
static int woman(const ArcHero* h) { return h->cls >= 0 && h->cls < 17 && s_woman[h->cls]; }
static void set_walker(int i, int leaving) {
    Seat* s = &s_seat[i];
    Walker* w = &s_walk[i];
    int left = (i & 3) < 2;
    float cab, edge;
    if (s_two > 0.3f || i > 3) left = i < 4;                      /* two cabinets: around the outside */
    memset(w, 0, sizeof *w);
    w->on = 1;
    w->d = 3.75f + 0.12f * (i & 3);
    w->kind = woman(&s->h) + 2 * leaving;
    w->shirt = hero_shirt(&s->h);
    w->skin = hero_skin(&s->h);
    w->t0 = s_now;
    cab = 300 * w->d / FOCAL;                                     /* behind the side of the cabinet */
    if (s_two > 0.3f || i > 3) cab = 520 * w->d / FOCAL;
    edge = side_x(w->d);
    if (leaving) {
        w->dir = left ? -1.0f : 1.0f;
        w->x = -w->dir * -cab;
        w->speed = 1.25f;
    } else {
        w->dir = left ? 1.0f : -1.0f;
        w->x = -w->dir * edge;
        w->speed = (edge - cab) / WALK_IN;
        if (w->speed < 0.9f) w->speed = 0.9f;
    }
}
static void go(Seat* s, int st) {
    s->st = st;
    s->t0 = s_now;
    s->done = 0;
}
static void cheer_tick(int i);
static int stick_dir(const ArcHero* h) {
    float a;
    if (h->x * h->x + h->y * h->y < 0.09f) return 0;
    a = atan2f(h->y, h->x) * 4 / 3.14159265f;
    return 1 + ((int)floorf(a + 0.5f) & 7);
}
static void seat_tick(int i, const ArcHero* now) {
    Seat* s = &s_seat[i];
    int k = i & 3, cab = i >> 2, n;
    float t, pan = pan_of(i), off;
    int here = now->here;
    if (here && s->st != GOODBYE) {
        s->h = *now;
        n = hand_kind(now);
        if (n != s->kind) {      /* another hero */
            s->kind = n;
            s->loading = 0;
            if (s->st != GONE) drop_unused();
        }
    }
    if (s->st != GONE) read_ahead(i);
    t = (float)(s_now - s->t0);
    switch (s->st) {
    case GONE:
        if (here) {
            s->loading = 0;
            s->px = 0;
            s->cheer = s->five = 0;
            if (!HOME) set_walker(i, 0);
            go(s, COMING);
            drop_unused();
        }
        return;
    case COMING:
    case COIN:
        if (!here) {
            s_walk[i].on = 0;
            go(s, GONE);
            return;
        }
        if (HOME) {                  /* picks a controller up */
            if (t > 0.35f) { go(s, PLAYING); arcade_sound(ARC_S_PICK, pan, 1); }
        } else if (s->st == COMING && t > WALK_IN) {
            s_walk[i].on = 0;
            go(s, COIN);
        } else if (s->st == COIN) {
            static const float at[4] = {COIN_FLICK, COIN_FLICK + 0.62f, COIN_SLOT, COIN_PAID};
            static const int what[4] = {ARC_S_FLICK, ARC_S_THUMP, ARC_S_COIN, ARC_S_CREDIT};
            if (s->done < 4 && t > at[s->done]) arcade_sound(what[s->done++], pan, 1);
            if (t > COIN_TIME) go(s, PLAYING);
        }
        return;
    case GOODBYE:
        if (t > BYE_TIME) {
            if (!HOME) set_walker(i, 1);
            else arcade_sound(ARC_S_PICK, pan, 0.8f);
            go(s, GONE);
        }
        return;
    }
    if (!here) {   /* leaves the game */
        s->five = s->cheer = 0;
        s->bye = (s->bye + 1 + i) % 3;
        go(s, GOODBYE);
        return;
    }
    if (now->down && s->st == PLAYING) {
        s->slams = SLAMS;
        s->five = s->cheer = 0;
        go(s, SLAMMING);
    } else if (!now->down && s->st != PLAYING) {
        go(s, PLAYING);
        s->t0 = s_now - 5;
    }
    t = (float)(s_now - s->t0);
    if (s->st == SLAMMING) {
        n = (int)(t / SLAM_TIME);
        if (n >= s->done && t - n * SLAM_TIME > SLAM_TIME * 0.45f && n < s->slams) {   /* the fists land */
            s->done = n + 1;
            s_shake[cab] = 1;
            arcade_sound(ARC_S_SLAM, pan, 1);
        }
        if (n >= s->slams) {
            s->next_slam = s_now + 5 + 6 * rnd();
            go(s, rnd() < (s->slams == SLAMS ? 0.45f : 0.25f) ? RUDE : BEATEN);   /* some tell the machine what they think of it */
        }
        return;
    }
    if (s->st == RUDE) {
        if (t > RUDE_TIME) go(s, BEATEN);
        return;
    }
    if (s->st == BEATEN) {
        if (s_now > s->next_slam) {
            s->slams = 1 + (int)(rnd() * 2);
            go(s, SLAMMING);
        }
        return;
    }
    cheer_tick(i);
    /* playing: the stick */
    n = stick_dir(now);
    if (n != s->dir) {
        stick_step(k, s->dir, n, &s->lx, &s->ly);
        s->dir = n;
        arcade_sound(ARC_S_STICK, pan, (n ? 0.8f : 0.4f) + 0.5f * now->low);
    }
    off = expf(-(float)s_dt * 28);
    s->lx *= off;
    s->ly *= off;
    off = 1 - expf(-(float)s_dt * 7);
    s->lean[0] += (now->x * 9 - s->lean[0]) * off;
    s->lean[1] += (now->y * -5 - s->lean[1]) * off;
    /* and the buttons: the newest one has the hand, and it stays down for as long as the button does */
    {
        int first = t < START_AT + 0.30f;   /* the coin is in: Start, whatever the player does already */
        unsigned held = first ? (t > HANDS_IN * 0.5f ? 1u << ARC_START : 0) : now->held;
        unsigned fresh = held & ~s->held;
        int want = -1, down = 0;
        for (n = 0; n < ARC_BUTTONS; n++)
            if (fresh & (1u << n)) want = n;
        if (want < 0 && held && !(held & (1u << s->btn)))
            for (n = 0; n < ARC_BUTTONS; n++)
                if (held & (1u << n)) want = n;
        if (want >= 0) {
            if (want != s->btn) button_step(k, s->btn, want, &s->rx, &s->ry);
            s->btn = want;
            s->since = s_now;
            s->hit = want == ARC_START ? 1.0f : 0;
        }
        s->held = held;
        off = expf(-(float)s_dt * 30);
        s->rx *= off;
        s->ry *= off;
        if (held & (1u << s->btn)) {
            down = !first || t > START_AT;
            s->up_at = s_now;
        } else if (s_now - s->since < (s->btn == ARC_START ? 0.24 : 0.07)) down = 1;                       /* a very short press is still seen */
        if (s->rx * s->rx + s->ry * s->ry > 900) down = 0;                  /* not there yet */
        if (s->five & 1) down = 0;
        if (s->btn == ARC_START) {                                          /* a real slap: up, then down hard */
            if (first && t < START_AT - 0.07f) s->hit = 1;
            else s->hit -= (float)s_dt / 0.07f;
            if (s->hit < 0) s->hit = 0;
            if (s->hit > 0) down = 0;
        } else s->hit = 0;
        if (down != s->down) {
            arcade_sound(down ? ARC_S_DOWN : ARC_S_UP, pan, 1 + 0.5f * now->low);
            if (down && s->btn == ARC_START) {
                arcade_sound(ARC_S_SLAP, pan, 1);
                if (s_shake[cab] < 0.30f) s_shake[cab] = 0.30f;
            }
            if (down && now->low > 0.4f && !(i & 1)) {
                arcade_sound(ARC_S_THUMP, pan, now->low);
                if (s_shake[cab] < 0.12f) s_shake[cab] = 0.12f;
            }
            s->down = down;
        }
        /* nearly dead: some raise the hand high between presses, the others tremble */
        off = down ? 0 : -(i & 1 ? 3.0f : 26.0f) * now->low - 5.0f * ease((float)(s_now - s->up_at) * 1.5f - 0.5f) * (0.6f + 0.4f * sinf((float)s_now * 2.1f + i));
        s->lift += (off - s->lift) * (1 - expf(-(float)s_dt * 26));
    }
}
/* a raised hand (or the coin, or its slot) with its middle at x, y; the arm hangs down from it */
static void free_pic(Pic* p, float x, float y, float size, float wide, int flip, Rgb shirt, Rgb skin, float dark, float alpha) {
    float k = ART * size, x0, y0, w, h;
    if (!load(p)) return;
    w = p->w * k * wide;
    h = p->h * k;
    x0 = flip ? x - (p->x + p->w - p->fx) * k * wide : x + (p->x - p->fx) * k * wide;
    y0 = y + (p->y - p->fy) * k;
    draw_at(p, s_left + x0 * s_scale, s_top + y0 * s_scale, s_left + (x0 + w) * s_scale, s_top + (y0 + h) * s_scale, flip, shirt, skin, CAB_ROOM * 1.35f, HOME ? 1.5f : 0.9f, 0.3f, 0.4f, TUBE_LIGHT, alpha, dark);
}
static void glow(int kind, float x, float y, float hw, float hh, Rgb c, float a) {
    G(glUseProgram)(s_soft_p.id);
    soft(kind, x, y, hw, hh, c, a, 0, 0);
    G(glUseProgram)(s_pic_p.id);
}
static float seat_x(int i) { return HOME ? s_seat[i].px : (s_btn_at[i & 3][ARC_FIGHT][0] + s_stick_at[i & 3][0][0]) * 0.5f + cab_x(i >> 2); }
static void draw_coin(int i, Seat* s, float t, Rgb shirt, Rgb skin) {
    const Rgb none = {1, 1, 1}, warm = {1, 0.42f, 0.10f}, white = {1, 0.97f, 0.88f};
    const float cx = seat_x(i), up = ease(t / 0.32f) * (1 - ease((t - 2.55f) / 0.35f)), bx = cx + 62, by = 1290 - 330 * up, sx = bx + 43, sy = by - 24;
    float hx = cx - 60, hy = 1230 - 400 * ease(t / 0.36f), qx, qy, wide = 1, size = 0.88f, a = 1, u;
    int f = 0;
    if (s_box) free_pic(s_box, bx, by, 0.70f, 1, 0, none, none, 0.72f, 1);
    u = (t - COIN_FLICK - 0.72f) / 0.36f;                                 /* the hand goes to the slot, and away again */
    hx += (sx - hx) * ease(u);
    hy += (sy - hy) * ease(u) + 420 * ease((t - COIN_SLOT - 0.10f) / 0.35f);
    qx = hx;
    qy = hy - 6;
    u = (t - COIN_FLICK) / 0.62f;
    if (u > 0 && u < 1) {                                                 /* flicked up, turning over and over */
        qy -= 150 * 4 * u * (1 - u);
        f = (int)(u * 24) & 7;
    } else if (u >= 1) f = (int)(4 * ease((t - COIN_FLICK - 0.72f) / 0.30f));   /* the edge first */
    if (t > COIN_SLOT - 0.10f) {                                          /* in it goes */
        u = (t - COIN_SLOT + 0.10f) / 0.20f;
        qx = sx;
        qy = sy;
        f = 4;
        a = 1 - ease(u);
        size *= 1 - 0.15f * ease(u);
    }
    if (a > 0 && s_coin[f]) free_pic(s_coin[f], qx, qy, size, wide, 0, none, none, 0.80f, a);
    free_pic(s_free[s->kind][F_COIN], hx, hy, 0.95f, 1, 0, shirt, skin, 1, 1);
    if (t > COIN_FLICK - 0.24f && t < COIN_FLICK + 0.62f) {               /* the shine */
        u = (t - COIN_FLICK + 0.24f) / 0.24f;
        if (u < 1.6f) glow(4, qx - 11, qy - 13, 92, 92, white, 1.1f * sinf(ease(u / 1.6f) * 3.14159f));
        else glow(4, qx, qy, 54, 54, white, f == 0 || f == 7 || f == 1 ? 0.9f : 0.15f);
    }
    if (t > COIN_SLOT && t < COIN_SLOT + 0.12f) glow(4, sx, sy, 70, 70, white, 0.8f);
    u = t - COIN_PAID;
    glow(5, bx - 42, by - 22, 80, 100, warm, (0.10f + (u > 0 && u < 0.5f ? 0.55f * (sinf(u * 38) > -0.2f) : 0)) * up);   /* its light: paid */
}
static void draw_bye(const Seat* s, float t, float x, Rgb shirt, Rgb skin) {
    float y = 1230 - 400 * ease(t / 0.25f) + 420 * ease((t - (BYE_TIME - 0.28f)) / 0.28f);
    int f;
    if (s->bye == 0) f = F_UP, y -= 14 * fabsf(sinf(ease((t - 0.3f) / 0.7f) * 6.28f));                 /* thumbs up */
    else if (s->bye == 1) f = F_WAVE + ((int)(t * 6.5f) & 1), y -= 6;                                  /* waving */
    else f = F_GUN, y -= 34 * fabsf(sinf(ease((t - 0.35f) / 0.65f) * 6.28f));                          /* finger guns, two shots */
    free_pic(s_free[s->kind][f], x, y, 1, 1, 0, shirt, skin, 1, 1);
}
/* a new level: both hands leave the controls and wave in the air; at 10, 20, 30 and so on longer, higher and with sparks */
#define CHEER_TIME 2.0f
#define CHEER_BIG 3.6f
#define CHEER_BACK 0.28f
void arcade_cheer(int i, int big) {
    Seat* s;
    if (i < 0 || i > 7) return;
    s = &s_seat[i];
    if (s->st == GONE || s->st == GOODBYE) return;
    if (s->cheer) { s->big |= big; return; }
    s->cheer = 1;
    s->big = big;
    s->cheer_t0 = s_now;
}
static void cheer_tick(int i) {      /* only while they play */
    Seat* s = &s_seat[i];
    float t = (float)(s_now - s->cheer_t0);
    if (s->cheer == 1) {             /* the hands may still be busy with a high five, or with coming */
        if (t > 6 || t < 0) s->cheer = 0;
        else if (!s->five && s_now - s->t0 > 1) { s->cheer = 2; s->five = 3; s->cheer_t0 = s_now; }
    } else if (s->cheer == 2 && t > (s->big ? CHEER_BIG : CHEER_TIME)) {
        s->cheer = s->five = 0;
        s->back = s_now;
    }
}
static void draw_cheer(int i) {
    const Seat* s = &s_seat[i];
    const Rgb gold = {1, 0.78f, 0.30f};
    float t = (float)(s_now - s->cheer_t0), all = s->big ? CHEER_BIG : CHEER_TIME, x = seat_x(i), y, in, sway;
    Rgb shirt = hero_shirt(&s->h), skin = hero_skin(&s->h);
    int k, n = s->big ? 9 : 0;
    if (s->cheer != 2 || s->st != PLAYING) return;
    in = ease(t / 0.26f) * (1 - ease((t - all + CHEER_BACK) / CHEER_BACK));
    sway = sinf(t * (s->big ? 10.5f : 9.0f));
    y = 1235 - (s->big ? 520 : 455) * (HOME ? 1.0f : 0.88f) * in;   /* the cabinet has its picture lower */
    glow(5, x, y - 10, s->big ? 330 : 210, s->big ? 300 : 190, s->big ? gold : shirt, (s->big ? 0.30f : 0.16f) * in);
    for (k = 0; k < 2; k++) {        /* side to side together, each with its own little hop */
        float hop = fabsf(sinf(t * 7.4f + k * 0.9f)), side = k ? 1.0f : -1.0f;
        free_pic(s_free[s->kind][sway * side > 0 ? F_WAVE : F_WAVE2], x + side * (s->big ? 104 : 92) + (s->big ? 30 : 20) * sway, y - (s->big ? 34 : 20) * hop, 1, 1, !k, shirt, skin, 1, 1);
    }
    for (k = 0; k < n; k++) {        /* sparks, flying out in turns */
        float u = fmodf(t * 1.1f + k * 0.37f, 1), a = k * 2.4f + floorf(t * 1.1f + k * 0.37f) * 1.7f, d = 70 + 170 * ease(u);
        glow(4, x + cosf(a) * d * 1.15f, y - 30 + sinf(a) * d * 0.80f, 46, 46, gold, 1.1f * in * sinf(u * 3.14159f));
    }
}
#include "arcade_home.h"
static void draw_seat(int i) {
    static const int lamps[4] = {0xFFB010, 0x3060FF, 0xFF2818, 0x18E050};
    Seat* s = &s_seat[i];
    int k = i & 3, cab = i >> 2, n;
    Pic **hand = s_hand[k][s->kind], **up = s_free[s->kind];
    Rgb shirt = hero_shirt(&s->h), skin = hero_skin(&s->h), none = {1, 1, 1};
    float t = (float)(s_now - s->t0), sh = s_shake[cab] * 4 * sinf((float)s_now * 71), rise = 0, bob = 1.6f * sinf((float)s_now * 1.7f + i * 1.9f);
    if (HOME) { home_seat(i); return; }
    if (s_stick[k] && (s->st != PLAYING || (s->five & 2))) cab_pic(s_stick[k], cab, 0, sh, none, none);
    switch (s->st) {
    case COIN: draw_coin(i, s, t, shirt, skin); break;
    case PLAYING: {
        float jl = s->h.low * (i & 1 ? 1.0f : 0.7f);
        rise = 300 * (1 - ease(t / HANDS_IN));
        if (s_now - s->back < CHEER_BACK) rise = 300 * (1 - ease((float)(s_now - s->back) / CHEER_BACK));
        for (n = 0; n < ARC_BUTTONS; n++)          /* every button that is held is lit, also the ones the hand has no finger for */
            if (s->held & (1u << n)) glow(5, s_btn_at[k][n][0] + cab_x(cab), (float)s_btn_at[k][n][1], 46, 34, rgb(lamps[k], 1), n == s->btn && !s->down ? 0.2f : 0.75f);
        for (n = 0; n < 2; n++) {                  /* the right hand lies over the left one, at places 4 and 8 under it */
            if (n == (k == 3)) {
                if (!(s->five & 2)) cab_pic(hand[H_L + s->dir], cab, s->lx + s->jx[0] * jl, s->ly + s->jy[0] * jl + rise + bob * 0.3f, shirt, skin);
            } else if (!(s->five & 1)) cab_pic(hand[H_R + 2 * s->btn + s->down], cab, s->rx + s->jx[1] * jl, s->ry + s->jy[1] * jl + rise * 1.2f + s->lift + (s->down ? 0 : bob) - 85 * sinf(s->hit * 1.5708f), shirt, skin);
        }
        break;
    }
    case SLAMMING: {
        float u = fmodf(t, SLAM_TIME) / SLAM_TIME, y;
        int high = u < 0.45f;
        y = high ? -75 * sinf(ease(u / 0.40f) * 1.9f) + 14 : 0;
        cab_pic(hand[H_A + !high], cab, high ? s->jx[0] * 0.5f : 0, y + (high ? 0 : sh), shirt, skin);
        break;
    }
    case RUDE: {   /* the fists go down, one hand comes up */
        float in = ease((t - 0.12f) / 0.25f) * (1 - ease((t - RUDE_TIME + 0.35f) / 0.25f));
        cab_pic(hand[H_A + 1], cab, 0, 420 * (ease(t / 0.22f) - ease((t - RUDE_TIME + 0.20f) / 0.20f)), shirt, skin);
        free_pic(up[F_RUDE], seat_x(i) + 4 * sinf(t * 9), 1230 - 420 * in - 26 * fabsf(sinf(ease((t - 0.45f) / 0.8f) * 6.28f)), 1, 1, 0, shirt, skin, 1, 1);
        break;
    }
    case BEATEN:
        cab_pic(hand[H_A + 1], cab, 0, 3 + 2.0f * sinf((float)s_now * 2.6f + i), shirt, skin);
        break;
    case GOODBYE: draw_bye(s, t, seat_x(i), shirt, skin); break;
    }
}
/* high fives: the player on the left gives the left hand, the other the right one */
#define FIVES 4
static struct { int a, b, on; double t0; float clap; } s_five[FIVES];
void arcade_five(int a, int b) {
    int i;
    if (a == b || a < 0 || b < 0 || a > 7 || b > 7) return;
    for (i = 0; i < FIVES; i++)
        if (s_five[i].on && s_five[i].a + s_five[i].b == a + b && (s_five[i].a == a || s_five[i].a == b)) return;
    for (i = 0; i < FIVES; i++)
        if (!s_five[i].on) {
            s_five[i].a = a < b ? a : b;
            s_five[i].b = a < b ? b : a;
            s_five[i].on = 1;                                             /* waits until both have their hands free */
            s_five[i].t0 = s_now;
            return;
        }
}
static void fives_tick(void) {
    int i, k;
    for (i = 0; i < FIVES; i++) {
        Seat *a = &s_seat[s_five[i].a], *b = &s_seat[s_five[i].b];
        float t = (float)(s_now - s_five[i].t0);
        if (!s_five[i].on) continue;
        if (s_five[i].on == 1) {
            if (a->st == PLAYING && b->st == PLAYING && s_now - a->t0 > 1 && s_now - b->t0 > 1 && !a->five && !b->five) {
                s_five[i].on = 2;
                s_five[i].t0 = s_now;
                s_five[i].clap = 0;
                a->five = 2;
                b->five = 1;
            } else if (t > 5 || t < 0) s_five[i].on = 0;
            continue;
        }
        if (!s_five[i].clap && t > FIVE_CLAP) {
            s_five[i].clap = 1;
            arcade_sound(ARC_S_CLAP, (pan_of(s_five[i].a) + pan_of(s_five[i].b)) / 2, 1);
        }
        if (t > FIVE_TIME || a->st != PLAYING || b->st != PLAYING) {
            s_five[i].on = 0;
            a->five = b->five = 0;
            for (k = 0; k < 2; k++) (k ? a : b)->t0 = s_now - 5;
        }
    }
}
static void draw_fives(void) {
    const Rgb white = {1, 0.95f, 0.8f};
    int i, k;
    for (i = 0; i < FIVES; i++) {
        float t = (float)(s_now - s_five[i].t0), xa, xb, m, y, apart, u;
        if (s_five[i].on != 2) continue;
        xa = seat_x(s_five[i].a);
        xb = seat_x(s_five[i].b);
        m = (xa + xb) / 2;
        y = 1230 - 430 * ease(t / 0.30f) + 450 * ease((t - FIVE_TIME + 0.30f) / 0.30f);
        apart = t < FIVE_CLAP ? 44 + 62 * ease(t / 0.36f) * (1 - ease((t - 0.36f) / (FIVE_CLAP - 0.36f))) - 16 * ease((t - 0.36f) / (FIVE_CLAP - 0.36f)) : 28 + 60 * ease((t - 0.86f) / 0.3f);
        u = 1 - ease(t / 0.30f);
        for (k = 1; k >= 0; k--) {
            const Seat* s = &s_seat[k ? s_five[i].b : s_five[i].a];
            float x = m + (k ? apart : -apart) + ((k ? xb : xa) - m) * u * 0.6f;
            free_pic(s_free[s->kind][F_FIVE], x, y, 1, 1, !k, hero_shirt(&s->h), hero_skin(&s->h), 1, 1);
        }
        if (t > FIVE_CLAP && t < FIVE_CLAP + 0.28f) glow(4, m, y - 40, 60 + 380 * (t - FIVE_CLAP), 60 + 380 * (t - FIVE_CLAP), white, 1.2f * (1 - (t - FIVE_CLAP) / 0.28f));
    }
}

/* The light of the picture on everything around it: a flash in the game (magic, thunder, a cut) must not make the
   cabinet and the hands blink, so it takes about half a second to follow */
static void light_tick(void) {
    G(glBindFramebuffer)(GL_FRAMEBUFFER, s_lit_fbo);
    glViewport(0, 0, LIT_W, LIT_H);
    G(glUseProgram)(s_soft_p.id);
    G(glUniform4f)(s_soft_p.shirt, 0, 0, 0, 1 - expf(-(float)s_dt / 0.45f));
    G(glUniform4f)(s_soft_p.tube, 6, 0, 0, 0);
    G(glUniform4f)(s_soft_p.skin, 0, 0, 0, 0);
    quad(&s_soft_p, 0, 0, s_ww, s_wh, -1, 1, 1, -1);
    bind(3, s_lit_tex);
}

/* ---- a frame ---- */
/* the other scene: everything of the last one goes, and everybody comes in again */
static int scene_start(void) {
    int i, ok;
    if (s_at == HOME) return 1;
    for (i = 0; s_at >= 0 && i < s_pak->n; i++) drop(&s_pak->pics[i]);
    s_at = HOME;
    s_pak = &s_paks[s_at];
again:
    memset(s_seat, 0, sizeof s_seat);
    memset(s_walk, 0, sizeof s_walk);
    memset(s_five, 0, sizeof s_five);
    s_shake[0] = s_shake[1] = s_two = 0;
    s_con = 0;
    s_stay_read = 0;
    find_pics();
    ok = HOME ? home_start() : load(pic("bg")) && load(pic("plate"));
    if (!ok) {
        host_log("arcade: %s cannot be shown\n", s_pak->file);
        for (i = 0; i < s_pak->n; i++) drop(&s_pak->pics[i]);
        fclose(s_pak->f);        /* its list stays in memory: pointers into it are still around */
        s_pak->f = NULL;
        s_pak->n = s_pak->state = 0;
        s_pak->wrong = 1;
        pak_open(s_pak);         /* a good one in the next place? */
        if (s_pak->state == 1) goto again;
        return 0;
    }
    if (!HOME) bg_mips(pic("bg"));
    sounds();
    return 1;
}
void arcade_draw(unsigned target, int win_w, int win_h, unsigned picture, const ArcHero heroes[8], double now) {
    static const ArcHero nobody;
    Rgb none = {1, 1, 1}, black = {0, 0, 0}, haze = {0.022f, 0.009f, 0.035f};
    Pic *bg, *plate;
    int i, cab, more = 0;
    float lines, px, sx[2], sy[2], want;
    if (!gl_start()) return;
    s_dt = now - s_now;
    if (s_dt < 0 || s_dt > 0.25) s_dt = 0.25;                         /* was off, or a level was loading */
    s_now = now;
    s_loaded_now = 0;
    if (now - s_jitter > 1 / 14.0 || now < s_jitter) {               /* trembling, in clay's own frame rate */
        s_jitter = now;
        for (i = 0; i < 8; i++)
            for (cab = 0; cab < 2; cab++) { s_seat[i].jx[cab] = (rnd() * 2 - 1) * 5; s_seat[i].jy[cab] = (rnd() * 2 - 1) * 4; }
    }
    for (i = 4; i < 8; i++) more |= heroes[i].here || s_seat[i].st != GONE || s_walk[i].on;
    want = more ? 1.0f : 0.0f;
    if (HOME) {
        home_console(heroes);
        for (more = i = 0; i < 8; i++) more += s_seat[i].st != GONE || (heroes[i].here && (i < 4 || s_con == CON_THERE));
        want = more > 4 ? (more - 4) / 4.0f : 0;
    }
    if (s_two < want) { s_two += (float)s_dt / 1.3f; if (s_two > want) s_two = want; }
    if (s_two > want) { s_two -= (float)s_dt / 1.3f; if (s_two < want) s_two = want; }
    place(win_w, win_h);
    for (i = 0; i < 8; i++) seat_tick(i, i > 3 && s_seat[i].st == GONE && (HOME ? s_con != CON_THERE : s_two < 0.6f) ? &nobody : &heroes[i]);   /* the second cabinet, or console, comes first */
    fives_tick();
    if (HOME) home_places();
    for (cab = 0; cab < 2; cab++) {
        s_shake[cab] *= expf(-(float)s_dt * 8);
        sx[cab] = s_shake[cab] * 5 * sinf((float)now * 63);
        sy[cab] = s_shake[cab] * 7 * sinf((float)now * 71);
    }
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    G(glBindVertexArray)(s_vao);
    bind(2, picture);
    G(glGenerateMipmap)(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glEnable(GL_BLEND);
    G(glBlendEquation)(GL_FUNC_ADD);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    light_tick();
    G(glBindFramebuffer)(GL_FRAMEBUFFER, target);
    glViewport(0, 0, win_w, win_h);
    /* the room fills the window */
    bg = pic("bg");
    plate = pic("plate");
    if (HOME) {
        home_room();
        G(glUseProgram)(s_soft_p.id);
        G(glUniform4f)(s_soft_p.shirt, 0.012f, 0.007f, 0.004f, 0.42f);
        G(glUniform4f)(s_soft_p.tube, 2, 0, 0, 0);
        G(glUniform4f)(s_soft_p.skin, 0, 0, 0, 0);
        quad(&s_soft_p, 0, 0, (float)win_w, (float)win_h, -1, -1, 1, 1);
    } else {
    s_bg_scale = s_scale > win_h / 1080.0f ? s_scale : win_h / 1080.0f;
    if (win_w / BG_W > s_bg_scale) s_bg_scale = win_w / BG_W;
    s_bg_left = (win_w - BG_W * s_bg_scale) / 2;
    s_bg_top = (win_h - 1080 * s_bg_scale) * 0.6f;
    G(glUseProgram)(s_pic_p.id);
    bg_quad(bg, 1, 0, 0, BG_W, 1080, 0, none, none, 1, 1);
    room_people();
    G(glUseProgram)(s_soft_p.id);   /* dark corners, a little smoke in the light */
    G(glUniform4f)(s_soft_p.shirt, haze.r, haze.g, haze.b, 0.70f);
    G(glUniform4f)(s_soft_p.tube, 2, 0, 0, 0);
    G(glUniform4f)(s_soft_p.skin, 0, 0, 0, 0);
    quad(&s_soft_p, 0, 0, (float)win_w, (float)win_h, -1, -1, 1, 1);
    }
    lines = floorf(2 * TUBE_HH * s_scale / 3);                          /* a line needs three pixels to be seen as one */
    if (lines > 240) lines = 240;
    px = s_scale;
    for (cab = 0; cab < 2; cab++) {
        float x = cab_x(cab), cx = TUBE_X + x + sx[cab], cy = TUBE_Y + sy[cab], e = HOME ? 0 : 3;
        if (cab && (HOME || s_two <= 0)) break;
        if (HOME) cx = TUBE_X + x, cy = TUBE_Y;
        G(glUseProgram)(s_soft_p.id);
        if (!HOME) soft(0, TUBE_X + x, 620, 640, 900, black, 0.62f, 0, 0);         /* the cabinet takes the room's light */
        G(glUseProgram)(s_crt_p.id);
        bind(0, bg->a);
        G(glUniform4f)(s_crt_p.tube, TUBE_HW, TUBE_HH, HOLE_X, TUBE_Y - HOLE_T);
        G(glUniform4f)(s_crt_p.shirt, px, lines, (float)fmod(now, 1000), (float)g_gfx.arcade_curve);
        G(glUniform4f)(s_crt_p.skin, (float)g_gfx.arcade_lines, HOLE_B - TUBE_Y, 0, 0);
        quad(&s_crt_p, s_left + (cx - HOLE_X - e) * s_scale, s_top + (cy - (TUBE_Y - HOLE_T) - e) * s_scale, s_left + (cx + HOLE_X + e) * s_scale, s_top + (cy + (HOLE_B - TUBE_Y) + e) * s_scale,
             -HOLE_X - e, HOLE_T - TUBE_Y - e, HOLE_X + e, HOLE_B - TUBE_Y + e);
        G(glUseProgram)(s_pic_p.id);
        if (!HOME) cab_pic(plate, cab, sx[cab], sy[cab], none, none);
        glBlendFunc(GL_ONE, GL_ONE);                                    /* the picture's glow in the air */
        G(glUseProgram)(s_soft_p.id);
        soft(1, cx, cy, 1000, 1000, none, HOME ? 0.36f : 0.20f, TUBE_HW / 1000, TUBE_HH / 1000);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    G(glUseProgram)(s_pic_p.id);
    if (HOME) home_wires();
    for (i = 0; i < 16; i++) {   /* whoever slams, pays or says goodbye does it in front of the others */
        int st = s_seat[i & 7].st, front = st == COIN || st == SLAMMING || st == RUDE || st == GOODBYE;
        if (front == i >> 3 && ((i & 7) < 4 || s_two > 0 || HOME)) draw_seat(i & 7);
    }
    if (HOME) home_carry();
    draw_fives();
    for (i = 0; i < 8; i++) draw_cheer(i);
    if (!HOME && win_h > 1100 * s_scale) {                                       /* a tall window: the cabinets end in the dark */
        G(glUseProgram)(s_soft_p.id);
        soft(3, 960, 1080 + 2000, 3000, 2000, black, 1, 0, 0);
    }
    glDisable(GL_BLEND);
    bind(3, 0);
    bind(2, 0);
    bind(1, 0);
    bind(0, 0);
}
