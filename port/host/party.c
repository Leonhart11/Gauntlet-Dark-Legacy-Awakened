/* Party Cameras (see party.h) */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/camera.h"
#include "code/game/bosscam.h"
#include "code/game/newcam.h"
#include "code/game/mathfunc.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/player.h"
#include "code/game/enemy.h"
#include "code/game/items.h"
#include "code/game/options.h"
#include "game/gamemode.h"
#include "game/pbwindow.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_window.h"
#include "code/mb/pb_tree.h"
#include "code/mb/pb_window.h"
#include "coop.h"
#include "party.h"
#include "chat.h"
#include "cols.h"
#include "net_game.h"
#include "spectate.h"
#include "trialmods.h"
#include "host.h"

#define NPLAYERS 8
#define PI 3.14159265f
#define BACK_INSIDE 0.6f      /* back with the group: everyone would be inside this part of the widest main view ... */
#define BACK_EDGE 1.2f        /* ... and the hero is at least about to come into it ... */
#define BACK_SECONDS 0.3f     /* ... for this long */
#define SETTLE_SECONDS 1.0f   /* the main camera has this long to take them in again */
#define LEFT_OUTSIDE 1.15f    /* left behind (a lift, a teleporter): outside this much of it, as long */
#define OPEN_SECONDS 0.3f
#define ZOOM_OUT 1.4f         /* before anyone leaves, the main camera goes back to this much of the level's widest distance */
#define ZOOM_BACK 10.0f       /* how fast it goes there, a second ... */
#define ZOOM_HOME 3.0f        /* ... and home again */
#define STAY 0.35f            /* a window keeps its place until another one fits the hero's way this much better ... */
#define STAY_SIDE 0.35f       /* ... and one at the other edge this much more */
#define LOWER 0.1f            /* straight to the side: the lower place, Coop Scaling's numbers and the scroll are above */
#define OFF_CHAT 1.2f         /* so much worse is a place on the chat */
#define WIDEST 0.28f          /* of the picture's width, so that its middle stays free also in 4:3 */
#define GAP (2.0f / 120.0f)   /* between windows, and to the picture's edge */
#define PUSH 0.25f            /* the stick has to be moved this much to leave: a shove from an enemy is not enough */
#define JOIN_DIST 16.0f       /* two lone heroes this close share a window ... */
#define SPLIT_DIST 24.0f      /* ... until they are this far apart */
#define REACH 50.0f           /* what is this near a lone hero is awake (items.c debugcam_item_dist_sq: 50 too) */
#define BESIDE 20.0f          /* party_beside */
#define TURN_SECONDS 1.7f     /* the level's own cameras turn this long */

typedef struct {
    s32 apart;
    s32 with;            /* the lone hero whose window this one shares, or its own number */
    f32 edge_time;       /* how long the hero has been back inside, or left outside; below 0: just back */
    f32 open;            /* the window: 0 closed, 1 open */
    s32 transmitter;     /* the level camera that sets the direction */
    f32 turn;            /* seconds left of the turn to it */
    f32 x, y, width;     /* the window's middle and width, in halves of the picture's height from its middle, y up */
    f32 side, up;        /* ... and which place that is (place_at) */
    struct newcam cam;
} View;

static View s_v[NPLAYERS];
static f32 s_dist;       /* party_zoom: the main camera's distance while it is beyond the level's widest, else 0 */
static s32 s_base_slots = 25;
static const unsigned char s_rgb[NUM_COLORS][3] = {{232, 200, 64}, {80, 128, 240}, {224, 64, 56}, {72, 200, 80},
                                                     {40, 200, 192}, {168, 64, 200}, {240, 112, 32}, {236, 236, 236}};

static s32 counts(s32 i) {   /* as newcam.c CamIsPlayerValid: the main camera looks at this hero */
    const Player* p = &players[i];
    return !net_camera_skips(i) && !(p->hud_flags & 0x20) && (p->state == 1 || p->state == 4);
}

static s32 group_size(void) {
    s32 i, n = 0;
    for (i = 0; i < NPLAYERS; i++) {
        n += counts(i) && !s_v[i].apart;
    }
    return n;
}

/* ordinary play under the shared camera: no boss, no camera cut, no level start */
static s32 playing(void) {
    return game_mode == MG_PLAY && newcam_mode == 2 && StdCam != NULL && start_of_stage == 0 && end_of_stage == 0 &&
           cam_wait == 0 && level_data != NULL && level_data->camera != NULL;
}

void party_reset(void) {
    memset(s_v, 0, sizeof s_v);
    s_dist = 0.0f;
}

int party_apart(int num) {
    return s_v[num].apart;
}

static f32 wrap(f32 a) {
    while (a > PI) {
        a -= 2.0f * PI;
    }
    while (a <= -PI) {
        a += 2.0f * PI;
    }
    return a;
}

/* ---- the main camera goes back before anyone gets a window ---- */

static s32 zooms(void) {
    s32 i, n = 0;
    for (i = 0; i < NPLAYERS; i++) {
        n += counts(i);
    }
    return n > 1 && g_coop.party_cameras && playing();
}

/* the widest distance for heroes who walk apart; `most`: the level's own widest, the limit in its closer areas */
float party_zoom_max(float max, float most) {
    f32 wide = max * ZOOM_OUT;
    if (!zooms()) {
        return max;
    }
    if (max < most && wide > most) {
        wide = most;
    }
    return wide;
}

