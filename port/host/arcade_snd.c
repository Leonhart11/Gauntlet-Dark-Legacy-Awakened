/* The sound of the arcade mode (arcade.h): the game's sound as from the cabinet's speakers, the buttons and sticks, and the room.
 * The room, the coin's way down and the clap are recordings of arcade.pak; the rest is made here, and all of it without them. */
#include "arcade.h"
#include <math.h>
#include <string.h>
/* the system's own, not the game's (pc_prelude.h) */
#undef sinf
#undef cosf
#undef atan2f
#undef tanhf
#define sinf __builtin_sinf
#define cosf __builtin_cosf
#define atan2f __builtin_atan2f
#define tanhf __builtin_tanhf

#define PI 3.14159265f
static volatile int s_on, s_home, s_cabinet = 1, s_noise = 50, s_buttons = 60;
static float s_mix;                          /* 0 the game as it is, 1 all of the cabinet: turned on and off without a click */

/* ---- what happened: a small ring, one writer (the game), one reader (the sound) ---- */
#define EVENTS 64
static struct { int what; float pan, loud; } s_ev[EVENTS];
static volatile unsigned s_ev_in, s_ev_out;
void arcade_sound(int what, float pan, float loud) {
    unsigned at = s_ev_in;
    if (at - s_ev_out >= EVENTS || !s_on) return;
    s_ev[at % EVENTS].what = what;
    s_ev[at % EVENTS].pan = pan;
    s_ev[at % EVENTS].loud = loud;
    __sync_synchronize();
    s_ev_in = at + 1;
}
void arcade_sound_set(int scene, int cabinet, int noise, int buttons) {
    s_cabinet = cabinet;
    s_noise = noise < 0 ? 0 : noise > 100 ? 100 : noise;
    s_buttons = buttons < 0 ? 0 : buttons > 100 ? 100 : buttons;
    if (scene) s_home = scene == 2;      /* turned off: fades out as what it was */
    s_on = scene != 0;
}

static const short* volatile s_rec[ARC_RECS];
static int s_rec_n[ARC_RECS], s_rec_ch[ARC_RECS];
static int s_room_at;
static struct { int which, at; float l, r; } s_play[8];   /* short recordings being played; at past the end: free */
void arcade_recording(int which, const short* data, int frames, int channels) {
    if (which < 0 || which >= ARC_RECS || s_rec[which]) return;
    s_rec_n[which] = frames;
    s_rec_ch[which] = channels;
    __sync_synchronize();
    s_rec[which] = data;
}

static unsigned s_rnd = 12345;
static float rnd(void) {   /* 0 to 1 */
    s_rnd = s_rnd * 1664525u + 1013904223u;
    return (float)(s_rnd >> 8) / 16777216.0f;
}
static float hiss(void) { return rnd() * 2 - 1; }

/* ---- filters ---- */
typedef struct { float b0, b1, b2, a1, a2, x1, x2, y1, y2; } Bq;
static float bq(Bq* f, float x) {
    float y = f->b0 * x + f->b1 * f->x1 + f->b2 * f->x2 - f->a1 * f->y1 - f->a2 * f->y2;
    f->x2 = f->x1; f->x1 = x; f->y2 = f->y1; f->y1 = y + 1e-20f;
    return y;
}
enum { LOW, HIGH, BAND, PEAK };
static void bq_make(Bq* f, int kind, float hz, float q, float db, int rate) {
    float w = 2 * PI * hz / rate, c = cosf(w), al = sinf(w) / (2 * q), A = powf(10, db / 40), a0;
    if (kind == PEAK) {
        a0 = 1 + al / A;
        f->b0 = 1 + al * A; f->b1 = -2 * c; f->b2 = 1 - al * A; f->a1 = -2 * c; f->a2 = 1 - al / A;
    } else {
        a0 = 1 + al;
        f->a1 = -2 * c; f->a2 = 1 - al;
        if (kind == LOW) f->b0 = f->b2 = (1 - c) / 2, f->b1 = 1 - c;
        else if (kind == HIGH) f->b0 = f->b2 = (1 + c) / 2, f->b1 = -(1 + c);
        else f->b0 = al, f->b1 = 0, f->b2 = -al;
    }
    f->b0 /= a0; f->b1 /= a0; f->b2 /= a0; f->a1 /= a0; f->a2 /= a0;
}

