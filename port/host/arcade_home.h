/* The friend's room of the arcade mode (part of arcade_gl.c): the game on a television in a teenager's room around 2002, at Christmas,
 * with wired controllers. Players 1 to 4 play on the console at the television's left; whoever is the first of players 5 to 8 brings
 * a second one and puts it down at the right. With Widescreen on the television is a wide one. Its pictures are in home.pak, and all of
 * them were made for this: no photos and nothing from the game's disc. */
static const char* HOME_FS = COMMON      /* the room: its lamps, the television's light, four sets of Christmas lights */
    "uniform sampler2D uX0, uX1, uX2, uX3;\n"
    "uniform vec4 uShirt;\n"             /* room, television, all of the Christmas lights, time */
    "uniform vec4 uSkin;\n"              /* the four sets */
    "uniform vec4 uTube;\n"              /* where on the television's light this is: from, times; how far round the colors are; how strong */
    "vec3 turned(vec3 c, float a) { a = (a + uTube.z) * 6.2831853; float s = sin(a), k = cos(a); return max(c * k + cross(vec3(0.57735), c) * s + vec3(dot(c, vec3(0.33333))) * (1.0 - k), 0.0); }\n"
    "void main() {\n"
    "  float x = clamp(0.5 + (vUv.x * uTube.y + uTube.x - 0.5) * 0.7, 0.05, 0.95);\n"
    "  vec3 g = texture(uLit, vec2(x, 0.32)).rgb * 0.6 + (texture(uLit, vec2(0.25)).rgb + texture(uLit, vec2(0.75)).rgb + texture(uLit, vec2(0.25, 0.75)).rgb + texture(uLit, vec2(0.75, 0.25)).rgb) * 0.1;\n"
    "  g = g * uTube.w; g = g / (1.0 + 0.45 * max(g.r, max(g.g, g.b)));\n"
    "  vec3 c = lin(texture(uA, vUv).rgb) * uShirt.x + lin(texture(uB, vUv).rgb) * uShirt.y * g;\n"
    "  c += (turned(lin(texture(uX0, vUv).rgb), 0.0) * uSkin.x + turned(lin(texture(uX1, vUv).rgb), 0.5) * uSkin.y + turned(lin(texture(uX2, vUv).rgb), 0.25) * uSkin.z + turned(lin(texture(uX3, vUv).rgb), 0.75) * uSkin.w) * uShirt.z;\n"
    "  c = c / (1.0 + 0.18 * c);\n"
    "  float n = fract(sin(dot(gl_FragCoord.xy + uShirt.w, vec2(12.9898, 78.233))) * 43758.5453) - 0.5;\n"
    "  oCol = vec4(enc(c) + n * 0.008, 1.0);\n"
    "}\n";
static const char* WIRE_FS = COMMON      /* a controller's wire: a curve. vUv: units */
    "uniform vec4 uShirt, uSkin;\n"      /* its four points */
    "uniform vec4 uTube;\n"              /* half as thick as, how light, pixels per unit, alpha */
    "vec2 at(float t) { float s = 1.0 - t; return s * s * s * uShirt.xy + 3.0 * s * s * t * uShirt.zw + 3.0 * s * t * t * uSkin.xy + t * t * t * uSkin.zw; }\n"
    "void main() {\n"
    "  vec2 a = uShirt.xy; float d = 1e9, side = 0.0;\n"
    "  for (int i = 1; i <= 24; i++) {\n"
    "    vec2 b = at(float(i) / 24.0), k = b - a, q = vUv - a - k * clamp(dot(vUv - a, k) / dot(k, k), 0.0, 1.0);\n"
    "    float l = length(q); if (l < d) { d = l; side = -q.y; }\n"
    "    a = b;\n"
    "  }\n"
    "  float al = clamp((uTube.x - d) * uTube.z + 0.5, 0.0, 1.0), dark = 0.45 * uTube.w * smoothstep(uTube.x * 3.5, 0.0, d);\n"
    "  vec3 c = vec3(0.9, 0.95, 1.1) * uTube.y * (0.35 + 1.6 * clamp(side / uTube.x, 0.0, 1.0));\n"
    "  oCol = vec4(enc(c) * al * uTube.w, max(al * uTube.w, dark));\n"
    "}\n";