/* the distance that shows everyone, `max` the original's widest: up to there it is the original's, beyond it eases, as a
 * hero who leaves or comes back changes it at once */
float party_zoom(float dist, float max) {
    if (!zooms() || (dist <= max && s_dist <= max)) {
        s_dist = 0.0f;
        return dist;
    }
    if (s_dist < max) {
        s_dist = max;
    }
    s_dist += (dist - s_dist) * (1.0f - __builtin_expf(-(dist > s_dist ? ZOOM_BACK : ZOOM_HOME) * SPF));
    return s_dist;
}

/* items.c: how much farther than in the original the main view reaches now */
float party_reach(void) {
    f32 most;
    if (s_dist <= 0.0f || !playing()) {
        return 1.0f;
    }
    most = level_data->camera->maxrad;
    return most > 0.0f && StdCam->dist > most ? StdCam->dist / most : 1.0f;
}

/* ---- the main group ---- */

/* how far out of the widest main view (its middle 0, its edge 1) a hero stands when it looks at `attn`; behind the
 * camera counts as far out */
static f32 out_of_view(const Player* p, const NcVec3* attn) {
    const f32* m = (const f32*)StdCam;
    f32 d[3], x, y, z;
    d[0] = p->pos[0] - (attn->x - StdCam->lookdir.x * StdCam->cur_max_dist);
    d[1] = p->pos[1] - (attn->y - StdCam->lookdir.y * StdCam->cur_max_dist);
    d[2] = p->pos[2] - (attn->z - StdCam->lookdir.z * StdCam->cur_max_dist);
    x = d[0] * m[0] + d[1] * m[1] + d[2] * m[2];
    y = d[0] * m[4] + d[1] * m[5] + d[2] * m[6];
    z = d[0] * m[8] + d[1] * m[9] + d[2] * m[10];
    if (z < 1.0f) {
        return 100.0f;
    }
    x = __builtin_fabsf(x) / (z * MboxWinPtr->hvam * gfx_extra_wide());   /* as CalcDist (newcam.c) */
    y = __builtin_fabsf(y) / (z * MboxWinPtr->vvam);
    return x > y ? x : y;
}

/* the same for everyone once the lone hero is back: the main camera then looks at the middle between them */
static f32 out_together(s32 num) {
    const Player* p = &players[num];
    NcVec3 mid;
    f32 out, o;
    s32 i;
    mid.x = 0.5f * (StdCam->attn.x + p->col_pos[0]);
    mid.y = 0.5f * (StdCam->attn.y + p->col_pos[1]);
    mid.z = 0.5f * (StdCam->attn.z + p->col_pos[2]);
    out = out_of_view(p, &mid);
    for (i = 0; i < NPLAYERS; i++) {
        if (counts(i) && !s_v[i].apart) {
            o = out_of_view(&players[i], &mid);
            out = o > out ? o : out;
        }
    }
    return out;
}

static s32 is_back(s32 num) {
    return group_size() > 0 && out_of_view(&players[num], &StdCam->attn) < BACK_EDGE && out_together(num) < BACK_INSIDE;
}

static s32 find_transmitter(const f32* pos, s32 cur) {
    s32 i, best = cur;
    f32 d, min = 0.0f;
    if (cur >= 0 && cur < NumTransmitters) {
        const f32* t = Transmitters[cur].pos;
        /* the original's hysteresis: another one has to be clearly nearer (2/3 of the distance) */
        min = 0.4444f * ((pos[0] - t[0]) * (pos[0] - t[0]) + (pos[1] - t[1]) * (pos[1] - t[1]) + (pos[2] - t[2]) * (pos[2] - t[2]));
    }
    for (i = 0; i < NumTransmitters; i++) {
        const f32* t = Transmitters[i].pos;
        if (Transmitters[i].attract != 0 || i == cur) {
            continue;
        }
        d = (pos[0] - t[0]) * (pos[0] - t[0]) + (pos[1] - t[1]) * (pos[1] - t[1]) + (pos[2] - t[2]) * (pos[2] - t[2]);
        if (best < 0 || d < min) {
            min = d;
            best = i;
        }
    }
    return best;
}

static f32 window_dist(void) {
    return 0.75f * level_data->camera->minrad;
}

static void look(struct newcam* cam) {
    YawVec3(fvector, &cam->lookdir.x, -cam->yaw);
    PitchVec3(&cam->lookdir.x, &cam->lookdir.x, -cam->pitch);
    cam->pos.x = cam->attn.x - cam->lookdir.x * cam->dist;
    cam->pos.y = cam->attn.y - cam->lookdir.y * cam->dist;
    cam->pos.z = cam->attn.z - cam->lookdir.z * cam->dist;
    CamLookInDir(&cam->lookdir.x, cam);
}

static void leave(s32 num) {
    View* v = &s_v[num];
    const Player* p = &players[num];
    v->apart = 1;
    v->with = num;
    v->edge_time = 0.0f;
    v->transmitter = Cur3DTransmitter;
    v->turn = 0.0f;
    v->cam = *StdCam;   /* the window starts with the main camera's direction */
    v->cam.attn.x = p->col_pos[0];
    v->cam.attn.y = p->col_pos[1];
    v->cam.attn.z = p->col_pos[2];
    v->cam.dist = window_dist();
    look(&v->cam);
    host_log("party cameras: player %d leaves the main view\n", (int)num + 1);
}

