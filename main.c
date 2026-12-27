#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libpad.h>
#include <gsKit.h>
#include <dmaKit.h>
#include "analog.h"
#include "sound.h"
#define LANGIT (tema == 1 ? rgb(230, 90, 30) : tema == 2 ? rgb(10, 130, 110) : rgb(120, 20, 100))

#define ABS(a) ((a) < 0 ? -(a) : (a))
#define NP 80
enum { TITLE, INTRO, PLAY, KO, END };
enum { PUKUL = 1, TENDANG, UPPER };

typedef struct {
    float x, z, y, vy, hp, lag, en;
    int atk, kind, block, face, stun, walk, combo, ctime, wins;
} Fighter;
typedef struct { float x, y, z, vx, vy; int life; u64 col; } Part;
typedef struct { float x, y, z, dir; int on; } Ball;

static GSGLOBAL *gs;
static char padBuf[256] __attribute__((aligned(64)));
static Part part[NP];
static Ball ball[2];
static float ox, oy;
static int shake, stop, frame, waktu, tema, beku, pfx;
static u32 seed = 12345;

static int rnd(int n) { seed = seed * 1103515245 + 12345; return (seed >> 16) % n; }
static float SX(float x, float z) { return 320.0f + ox + x * 600.0f / (z + 7.0f); }
static float SY(float y, float z) { return 180.0f + oy - (y - 2.0f) * 600.0f / (z + 7.0f); }