/* ---- short sounds ---- */
#define VOICES 40
#define PARTS 4
typedef struct {
    int at, len;             /* samples; at < 0: waits */
    float l, r;
    struct { float ph, step, slide, amp, fall; } tone[PARTS];
    float noise, noise_fall;
    Bq band;
    int room;                /* goes through the room's echo */
} Voice;
static Voice s_v[VOICES];
static int s_rate;
static Voice* voice(float secs, float wait, float pan, float loud, int room) {
    int i, best = 0;
    for (i = 0; i < VOICES; i++) {
        if (s_v[i].at >= s_v[i].len) { best = i; break; }
        if (s_v[i].at - s_v[i].len > s_v[best].at - s_v[best].len) best = i;   /* none free: the one nearest its end */
    }
    memset(&s_v[best], 0, sizeof s_v[best]);
    s_v[best].len = (int)(secs * s_rate);
    s_v[best].at = -(int)(wait * s_rate);
    s_v[best].l = loud * cosf(pan * PI / 2) * 1.3f;
    s_v[best].r = loud * sinf(pan * PI / 2) * 1.3f;
    s_v[best].room = room;
    return &s_v[best];
}
static void tone(Voice* v, int k, float hz, float amp, float secs) {
    v->tone[k].step = 2 * PI * hz / s_rate;
    v->tone[k].ph = rnd() * 6;
    v->tone[k].amp = amp;
    v->tone[k].fall = expf(-1 / (secs * s_rate));
}
static void noise(Voice* v, float hz, float q, float amp, float secs) {
    bq_make(&v->band, BAND, hz, q, 0, s_rate);
    v->noise = amp;
    v->noise_fall = expf(-1 / (secs * s_rate));
}
static int recording(int which, float pan, float loud) {
    int i;
    if (!s_rec[which]) return 0;
    for (i = 0; i < 8; i++)
        if (s_play[i].at >= s_rec_n[s_play[i].which]) {
            s_play[i].which = which;
            s_play[i].l = loud * cosf(pan * PI / 2) * 1.3f;
            s_play[i].r = loud * sinf(pan * PI / 2) * 1.3f;
            __sync_synchronize();
            s_play[i].at = 0;
            break;
        }
    return 1;
}
static void coin(float wait, float pan, float loud, int room) {   /* down the chute, onto the others */
    static const float at[5] = {0, 0.11f, 0.20f, 0.33f, 0.37f};
    int i;
    for (i = 0; i < 5; i++) {
        float f = 1 + 0.05f * i - 0.1f * (i == 3) + 0.03f * rnd();
        Voice* v = voice(0.35f, wait + at[i], pan, loud * (i < 3 ? 0.6f : 1.0f), room);
        tone(v, 0, 3100 * f, 0.30f, 0.055f);
        tone(v, 1, 4720 * f, 0.22f, 0.040f);
        tone(v, 2, 6350 * f, 0.14f, 0.028f);
        noise(v, 5000, 1, 0.5f, 0.004f);
    }
    Voice* v = voice(0.10f, wait + 0.50f, pan, loud, room);          /* the counter in the coin door */
    tone(v, 0, 210, 0.5f, 0.018f);
    noise(v, 1500, 1, 1.0f, 0.004f);
}
/* the friend's room's own: small plastic buttons, a rubber stick, fists on a cushion */
static int home_sound(int what, float pan, float loud, float f) {
    Voice* v;
    switch (what) {
    case ARC_S_DOWN:
    case ARC_S_UP:
        if (what == ARC_S_UP) f *= 1.2f, loud *= 0.4f;
        v = voice(0.05f, 0, pan, 0.085f * loud, 0);
        noise(v, 3000 * f, 0.8f, 1.9f, 0.0020f);
        tone(v, 0, 780 * f, 0.6f, 0.006f);
        tone(v, 1, 1650 * f, 0.3f, 0.003f);
        return 1;
    case ARC_S_STICK:
        v = voice(0.06f, 0, pan, 0.045f * loud, 0);
        noise(v, 1100 * f, 0.8f, 1.5f, 0.005f);
        tone(v, 0, 300 * f, 0.6f, 0.010f);
        return 1;
    case ARC_S_THUMP:
    case ARC_S_SLAP: return 1;
    case ARC_S_SLAM:
        v = voice(0.30f, 0, pan, 0.26f * loud, 0);
        tone(v, 0, 74 * f, 1.0f, 0.050f);
        noise(v, 260, 0.6f, 1.8f, 0.028f);
        v = voice(0.10f, 0.012f, pan, 0.10f * loud, 0);
        noise(v, 2300 * f, 0.9f, 1.8f, 0.006f);
        tone(v, 0, 410 * f, 0.6f, 0.012f);
        return 1;
    }
    return 0;
}
static void begin(int what, float pan, float loud) {
    float f = 0.93f + 0.14f * rnd();
    Voice* v;
    if (s_home && home_sound(what, pan, loud, f)) return;
    switch (what) {
    case ARC_S_DOWN:
    case ARC_S_UP: {   /* the leaf switch, then the button's body */
        int down = what == ARC_S_DOWN;
        if (!down) f *= 1.25f, loud *= 0.45f;
        v = voice(0.07f, 0, pan, 0.17f * loud, 0);
        noise(v, 3800 * f, 0.7f, 2.0f, 0.0022f);
        tone(v, 0, 410 * f, 0.8f, 0.011f);
        tone(v, 1, 960 * f, 0.5f, 0.007f);
        tone(v, 2, 1850 * f, 0.35f, 0.004f);
        break;
    }
    case ARC_S_STICK:  /* the stick against its gate */
        v = voice(0.12f, 0, pan, 0.13f * loud, 0);
        noise(v, 1500 * f, 0.7f, 1.6f, 0.006f);
        tone(v, 0, 145 * f, 1.0f, 0.030f);
        tone(v, 1, 330 * f, 0.7f, 0.016f);
        tone(v, 2, 720 * f, 0.4f, 0.008f);
        break;
    case ARC_S_THUMP:  /* a hard press: the panel */
        v = voice(0.10f, 0, pan, 0.10f * loud, 0);
        tone(v, 0, 95 * f, 1.0f, 0.022f);
        break;
    case ARC_S_SLAM:   /* two fists on a wooden box full of loose parts */
        v = voice(0.45f, 0, pan, 0.30f * loud, 0);
        tone(v, 0, 62 * f, 1.0f, 0.090f);
        tone(v, 1, 118 * f, 0.7f, 0.050f);
        tone(v, 2, 231 * f, 0.35f, 0.030f);
        noise(v, 420, 0.6f, 1.6f, 0.020f);
        v = voice(0.30f, 0.02f, pan, 0.10f * loud, 0);
        noise(v, 2600, 1.5f, 1.4f, 0.060f);
        tone(v, 0, 1240 * f, 0.4f, 0.050f);
        break;
    case ARC_S_COIN:
        if (!recording(ARC_R_COIN, pan, 0.26f * loud)) coin(0, pan, 0.30f * loud, 0);
        break;
    case ARC_S_FLICK:  /* a thumbnail, and the quarter rings in the air: a little uneven, so it beats */
        v = voice(0.90f, 0, pan, 0.085f * loud, 0);
        tone(v, 0, 5230, 1.0f, 0.26f);
        tone(v, 1, 5262, 0.7f, 0.24f);
        tone(v, 2, 8710, 0.5f, 0.15f);
        tone(v, 3, 12400, 0.25f, 0.08f);
        noise(v, 6000, 0.8f, 1.5f, 0.003f);
        break;
    case ARC_S_CREDIT: {   /* "ding!": the machine has it */
        int k;
        for (k = 0; k < 2; k++) {
            v = voice(0.80f, k * 0.11f, pan, 0.12f * loud, 0);
            tone(v, 0, k ? 1568 : 1175, 1.0f, k ? 0.22f : 0.07f);
            tone(v, 1, k ? 3136 : 2350, 0.45f, k ? 0.13f : 0.05f);
            tone(v, 2, k ? 4704 : 3525, 0.20f, 0.05f);
        }
        break;
    }
    case ARC_S_SLAP:   /* a flat hand on Start */
        v = voice(0.16f, 0, pan, 0.20f * loud, 0);
        tone(v, 0, 128 * f, 1.0f, 0.030f);
        tone(v, 1, 290 * f, 0.5f, 0.014f);
        noise(v, 1300 * f, 0.6f, 1.6f, 0.008f);
        break;
    case ARC_S_CLAP:
        recording(ARC_R_CLAP, pan, 0.85f * loud);
        v = voice(0.10f, 0, pan, 0.55f * loud, 0);     /* palm on palm: a sharp crack, */
        noise(v, 2700 * f, 0.5f, 3.4f, 0.0035f);
        v = voice(0.20f, 0.001f, pan, 0.50f * loud, 0);   /* the hollow of the hands, */
        noise(v, 1050 * f, 0.8f, 2.6f, 0.016f);
        tone(v, 0, 430 * f, 0.55f, 0.012f);
        tone(v, 1, 205 * f, 0.60f, 0.018f);
        v = voice(0.16f, 0.011f, pan, 0.24f * loud, 0);   /* and the fingers a moment later */
        noise(v, 3400 * f, 0.6f, 2.6f, 0.007f);
        v = voice(0.30f, 0.030f, pan, 0.16f * loud, 1);   /* the walls */
        noise(v, 1600, 0.5f, 2.0f, 0.030f);
        break;
    case ARC_S_PICK:   /* a controller picked up or put down */
        v = voice(0.10f, 0, pan, 0.11f * loud, 0);
        noise(v, 1900 * f, 0.8f, 1.8f, 0.006f);
        tone(v, 0, 340 * f, 0.6f, 0.014f);
        v = voice(0.09f, 0.075f, pan, 0.07f * loud, 0);
        noise(v, 2700 * f, 0.9f, 1.8f, 0.005f);
        tone(v, 0, 520 * f, 0.5f, 0.010f);
        break;
    case ARC_S_STEP:
        v = voice(0.08f, 0, pan, 0.05f * loud, 1);
        noise(v, 700 * f, 0.8f, 1.5f, 0.012f);
        tone(v, 0, 90 * f, 0.6f, 0.020f);
        break;
    }
}