/* hero num is outside the main view though nobody walked over its edge. When that is so for most of the group, it is the
 * others who went away: they get the window, and the main camera stays with the many. With as many outside as inside, it is
 * those who walk who went away */
static void left_behind(s32 num) {
    s32 i, group = group_size(), outside = 0, walking = 0, out[NPLAYERS];
    for (i = 0; i < NPLAYERS; i++) {
        out[i] = counts(i) && !s_v[i].apart && out_of_view(&players[i], &StdCam->attn) > 1.0f;
        outside += out[i];
        walking += counts(i) && !s_v[i].apart && !out[i] && PlayerControl[i].joymag >= PUSH;
    }
    if (2 * outside < group || outside == group || (2 * outside == group && (!walking || PlayerControl[num].joymag >= PUSH))) {
        leave(num);
        return;
    }
    for (i = 0; i < NPLAYERS; i++) {
        if (counts(i) && !s_v[i].apart && !out[i]) {
            leave(i);
        }
        s_v[i].edge_time = out[i] ? -SETTLE_SECONDS : s_v[i].edge_time;
    }
}

int party_leaves(int num, const float* dpos) {
    const Player* p = &players[num];
    s32 i;
    if (s_v[num].apart || s_v[num].edge_time < 0.0f) {
        return 1;
    }
    if (PlayerControl[num].joymag < PUSH || !g_coop.party_cameras || !playing() || !counts(num) || group_size() < 2) {
        return 0;
    }
    /* the same four planes and the same points of the hero as NewCamLimitPlayerDpos, which stops the hero in the original
     * game. With any other point (col_pos is higher up) there is a strip at the edge where it stops them and no window opens */
    for (i = 0; i < 4; i++) {
        const NcVec3* n = &StdCam->normal[i].normal;
        const f32* at = i == 3 ? p->pos : p->effectpos;
        f32 x = at[0] + dpos[0] - (StdCam->attn.x - StdCam->lookdir.x * StdCam->cur_max_dist);
        f32 y = at[1] + dpos[1] - (StdCam->attn.y - StdCam->lookdir.y * StdCam->cur_max_dist);
        f32 z = at[2] + dpos[2] - (StdCam->attn.z - StdCam->lookdir.z * StdCam->cur_max_dist);
        if (x * n->x + y * n->y + z * n->z > 0.0f && dpos[0] * n->x + dpos[1] * n->y + dpos[2] * n->z > 0.0f) {
            leave(num);
            return 1;
        }
    }
    return 0;
}

/* nobody is left in the main group: the lone hero nearest to it takes the main camera, as their window shows it */
static void take_main_camera(void) {
    s32 i, best = -1;
    f32 d, min = 0.0f;
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        if (!s_v[i].apart || !counts(i)) {
            continue;
        }
        d = (p->pos[0] - StdCam->attn.x) * (p->pos[0] - StdCam->attn.x) + (p->pos[2] - StdCam->attn.z) * (p->pos[2] - StdCam->attn.z);
        if (best < 0 || d < min) {
            best = i;
            min = d;
        }
    }
    if (best >= 0) {
        const struct newcam* c = &s_v[best].cam;
        StdCam->yaw = c->yaw;
        StdCam->pitch = c->pitch;
        StdCam->attn = c->attn;
        StdCam->dist = c->dist;
        for (i = 0; i < 9; i++) {
            StdCam->histAttnPos[i] = c->attn;
            StdCam->histDist[i] = c->dist;
        }
        Cur3DTransmitter = s_v[best].transmitter;
        StdCam->lastTransmitter = -1;   /* the turn starts again from here */
        s_v[best].apart = 0;
        s_v[best].open = 0.0f;
        host_log("party cameras: player %d takes the main camera\n", (int)best + 1);
    }
}

/* the main camera stands by this hero from one frame to the next (spectate.c) */
void party_look_at(int num) {
    const Player* p = &players[num];
    s32 i, t;
    if (!playing()) {
        return;
    }
    s_v[num].apart = 0;
    s_v[num].open = 0.0f;
    s_v[num].edge_time = -SETTLE_SECONDS;
    t = find_transmitter(p->pos, -1);
    if (t >= 0) {
        StdCam->yaw = wrap(Transmitters[t].pyr[1] - PI);
        StdCam->pitch = -Transmitters[t].pyr[0];
        if (StdCam->pitch > -level_data->camera->minpitch) {
            StdCam->pitch = -level_data->camera->minpitch;
        }
        Cur3DTransmitter = t;
    }
    StdCam->attn.x = p->col_pos[0];
    StdCam->attn.y = p->col_pos[1];
    StdCam->attn.z = p->col_pos[2];
    StdCam->dist = window_dist();
    for (i = 0; i < 9; i++) {
        StdCam->histAttnPos[i] = StdCam->attn;
        StdCam->histDist[i] = StdCam->dist;
    }
    StdCam->lastTransmitter = -1;
    look(StdCam);
}

/* ---- the windows ---- */