#define BLOBS 7
static const char* LAVA_FS = COMMON      /* the wax in the lava lamp. vUv: units from the middle of the glass's bottom, up */
    "uniform vec4 uBlob[7];\n"           /* where, how large, how much longer than wide */
    "uniform vec4 uTube;\n"              /* pixels per unit */
    "float join(float a, float b) { float h = max(9.0 - abs(a - b), 0.0) / 9.0; return min(a, b) - h * h * 2.25; }\n"
    "float wax(vec2 p) {\n"
    "  float d = (length(p / vec2(31.0, 14.0 + 1.5 * sin(p.x * 0.09 + uTube.y))) - 1.0) * 13.0;\n"     /* what always lies on the ground */
    "  for (int i = 0; i < 7; i++) { vec2 q = (p - uBlob[i].xy) * vec2(sqrt(uBlob[i].w), 1.0 / sqrt(uBlob[i].w)); d = join(d, length(q) - uBlob[i].z); }\n"
    "  return d;\n"
    "}\n"
    "void main() {\n"
    "  vec2 p = vUv; float d = wax(p), y = p.y;\n"
    "  float w = y < 26.0 ? mix(31.4, 35.8, y / 26.0) : y < 87.0 ? mix(35.8, 31.4, (y - 26.0) / 61.0) : mix(31.4, 20.9, (y - 87.0) / 87.0);\n"
    "  float in_ = clamp((w - 2.0 - abs(p.x)) * uTube.x + 0.5, 0.0, 1.0) * clamp((y - 1.0 + 8.5 * sqrt(max(1.0 - p.x * p.x / 1024.0, 0.0))) * uTube.x + 0.5, 0.0, 1.0) * clamp((172.0 - y) * uTube.x + 0.5, 0.0, 1.0);\n"
    "  float al = clamp(0.5 - d * uTube.x, 0.0, 1.0) * in_, deep = clamp(-d / 11.0, 0.0, 1.0);\n"
    "  vec2 n = vec2(wax(p + vec2(1.0, 0.0)) - wax(p - vec2(1.0, 0.0)), wax(p + vec2(0.0, 1.0)) - wax(p - vec2(0.0, 1.0))) * 0.5;\n"
    "  float low = 1.0 - clamp(y / 172.0, 0.0, 1.0), lit = 0.55 + 0.45 * deep - 0.30 * n.y * (1.0 - deep) * (0.4 + low);\n"   /* the bulb is below */
    "  vec3 c = mix(vec3(1.0, 0.26, 0.06), vec3(1.0, 0.76, 0.16), clamp(lit * (0.65 + 0.75 * low), 0.0, 1.0)) * (0.35 + 0.65 * lit) * (1.15 + 0.5 * low);\n"
    "  float halo = 0.22 * exp(-max(d, 0.0) / 9.0) * in_ * (1.0 - al);\n"          /* and it shines into the liquid */
    "  oCol = vec4(enc(c) * al + vec3(0.9, 0.25, 0.35) * halo, al);\n"
    "}\n";
static struct { float x, y, r, warm, vx, vy; } s_wax[BLOBS];
static float s_wax_t;
static GLint s_blob_at[BLOBS];
static Prog s_lava_p;
static Prog s_home_p, s_wire_p;
static Pic *s_cat[24], *s_pad;          /* 12 of each cat */
static int s_cat_read;
static double s_cat_t0;
#define HOME_X0 -400.0f          /* the room's picture, in units */
#define HOME_X1 3200.0f
#define HOME_Y0 -270.0f
#define CON_X 612.0f             /* the consoles, from the television's middle (KX in room.py) */
#define CON_Y 730.0f             /* where they stand on the furniture */
#define HAND_SIZE 1.12f
#define HAND_FIT 1.42f           /* so large the hands fit round the console */
#define PAD_Y 893.0f             /* the controllers' middle */

