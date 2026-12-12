/* STICK FIGHT - Miyoo Mini (Onion OS) / SDL 1.2
 * Everything is drawn in code: no image or sound assets needed.
 * Frame is rendered to a 640x480 XRGB buffer, then converted to the real
 * screen format and (optionally) flipped 180 degrees in present(). */
#include <SDL/SDL.h>
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 640
#define H 480
#define GROUND 400
#define STEP_MS (1000.0 / 60.0)
#define RGB(r, g, b) ((uint32_t)(((r) << 16) | ((g) << 8) | (b)))
#ifndef ROTATE180
#define ROTATE180 0 /* Makefile sets 1 for the miyoomini build */
#endif
#define SAVE_FILE "stickfight.sav"

static SDL_Surface *screen, *bufs;
static uint32_t *pix;
static int rot180 = ROTATE180, difficulty = 1, best = 0, running = 1, smoke = 0;
static unsigned long tick = 0;

/* ------------------------------------------------------------ drawing */
static void px(int x, int y, uint32_t c) {
    if ((unsigned)x < W && (unsigned)y < H) pix[y * W + x] = c;
}
static void rect(int x, int y, int w, int h, uint32_t c) {
    int x1 = x + w, y1 = y + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
    for (int j = y; j < y1; j++)
        for (int i = x; i < x1; i++) pix[j * W + i] = c;
}
static void disc(int cx, int cy, int r, uint32_t c) {
    for (int j = -r; j <= r; j++) {
        int w = (int)sqrtf((float)(r * r - j * j));
        rect(cx - w, cy + j, 2 * w + 1, 1, c);
    }
}
static void ring(int cx, int cy, int r, int t, uint32_t c) {
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++) {
            int d = i * i + j * j;
            if (d <= r * r && d >= (r - t) * (r - t)) px(cx + i, cy + j, c);
        }
}
static void line(float x0, float y0, float x1, float y1, int r, uint32_t c) {
    float dx = x1 - x0, dy = y1 - y0;
    int n = (int)fmaxf(fabsf(dx), fabsf(dy)) + 1;
    for (int i = 0; i <= n; i++) {
        float t = (float)i / n;
        disc((int)(x0 + dx * t + 0.5f), (int)(y0 + dy * t + 0.5f), r, c);
    }
}
static float lerp(float a, float b, float t) { return a + (b - a) * t; }
static uint32_t mix(uint32_t a, uint32_t b, float t) {
    int r = (int)lerp((a >> 16) & 255, (b >> 16) & 255, t);
    int g = (int)lerp((a >> 8) & 255, (b >> 8) & 255, t);
    int bl = (int)lerp(a & 255, b & 255, t);
    return RGB(r, g, bl);
}
static void vgrad(int y0, int y1, uint32_t a, uint32_t b) {
    for (int y = y0; y < y1; y += 2) rect(0, y, W, 2, mix(a, b, (float)(y - y0) / (y1 - y0)));
}