static f32 hero_dist(s32 a, s32 b) {
    f32 x = players[a].pos[0] - players[b].pos[0], y = players[a].pos[1] - players[b].pos[1], z = players[a].pos[2] - players[b].pos[2];
    return __builtin_sqrtf(x * x + y * y + z * z);
}

static void share_windows(void) {
    s32 i, j;
    for (i = 0; i < NPLAYERS; i++) {
        s32 was = s_v[i].with;
        if (!s_v[i].apart) {
            continue;
        }
        s_v[i].with = i;
        for (j = 0; j < i; j++) {
            if (s_v[j].apart && s_v[j].with == j && hero_dist(i, j) < (was == j ? SPLIT_DIST : JOIN_DIST)) {
                s_v[i].with = j;
                break;
            }
        }
        if (was != i && s_v[i].with == i && was < NPLAYERS && s_v[was].apart) {
            s_v[i].cam = s_v[was].cam;   /* a window of their own again, starting from the shared view */
            s_v[i].transmitter = s_v[was].transmitter;
            s_v[i].turn = s_v[was].turn;
        }
    }
}

/* the heroes in window i: how many, and the middle of them */
static s32 window_heroes(s32 i, f32* mid) {
    s32 j, k, n = 0;
    mid[0] = mid[1] = mid[2] = 0.0f;
    for (j = 0; j < NPLAYERS; j++) {
        if (s_v[j].apart && s_v[j].with == i) {
            for (k = 0; k < 3; k++) {
                mid[k] += players[j].col_pos[k];
            }
            n++;
        }
    }
    if (n > 0) {
        mid[0] /= n;
        mid[1] /= n;
        mid[2] /= n;
    }
    return n;
}

static void move_window(s32 i) {
    View* v = &s_v[i];
    struct newcam* cam = &v->cam;
    f32 mid[3], k, yaw, pitch, dist;
    s32 n = window_heroes(i, mid), t;
    if (n == 0) {
        return;
    }
    t = find_transmitter(mid, v->transmitter);
    if (t != v->transmitter) {
        v->transmitter = t;
        v->turn = TURN_SECONDS;
    }
    if (v->turn > 0.0f && t >= 0) {
        yaw = wrap(Transmitters[t].pyr[1] - PI);
        pitch = -Transmitters[t].pyr[0];
        if (pitch > -level_data->camera->minpitch) {
            pitch = -level_data->camera->minpitch;
        }
        k = SPF < v->turn ? SPF / v->turn : 1.0f;
        cam->yaw = wrap(cam->yaw + k * wrap(yaw - cam->yaw));
        cam->pitch = wrap(cam->pitch + k * wrap(pitch - cam->pitch));
        v->turn -= SPF;
    }
    k = 1.0f - __builtin_expf(-8.0f * SPF);
    cam->attn.x += k * (mid[0] - cam->attn.x);
    cam->attn.y += k * (mid[1] - cam->attn.y);
    cam->attn.z += k * (mid[2] - cam->attn.z);
    dist = window_dist() * (n > 1 ? 1.35f : 1.0f);
    cam->dist += k * (dist - cam->dist);
    look(cam);
}

/* the way from the main view to a place: on the screen while it is near the picture, else over the floor from the main
 * group's middle. A unit vector, x right and y up; 0 when there is none. `out`: the main view does not show it */
static s32 way_to(const f32* pos, const f32* m, const f32* eye, const f32* mid, f32* dx, f32* dy, s32* out) {
    f32 d[3], x, y, z, t;
    s32 j;
    for (j = 0; j < 3; j++) {
        d[j] = pos[j] - eye[j];
    }
    x = d[0] * m[0] + d[1] * m[1] + d[2] * m[2];
    y = d[0] * m[4] + d[1] * m[5] + d[2] * m[6];
    z = d[0] * m[8] + d[1] * m[9] + d[2] * m[10];
    if (z > 1.0f) {
        x /= z * MboxWinPtr->hvam * gfx_wide_factor();
        y /= z * MboxWinPtr->vvam;
    }
    *out = z <= 1.0f || __builtin_fabsf(x) > 1.0f || __builtin_fabsf(y) > 1.0f;
    if (z > 1.0f && __builtin_fabsf(x) < 4.0f && __builtin_fabsf(y) < 4.0f) {
        *dx = x * gfx_aspect();
        *dy = y;
    } else {   /* far behind the camera or beside it */
        f32 gx = pos[0] - mid[0], gz = pos[2] - mid[2], fl = __builtin_sqrtf(m[8] * m[8] + m[10] * m[10] + 1e-6f);
        *dx = gx * m[0] + gz * m[2];
        *dy = (gx * m[8] + gz * m[10]) / fl;
    }
    t = __builtin_sqrtf(*dx * *dx + *dy * *dy);
    if (t <= 1e-4f) {
        return 0;
    }
    *dx /= t;
    *dy /= t;
    return 1;
}

static s32 group_middle(f32* mid) {
    s32 i, j, n = 0;
    mid[0] = mid[1] = mid[2] = 0.0f;
    for (i = 0; i < NPLAYERS; i++) {
        if (counts(i) && !s_v[i].apart) {
            for (j = 0; j < 3; j++) {
                mid[j] += players[i].col_pos[j];
            }
            n++;
        }
    }
    for (j = 0; j < 3 && n > 0; j++) {
        mid[j] /= n;
    }
    return n;
}