static u64 rgb(int r, int g, int b) { return GS_SETREG_RGBAQ(r, g, b, 0x00, 0x00); }
static u64 shade(int r, int g, int b, int pct) {
    r = r * pct / 100; g = g * pct / 100; b = b * pct / 100;
    return rgb(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
}
static void quad(float x1, float y1, float x2, float y2,
                 float x3, float y3, float x4, float y4, u64 c) {
    gsKit_prim_quad(gs, x1, y1, x2, y2, x3, y3, x4, y4, 1, c);
}
static void rect(float x, float y, float w, float h, u64 c) {
    gsKit_prim_sprite(gs, x, y, x + w, y + h, 1, c);
}
static void line(float x1, float y1, float x2, float y2, u64 c) {
    gsKit_prim_line(gs, x1, y1, x2, y2, 1, c);
}

/* font pixel 3x5 */
static void text(const char *s, float cx, float y, float sz, u64 c) {
    static const char *keys = "ABCDEFGHIKLMNOPRSTUWXY1230456789";
    static const int gl[] = {
        025755,065656,034443,065556,074647,074644,034553,055755,072227,055655,
        044447,057755,065555,075557,075744,065655,034216,072222,055557,055775,
        055255,055222,026227,061247,061216,075557,055711,074717,074757,071111,075757,075717 };
    int len = 0, i, k, r, col;
    while (s[len]) len++;
    float x = cx - (len * 4 - 1) * sz / 2;
    for (i = 0; i < len; i++, x += sz * 4) {
        for (k = 0; keys[k] && keys[k] != s[i]; k++);
        if (!keys[k]) continue;
        for (r = 0; r < 5; r++)
            for (col = 0; col < 3; col++)
                if ((gl[k] >> ((4 - r) * 3)) & (4 >> col))
                    rect(x + col * sz, y + r * sz, sz, sz, c);
    }
}

static void box(float x, float y, float z, float w, float h, float d, int r, int g, int b) {
    float x0 = x - w / 2, x1 = x + w / 2, y0 = y - h / 2, y1 = y + h / 2;
    float z0 = z - d / 2, z1 = z + d / 2;
    if (x0 > 0)
        quad(SX(x0,z1), SY(y1,z1), SX(x0,z1), SY(y0,z1),
             SX(x0,z0), SY(y1,z0), SX(x0,z0), SY(y0,z0), shade(r,g,b,55));
    if (x1 < 0)
        quad(SX(x1,z0), SY(y1,z0), SX(x1,z0), SY(y0,z0),
             SX(x1,z1), SY(y1,z1), SX(x1,z1), SY(y0,z1), shade(r,g,b,55));
    if (y1 < 2.0f)
        quad(SX(x0,z1), SY(y1,z1), SX(x0,z0), SY(y1,z0),
             SX(x1,z1), SY(y1,z1), SX(x1,z0), SY(y1,z0), shade(r,g,b,135));
    quad(SX(x0,z0), SY(y1,z0), SX(x0,z0), SY(y0,z0),
         SX(x1,z0), SY(y1,z0), SX(x1,z0), SY(y0,z0), shade(r,g,b,100));
}

static void spark(float x, float y, float z, int n, u64 col) {
    int i;
    for (i = 0; i < NP && n > 0; i++) {
        if (part[i].life) continue;
        Part p = { x, y, z, (rnd(100) - 50) / 600.0f, (rnd(100) - 30) / 600.0f, 15 + rnd(20), col };
        part[i] = p; n--;
    }
}

static void draw(Fighter *f, int r, int g, int b) {
    float x = f->x, y = f->y, z = f->z, s = (float)f->face;
    int hit = f->atk > 6 && f->atk < 16;
    float step = ((f->walk / 8) % 2) ? 0.14f : -0.14f;
    if (!f->walk) step = 0.1f;
    float bob = ((frame / 20) % 2) ? 0.04f : 0.0f;
    if (f->hp <= 0 && y <= 0) {
        box(x, 0.2f, z, 1.6f, 0.4f, 0.5f, r, g, b);
        box(x - s * 1.05f, 0.25f, z, 0.45f, 0.45f, 0.4f, 235, 185, 145);
        return;
    }
    if (f->stun && (frame / 3) % 2) { r = 255; g = 255; b = 255; }
    box(x - step, y + 0.45f, z + 0.2f, 0.25f, 0.9f, 0.25f, 30, 30, 50);
    box(x + s * 0.25f, y + 1.35f + bob, z + 0.35f, 0.45f, 0.2f, 0.2f, 235, 185, 145);
    if (hit && f->kind == TENDANG)
        box(x + s * 0.65f, y + 0.95f, z - 0.2f, 1.2f, 0.26f, 0.26f, 45, 45, 70);
    else
        box(x + step, y + 0.45f, z - 0.2f, 0.25f, 0.9f, 0.25f, 45, 45, 70);
    box(x, y + 1.3f + bob, z, 0.65f, 0.8f, 0.45f, r, g, b);
    box(x, y + 0.95f + bob, z - 0.02f, 0.68f, 0.14f, 0.48f, 250, 210, 40);
    box(x, y + 1.97f + bob, z, 0.45f, 0.45f, 0.4f, 235, 185, 145);
    box(x, y + 2.12f + bob, z - 0.02f, 0.49f, 0.14f, 0.44f, r, g, b);
    box(x + s * 0.1f, y + 1.98f + bob, z - 0.22f, 0.1f, 0.08f, 0.02f, 10, 10, 10);
    if (f->block)
        box(x + s * 0.45f, y + 1.65f, z - 0.35f, 0.22f, 0.7f, 0.22f, 235, 185, 145);
    else if (hit && f->kind == PUKUL) {
        box(x + s * 0.65f, y + 1.5f, z - 0.35f, 0.8f, 0.2f, 0.2f, 235, 185, 145);
        box(x + s * 1.1f, y + 1.5f, z - 0.35f, 0.3f, 0.3f, 0.3f, r, g, b);
    } else if (hit && f->kind == UPPER) {
        box(x + s * 0.55f, y + 1.9f, z - 0.35f, 0.22f, 0.9f, 0.22f, 235, 185, 145);
        box(x + s * 0.55f, y + 2.45f, z - 0.35f, 0.32f, 0.32f, 0.32f, 255, 140, 20);
    } else {
        box(x + s * 0.35f, y + 1.35f + bob, z - 0.35f, 0.4f, 0.2f, 0.2f, 235, 185, 145);
        box(x + s * 0.6f, y + 1.4f + bob, z - 0.35f, 0.26f, 0.26f, 0.26f, r, g, b);
    }
}

static void shadow(Fighter *f) {
    float x = f->x, z = f->z, w = 0.55f - f->y * 0.12f;
    quad(SX(x-w,z+0.3f), SY(0,z+0.3f), SX(x-w,z-0.3f), SY(0,z-0.3f),
         SX(x+w,z+0.3f), SY(0,z+0.3f), SX(x+w,z-0.3f), SY(0,z-0.3f), rgb(15, 8, 30));
}

static void damage(Fighter *a, Fighter *o, float dmg, float push, float lift) {
    int blok = o->block && lift == 0;
    o->hp -= blok ? dmg * 0.15f : dmg;
    if (o->hp < 0) o->hp = 0;
    o->x += a->face * (blok ? push / 2 : push);
    spark(o->x, o->y + 1.4f, o->z - 0.4f, blok ? 6 : 18,
          blok ? rgb(120, 200, 255) : rgb(255, 220, 60));
    a->en += 9; if (a->en > 100) a->en = 100;
    snd_play(blok ? S_TANGKIS : (dmg > 7 ? S_TENDANG : S_PUKUL));
    if (blok) return;
    a->combo = a->ctime > 0 ? a->combo + 1 : 1;
    a->ctime = 60;
    o->stun = 14; o->atk = 0; o->vy = lift;
    stop = 4; shake = (int)dmg;
}

static void attack(Fighter *f, int kind) {
    if (f->atk == 0 && !f->stun && !f->block) {
        f->atk = kind == UPPER ? 34 : 20;
        f->kind = kind;
        snd_play(S_ANGIN);
    }
}

static void special(Fighter *f, int i) {
    if (f->en < 50 || ball[i].on || f->stun) return;
    f->en -= 50; f->atk = 20; f->kind = PUKUL;
    Ball b = { f->x + f->face * 0.7f, f->y + 1.4f, f->z, (float)f->face, 1 };
    ball[i] = b;
    snd_play(S_API);
}

static void update(Fighter *f, Fighter *o) {
    if (!f->stun && !f->atk) f->face = o->x >= f->x ? 1 : -1;
    f->y += f->vy;
    if (f->y > 0) f->vy -= 0.012f; else { f->y = 0; f->vy = 0; }
    if (f->x < -3.2f) f->x = -3.2f;
    if (f->x > 3.2f) f->x = 3.2f;
    if (f->z < -1.0f) f->z = -1.0f;
    if (f->z > 1.5f) f->z = 1.5f;
    if (f->stun) f->stun--;
    if (f->ctime) f->ctime--;
    if (f->lag > f->hp) f->lag -= 0.4f;
    if (f->atk > 0) {
        f->atk--;
        float reach = f->kind == TENDANG ? 1.65f : 1.35f;
        if (f->atk == 12 && o->hp > 0 && ABS(o->x - f->x) < reach &&
            ABS(o->z - f->z) < 0.6f && ABS(o->y - f->y) < 1.2f) {
            if (f->kind == UPPER) damage(f, o, 14, 0.4f, 0.2f);
            else if (f->kind == TENDANG) damage(f, o, 9, 0.35f, 0);
            else damage(f, o, 6, 0.2f, 0);
        }
    }
}

static void balls(Fighter *p, Fighter *c) {
    int i;
    for (i = 0; i < 2; i++) {
        Fighter *a = i ? c : p, *o = i ? p : c;
        if (!ball[i].on || (beku && i)) continue;
        ball[i].x += ball[i].dir * 0.09f;
        spark(ball[i].x, ball[i].y, ball[i].z, 2, i ? rgb(255, 80, 30) : rgb(60, 220, 255));
        if (ABS(ball[i].x - o->x) < 0.45f && ABS(ball[i].z - o->z) < 0.55f && o->y < 1.0f) {
            damage(a, o, 18, 0.6f, 0);
            ball[i].on = 0;
        }
        if (ABS(ball[i].x) > 4.5f) ball[i].on = 0;
    }
}

static void newRound(Fighter *p, Fighter *c) {
    int w1 = p->wins, w2 = c->wins, i;
    Fighter a = { -1.8f, 0, 0, 0, 100, 100, 0, 0, 0, 0, 1, 0, 0, 0, 0, w1 };
    Fighter b = { 1.8f, 0, 0, 0, 100, 100, 0, 0, 0, 0, -1, 0, 0, 0, 0, w2 };
    *p = a; *c = b;
    ball[0].on = ball[1].on = 0;
    for (i = 0; i < NP; i++) part[i].life = 0;
    stop = shake = beku = pfx = 0;
    waktu = 60 * 60; tema = (w1 + w2) % 3;
}

static void arena(void) {
    int i;
    gsKit_prim_quad_gouraud(gs, 0, 0, 0, 300, 640, 0, 640, 300, 1,
        rgb(8, 4, 30), LANGIT, rgb(8, 4, 30), LANGIT);
    for (i = 0; i < 50; i++)
        rect((i * 137) % 640, 60 + (i * 53) % 150, 2, 2,
             (frame / 15 + i) % 7 ? rgb(200, 200, 230) : rgb(90, 90, 130));
    rect(490 + ox, 70, 50, 60, rgb(255, 235, 180));
    rect(485 + ox, 80, 60, 40, rgb(255, 235, 180));
    for (i = 0; i < 11; i++) {
        float bx = i * 62 - 10 + ox * 0.4f, h = 50 + (i * 47) % 90;
        int j;
        rect(bx, 290 - h, 52, h + 20, rgb(25, 12, 50));
        for (j = 0; j < 8; j++)
            if ((i * 7 + j * 3) % 4)
                rect(bx + 8 + (j % 2) * 24, 298 - h + (j / 2) * 14, 8, 6, rgb(255, 190, 60));
    }
    quad(SX(-5,3), SY(0,3), SX(-5,-2), SY(0,-2),
         SX(5,3), SY(0,3), SX(5,-2), SY(0,-2), rgb(35, 15, 65));
    for (i = -5; i <= 5; i++)
        line(SX(i,3), SY(0,3), SX(i,-2), SY(0,-2), rgb(0, 210, 230));
    for (i = -2; i <= 3; i++)
        line(SX(-5,i), SY(0,i), SX(5,i), SY(0,i), rgb(230, 40, 190));
}

static void hud(Fighter *p, Fighter *c) {
    int i;
    rect(18, 26, 264, 22, rgb(240, 240, 240));
    rect(358, 26, 264, 22, rgb(240, 240, 240));
    rect(20, 28, 260, 18, rgb(60, 10, 20));
    rect(360, 28, 260, 18, rgb(60, 10, 20));
    if (p->lag > 0) rect(20, 28, p->lag * 2.6f, 18, rgb(255, 70, 40));
    if (p->hp > 0) rect(20, 28, p->hp * 2.6f, 18, rgb(40, 220, 90));
    if (c->lag > 0) rect(620 - c->lag * 2.6f, 28, c->lag * 2.6f, 18, rgb(255, 70, 40));
    if (c->hp > 0) rect(620 - c->hp * 2.6f, 28, c->hp * 2.6f, 18, rgb(250, 190, 30));
    if (p->en > 0) rect(20, 52, p->en * 1.6f, 8, p->en >= 50 ? rgb(60, 220, 255) : rgb(40, 90, 150));
    if (c->en > 0) rect(620 - c->en * 1.6f, 52, c->en * 1.6f, 8, c->en >= 50 ? rgb(255, 90, 40) : rgb(140, 60, 40));
    { int d = (waktu + 59) / 60; char s[3] = { 48 + d / 10, 48 + d % 10, 0 }; text(s, 320, 28, 6, rgb(255, 255, 255)); }
    for (i = 0; i < 2; i++) {
        rect(262 - i * 20, 66, 12, 12, i < p->wins ? rgb(255, 230, 40) : rgb(80, 80, 90));
        rect(366 + i * 20, 66, 12, 12, i < c->wins ? rgb(255, 230, 40) : rgb(80, 80, 90));
    }
    for (i = 0; i < 2; i++) {
        Fighter *f = i ? c : p;
        if (f->ctime && f->combo > 1) {
            char s[] = "1 HIT";
            s[0] = f->combo > 3 ? '3' : '0' + f->combo;
            text(s, i ? 540 : 100, 90, 6, rgb(255, 230, 40));
        }
    }
}

#include "sihir.h"
int main(void) {
    struct padButtonStatus btn = {0};
    Fighter p = {0}, c = {0};
    u32 pad = 0, old = 0;
    int mode = TITLE, timer = 0, round = 1, i;

    SifInitRpc(0);
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    padInit(0);
    padPortOpen(0, 0, padBuf);
    snd_init();

    gs = gsKit_init_global();
    gs->PSM = GS_PSM_CT24;
    gs->PSMZ = GS_PSMZ_16S;
    gs->ZBuffering = GS_SETTING_OFF;
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);
    newRound(&p, &c);

    while (1) {
        int state = padGetState(0, 0);
        old = pad; pad = 0;
        if ((state == PAD_STATE_STABLE || state == PAD_STATE_FINDCTP1) && padRead(0, 0, &btn))
            pad = 0xffff ^ btn.btns;
        analog(state, &btn, &pad);
        u32 tekan = pad & ~old;
        frame++; timer++;

        if ((mode == TITLE || mode == END) && (tekan & PAD_START)) {
            p.wins = c.wins = 0; round = 1;
            newRound(&p, &c); mode = INTRO; timer = 0;
        }
        if (mode == INTRO && timer == 70) snd_play(S_BEL);
        if (mode == INTRO && timer > 110) { mode = PLAY; timer = 0; }

        int jalan = (mode == PLAY || (mode == KO && timer % 3 == 0));
        if (stop) { stop--; jalan = 0; }
        if (jalan) {
            p.walk = c.walk = 0;
            if (mode == PLAY && !p.stun) {
                p.block = (pad & PAD_TRIANGLE) && p.y == 0;
                if (!p.block) {
                    float dx = 0, dz = 0;
                    if (pad & PAD_LEFT) dx = -0.05f;
                    if (pad & PAD_RIGHT) dx = 0.05f;
                    if (pad & PAD_UP) dz = 0.04f;
                    if (pad & PAD_DOWN) dz = -0.04f;
                    p.x += dx; p.z += dz;
                    if (dx != 0 || dz != 0) p.walk = frame;
                }
                if ((tekan & PAD_CROSS) && p.y == 0) p.vy = 0.19f;
                if (tekan & PAD_SQUARE) attack(&p, PUKUL);
                if (tekan & PAD_CIRCLE) attack(&p, TENDANG);
                if (tekan & PAD_L1) attack(&p, UPPER);
                if (tekan & PAD_R1) special(&p, 0);
            }
            if (mode == PLAY && !c.stun && !beku) {
                float cepat = 0.018f + round * 0.005f;
                c.block = p.atk > 12 && rnd(100) < 5 + round * 5 && c.y == 0;
                if (ABS(p.x - c.x) > 1.15f) { c.x += p.x > c.x ? cepat : -cepat; c.walk = frame; }
                if (ABS(p.z - c.z) > 0.2f) c.z += p.z > c.z ? cepat : -cepat;
                if (ABS(p.x - c.x) < 1.45f && rnd(100) < 2 + round) attack(&c, 1 + rnd(3));
                if (ABS(p.x - c.x) > 2.0f && rnd(200) < round) special(&c, 1);
                if (ball[0].on && c.y == 0 && rnd(100) < 4) c.vy = 0.19f;
            }
            if (mode == PLAY) sihir(&p, &c, tekan);
            update(&p, &c);
            if (!beku) update(&c, &p);
            balls(&p, &c);
            for (i = 0; i < NP; i++)
                if (part[i].life) {
                    part[i].life--;
                    part[i].x += part[i].vx; part[i].y += part[i].vy;
                    part[i].vy -= 0.006f;
                }
        }
        if (mode == PLAY && --waktu <= 0) { if (p.hp >= c.hp) c.hp = 0; else p.hp = 0; }
        if (mode == PLAY && (p.hp <= 0 || c.hp <= 0)) {
            if (c.hp <= 0) p.wins++; else c.wins++;
            mode = KO; timer = 0; shake = 24;
            snd_play(S_KO);
        }
        if (mode == KO && timer > 180) {
            if (p.wins == 2 || c.wins == 2) mode = END;
            else { round++; newRound(&p, &c); mode = INTRO; }
            timer = 0;
        }

        ox = shake ? rnd(shake) - shake / 2 : 0;
        oy = shake ? rnd(shake) - shake / 2 : 0;
        if (shake) shake--;

        gsKit_clear(gs, rgb(8, 4, 30));
        arena();
        shadow(&p); shadow(&c);
        if (p.z > c.z) { draw(&p, 30, 110, 240); draw(&c, 220, 40, 40); }
        else { draw(&c, 220, 40, 40); draw(&p, 30, 110, 240); }
        for (i = 0; i < 2; i++)
            if (ball[i].on) {
                box(ball[i].x, ball[i].y, ball[i].z, 0.4f, 0.4f, 0.4f,
                    i ? 255 : 60, i ? 110 : 220, i ? 30 : 255);
                box(ball[i].x, ball[i].y, ball[i].z - 0.22f, 0.18f, 0.18f, 0.05f, 255, 255, 255);
            }
        for (i = 0; i < NP; i++)
            if (part[i].life)
                rect(SX(part[i].x, part[i].z), SY(part[i].y, part[i].z), 5, 5, part[i].col);

        if (mode != TITLE) efek(&p, &c);
        if (mode == TITLE) {
            text("GELUT", 323, 93, 22, rgb(230, 40, 190));
            text("GELUT", 320, 90, 22, rgb(255, 230, 40));
            if ((frame / 30) % 2) text("PRESS START", 320, 390, 7, rgb(255, 255, 255));
        } else {
            hud(&p, &c);
            if (mode == INTRO) {
                char s[] = "ROUND 1";
                s[6] = '0' + round;
                text(timer < 70 ? s : "FIGHT", 320, 120, 14, rgb(255, 255, 255));
            }
            if (mode == KO) text("KO", 320, 110, 30, rgb(255, 60, 40));
            if (mode == KO && (p.hp >= 100 || c.hp >= 100)) text("PERFECT", 320, 300, 10, rgb(255, 230, 40));
            if (mode == END) {
                text(p.wins == 2 ? "YOU WIN" : "YOU LOSE", 320, 110, 16, rgb(255, 230, 40));
                text("PRESS START", 320, 390, 7, rgb(255, 255, 255));
            }
        }
        snd_update();
        gsKit_queue_exec(gs);
        gsKit_sync_flip(gs);
    }
    return 0;
}