/* ---- the room: other machines and people ---- */
static double s_clock;            /* seconds of room so far */
static double s_next[7], s_next_coin = 6;
static int s_step[3];
static float s_people[10][4];     /* loudness now, wanted, side, time to the next syllable */
static Bq s_talk[10];
#define ECHO 8192
static float s_echo[2][ECHO];
static unsigned s_echo_at;
static float s_damp[2];

static float hz(int note) { return 440 * powf(2, (note - 69) / 12.0f); }
static void machines(void) {
    static const unsigned char song0[12] = {72, 76, 79, 84, 79, 76, 74, 77, 81, 86, 81, 77};
    static const unsigned char song1[12] = {48, 0, 48, 55, 0, 51, 48, 0, 46, 0, 53, 51};
    static const unsigned char song2[13] = {88, 0, 0, 91, 0, 0, 0, 86, 0, 0, 0, 0, 0};
    static const float step[3] = {0.13f, 0.17f, 0.11f}, pan[3] = {0.08f, 0.93f, 0.85f}, loud[3] = {0.05f, 0.07f, 0.035f};
    Voice* v;
    int i;
    for (i = 0; i < 3; i++)
        while (s_clock >= s_next[i]) {   /* machines nobody plays: tunes that rest now and then */
            int n = i == 0 ? song0[s_step[0] % 12] : i == 1 ? song1[s_step[1] % 12] : song2[s_step[2] % 13];
            int bar = s_step[i] / (i == 2 ? 13 : 12);
            s_next[i] += step[i];
            s_step[i]++;
            if (!n || (bar + i * 3) % 9 >= 5) continue;
            n += (bar / 2 % 4 == 3) * 5 - (bar / 2 % 4 == 1) * 2;
            v = voice(step[i] * 0.95f, 0, pan[i], loud[i], 1);
            tone(v, 0, hz(n), 1.0f, step[i] * 0.7f);          /* the first parts of a square wave */
            tone(v, 1, hz(n) * 3, 0.33f, step[i] * 0.6f);
            tone(v, 2, hz(n) * 5, 0.20f, step[i] * 0.5f);
        }
    if (s_clock >= s_next[3]) {   /* a space game's shots */
        v = voice(0.32f, 0, 0.15f, 0.06f, 1);
        tone(v, 0, 1500, 1, 0.13f);
        v->tone[0].slide = expf(logf(0.12f) / (0.32f * s_rate));
        s_next[3] = s_clock + (rnd() < 0.6f ? 0.25f + 0.2f * rnd() : 2 + 5 * rnd());
    }
    if (s_clock >= s_next[4]) {   /* pinball bells */
        int n = 1 + (int)(rnd() * 5);
        for (i = 0; i < n; i++) {
            v = voice(0.5f, i * 0.08f, 0.22f, 0.022f, 1);
            tone(v, 0, 1318, 1, 0.10f);
            tone(v, 1, 2637, 1, 0.09f);
            tone(v, 2, 3480, 1, 0.07f);
        }
        s_next[4] = s_clock + 1.2f + 5 * rnd();
    }
    if (s_clock >= s_next[5]) {   /* somebody else's coin */
        if (s_clock > 1) coin(0, 0.2f + 0.6f * rnd(), 0.05f, 1);
        s_next[5] = s_clock + 9 + 16 * rnd();
    }
    if (s_clock >= s_next[6]) {   /* a laugh across the room */
        int n = 3 + (int)(rnd() * 4);
        float f = 260 + 300 * rnd(), p = rnd();
        if (s_clock > 2)
            for (i = 0; i < n; i++) {
                v = voice(0.14f, i * 0.17f, p, 0.05f * (1 - 0.1f * i), 1);
                noise(v, 900 + f, 2, 0.8f, 0.035f);
                tone(v, 0, f * (1.15f - 0.06f * i), 0.5f, 0.045f);
                tone(v, 1, f * 2 * (1.15f - 0.06f * i), 0.35f, 0.04f);
                tone(v, 2, f * 3 * (1.15f - 0.06f * i), 0.18f, 0.03f);
            }
        s_next[6] = s_clock + 7 + 13 * rnd();
    }
}