/* The windows stand in a column at the left and one at the right edge of the picture, never at the middle of its top or
 * bottom: there they would cover the main group. A hero who went up or down gets the upper or lower end of the nearer
 * column. Up to four windows have two places in each column, up to six three, seven four. Two never stand on each other:
 * the second one takes the next best place. A place is its side, -1 or 1, and its height in the column, -1 to 1. */
static f32 place_up(s32 row, s32 rows) {
    return 2.0f * row / (rows - 1) - 1.0f;
}

static void place_at(f32 side, f32 up, f32 width, f32 floor, f32* x, f32* y) {
    f32 h = 0.75f * width, low = floor + 0.5f * h, high = 1.0f - GAP - 0.5f * h;
    *x = side * (gfx_aspect() - GAP - 0.5f * width);
    *y = low + 0.5f * (up + 1.0f) * (high - low);
}

/* this place is the one window v has, also when the columns had another number of places then */
static s32 has_place(const View* v, f32 side, f32 up, s32 rows) {
    return v->side == side && __builtin_fabsf(v->up - up) <= 1.01f / (rows - 1);
}

/* the chat's window (online), wherever the player put it: also while its lines have faded, or a window would move away
 * from every message */
static s32 on_chat(f32 x, f32 y, f32 width) {
    f32 r[4];
    if (!chat_rect(r)) {
        return 0;
    }
    return x - 0.5f * width < (r[2] - 256.0f) / 192.0f && x + 0.5f * width > (r[0] - 256.0f) / 192.0f &&
           y - 0.375f * width < 1.0f - r[1] / 192.0f && y + 0.375f * width > 1.0f - r[3] / 192.0f;
}

static s32 is_window(s32 i) {
    return s_v[i].apart && s_v[i].with == i && s_v[i].open > 0.0f;
}

static void place_windows(void) {
    s32 i, j, k, n = 0, rows, pass, best, out, set[NPLAYERS] = {0}, old[NPLAYERS];
    f32 floor, panel, width, high, mid[3], at[3], tx[NPLAYERS], ty[NPLAYERS], dx, dy, x, y, side, up, score, top = 0.0f;
    f32 ease = 1.0f - __builtin_expf(-6.0f * SPF);
    for (i = 0; i < NPLAYERS; i++) {
        old[i] = is_window(i) && s_v[i].width > 0.0f;
        n += is_window(i);
        if (s_v[i].open <= 0.0f) {
            s_v[i].width = 0.0f;   /* closed: the next one opens where its hero goes */
        }
    }
    if (n == 0) {
        return;
    }
    gfx_subview_room(&floor, &panel);
    high = 1.0f - floor;
    /* all of one size, and small enough that a column of them fits */
    rows = n > 6 ? 4 : n > 4 ? 3 : 2;
    width = panel * (n > 2 ? 1.1f : 1.4f);
    x = WIDEST * 2.0f * gfx_aspect();
    y = (high - rows * GAP) / rows / 0.75f;
    width = width > x ? x : width;
    width = width > y ? y : width;
    if (!group_middle(mid)) {
        mid[0] = StdCam->attn.x;
        mid[1] = StdCam->attn.y;
        mid[2] = StdCam->attn.z;
    }
    for (pass = 0; pass < 2; pass++) {   /* the windows that are open choose first */
        for (i = 0; i < NPLAYERS; i++) {
            View* v = &s_v[i];
            if (!is_window(i) || old[i] != (pass == 0)) {
                continue;
            }
            window_heroes(i, at);
            if (!way_to(at, (const f32*)StdCam, &StdCam->pos.x, mid, &dx, &dy, &out)) {
                dx = old[i] ? v->side : 0.0f;
                dy = old[i] ? v->up : -1.0f;
            }
            best = -1;
            for (k = 0; k < 2 * rows; k++) {
                side = k & 1 ? 1.0f : -1.0f;
                up = place_up(k >> 1, rows);
                place_at(side, up, width, floor, &x, &y);
                score = dx * side + (dy - LOWER) * up;
                if (old[i] && v->side == side) {
                    score += STAY_SIDE + (has_place(v, side, up, rows) ? STAY : 0.0f);
                }
                if (on_chat(x, y, width)) {
                    score -= OFF_CHAT;
                }
                for (j = 0; j < NPLAYERS; j++) {
                    if (set[j] && __builtin_fabsf(tx[j] - x) < width && __builtin_fabsf(ty[j] - y) < 0.75f * width) {
                        score -= 10.0f;
                    } else if (j != i && old[j] && !set[j] && has_place(&s_v[j], side, up, rows)) {
                        score -= 0.5f;   /* another one's place, who has not chosen yet */
                    }
                }
                if (best < 0 || score > top) {
                    best = k;
                    top = score;
                }
            }
            side = best & 1 ? 1.0f : -1.0f;
            up = place_up(best >> 1, rows);
            place_at(side, up, width, floor, &tx[i], &ty[i]);
            set[i] = 1;
            if (old[i] && v->side != side && v->apart) {
                v->open = 0.01f;   /* to the other edge: it opens there anew, on its way it would cross the middle */
            }
            if (!old[i] || v->side != side) {   /* it opens here */
                v->x = tx[i];
                v->y = ty[i];
                v->width = width;
            }
            v->side = side;
            v->up = up;
            v->x += ease * (tx[i] - v->x);
            v->y += ease * (ty[i] - v->y);
            v->width += ease * (width - v->width);
        }
    }
}