/* the second console */
enum { CON_NONE, CON_BRING, CON_THERE, CON_TAKE };
static int s_con;
static double s_con_t0, s_con_free;
static ArcHero s_con_h;          /* whose hands */
#define CON_DOWN 1.05f           /* it stands */
#define CON_AWAY 1.50f           /* and the hands are gone */
static Pic* carry_pic(void) {
    char n[16];
    snprintf(n, sizeof n, "p%d_B", hand_kind(&s_con_h));
    return pic(n);
}
static void home_console(const ArcHero heroes[8]) {
    int i, sit = 0, want = -1;
    float t;
    for (i = 7; i > 3; i--) { sit |= s_seat[i].st != GONE; if (heroes[i].here) want = i; }
    if (sit || want >= 0 || s_con_free > s_now) s_con_free = s_now;
    if (s_con == CON_THERE && s_now - s_con_free > 0.6) {      /* the last one has said goodbye: it goes home with them */
        s_con = CON_TAKE;
        s_con_t0 = s_now;
    }
    if (s_con == CON_NONE && want >= 0) {
        s_con = CON_BRING;
        s_con_h = heroes[want];
        load(carry_pic());
        s_con_t0 = s_now;
    }
    if (s_con != CON_BRING && s_con != CON_TAKE) return;
    if (s_dt >= 0.25) s_con_t0 += s_dt;                          /* a level was loading */
    t = (float)(s_now - s_con_t0);
    if (s_con == CON_BRING && t >= CON_DOWN && t - (float)s_dt < CON_DOWN) arcade_sound(ARC_S_THUMP, 0.72f, 0.7f);
    if (s_con == CON_TAKE && t >= CON_AWAY - CON_DOWN && t - (float)s_dt < CON_AWAY - CON_DOWN) arcade_sound(ARC_S_PICK, 0.72f, 0.9f);
    if (t < CON_AWAY) return;
    s_con = s_con == CON_BRING ? CON_THERE : CON_NONE;
    drop(carry_pic());
}