/* a quiet evening: wind at the window, a clock, the cat */
static Bq s_wind[2], s_purr;
static double s_tick_at;
static int s_tock;
static void evening(float* l, float* r, int rate) {
    float t = (float)fmod(s_clock, 1000), n = hiss(), w, p;
    w = 0.35f + 0.30f * sinf(t * 0.29f) + 0.20f * sinf(t * 0.71f + 1) + 0.15f * sinf(t * 1.7f);
    if (w < 0.05f) w = 0.05f;
    *l += bq(&s_wind[0], n) * w * 0.10f;
    *r += bq(&s_wind[1], n * 0.6f + hiss() * 0.4f) * w * 0.12f;
    w = 0.55f + 0.45f * sinf(t * 1.5708f);                          /* in and out, four seconds, as its side moves */
    p = 0.5f + 0.5f * sinf(t * 2 * PI * 24);
    n = bq(&s_purr, hiss()) * p * p * w * 0.055f;
    *l += n;
    *r += n;
    if (s_clock >= s_tick_at) {
        Voice* v = voice(0.05f, 0, 0.82f, 0.016f, 1);
        tone(v, 0, s_tock ? 1450 : 1800, 0.8f, 0.006f);
        noise(v, 2600, 1, 1.4f, 0.0025f);
        s_tock ^= 1;
        s_tick_at = s_clock + 1;
    }
}