void party_frame(void) {
    s32 i, target;
    if (!playing()) {
        return;
    }
    for (i = 0; i < NPLAYERS; i++) {
        View* v = &s_v[i];
        if (!counts(i)) {
            if (v->apart && players[i].state != 1 && players[i].state != 4 && players[i].state != 8) {
                v->apart = 0;   /* out of play */
            }
            continue;
        }
        if (v->edge_time < 0.0f) {
            v->edge_time = v->edge_time + SPF > 0.0f ? 0.0f : v->edge_time + SPF;
            continue;
        }
        if (v->apart ? is_back(i) : g_coop.party_cameras && group_size() > 1 && out_of_view(&players[i], &StdCam->attn) > LEFT_OUTSIDE) {
            v->edge_time += SPF;
            if (v->edge_time >= BACK_SECONDS) {
                if (v->apart) {
                    v->apart = 0;
                    v->edge_time = -SETTLE_SECONDS;
                    host_log("party cameras: player %d is back in the main view\n", (int)i + 1);
                } else {
                    left_behind(i);
                }
            }
        } else {
            v->edge_time = 0.0f;
        }
    }
    if (group_size() == 0) {
        take_main_camera();
    }
    share_windows();
    for (i = 0; i < NPLAYERS; i++) {
        View* v = &s_v[i];
        f32 step = SPF / OPEN_SECONDS;
        if (v->apart && v->with == i) {
            v->open = v->open + step > 1.0f ? 1.0f : v->open + step;
            move_window(i);
        } else if (v->open > 0.0f) {   /* closing: it still follows the hero */
            v->open = v->open - step < 0.0f ? 0.0f : v->open - step;
            v->cam.attn.x = players[i].col_pos[0];
            v->cam.attn.y = players[i].col_pos[1];
            v->cam.attn.z = players[i].col_pos[2];
            look(&v->cam);
        }
    }
    place_windows();
    /* every separate part of the party has the level's whole number of enemies around it */
    target = party_enemy_slots(ENEMY_SLOTS);
    if (NumEnemies < target) {
        NumEnemies = target;
    }
    while (NumEnemies > target && enemies[NumEnemies - 1].state == 0) {
        NumEnemies--;
    }
}

void party_base_slots(int slots) {
    s_base_slots = slots;
}

int party_enemy_slots(int slots) {
    s32 i, n = s_base_slots * (1 + net_enemy_parts());
    for (i = 0; i < NPLAYERS; i++) {
        if (s_v[i].apart && s_v[i].with == i) {
            n += s_base_slots;
        }
    }
    return n < slots ? n : slots;
}

/* ---- what is around a lone hero ---- */

int party_near(const float* pos, float radius) {
    s32 i;
    f32 reach = radius + REACH;
    if (net_near(pos, radius)) {
        return 1;
    }
    for (i = 0; i < NPLAYERS; i++) {
        const f32* at = players[i].pos;
        if (s_v[i].apart && (pos[0] - at[0]) * (pos[0] - at[0]) + (pos[1] - at[1]) * (pos[1] - at[1]) +
                                    (pos[2] - at[2]) * (pos[2] - at[2]) < reach * reach) {
            return 1;
        }
    }
    return 0;
}

/* On an ultra-wide picture heroes walk farther apart to the sides, past what a 16:9 one shows around the middle. What stands
 * this near one of them is awake as it would be with that hero in the middle. */
int party_beside(const float* pos, float radius) {
    s32 i;
    f32 reach = radius + BESIDE;
    if (gfx_extra_wide() <= 1.0f) {
        return 0;
    }
    for (i = 0; i < NPLAYERS; i++) {
        const f32* at = players[i].pos;
        if (counts(i) && !s_v[i].apart && (pos[0] - at[0]) * (pos[0] - at[0]) + (pos[1] - at[1]) * (pos[1] - at[1]) +
                                                  (pos[2] - at[2]) * (pos[2] - at[2]) < reach * reach) {
            return 1;
        }
    }
    return 0;
}

const float* party_focus(const float* pos, const float* attn) {
    s32 i;
    f32 d, min = 0.0f;
    const float* best = NULL;
    for (i = -1; i < NPLAYERS; i++) {
        const float* at = i < 0 ? attn : players[i].col_pos;
        if (i >= 0 && !s_v[i].apart) {
            continue;
        }
        d = (pos[0] - at[0]) * (pos[0] - at[0]) + (pos[1] - at[1]) * (pos[1] - at[1]) + (pos[2] - at[2]) * (pos[2] - at[2]);
        if (best == NULL || d < min) {
            best = at;
            min = d;
        }
    }
    return net_focus(pos, best);
}

const float* party_camera(int num, const float* mat) {
    return s_v[num].apart ? (const float*)&s_v[s_v[num].with].cam : mat;
}

float party_out(int num) {
    return !playing() ? 0.0f : s_v[num].apart ? out_together(num) : out_of_view(&players[num], &StdCam->attn);
}