static int home_start(void) {
    char n[16];
    int i;
    if (!s_home_p.id && (!program(&s_home_p, HOME_FS) || !program(&s_wire_p, WIRE_FS) || !program(&s_lava_p, LAVA_FS))) return 0;
    for (i = 0; i < BLOBS; i++) {
        static const float r[BLOBS] = {15.0f, 13.5f, 12.0f, 10.5f, 9.0f, 7.5f, 6.5f};
        snprintf(n, sizeof n, "uBlob[%d]", i);
        s_blob_at[i] = G(glGetUniformLocation)(s_lava_p.id, n);
        if (s_wax[i].r > 0) continue;
        s_wax[i].r = r[i];
        s_wax[i].x = 9.0f * sinf(i * 2.4f);
        s_wax[i].y = 16 + 132 * fmodf(i * 0.618f, 1);
        s_wax[i].warm = 0.3f + 0.5f * fmodf(i * 0.37f, 1);
    }
    if (!load(pic("bg")) || !load(pic("xm0")) || !load(pic("xm1"))) return 0;
    for (i = 0; i < 24; i++) { snprintf(n, sizeof n, i < 12 ? "cat%d" : "catb%d", i % 12); s_cat[i] = pic(n); }
    s_pad = pic("pad");
    s_cat_read = 0;
    return 1;
}
static float swell(float period, float phase) {   /* the Christmas lights: always on their way up or down. Squared, as the eye sees dark steps best */
    float k = 0.5f + 0.5f * sinf((float)fmod(s_now / period, 1) * 6.2831853f + phase);
    return 0.03f + 0.97f * k * k;
}
static float wax_wall(float y) {   /* half the glass's width at a height (LAVA_FS has the same) */
    return y < 26 ? 31.4f + 4.4f * y / 26 : y < 87 ? 35.8f - 4.4f * (y - 26) / 61 : 31.4f - 10.5f * (y - 87) / 87;
}
/* the lava lamp: wax that the bulb below warms gets lighter than the liquid and rises, cools down at the top and sinks */
static void wax_step(float dt) {
    int i, k;
    for (i = 0; i < BLOBS; i++) {
        float y = s_wax[i].y, r = s_wax[i].r, up, wall, slow = 10.0f / r;
        if (y < 34) s_wax[i].warm += (1.05f - s_wax[i].warm) * 0.085f * slow * dt;
        else s_wax[i].warm -= s_wax[i].warm * (0.010f + 0.085f * (y / 172) * (y / 172)) * slow * dt;
        up = 95 * (s_wax[i].warm - 0.52f);
        if (y < 30) up -= 16 * (1 - y / 30) + 4;                         /* it sticks to the wax on the ground, until it is warm enough to tear off */
        s_wax[i].vy += (up - 2.2f * s_wax[i].vy) * dt;
        s_wax[i].vx += (6 * sinf(s_wax_t * 0.23f + i * 1.9f) - 0.35f * s_wax[i].x - 2.2f * s_wax[i].vx) * dt;
        for (k = 0; k < BLOBS; k++) {                                    /* they push each other away, softly */
            float dx = s_wax[i].x - s_wax[k].x, dy = y - s_wax[k].y, d = hypotf(dx, dy) + 0.01f, in = 0.92f * (r + s_wax[k].r) - d;
            if (k == i || in <= 0) continue;
            in *= 5.0f * s_wax[k].r / (r + s_wax[k].r) * dt / d;
            s_wax[i].vx += (dx + (i > k ? 0.8f : -0.8f)) * in;
            s_wax[i].vy += dy * in;
        }
        s_wax[i].x += s_wax[i].vx * dt;
        s_wax[i].y += s_wax[i].vy * dt;
        if (s_wax[i].y < 6) { s_wax[i].y = 6; if (s_wax[i].vy < 0) s_wax[i].vy = 0; }
        if (s_wax[i].y > 169 - r) { s_wax[i].y = 169 - r; if (s_wax[i].vy > 0) s_wax[i].vy *= -0.2f; }
        wall = wax_wall(s_wax[i].y) - 3 - r;
        if (wall < 0) wall = 0;
        if (s_wax[i].x > wall) { s_wax[i].x = wall; if (s_wax[i].vx > 0) s_wax[i].vx = 0; }
        if (s_wax[i].x < -wall) { s_wax[i].x = -wall; if (s_wax[i].vx < 0) s_wax[i].vx = 0; }
    }
    s_wax_t += dt;
}
static void home_lava(void) {
    const float x = 336, y = 354;                                       /* the middle of the glass's bottom in the picture */
    static float left;
    int i;
    for (left += (float)s_dt; left > 0; left -= 1 / 60.0f) wax_step(1 / 60.0f);
    if (s_wax_t > 27318) s_wax_t -= 27318.2f;                            /* a whole number of turns */
    G(glUseProgram)(s_lava_p.id);
    for (i = 0; i < BLOBS; i++) G(glUniform4f)(s_blob_at[i], s_wax[i].x, s_wax[i].y, s_wax[i].r, 1 + fminf(fabsf(s_wax[i].vy) * 0.022f, 0.45f));
    G(glUniform4f)(s_lava_p.tube, s_scale, s_wax_t * 0.5f, 0, 0);
    quad(&s_lava_p, s_left + (x - 40) * s_scale, s_top + (y - 176) * s_scale, s_left + (x + 40) * s_scale, s_top + (y + 10) * s_scale, -40, 176, 40, -10);
}
static void home_pic(Pic* p, float a) {
    float x, y;
    if (!p || a <= 0) return;
    x = p->x * ART;
    y = p->y * ART;
    draw_at(p, s_left + x * s_scale, s_top + y * s_scale, s_left + (x + p->w * ART) * s_scale, s_top + (y + p->h * ART) * s_scale, 0, (Rgb){1, 1, 1}, (Rgb){1, 1, 1}, 1.2f, 3.4f, 0.2f, 0.6f, TUBE_LIGHT, a, 1);
}
static void console_at(float x, float y, float size) {   /* its front's middle, at the bottom */
    Pic* p = pic("con2");
    const float cx = 960 + CON_X;
    float x0, y0;
    if (!p) return;
    x0 = x + (p->x * ART - cx) * size;
    y0 = y + (p->y * ART - CON_Y) * size;
    draw_at(p, s_left + x0 * s_scale, s_top + y0 * s_scale, s_left + (x0 + p->w * ART * size) * s_scale, s_top + (y0 + p->h * ART * size) * s_scale, 0, (Rgb){1, 1, 1}, (Rgb){1, 1, 1}, 1.2f, 3.4f, 0.6f, 0.4f, TUBE_LIGHT, 1, 1);
}
static void con_shadow(float a) {
    const Rgb black = {0, 0, 0};
    G(glUseProgram)(s_soft_p.id);
    soft(0, 960 + CON_X, CON_Y - 6, 205, 26, black, a, 0, 0);
    G(glUseProgram)(s_pic_p.id);
}
/* both hands bring the console up from below, a little over its place, and put it down; then they go. Taking it away is the same backwards */
static void home_carry(void) {
    float t = (float)(s_now - s_con_t0), up, down, away, x, y, size;
    if (s_con != CON_BRING && s_con != CON_TAKE) return;
    if (s_con == CON_TAKE) t = CON_AWAY - t;
    up = ease(t / 0.72f);
    down = ease((t - 0.70f) / (CON_DOWN - 0.70f));
    away = ease((t - CON_DOWN - 0.05f) / (CON_AWAY - CON_DOWN - 0.05f));
    x = 960 + CON_X - 90 * (1 - up);
    y = CON_Y + 760 * (1 - up) - 46 * up * (1 - down);
    size = 1 + 0.34f * (1 - up) + 0.05f * (1 - down);
    if (down < 1) {
        if (up > 0.6f) con_shadow(0.75f * down);
        console_at(x, y, size);
    }
    free_pic(carry_pic(), x, y + 620 * away, HAND_FIT * size * (1 + 0.25f * away), 1, 0, hero_shirt(&s_con_h), hero_skin(&s_con_h), 1, 1);
}
static void home_room(void) {
    static const float panes[5][4] = {{1376, -270, 1652, -21}, {1376, -2, 1652, 250}, {1675, -270, 1995, -21}, {1675, -2, 1995, 136}, {1726, 136, 1995, 250}}   /* not over the guitar */;
    Pic *bg = pic("bg"), *x0 = pic("xm0"), *x1 = pic("xm1");
    int i;
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    G(glUseProgram)(s_home_p.id);
    bind(0, bg->a);
    bind(1, bg->b);
    bind(4, x0->a);
    bind(5, x0->b);
    bind(6, x1->a);
    bind(7, x1->b);
    G(glUniform4f)(s_home_p.shirt, 1.05f, 3.4f, 0.75f, (float)fmod(s_now, 7));
    G(glUniform4f)(s_home_p.skin, swell(10, 0), swell(10, 3.14f), swell(14, 1), swell(14, 4.14f));
    G(glUniform4f)(s_home_p.tube, (HOME_X0 - 540) / 840, (HOME_X1 - HOME_X0) / 840, (float)fmod(s_now / 48, 1), TUBE_LIGHT);
    quad(&s_home_p, s_left + HOME_X0 * s_scale, s_top + HOME_Y0 * s_scale, s_left + HOME_X1 * s_scale, s_top + 1080 * s_scale, 0, 0, 1, 1);
    for (i = 7; i > 3; i--) bind(i, 0);
    home_lava();
    G(glUseProgram)(s_soft_p.id);                                       /* snow outside */
    G(glUniform4f)(s_soft_p.shirt, 0.55f, 0.62f, 0.85f, 0.55f);
    G(glUniform4f)(s_soft_p.tube, 7, 0, 0, 0);
    G(glUniform4f)(s_soft_p.skin, 0, 0, (float)fmod(s_now, 3600), 0);
    for (i = 0; i < 5; i++)
        quad(&s_soft_p, s_left + panes[i][0] * s_scale, s_top + panes[i][1] * s_scale, s_left + panes[i][2] * s_scale, s_top + panes[i][3] * s_scale, panes[i][0], panes[i][1], panes[i][2], panes[i][3]);
    G(glUseProgram)(s_pic_p.id);
    if (WIDE) home_pic(pic("tvw"), 1);
    /* the cats: 12 pictures of one breath each. They wait until all of theirs are read */
    if (s_cat_read < 24) {
        if (s_loaded_now < 2) load(s_cat[s_cat_read++]);
        if (s_cat_read <= 12) s_cat_t0 = s_now;
    }
    home_pic(s_cat[(int)((s_now - s_cat_t0) * 3.0) % 12], 1);
    home_pic(s_cat[12 + (s_cat_read == 24 ? (int)((s_now - s_cat_t0) * 2.6) % 12 : 0)], 1);
    if (s_con == CON_THERE || (s_con == CON_BRING && s_now - s_con_t0 >= CON_DOWN) || (s_con == CON_TAKE && s_now - s_con_t0 <= CON_AWAY - CON_DOWN)) {
        con_shadow(0.75f);
        console_at(960 + CON_X, CON_Y, 1);
    }
}
/* the wires hang from the consoles down to the rug and come up to the players */
static void home_wires(void) {
    static const float port[4] = {-123.5f, -69.8f, 69.8f, 123.5f};   /* PORTS in room.py */
    int i;
    G(glUseProgram)(s_wire_p.id);
    for (i = 0; i < 8; i++) {
        const Seat* s = &s_seat[i];
        float cab = (float)(i >> 2), x0, y0 = 712, x3, y3, x1, y1, x2, y2, l, r, t, b;
        if (s->st == GONE) continue;
        x0 = 960 + (cab > 0 ? CON_X : -CON_X) + port[i & 3];
        x3 = s->px + s->gx;
        y3 = PAD_Y - 32 * HAND_SIZE + s->gy;
        x1 = x0 + 6;
        y1 = y0 + 330;
        x2 = x3 + (x0 - x3) * 0.12f;
        y2 = y3 - 120 + 30 * (i & 1);
        l = fminf(fminf(x0, x1), fminf(x2, x3)) - 14;
        r = fmaxf(fmaxf(x0, x1), fmaxf(x2, x3)) + 14;
        t = fminf(fminf(y0, y1), fminf(y2, y3)) - 14;
        b = fmaxf(fmaxf(y0, y1), fmaxf(y2, y3)) + 14;
        if (b > 1090) b = 1090;
        G(glUniform4f)(s_wire_p.shirt, x0, y0, x1, y1);
        G(glUniform4f)(s_wire_p.skin, x2, y2, x3, y3);
        G(glUniform4f)(s_wire_p.tube, 3.1f, 0.016f, s_scale, 1);
        quad(&s_wire_p, s_left + l * s_scale, s_top + t * s_scale, s_left + r * s_scale, s_top + b * s_scale, l, t, r, b);
    }
    G(glUseProgram)(s_pic_p.id);
}
/* they sit side by side in front of the television, closer together or not as they come and go */
static void home_places(void) {
    int i, n = 0, at = 0;
    float gap, most;
    for (i = 0; i < 8; i++) n += s_seat[i].st != GONE;
    gap = n < 3 ? 330.0f : n < 5 ? 268.0f : 242.0f;
    most = n > 1 ? (s_ww / s_scale - 250) / (n - 1) : gap;
    if (gap > most) gap = most;
    for (i = 0; i < 8; i++) {
        Seat* s = &s_seat[i];
        float want;
        if (s->st == GONE) { s->px = 0; continue; }
        want = 960 + (at++ - (n - 1) * 0.5f) * gap;
        if (s->px == 0) s->px = want;
        s->px += (want - s->px) * (1 - expf(-(float)s_dt * 4));
    }
}
static void home_hand(const Seat* s, Pic* p, float dx, float dy, Rgb shirt, Rgb skin) {
    if (p) free_pic(p, s->px + dx, PAD_Y + dy, HAND_SIZE, 1, 0, shirt, skin, 1, 1);
}
static void home_seat(int i) {
    Seat* s = &s_seat[i];
    Pic** hand = s_hand[i & 3][s->kind];
    __auto_type up = s_free[s->kind];
    Rgb shirt = hero_shirt(&s->h), skin = hero_skin(&s->h), none = {1, 1, 1};
    float t = (float)(s_now - s->t0), low = s->h.low, x = 0, y = 1.8f * sinf((float)s_now * 1.7f + i * 1.9f), k;
    int l = H_L, r = H_R + 2 * s->btn, left = 1, right = 1;
    if (s->st == GONE) return;
    switch (s->st) {
    case COMING: y += 400; break;
    case PLAYING:
        y += 360 * (1 - ease(t / 0.45f));
        x += s->lean[0] * (1 + 0.8f * low);                             /* people lean with what they steer */
        y += s->lean[1] * (1 + 0.8f * low) + s->jy[0] * low * 0.8f;
        x += s->jx[0] * low * 0.8f;
        l = H_L + s->dir;
        y += s->lift * 0.4f;
        r += s->down;
        left = !(s->five & 2);
        right = !(s->five & 1);
        if (!left && !right) y += 130;                                  /* in the lap: both hands are in the air */
        break;
    case SLAMMING:                                                      /* shaken with both hands, and down on the knees */
        k = fmodf(t, SLAM_TIME) / SLAM_TIME;
        y += k < 0.45f ? -64 * sinf(ease(k / 0.40f) * 1.9f) : 34 * (1 - (k - 0.45f) / 0.55f);
        x += 7 * sinf(t * 41);
        break;
    case RUDE: right = 0; y += 26; x -= 14; break;
    case BEATEN: y += 58 + 2.5f * sinf((float)s_now * 2.6f + i); break;
    case GOODBYE: y += 60 * ease(t / 0.3f) + 330 * ease((t - BYE_TIME + 0.42f) / 0.42f); right = 0; break;
    }
    s->gx = x;
    s->gy = y;
    home_hand(s, s_pad, x, y, shirt, none);
    if (left) home_hand(s, hand[l], x, y, shirt, skin);
    if (right) home_hand(s, hand[r], x, y, shirt, skin);
    if (s->st == RUDE) {
        k = ease((t - 0.12f) / 0.25f) * (1 - ease((t - RUDE_TIME + 0.35f) / 0.25f));
        free_pic(up[F_RUDE], s->px + 62 + 4 * sinf(t * 9), 1230 - 440 * k - 26 * fabsf(sinf(ease((t - 0.45f) / 0.8f) * 6.28f)), 1, 1, 0, shirt, skin, 1, 1);
    }
    if (s->st == GOODBYE) draw_bye(s, t, s->px + 62, shirt, skin);
}