static Bq s_set[2][4];            /* the television's speakers: middle, sides */
static Bq s_box[2][5];            /* the cabinet: middle, sides */
static float s_wood[2][256];
static unsigned s_wood_at;
static void start(int rate) {
    int i, k;
    s_rate = rate;
    for (k = 0; k < 2; k++) {
        bq_make(&s_box[k][0], HIGH, 105, 0.7f, 0, rate);
        bq_make(&s_box[k][1], PEAK, 190, 1.1f, 4.5f, rate);
        bq_make(&s_box[k][2], PEAK, 420, 1.2f, -2.5f, rate);
        bq_make(&s_box[k][3], PEAK, 1700, 1.0f, 3, rate);
        bq_make(&s_box[k][4], LOW, 5200, 0.7f, 0, rate);
    }
    for (k = 0; k < 2; k++) {
        bq_make(&s_set[k][0], HIGH, 125, 0.7f, 0, rate);
        bq_make(&s_set[k][1], PEAK, 330, 1.0f, 2.5f, rate);
        bq_make(&s_set[k][2], PEAK, 2600, 0.9f, 2.5f, rate);
        bq_make(&s_set[k][3], LOW, 8200, 0.7f, 0, rate);
    }
    bq_make(&s_wind[0], BAND, 330, 0.9f, 0, rate);
    bq_make(&s_wind[1], BAND, 410, 0.9f, 0, rate);
    bq_make(&s_purr, BAND, 150, 0.8f, 0, rate);
    for (i = 0; i < 10; i++) {
        bq_make(&s_talk[i], BAND, 260 + 640 * rnd(), 2.6f, 0, rate);
        s_people[i][2] = rnd();
    }
}