/* how far right something of the 2D screen between the lines y0 and y1, `wide` wide, can stand without a window behind it */
float party_clear_right(float right, float y0, float y1, float wide) {
    s32 i;
    for (i = 0; i < NPLAYERS; i++) {
        const View* v = &s_v[i];
        f32 left = 256.0f + 192.0f * (v->x - 0.5f * v->width), up = 192.0f * (1.0f - v->y - 0.375f * v->width);
        if (v->open > 0.02f && v->width > 0.0f && left < right && left + 192.0f * v->width > right - wide && up < y1 &&
            up + 144.0f * v->width > y0) {
            right = left - 6.0f;
        }
    }
    return right;
}

int party_mouse_aim(int num, float x, float y, float* dx, float* dz) {
    const f32* m;
    f32 cx, cy, right, up;
    s32 w = s_v[num].with;
    if (!s_v[num].apart || s_v[w].width == 0.0f) {
        return 0;
    }
    cx = 256.0f + 256.0f * s_v[w].x * gfx_wide_factor() / gfx_aspect();
    cy = 192.0f - 192.0f * s_v[w].y;
    m = (const f32*)&s_v[w].cam;
    right = x - cx;
    /* the camera looks down at the floor: the same way up the screen is a longer one along the floor */
    up = (cy - y) / (__builtin_fabsf(m[9]) > 0.3f ? __builtin_fabsf(m[9]) : 0.3f);
    *dx = right * m[0] + up * m[8] / __builtin_sqrtf(m[8] * m[8] + m[10] * m[10] + 1e-6f);
    *dz = right * m[2] + up * m[10] / __builtin_sqrtf(m[8] * m[8] + m[10] * m[10] + 1e-6f);
    return 1;
}

/* ---- drawing ---- */

/* Player Markers, always on: an arrow at the edge of the main view for each hero it does not show, another PC's or one with a
 * window of their own. It fades in, keeps clear of the panels and the windows, and grows a little while they are in need */
static struct { f32 shown, dx, dy; } s_mark[NPLAYERS];
static f32 s_at[NPLAYERS][2];

static void draw_markers(void) {
    const f32* m = (const f32*)&MboxWinPtr->worldcammat;
    f32 aspect = gfx_aspect(), mid[3];
    f32 floor_y = 1.12f - 2.0f * gVpScaleY;  /* the panels begin just below */
    s32 i, j, pass, n = group_middle(mid);
    for (i = 0; i < NPLAYERS; i++) {
        const Player* p = &players[i];
        f32 dx, dy, t, step, px, py, ey, back, middle = 0.5f * (1.0f + floor_y);
        s32 out = 0;
        if (n > 0 && (net_remote(i) || s_v[i].apart) && (p->state == 1 || p->state == 4 || p->state == 8)) {
            s32 way = way_to(p->col_pos, m, &m[12], mid, &dx, &dy, &out);
            if (out && way) {
                f32 follow = s_mark[i].shown <= 0.0f ? 1.0f : 1.0f - __builtin_expf(-10.0f * SPF);
                s_mark[i].dx += (dx - s_mark[i].dx) * follow;
                s_mark[i].dy += (dy - s_mark[i].dy) * follow;
            }
        }
        step = SPF / 0.25f;
        s_mark[i].shown += out ? step : -step;
        s_mark[i].shown = s_mark[i].shown > 1.0f ? 1.0f : s_mark[i].shown < 0.0f ? 0.0f : s_mark[i].shown;
        if (s_mark[i].shown <= 0.0f) {
            continue;
        }
        /* from the middle of the view along the arrow to the border it reaches first; in halves of the picture's height */
        dx = s_mark[i].dx;
        dy = s_mark[i].dy;
        ey = 0.5f * (1.0f - floor_y) - 0.13f;
        t = 1e9f;
        if (__builtin_fabsf(dx) > 1e-4f) {
            t = (aspect - 0.13f) / __builtin_fabsf(dx);
        }
        if (__builtin_fabsf(dy) > 1e-4f && ey / __builtin_fabsf(dy) < t) {
            t = ey / __builtin_fabsf(dy);
        }
        px = dx * t;
        py = 0.5f * (1.0f + floor_y) + dy * t;
        for (pass = 0; pass < 2; pass++) {
            for (j = 0; j < NPLAYERS; j++) {   /* beside an open window, toward the middle of the view */
                const View* v = &s_v[j];
                f32 hw = 0.5f * v->width + 0.13f, hh = 0.375f * v->width + 0.13f, gx, gy;
                if (v->open <= 0.02f || v->width <= 0.0f || __builtin_fabsf(px - v->x) >= hw || __builtin_fabsf(py - v->y) >= hh) {
                    continue;
                }
                gx = v->x < 0.0f ? v->x + hw : v->x - hw;
                gy = v->y < middle ? v->y + hh : v->y - hh;
                if (__builtin_fabsf(v->x) < 0.1f ||
                    (__builtin_fabsf(v->y - middle) > 0.2f && __builtin_fabsf(gy - py) < __builtin_fabsf(gx - px))) {
                    py = gy;
                } else {
                    px = gx;
                }
            }
        }
        for (j = 0; j < i; j++) {          /* two heroes the same way: side by side */
            if (s_mark[j].shown > 0.0f && __builtin_fabsf(s_at[j][0] - px) + __builtin_fabsf(s_at[j][1] - py) < 0.16f) {
                if (__builtin_fabsf(px) > aspect - 0.2f) {
                    py += py > 0.5f * (1.0f + floor_y) ? -0.18f : 0.18f;
                } else {
                    px += px > 0.0f ? -0.18f : 0.18f;
                }
            }
        }
        s_at[i][0] = px;
        s_at[i][1] = py;
        back = p->health < 200.0f ? 1.0f + 0.12f * __builtin_sinf((f32)Time * 8.0f) : 1.0f;
        gfx_marker(px / aspect, py, dx, dy, s_rgb[p->class_id & (NUM_COLORS - 1)], s_mark[i].shown, back);
        if (g_host.headless && host_frame_number() % 60 == 0) {
            host_log("markers: hero %d at %.2f %.2f points %.2f %.2f\n", i + 1, px / aspect, py, dx, dy);
        }
    }
}