/* 3x5 bitmap font, upper-case only */
static const char FCH[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:!-./><+";
static const uint8_t FG[][5] = {
    {0, 0, 0, 0, 0}, {2, 5, 7, 5, 5}, {6, 5, 6, 5, 6}, {3, 4, 4, 4, 3}, {6, 5, 5, 5, 6},
    {7, 4, 6, 4, 7}, {7, 4, 6, 4, 4}, {3, 4, 5, 5, 3}, {5, 5, 7, 5, 5}, {7, 2, 2, 2, 7},
    {1, 1, 1, 5, 2}, {5, 5, 6, 5, 5}, {4, 4, 4, 4, 7}, {5, 7, 7, 5, 5}, {6, 5, 5, 5, 5},
    {2, 5, 5, 5, 2}, {6, 5, 6, 4, 4}, {2, 5, 5, 7, 3}, {6, 5, 6, 5, 5}, {3, 4, 2, 1, 6},
    {7, 2, 2, 2, 2}, {5, 5, 5, 5, 7}, {5, 5, 5, 5, 2}, {5, 5, 7, 7, 5}, {5, 5, 2, 5, 5},
    {5, 5, 2, 2, 2}, {7, 1, 2, 4, 7}, {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {6, 1, 2, 4, 7},
    {6, 1, 2, 1, 6}, {5, 5, 7, 1, 1}, {7, 4, 6, 1, 6}, {3, 4, 7, 5, 7}, {7, 1, 2, 2, 2},
    {7, 5, 7, 5, 7}, {7, 5, 7, 1, 6}, {0, 2, 0, 2, 0}, {2, 2, 2, 0, 2}, {0, 0, 7, 0, 0},
    {0, 0, 0, 0, 2}, {1, 1, 2, 4, 4}, {4, 2, 1, 2, 4}, {1, 2, 4, 2, 1}, {0, 2, 7, 2, 0}};
_Static_assert(sizeof(FCH) - 1 == sizeof(FG) / 5, "font table size mismatch");

static int text_w(const char *s, int sc) { return (int)strlen(s) * 4 * sc - sc; }
static void text_raw(int x, int y, int sc, uint32_t c, const char *s) {
    for (; *s; s++) {
        const char *p = strchr(FCH, toupper((unsigned char)*s));
        int gi = p ? (int)(p - FCH) : 0;
        for (int r = 0; r < 5; r++)
            for (int k = 0; k < 3; k++)
                if (FG[gi][r] & (4 >> k)) rect(x + k * sc, y + r * sc, sc, sc, c);
        x += 4 * sc;
    }
}
static void text(int x, int y, int sc, uint32_t c, const char *s) {
    text_raw(x + sc, y + sc, sc, RGB(0, 0, 0), s);
    text_raw(x, y, sc, c, s);
}
static void textc(int y, int sc, uint32_t c, const char *s) { text((W - text_w(s, sc)) / 2, y, sc, c, s); }

/* -------------------------------------------------------------- input */
typedef struct { int l, r, u, d, a, b, x, y, st, menu; } Pad;
static Pad pad, prv;
#define PRESS(f) (pad.f && !prv.f)
/* Miyoo Mini (Onion) key map: A=SPACE B=LCTRL X=LSHIFT Y=LALT Start=RETURN Menu=ESC.
 * Desktop extras: Z/X/C/V for A/B/X/Y. */
static void read_pad(void) {
    prv = pad;
    const Uint8 *k = SDL_GetKeyState(NULL);
    pad.l = k[SDLK_LEFT];
    pad.r = k[SDLK_RIGHT];
    pad.u = k[SDLK_UP];
    pad.d = k[SDLK_DOWN];
    pad.a = k[SDLK_SPACE] || k[SDLK_z];
    pad.b = k[SDLK_LCTRL] || k[SDLK_x];
    pad.x = k[SDLK_LSHIFT] || k[SDLK_c];
    pad.y = k[SDLK_LALT] || k[SDLK_v];
    pad.st = k[SDLK_RETURN];
    pad.menu = k[SDLK_ESCAPE];
}

/* --------------------------------------------------------------- save */
static void save(void) {
    FILE *f = fopen(SAVE_FILE, "w");
    if (f) { fprintf(f, "%d %d %d\n", best, rot180, difficulty); fclose(f); }
}
static void load(void) {
    int b, r, d;
    FILE *f = fopen(SAVE_FILE, "r");
    if (!f) return;
    if (fscanf(f, "%d %d %d", &b, &r, &d) == 3) {
        best = b > 0 ? b : 0;
        rot180 = r ? 1 : 0;
        difficulty = d < 0 ? 0 : d > 2 ? 2 : d;
    }
    fclose(f);
}

/* ------------------------------------------------------------ fighters */
enum { S_IDLE, S_WALK, S_JUMP, S_PUNCH, S_KICK, S_SPECIAL, S_BLOCK, S_HIT, S_KO };
typedef struct { int left, right, jump, block, punch, kick, special; } In;
typedef struct {
    float x, h, vx, vh, walk, meter;
    int face, st, t, stun, hp, maxhp, hit_done, queued, qt, wins, id;
    int combo, combo_disp, combo_t, flash;
    In in;
    int ai_act, ai_t;
} F;
typedef struct { int total, hs, he, dmg, stun, range, kb; } Atk;
static const Atk PUNCH = {18, 5, 9, 6, 16, 56, 4};
static const Atk KICK = {28, 9, 15, 11, 22, 74, 9};
#define SPECIAL_TOTAL 34
#define SPECIAL_SPAWN 12

typedef struct { float x, y, vx, vy; int life; uint32_t c; } Part;
typedef struct { int on, owner; float x, h, vx; } Proj;
static Part parts[96];
static Proj pr[4];
static F pl[2];
static int hitstop, shake;

static void spark(float x, float y, int n, uint32_t c) {
    for (int k = 0; k < n; k++)
        for (int i = 0; i < 96; i++)
            if (parts[i].life <= 0) {
                float a = (rand() % 628) / 100.0f, s = 2 + (rand() % 50) / 10.0f;
                parts[i] = (Part){x, y, cosf(a) * s, sinf(a) * s, 10 + rand() % 8, c};
                break;
            }
}

static void set(F *f, int s) { f->st = s; f->t = 0; f->hit_done = 0; }
static int free_state(const F *f) { return f->st <= S_JUMP || f->st == S_BLOCK; }
static void capture(F *f, const In *in) {
    if (in->punch) { f->queued = 1; f->qt = 8; }
    if (in->kick) { f->queued = 2; f->qt = 8; }
    if (in->special && f->meter >= 100) { f->queued = 3; f->qt = 8; }
}

static void hurt(F *a, F *d, int dmg, int stun, int kb) {
    int dir = d->x >= a->x ? 1 : -1;
    int blk = d->st == S_BLOCK && d->h <= 0 && (a->x - d->x) * d->face > 0;
    float cy = GROUND - 70 - d->h;
    if (blk) {
        int chip = dmg / 5 < 1 ? 1 : dmg / 5;
        d->hp -= chip;
        if (d->hp < 1) d->hp = 1; /* chip damage never kills */
        d->vx = dir * kb * 0.5f;
        d->flash = 8;
        d->meter = fminf(100, d->meter + 4);
        hitstop = 3;
        spark(d->x + d->face * 26, cy, 5, RGB(130, 210, 255));
        return;
    }
    d->hp -= dmg;
    a->combo = (d->st == S_HIT) ? a->combo + 1 : 1;
    a->combo_disp = a->combo;
    a->combo_t = 70;
    stun -= (a->combo - 1) * 3;
    if (stun < 8) stun = 8;
    a->meter = fminf(100, a->meter + dmg * 1.6f);
    d->meter = fminf(100, d->meter + dmg * 0.7f);
    hitstop = dmg > 9 ? 7 : 5;
    shake = dmg > 9 ? 8 : 5;
    d->queued = 0;
    spark(d->x - dir * 10, cy, 8, RGB(255, 240, 120));
    if (d->hp <= 0) {
        d->hp = 0;
        set(d, S_KO);
        d->vx = dir * 7;
        d->vh = 7;
        hitstop = 16;
        shake = 14;
        spark(d->x, cy, 20, RGB(255, 255, 255));
    } else {
        set(d, S_HIT);
        d->stun = stun;
        d->vx = dir * kb;
        if (d->h > 0) d->vh = 3;
    }
}

static void try_hit(F *a, F *d, const Atk *k) {
    float dx = (d->x - a->x) * a->face;
    if (d->st == S_KO || dx < -10 || dx > k->range) return;
    if (fabsf(d->h - a->h) > 60) return;
    a->hit_done = 1;
    hurt(a, d, k->dmg, k->stun, k->kb);
}

static void spawn_proj(F *f) {
    for (int i = 0; i < 4; i++)
        if (!pr[i].on) { pr[i] = (Proj){1, f->id, f->x + f->face * 30, f->h, f->face * 8.0f}; break; }
}

static void fupdate(F *f, F *o) {
    In *in = &f->in;
    int ground;
    f->t++;
    if (f->flash > 0) f->flash--;
    if (f->combo_t > 0) f->combo_t--;
    if (o->st != S_HIT && o->st != S_KO) f->combo = 0;
    capture(f, in);
    if (f->qt > 0 && --f->qt == 0) f->queued = 0;
    ground = f->h <= 0;

    if (free_state(f)) {
        if (ground && f->st != S_JUMP) f->face = o->x > f->x ? 1 : -1;
        if (f->queued) {
            int q = f->queued;
            f->queued = 0;
            if (q == 1) set(f, S_PUNCH);
            else if (q == 2) set(f, S_KICK);
            else { f->meter = 0; set(f, S_SPECIAL); }
        } else if (ground) {
            int d = in->right - in->left;
            if (in->jump) { f->vh = 12.5f; f->vx = d * 3.2f; set(f, S_JUMP); }
            else if (in->block) { f->vx = 0; f->st = S_BLOCK; }
            else if (d) {
                f->vx = d * (d == f->face ? 3.2f : 2.5f);
                f->st = S_WALK;
                f->walk += fabsf(f->vx) * 0.13f;
            } else { f->vx = 0; f->st = S_IDLE; }
        } else f->st = S_JUMP;
    } else {
        switch (f->st) {
        case S_PUNCH:
        case S_KICK: {
            const Atk *k = f->st == S_PUNCH ? &PUNCH : &KICK;
            if (ground) f->vx *= 0.8f;
            if (f->t >= k->hs && f->t <= k->he && !f->hit_done) try_hit(f, o, k);
            if (f->t >= k->total) set(f, ground ? S_IDLE : S_JUMP);
            break;
        }
        case S_SPECIAL:
            if (ground) f->vx *= 0.8f;
            if (f->t == SPECIAL_SPAWN) spawn_proj(f);
            if (f->t >= SPECIAL_TOTAL) set(f, ground ? S_IDLE : S_JUMP);
            break;
        case S_HIT:
            if (ground) f->vx *= 0.85f;
            if (f->t >= f->stun) set(f, ground ? S_IDLE : S_JUMP);
            break;
        case S_KO:
            if (ground) f->vx *= 0.9f;
            break;
        }
    }
    f->x += f->vx;
    if (f->x < 24) { f->x = 24; f->vx = 0; }
    if (f->x > W - 24) { f->x = W - 24; f->vx = 0; }
    if (f->h > 0 || f->vh > 0) {
        f->h += f->vh;
        f->vh -= 0.7f;
        if (f->h <= 0) {
            f->h = 0;
            f->vh = 0;
            if (f->st == S_JUMP) { f->st = S_IDLE; f->vx = 0; }
        }
    }
}

/* ----------------------------------------------------------------- AI */
enum { A_WAIT, A_APPR, A_RETR, A_PUNCH, A_KICK, A_BLOCK, A_JUMP, A_SPEC };
static float ai_lvl = 3;

static void ai_think(F *m, F *o) {
    In *in = &m->in;
    memset(in, 0, sizeof *in);
    float dist = fabsf(o->x - m->x);
    int tw = o->x > m->x ? 1 : -1;
    int interval = (int)(46 - ai_lvl * 3.2f);
    if (interval < 10) interval = 10;
    float bp = 0.12f + ai_lvl * 0.075f;
    if (bp > 0.85f) bp = 0.85f;
    int threat = (o->st == S_PUNCH || o->st == S_KICK) && dist < 95;
    for (int i = 0; i < 4; i++)
        if (pr[i].on && pr[i].owner != m->id && fabsf(pr[i].x - m->x) < 150) threat = 1;
    if (threat && m->ai_act != A_BLOCK && rand() % 100 < (int)(bp * 22)) { m->ai_act = A_BLOCK; m->ai_t = 20; }

    if (m->ai_t > 0) m->ai_t--;
    else {
        int r = rand() % 100;
        int a;
        if (rand() % 100 < 30 - ai_lvl * 2.5f) { a = A_WAIT; m->ai_t = interval / 2 + rand() % interval; }
        else if (m->meter >= 100 && dist > 140 && r < 60) a = A_SPEC;
        else if (dist > 115) { a = r < 72 ? A_APPR : r < 82 ? A_JUMP : A_WAIT; m->ai_t = 8 + rand() % 18; }
        else if (dist > 62) {
            a = r < 38 ? A_KICK : r < 62 ? A_APPR : r < 76 ? A_PUNCH : r < 88 ? A_RETR : A_WAIT;
            m->ai_t = 6 + rand() % 12;
        } else {
            a = r < 38 ? A_PUNCH : r < 60 ? A_KICK : r < 70 ? A_BLOCK : r < 86 ? A_RETR : A_WAIT;
            m->ai_t = 8 + rand() % 14;
        }
        if (a == A_BLOCK) m->ai_t = 20;
        m->ai_act = a;
    }
    switch (m->ai_act) {
    case A_APPR: if (tw > 0) in->right = 1; else in->left = 1; break;
    case A_RETR: if (tw > 0) in->left = 1; else in->right = 1; break;
    case A_BLOCK: in->block = 1; break;
    case A_JUMP:
        in->jump = 1;
        if (tw > 0) in->right = 1; else in->left = 1;
        m->ai_act = A_WAIT; m->ai_t = interval / 2;
        break;
    case A_PUNCH: in->punch = 1; m->ai_act = A_WAIT; m->ai_t = interval / 2 + rand() % (interval / 2 + 1); break;
    case A_KICK: in->kick = 1; m->ai_act = A_WAIT; m->ai_t = interval / 2 + rand() % (interval / 2 + 1); break;
    case A_SPEC: in->special = 1; m->ai_act = A_WAIT; m->ai_t = interval; break;
    default: break;
    }
}

/* -------------------------------------------------------- fighter art */
static void ik(float sx, float sy, float *tx, float *ty, float l1, float l2, float bend, float *ex, float *ey) {
    float dx = *tx - sx, dy = *ty - sy, d = sqrtf(dx * dx + dy * dy);
    if (d < 6) { dx = 0; dy = 6; d = 6; }
    float mx = l1 + l2 - 0.5f;
    if (d > mx) { dx *= mx / d; dy *= mx / d; d = mx; }
    *tx = sx + dx;
    *ty = sy + dy;
    float a = (l1 * l1 - l2 * l2 + d * d) / (2 * d), h2 = l1 * l1 - a * a, hh = h2 > 0 ? sqrtf(h2) : 0;
    *ex = sx + dx * a / d + (-dy / d) * hh * bend;
    *ey = sy + dy * a / d + (dx / d) * hh * bend;
}
static void limb(float sx, float sy, float tx, float ty, float l1, float l2, float bend, uint32_t c) {
    float ex, ey;
    ik(sx, sy, &tx, &ty, l1, l2, bend, &ex, &ey);
    line(sx, sy, ex, ey, 2, c);
    line(ex, ey, tx, ty, 2, c);
}

static void draw_fighter(const F *f, int ox, int oy, uint32_t c) {
    float fc = (float)f->face;
    uint32_t dim = (c >> 1) & 0x7F7F7F;
    if (f->st == S_KO) {
        float dir = -fc, gx = f->x + ox, gy = GROUND - 6 - f->h + oy;
        line(gx, gy, gx + dir * 32, gy, 3, c);
        ring((int)(gx + dir * 45), (int)gy - 2, 10, 3, c);
        line(gx + dir * 24, gy, gx + dir * 36, gy - 16, 2, dim);
        line(gx + dir * 20, gy, gx + dir * 8, gy - 14, 2, dim);
        line(gx, gy, gx - dir * 20, gy - 12, 2, c);
        line(gx - dir * 20, gy - 12, gx - dir * 38, gy, 2, c);
        return;
    }
    if (f->st == S_HIT && f->t < 4) c = RGB(255, 70, 70);
    float hx = f->x + ox, hy = GROUND - 40 - f->h + oy;
    float lean = 3, hfx = 20, hfy = -30, hbx = 10, hby = -22, ffx = 14, ffy = 40, fbx = -14, fby = 40;
    float bob = sinf(tick * 0.12f + f->id * 2) * 1.5f;
    switch (f->st) {
    case S_IDLE: hfy += bob; hby += bob; break;
    case S_WALK: {
        float s = sinf(f->walk), cc = cosf(f->walk);
        ffx = 2 + s * 16; ffy = 40 - fmaxf(0, cc) * 10;
        fbx = -2 - s * 16; fby = 40 - fmaxf(0, -cc) * 10;
        break;
    }
    case S_JUMP: ffx = 14; ffy = 26; fbx = -8; fby = 22; hfx = 18; hfy = -38; hbx = 0; hby = -34; break;
    case S_PUNCH: {
        float p = (float)f->t / PUNCH.total, e = p < 0.4f ? p / 0.4f : (1 - p) / 0.6f;
        hfx = lerp(6, 50, e); hfy = lerp(-22, -32, e); lean = 3 + 6 * e; hbx = 4; hby = -26;
        break;
    }
    case S_KICK: {
        float p = (float)f->t / KICK.total, e = p < 0.43f ? p / 0.43f : (1 - p) / 0.57f;
        ffx = lerp(14, 44, e); ffy = lerp(40, 2, e); fbx = -12; lean = 3 - 7 * e;
        hfx = 4; hfy = -24; hbx = -12; hby = -30;
        break;
    }
    case S_SPECIAL: {
        float p = (float)f->t / SPECIAL_TOTAL, w = p < 0.35f ? p / 0.35f : 1;
        float th = p < 0.35f ? 0 : fminf(1, (p - 0.35f) / 0.1f);
        hfx = lerp(lerp(20, -4, w), 42, th); hbx = lerp(lerp(10, -8, w), 36, th);
        hfy = -30; hby = -27; lean = lerp(lerp(3, -5, w), 8, th);
        break;
    }
    case S_BLOCK: hfx = 16; hfy = -42; hbx = 22; hby = -32; lean = -2; break;
    case S_HIT: lean = -9; hfx = -6; hfy = -12; hbx = -14; hby = -22; ffx = 18; fbx = -16; break;
    }
    float nx = hx + fc * lean, ny = hy - 32, shy = ny + 6;
    limb(hx, hy, hx + fc * fbx, hy + fby, 20, 20, -fc, dim);
    limb(nx, shy, hx + fc * hbx, hy + hby, 18, 18, fc, dim);
    line(hx, hy, nx, ny, 3, c);
    ring((int)(nx + fc * lean * 0.3f), (int)ny - 11, 10, 3, c);
    disc((int)(nx + fc * (lean * 0.3f + 4)), (int)ny - 12, 1, c);
    limb(hx, hy, hx + fc * ffx, hy + ffy, 20, 20, -fc, c);
    limb(nx, shy, hx + fc * hfx, hy + hfy, 18, 18, fc, c);
    if (f->flash > 0) ring((int)(hx + fc * 30), (int)(hy - 24), 18, 3, RGB(130, 210, 255));
}

/* ----------------------------------------------------------- game flow */
enum { G_TITLE, G_INTRO, G_PLAY, G_PAUSE, G_ROUNDEND, G_MATCHEND };
enum { M_VERSUS, M_SURV };
static int gs = G_TITLE, mode = M_VERSUS, round_no = 1, wave = 1, kills = 0, round_t, intro_t, end_t;
static int res = -1, match_res = -1, stage = 1, sel = 0, new_best = 0;

static void freset(F *f, int id, float x, int face) {
    memset(f, 0, sizeof *f);
    f->id = id; f->x = x; f->face = face; f->maxhp = f->hp = 100;
}
static void start_round(void) {
    int w0 = pl[0].wins, w1 = pl[1].wins;
    static const float L[3] = {1, 4, 8};
    freset(&pl[0], 0, 170, 1);
    freset(&pl[1], 1, 470, -1);
    pl[0].wins = w0; pl[1].wins = w1;
    if (mode == M_SURV) {
        ai_lvl = (float)(wave + difficulty);
        pl[1].maxhp = pl[1].hp = 80 + 8 * (wave > 12 ? 12 : wave);
    } else ai_lvl = L[difficulty];
    memset(pr, 0, sizeof pr);
    round_t = 60 * 60; intro_t = 0; hitstop = shake = 0;
    stage = ((mode == M_SURV ? wave : round_no) - 1) % 3;
    gs = G_INTRO;
}
static void new_game(int m) {
    mode = m; round_no = 1; wave = 1; kills = 0; new_best = 0;
    memset(pl, 0, sizeof pl);
    start_round();
}

static void world_step(int live) {
    if (live) {
        if (smoke) ai_think(&pl[0], &pl[1]);
        else pl[0].in = (In){pad.l, pad.r, pad.u, pad.x, PRESS(a), PRESS(b), PRESS(y)};
        ai_think(&pl[1], &pl[0]);
    } else { memset(&pl[0].in, 0, sizeof(In)); memset(&pl[1].in, 0, sizeof(In)); }
    if (shake > 0) shake--;
    if (hitstop > 0) { hitstop--; capture(&pl[0], &pl[0].in); return; }
    int o0 = (int)(tick & 1);
    fupdate(&pl[o0], &pl[!o0]);
    fupdate(&pl[!o0], &pl[o0]);
    F *a = &pl[0], *b = &pl[1];
    float dx = b->x - a->x;
    if (fabsf(dx) < 28 && fabsf(a->h - b->h) < 50 && a->st != S_KO && b->st != S_KO) {
        float push = (28 - fabsf(dx)) / 2;
        int s = dx >= 0 ? 1 : -1;
        a->x -= s * push; b->x += s * push;
        if (a->x < 24) a->x = 24;
        if (b->x > W - 24) b->x = W - 24;
    }
    for (int i = 0; i < 4; i++) {
        if (!pr[i].on) continue;
        F *ow = &pl[pr[i].owner], *tg = &pl[!pr[i].owner];
        pr[i].x += pr[i].vx;
        if (tg->st != S_KO && fabsf(pr[i].x - tg->x) < 26 && fabsf(tg->h - pr[i].h) < 55) {
            hurt(ow, tg, 16, 26, 9);
            pr[i].on = 0;
        } else if (pr[i].x < -20 || pr[i].x > W + 20) pr[i].on = 0;
    }
}

static void finish_round(int r) {
    res = r;
    if (r >= 0) pl[r].wins++;
    gs = G_ROUNDEND; end_t = 0;
}

static void title_step(void) {
    if (PRESS(u)) sel = (sel + 4) % 5;
    if (PRESS(d)) sel = (sel + 1) % 5;
    int act = PRESS(a) || PRESS(st), dl = PRESS(r) - PRESS(l);
    if (sel == 0 && act) new_game(M_VERSUS);
    else if (sel == 1 && act) new_game(M_SURV);
    else if (sel == 2 && (act || dl)) { difficulty = (difficulty + (dl ? dl : 1) + 3) % 3; save(); }
    else if (sel == 3 && (act || dl)) { rot180 = !rot180; save(); }
    else if (sel == 4 && act) running = 0;
    if (PRESS(menu)) running = 0;
}

static void step(void) {
    tick++;
    read_pad();
    for (int i = 0; i < 96; i++)
        if (parts[i].life > 0) { parts[i].x += parts[i].vx; parts[i].y += parts[i].vy; parts[i].vy += 0.2f; parts[i].life--; }
    switch (gs) {
    case G_TITLE: title_step(); break;
    case G_INTRO:
        if (++intro_t >= 100) gs = G_PLAY;
        break;
    case G_PLAY:
        if (PRESS(st) || PRESS(menu)) { gs = G_PAUSE; break; }
        world_step(1);
        if (mode == M_VERSUS) round_t--;
        if (pl[0].hp <= 0 && pl[1].hp <= 0) finish_round(-1);
        else if (pl[0].hp <= 0) finish_round(1);
        else if (pl[1].hp <= 0) finish_round(0);
        else if (mode == M_VERSUS && round_t <= 0) {
            float a = (float)pl[0].hp / pl[0].maxhp, b = (float)pl[1].hp / pl[1].maxhp;
            finish_round(a > b ? 0 : b > a ? 1 : -1);
        }
        break;
    case G_PAUSE:
        if (PRESS(st)) gs = G_PLAY;
        else if (PRESS(menu)) gs = G_TITLE;
        break;
    case G_ROUNDEND:
        end_t++;
        if (end_t > 50 || (tick & 1)) world_step(0);
        if (end_t >= 150) {
            if (mode == M_VERSUS) {
                if (pl[0].wins >= 2 || pl[1].wins >= 2 || round_no >= 5) {
                    match_res = pl[0].wins > pl[1].wins ? 0 : pl[1].wins > pl[0].wins ? 1 : -1;
                    gs = G_MATCHEND;
                } else { round_no++; start_round(); }
            } else if (pl[0].hp <= 0) {
                if (kills > best) { best = kills; new_best = 1; save(); }
                gs = G_MATCHEND;
            } else {
                int hp = pl[0].hp;
                float mt = pl[0].meter;
                kills++; wave++;
                start_round();
                pl[0].hp = hp + 35 > 100 ? 100 : hp + 35;
                pl[0].meter = fminf(100, mt + 30);
            }
        }
        break;
    case G_MATCHEND:
        if (PRESS(a) || PRESS(st) || PRESS(menu)) gs = G_TITLE;
        break;
    }
}

/* ------------------------------------------------------------- render */
static void background(int oy) {
    static const uint32_t SKY[3][2] = {{RGB(30, 20, 60), RGB(170, 80, 100)}, {RGB(5, 8, 30), RGB(35, 50, 100)}, {RGB(20, 40, 60), RGB(110, 150, 120)}};
    static const uint32_t SKL[3] = {RGB(70, 40, 80), RGB(15, 20, 50), RGB(60, 100, 70)};
    static const uint32_t GR[3] = {RGB(40, 22, 44), RGB(18, 22, 44), RGB(30, 52, 34)};
    static const uint32_t ACC[3] = {RGB(255, 170, 120), RGB(130, 160, 255), RGB(190, 240, 150)};
    static const uint8_t SK[16] = {40, 70, 55, 90, 60, 45, 80, 110, 65, 50, 75, 95, 50, 60, 85, 45};
    int s = stage;
    vgrad(0, GROUND + 8, SKY[s][0], SKY[s][1]);
    if (s == 0) disc(470, 290, 52, RGB(255, 205, 130));
    if (s == 1) {
        for (int i = 0; i < 40; i++) px((i * 97) % W, (i * 53) % 220, RGB(220, 220, 255));
        disc(150, 110, 34, RGB(232, 232, 205));
        disc(162, 102, 30, SKY[1][0]);
    }
    if (s == 2) {
        disc(80, GROUND + 40, 130, SKL[2]); disc(300, GROUND + 60, 170, SKL[2]); disc(540, GROUND + 30, 120, SKL[2]);
    } else
        for (int i = 0; i < 16; i++) rect(i * 40, GROUND - SK[i], 38, SK[i] + 10, SKL[s]);
    rect(0, GROUND + oy, W, H - GROUND, GR[s]);
    rect(0, GROUND + oy, W, 3, ACC[s]);
    for (int k = 1; k <= 3; k++) rect(0, GROUND + oy + k * k * 8, W, 1, mix(GR[s], ACC[s], 0.25f));
}

static void bar(int x, int y, int w, int h, float r, uint32_t c, int right) {
    int fw = (int)(w * (r < 0 ? 0 : r > 1 ? 1 : r));
    rect(x - 2, y - 2, w + 4, h + 4, RGB(255, 255, 255));
    rect(x, y, w, h, RGB(30, 30, 40));
    rect(right ? x + w - fw : x, y, fw, h, c);
}

static void hud(void) {
    char b[32];
    for (int i = 0; i < 2; i++) {
        const F *f = &pl[i];
        float r = (float)f->hp / f->maxhp;
        uint32_t c = r > .5f ? RGB(80, 220, 90) : r > .25f ? RGB(240, 200, 50) : RGB(230, 60, 50);
        int x = i ? 360 : 20;
        bar(x, 20, 260, 18, r, c, i);
        bar(x, 44, 260, 6, f->meter / 100, (f->meter >= 100 && (tick & 8)) ? RGB(255, 230, 90) : RGB(80, 160, 255), i);
        const char *nm = i ? (mode == M_SURV ? "ENEMY" : "CPU") : "YOU";
        text(i ? 620 - text_w(nm, 2) : 20, 58, 2, i ? RGB(255, 205, 70) : RGB(255, 255, 255), nm);
        if (mode == M_VERSUS)
            for (int k = 0; k < 2; k++) {
                int cx = i ? 620 - 6 - k * 18 : 26 + k * 18;
                if (k < f->wins) disc(cx, 86, 6, RGB(255, 230, 90)); else ring(cx, 86, 6, 2, RGB(255, 255, 255));
            }
        if (f->combo_disp >= 2 && f->combo_t > 0) {
            snprintf(b, sizeof b, "%d HITS", f->combo_disp);
            text(i ? 620 - text_w(b, 4) : 20, 110, 4, RGB(255, 230, 90), b);
        }
    }
    if (mode == M_VERSUS) {
        snprintf(b, sizeof b, "%d", (round_t + 59) / 60 < 0 ? 0 : (round_t + 59) / 60);
        textc(18, 5, RGB(255, 255, 255), b);
    } else {
        snprintf(b, sizeof b, "WAVE %d", wave);
        textc(16, 2, RGB(255, 255, 255), b);
        snprintf(b, sizeof b, "KILLS %d", kills);
        textc(36, 2, RGB(255, 230, 90), b);
    }
}

static void render(void) {
    int ox = 0, oy = 0;
    char b[48];
    if (shake > 0) { ox = rand() % (shake + 1) - shake / 2; oy = rand() % (shake + 1) - shake / 2; }
    static F dm[2];
    if (gs == G_TITLE) {
        stage = 1;
        freset(&dm[0], 0, 130, 1); freset(&dm[1], 1, 510, -1);
        int a = (int)(tick % 120), c = (int)((tick + 60) % 120);
        if (a < PUNCH.total) { dm[0].st = S_PUNCH; dm[0].t = a; }
        if (c < KICK.total) { dm[1].st = S_KICK; dm[1].t = c; }
    }
    background(oy);
    if (gs == G_TITLE) {
        draw_fighter(&dm[0], 0, 0, RGB(255, 255, 255));
        draw_fighter(&dm[1], 0, 0, RGB(255, 205, 70));
        textc(40, 12, RGB(255, 255, 255), "STICK FIGHT");
        static const char *nm[3] = {"EASY", "NORMAL", "HARD"};
        char it[5][40];
        snprintf(it[0], 40, "VERSUS CPU");
        snprintf(it[1], 40, "SURVIVAL");
        snprintf(it[2], 40, "DIFFICULTY: %s", nm[difficulty]);
        snprintf(it[3], 40, "ROTATE 180: %s", rot180 ? "ON" : "OFF");
        snprintf(it[4], 40, "QUIT");
        for (int i = 0; i < 5; i++) {
            uint32_t c = i == sel ? RGB(255, 230, 90) : RGB(255, 255, 255);
            int y = 150 + i * 36, x = (W - text_w(it[i], 4)) / 2;
            text(x, y, 4, c, it[i]);
            if (i == sel) text(x - 36, y, 4, c, ">");
        }
        snprintf(b, sizeof b, "BEST SURVIVAL: %d", best);
        textc(344, 2, RGB(255, 230, 90), b);
        textc(420, 2, RGB(255, 255, 255), "A PUNCH  B KICK  X BLOCK  Y SPECIAL  UP JUMP");
        textc(444, 2, RGB(200, 200, 220), "START PAUSE   MENU BACK");
        return;
    }
    for (int i = 0; i < 2; i++) {
        int sw = 18 - (int)(pl[i].h / 10);
        if (sw < 6) sw = 6;
        rect((int)pl[i].x + ox - sw, GROUND + 6 + oy, sw * 2, 5, RGB(15, 10, 20));
    }
    draw_fighter(&pl[0], ox, oy, RGB(255, 255, 255));
    draw_fighter(&pl[1], ox, oy, RGB(255, 205, 70));
    for (int i = 0; i < 4; i++)
        if (pr[i].on) {
            int x = (int)pr[i].x + ox, y = GROUND - 66 - (int)pr[i].h + oy;
            uint32_t c = pr[i].owner ? RGB(255, 150, 40) : RGB(90, 190, 255);
            line(x - pr[i].vx * 3, y, x, y, 5, mix(c, RGB(0, 0, 0), 0.5f));
            disc(x, y, 12, c);
            disc(x, y, 6, RGB(255, 255, 255));
        }
    for (int i = 0; i < 96; i++)
        if (parts[i].life > 0) disc((int)parts[i].x + ox, (int)parts[i].y + oy, parts[i].life > 5 ? 3 : 2, parts[i].c);
    hud();
    switch (gs) {
    case G_INTRO:
        if (intro_t < 55) {
            snprintf(b, sizeof b, mode == M_SURV ? "WAVE %d" : "ROUND %d", mode == M_SURV ? wave : round_no);
            textc(170, 8, RGB(255, 255, 255), b);
        } else textc(170, 12, RGB(255, 80, 70), "FIGHT!");
        break;
    case G_ROUNDEND:
        if (res < 0) textc(170, 10, RGB(255, 255, 255), "DRAW");
        else if (pl[res ? 0 : 1].hp <= 0) textc(160, 14, RGB(255, 80, 70), "K.O.");
        else textc(170, 10, RGB(255, 255, 255), "TIME UP");
        break;
    case G_PAUSE:
        for (int i = 0; i < W * H; i++) pix[i] = (pix[i] >> 1) & 0x7F7F7F;
        textc(170, 10, RGB(255, 255, 255), "PAUSED");
        textc(270, 3, RGB(255, 230, 90), "START: RESUME");
        textc(310, 3, RGB(255, 255, 255), "MENU: QUIT TO TITLE");
        break;
    case G_MATCHEND:
        for (int i = 0; i < W * H; i++) pix[i] = (pix[i] >> 1) & 0x7F7F7F;
        if (mode == M_VERSUS) {
            textc(140, 9, match_res == 0 ? RGB(255, 230, 90) : RGB(255, 80, 70), match_res == 0 ? "YOU WIN!" : match_res == 1 ? "YOU LOSE" : "DRAW");
        } else {
            textc(120, 9, RGB(255, 80, 70), "GAME OVER");
            snprintf(b, sizeof b, "KILLS: %d", kills);
            textc(220, 5, RGB(255, 255, 255), b);
            if (new_best) textc(280, 4, RGB(255, 230, 90), "NEW BEST!");
        }
        textc(380, 3, RGB(255, 255, 255), "PRESS A");
        break;
    default: break;
    }
}

/* ------------------------------------------------------------ present */
static void present(void) {
    if (SDL_MUSTLOCK(screen)) SDL_LockSurface(screen);
    const SDL_PixelFormat *pf = screen->format;
    int bpp = pf->BytesPerPixel;
    int same = bpp == 4 && pf->Rmask == 0xFF0000 && pf->Gmask == 0x00FF00 && pf->Bmask == 0x0000FF;
    for (int y = 0; y < H && y < screen->h; y++) {
        const uint32_t *src = pix + (rot180 ? H - 1 - y : y) * W;
        uint8_t *d = (uint8_t *)screen->pixels + y * screen->pitch;
        if (same && !rot180) { memcpy(d, src, W * 4); continue; }
        for (int x = 0; x < W && x < screen->w; x++) {
            uint32_t c = src[rot180 ? W - 1 - x : x], o;
            if (same) o = c;
            else o = (((c >> 16) & 255) >> pf->Rloss << pf->Rshift) | (((c >> 8) & 255) >> pf->Gloss << pf->Gshift) | ((c & 255) >> pf->Bloss << pf->Bshift);
            if (bpp == 4) ((uint32_t *)d)[x] = o;
            else if (bpp == 2) ((uint16_t *)d)[x] = (uint16_t)o;
        }
    }
    if (SDL_MUSTLOCK(screen)) SDL_UnlockSurface(screen);
    SDL_Flip(screen);
}

int main(int argc, char **argv) {
    load();
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--rot180")) rot180 = 1;
        else if (!strcmp(argv[i], "--norot")) rot180 = 0;
        else if (!strcmp(argv[i], "--smoke")) smoke = 1;
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) < 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_WM_SetCaption("Stick Fight", NULL);
    screen = SDL_SetVideoMode(W, H, 32, SDL_SWSURFACE);
    if (!screen) { fprintf(stderr, "SDL_SetVideoMode: %s\n", SDL_GetError()); return 1; }
    bufs = SDL_CreateRGBSurface(SDL_SWSURFACE, W, H, 32, 0xFF0000, 0x00FF00, 0x0000FF, 0);
    if (!bufs) return 1;
    pix = (uint32_t *)bufs->pixels;
    srand((unsigned)SDL_GetTicks());

    if (smoke) { /* headless CI check: CPU vs CPU, then save a screenshot */
        new_game(M_VERSUS);
        for (int i = 0; i < 330; i++) step();
        render();
        SDL_SaveBMP(bufs, "smoke.bmp");
        SDL_Quit();
        puts("smoke ok");
        return 0;
    }

    Uint32 last = SDL_GetTicks();
    double acc = 0;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_QUIT) running = 0;
        Uint32 now = SDL_GetTicks();
        acc += now - last;
        last = now;
        if (acc > 100) acc = 100;
        int did = 0;
        while (acc >= STEP_MS) { step(); acc -= STEP_MS; did = 1; }
        if (did) { render(); present(); } else SDL_Delay(1);
    }
    SDL_Quit();
    return 0;
}