void arcade_mix(short* out, int frames, int rate) {
    int n, i, k;
    float noisev, handv, want = s_on ? 1.0f : 0.0f;
    if (!s_on && s_mix <= 0) {
        s_ev_out = s_ev_in;
        return;
    }
    if (rate != s_rate) start(rate);
    while (s_ev_out != s_ev_in) {
        unsigned at = s_ev_out;
        begin(s_ev[at % EVENTS].what, s_ev[at % EVENTS].pan, s_ev[at % EVENTS].loud);
        s_ev_out = at + 1;
    }
    if (s_home) {}
    else if (s_noise && !s_rec[ARC_R_ROOM]) machines();
    else if (s_noise && s_clock >= s_next_coin) {   /* somebody else's coin, now and then */
        if (recording(ARC_R_COIN, 0.15f + 0.7f * rnd(), 0.030f * s_noise / 50)) {}
        s_next_coin = s_clock + 14 + 22 * rnd();
    }
    noisev = s_noise / 50.0f;
    noisev = noisev * noisev * 0.55f;
    handv = s_buttons / 60.0f;
    handv = handv * handv * 0.9f;
    for (n = 0; n < frames; n++) {
        float l = out[n * 2] / 32768.0f, r = out[n * 2 + 1] / 32768.0f, near[2] = {0, 0}, room[2] = {0, 0}, place[2] = {0, 0}, o[2], a[2];
        s_mix += (want > s_mix ? 1.0f : -1.0f) / (0.25f * rate);
        if (s_mix > 1) s_mix = 1;
        if (s_mix < 0) s_mix = 0;
        s_clock += 1.0 / rate;
        for (i = 0; i < VOICES; i++) {
            Voice* v = &s_v[i];
            float x = 0, *to = v->room ? room : near;
            if (v->at >= v->len) continue;
            if (v->at++ < 0) continue;
            for (k = 0; k < PARTS; k++) {
                if (v->tone[k].amp < 1e-4f) continue;
                x += sinf(v->tone[k].ph) * v->tone[k].amp;
                v->tone[k].ph += v->tone[k].step;
                if (v->tone[k].ph > 2 * PI) v->tone[k].ph -= 2 * PI;
                if (v->tone[k].slide > 0) v->tone[k].step *= v->tone[k].slide;
                v->tone[k].amp *= v->tone[k].fall;
            }
            if (v->noise > 1e-4f) {
                x += bq(&v->band, hiss()) * v->noise;
                v->noise *= v->noise_fall;
            }
            if (v->len - v->at < 64) x *= (v->len - v->at) / 64.0f;
            to[0] += x * v->l;
            to[1] += x * v->r;
        }
        for (i = 0; i < 8; i++) {   /* recordings, near */
            int w = s_play[i].which, at = s_play[i].at;
            float x;
            if (!s_rec[w] || at >= s_rec_n[w]) continue;
            x = s_rec[w][at * s_rec_ch[w]] / 32768.0f;
            s_play[i].at = at + 1;
            near[0] += x * s_play[i].l;
            near[1] += x * s_play[i].r;
        }
        if (s_home) {
            if (s_noise) evening(&place[0], &place[1], rate);
        } else if (s_noise && s_rec[ARC_R_ROOM]) {
            const short* d = s_rec[ARC_R_ROOM] + s_room_at * s_rec_ch[ARC_R_ROOM];
            place[0] = d[0] / 32768.0f;
            place[1] = d[s_rec_ch[ARC_R_ROOM] - 1] / 32768.0f;
            if (++s_room_at >= s_rec_n[ARC_R_ROOM]) s_room_at = 0;
        } else if (s_noise)
            for (i = 0; i < 10; i++) {   /* people: noise shaped like vowels, in syllables */
                float* p = s_people[i];
                float x;
                if ((p[3] -= 1.0f / rate) <= 0) {
                    p[3] = 0.09f + 0.10f * rnd();
                    p[1] = rnd() < 0.62f ? rnd() : 0;
                }
                p[0] += (p[1] - p[0]) * 40 / rate;
                x = bq(&s_talk[i], hiss()) * p[0] * 0.055f;
                room[0] += x * (1 - p[2]);
                room[1] += x * p[2];
            }
        for (k = 0; k < 2; k++) {   /* a small echoing room */
            float e = s_echo[k][(s_echo_at - 1637 - 211 * k) % ECHO] * 0.42f + s_echo[k ^ 1][(s_echo_at - 2683 + 173 * k) % ECHO] * 0.33f;
            s_damp[k] += (e - s_damp[k]) * 0.35f;
            s_echo[k][s_echo_at % ECHO] = room[k] + near[k] * 0.12f + s_damp[k];
            a[k] = room[k] * 0.6f + s_damp[k];
        }
        s_echo_at++;
        o[0] = l;
        o[1] = r;
        if (s_cabinet && s_home) {
            float m = (l + r) / 2, s = (l - r) / 2;
            for (i = 0; i < 4; i++) m = bq(&s_set[0][i], m), s = bq(&s_set[1][i], s);
            m = tanhf(m * 1.2f) / 1.2f;
            s *= 0.45f;
            s_echo[0][(s_echo_at - 1) % ECHO] += m * 0.02f;
            s_echo[1][(s_echo_at - 1) % ECHO] += m * 0.02f;
            o[0] = (m + s) * 1.06f;
            o[1] = (m - s) * 1.06f;
        } else if (s_cabinet) {
            float m = (l + r) / 2, s = (l - r) / 2;
            for (i = 0; i < 5; i++) m = bq(&s_box[0][i], m), s = bq(&s_box[1][i], s);
            m = tanhf(m * 1.4f) / 1.4f;
            s *= 0.2f;
            m += 0.20f * s_wood[0][(s_wood_at - 35) % 256] - 0.13f * s_wood[0][(s_wood_at - 61) % 256] + 0.09f * s_wood[0][(s_wood_at - 99) % 256];
            s_wood[0][s_wood_at++ % 256] = m;
            s_echo[0][(s_echo_at - 1) % ECHO] += m * 0.05f;
            s_echo[1][(s_echo_at - 1) % ECHO] += m * 0.05f;
            o[0] = (m + s) * 1.12f;
            o[1] = (m - s) * 1.12f;
        }
        for (k = 0; k < 2; k++) {
            float x = o[k] + near[k] * handv + a[k] * (s_noise ? noisev : 0.3f) + place[k] * noisev * 0.55f, y = (k ? r : l) * (1 - s_mix) + x * s_mix;
            if (y > 0.9f) y = 0.9f + 0.1f * tanhf((y - 0.9f) * 10);      /* no hard clipping when everything is loud */
            if (y < -0.9f) y = -0.9f - 0.1f * tanhf((-y - 0.9f) * 10);
            if (s_mix <= 0) y = k ? r : l;
            out[n * 2 + k] = (short)(y * 32767);
        }
    }
}