/* the meters over fallen heroes (coop.c), in the main view between the two texts pc_draw_world_label puts there: the
 * same place on the screen, the same bounds */
#define METER_HIGH 9.0f    /* of the 512x384 screen */
#define METER_WIDE 9.5f    /* times its height */
static void draw_meters(void) {
    s32 i;
    f32 k = gfx_wide_factor(), side = 256.0f * k - 6.0f - 0.5f * METER_HIGH * METER_WIDE, screen[4], pos[4], full, dy, low, x, y;
    for (i = 0; i < NPLAYERS; i++) {
        if (!coop_revive_meter(i, pos, &full, &dy, &low)) {
            continue;
        }
        MBWorldToScreen(screen, pos);
        x = screen[0] - 256.0f;
        x = x < -side ? -side : x > side ? side : x;
        y = screen[1] < 24.0f ? 24.0f : screen[1] > low ? low : screen[1];
        gfx_meter(x / (256.0f * k), 1.0f - (y + dy) / 192.0f, METER_HIGH / 384.0f, METER_WIDE, s_rgb[players[i].class_id & (NUM_COLORS - 1)], full, 1.0f);
    }
}

/* the same in a window of Party Cameras, whose camera is set: for the heroes it shows */
static void draw_window_meters(void) {
    const f32* m = (const f32*)&MboxWinPtr->worldcammat;
    s32 i, j;
    f32 pos[4], d[3], full, dy, low, x, y, z;
    for (i = 0; i < NPLAYERS; i++) {
        if (!coop_revive_meter(i, pos, &full, &dy, &low)) {
            continue;
        }
        for (j = 0; j < 3; j++) {
            d[j] = pos[j] - m[12 + j];
        }
        z = d[0] * m[8] + d[1] * m[9] + d[2] * m[10];
        if (z <= 1.0f) {
            continue;
        }
        x = (d[0] * m[0] + d[1] * m[1] + d[2] * m[2]) / (z * MboxWinPtr->hvam * gVpScaleY);
        y = (d[0] * m[4] + d[1] * m[5] + d[2] * m[6]) / (z * MboxWinPtr->vvam);
        if (x > -1.0f && x < 1.0f && y > -1.0f && y < 1.0f) {
            gfx_meter(x, y + 0.08f, 0.05f, METER_WIDE, s_rgb[players[i].class_id & (NUM_COLORS - 1)], full, 1.0f);
        }
    }
}

extern s32 EnableDrawBlit, EnableDrawFont;

static void draw_views(void) {
    static PBWINDOW win;
    static MBWINDOW mbwin;
    s32 i, blit = EnableDrawBlit, font = EnableDrawFont, drawn = 0;
    if (game_mode != MG_PLAY || end_of_stage != 0 || start_of_stage != 0 || paused != 0 || help != 0 || trig_cam_active != 0) {
        memset(s_mark, 0, sizeof s_mark);
        return;
    }
    if (newcam_mode != 2) {
        draw_markers();
        if (optmenu_active == 0) {
            draw_meters();
        }
        return;
    }
    for (i = 0; i < NPLAYERS; i++) {
        View* v = &s_v[i];
        f32 open = v->open * v->open * (3.0f - 2.0f * v->open);
        if (open <= 0.02f) {
            continue;
        }
        if (!gfx_subview_begin(v->x, v->y, v->width * open, 480.0f * gVpScaleY)) {
            continue;
        }
        if (!drawn) {
            win = *pbg->cwin_p;
            mbwin = *MboxWinPtr;
            EnableDrawBlit = EnableDrawFont = 0;
            drawn = 1;
        }
        MBCameraUpdate(&v->cam.pos.x, (f32*)&v->cam);
        pbWinSetup();
        InitFrontFaceYaw(&MboxWinPtr->worldcammat.mat[8]);
        pbTreeTraverse();
        tm_draw_window();
        draw_window_meters();
        gfx_subview_end(s_rgb[players[i].class_id & (NUM_COLORS - 1)]);
    }
    if (drawn) {   /* the game logic goes on with the main camera */
        EnableDrawBlit = blit;
        EnableDrawFont = font;
        *MboxWinPtr = mbwin;
        *pbg->cwin_p = win;
        pbWinSetup();
        InitFrontFaceYaw(&MboxWinPtr->worldcammat.mat[8]);
    }
    if (optmenu_active == 0) {
        draw_markers();
        draw_meters();
    }
}

void party_draw(void) {
    draw_views();
    coop_revive_drawn();
}
