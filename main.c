#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libpad.h>
#include <gsKit.h>
#include <dmaKit.h>

#define PUKUL 6
#define TENDANG 10
#define ABS(a) ((a) < 0 ? -(a) : (a))

typedef struct { float x, z, y, vy; int hp, atk, kind, block, face; } Fighter;

static GSGLOBAL *gs;
static char padBuf[256] __attribute__((aligned(64)));

static float SX(float x, float z) { return 320.0f + x * 600.0f / (z + 7.0f); }
static float SY(float y, float z) { return 180.0f - (y - 2.0f) * 600.0f / (z + 7.0f); }

static void quad(float x1, float y1, float x2, float y2,
                 float x3, float y3, float x4, float y4, u64 c) {
    gsKit_prim_quad(gs, x1, y1, x2, y2, x3, y3, x4, y4, 1, c);
}

static u64 rgb(int r, int g, int b, int pct) {
    return GS_SETREG_RGBAQ(r * pct / 100, g * pct / 100, b * pct / 100, 0x00, 0x00);
}

/* kotak 3D: x,y,z tengah; w,h,d ukuran */
static void box(float x, float y, float z, float w, float h, float d, int r, int g, int b) {
    float x0 = x - w / 2, x1 = x + w / 2, y0 = y - h / 2, y1 = y + h / 2;
    float z0 = z - d / 2, z1 = z + d / 2;
    if (x0 > 0)
        quad(SX(x0,z1), SY(y1,z1), SX(x0,z1), SY(y0,z1),
             SX(x0,z0), SY(y1,z0), SX(x0,z0), SY(y0,z0), rgb(r,g,b,60));
    if (x1 < 0)
        quad(SX(x1,z0), SY(y1,z0), SX(x1,z0), SY(y0,z0),
             SX(x1,z1), SY(y1,z1), SX(x1,z1), SY(y0,z1), rgb(r,g,b,60));
    if (y1 < 2.0f)
        quad(SX(x0,z1), SY(y1,z1), SX(x0,z0), SY(y1,z0),
             SX(x1,z1), SY(y1,z1), SX(x1,z0), SY(y1,z0), rgb(r,g,b,130));
    quad(SX(x0,z0), SY(y1,z0), SX(x0,z0), SY(y0,z0),
         SX(x1,z0), SY(y1,z0), SX(x1,z0), SY(y0,z0), rgb(r,g,b,100));
}

static void draw(Fighter *f, int r, int g, int b) {
    float x = f->x, y = f->y, z = f->z, s = (float)f->face;
    int hit = f->atk > 6 && f->atk < 16;
    if (f->hp <= 0) { box(x, 0.2f, z, 1.8f, 0.4f, 0.5f, r, g, b); return; }
    box(x, y + 0.4f, z + 0.2f, 0.25f, 0.8f, 0.25f, 40, 40, 60);
    box(x + s * 0.2f, y + 1.3f, z + 0.35f, 0.5f, 0.2f, 0.2f, 230, 180, 140);
    if (hit && f->kind == 2)
        box(x + s * 0.6f, y + 0.8f, z - 0.2f, 1.1f, 0.25f, 0.25f, 40, 40, 60);
    else
        box(x, y + 0.4f, z - 0.2f, 0.25f, 0.8f, 0.25f, 40, 40, 60);
    box(x, y + 1.15f, z, 0.6f, 0.75f, 0.45f, r, g, b);
    box(x, y + 1.8f, z, 0.45f, 0.45f, 0.4f, 230, 180, 140);
    if (f->block)
        box(x + s * 0.4f, y + 1.5f, z - 0.35f, 0.2f, 0.6f, 0.2f, 230, 180, 140);
    else if (hit && f->kind == 1)
        box(x + s * 0.75f, y + 1.35f, z - 0.35f, 1.0f, 0.2f, 0.2f, 230, 180, 140);
    else
        box(x + s * 0.3f, y + 1.2f, z - 0.35f, 0.4f, 0.2f, 0.2f, 230, 180, 140);
}

static void attack(Fighter *f, int kind) {
    if (f->atk == 0 && !f->block) { f->atk = 22; f->kind = kind; }
}

static void update(Fighter *f, Fighter *o) {
    f->face = o->x >= f->x ? 1 : -1;
    f->y += f->vy;
    if (f->y > 0) f->vy -= 0.012f; else { f->y = 0; f->vy = 0; }
    if (f->x < -3.2f) f->x = -3.2f;
    if (f->x > 3.2f) f->x = 3.2f;
    if (f->z < -1.0f) f->z = -1.0f;
    if (f->z > 1.5f) f->z = 1.5f;
    if (f->atk > 0) {
        f->atk--;
        float reach = f->kind == 2 ? 1.6f : 1.3f;
        if (f->atk == 12 && ABS(o->x - f->x) < reach && ABS(o->z - f->z) < 0.6f && o->y < 0.8f) {
            o->hp -= o->block ? 1 : (f->kind == 2 ? TENDANG : PUKUL);
            o->x += f->face * 0.25f;
            if (o->hp < 0) o->hp = 0;
        }
    }
}

static void reset(Fighter *a, Fighter *b) {
    Fighter p = { -1.5f, 0, 0, 0, 100, 0, 0, 0, 1 };
    Fighter c = { 1.5f, 0, 0, 0, 100, 0, 0, 0, -1 };
    *a = p; *b = c;
}

int main(void) {
    struct padButtonStatus btn;
    Fighter p, c;
    u32 pad = 0, old = 0;
    int frame = 0;

    SifInitRpc(0);
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    padInit(0);
    padPortOpen(0, 0, padBuf);

    gs = gsKit_init_global();
    gs->PSM = GS_PSM_CT24;
    gs->PSMZ = GS_PSMZ_16S;
    gs->ZBuffering = GS_SETTING_OFF;
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);
    reset(&p, &c);

    while (1) {
        int state = padGetState(0, 0);
        old = pad;
        pad = 0;
        if ((state == PAD_STATE_STABLE || state == PAD_STATE_FINDCTP1) && padRead(0, 0, &btn))
            pad = 0xffff ^ btn.btns;
        u32 tekan = pad & ~old;
        frame++;

        if (tekan & PAD_START) reset(&p, &c);
        if (p.hp > 0 && c.hp > 0) {
            p.block = (pad & PAD_TRIANGLE) != 0;
            if (!p.block) {
                if (pad & PAD_LEFT) p.x -= 0.05f;
                if (pad & PAD_RIGHT) p.x += 0.05f;
                if (pad & PAD_UP) p.z += 0.04f;
                if (pad & PAD_DOWN) p.z -= 0.04f;
            }
            if ((tekan & PAD_CROSS) && p.y == 0) p.vy = 0.18f;
            if (tekan & PAD_SQUARE) attack(&p, 1);
            if (tekan & PAD_CIRCLE) attack(&p, 2);

            /* AI musuh */
            c.block = p.atk > 12 && (frame / 90) % 3 == 0;
            if (ABS(p.x - c.x) > 1.1f) c.x += p.x > c.x ? 0.022f : -0.022f;
            if (ABS(p.z - c.z) > 0.2f) c.z += p.z > c.z ? 0.018f : -0.018f;
            if (ABS(p.x - c.x) < 1.4f && frame % 50 == 0) attack(&c, (frame / 50) % 3 ? 1 : 2);

            update(&p, &c);
            update(&c, &p);
        }

        gsKit_clear(gs, rgb(30, 20, 60, 100));
        quad(SX(-4,2), SY(0,2), SX(-4,-1.5f), SY(0,-1.5f),
             SX(4,2), SY(0,2), SX(4,-1.5f), SY(0,-1.5f), rgb(90, 70, 50, 100));
        if (p.z > c.z) { draw(&p, 30, 90, 220); draw(&c, 210, 40, 40); }
        else { draw(&c, 210, 40, 40); draw(&p, 30, 90, 220); }
        gsKit_prim_sprite(gs, 20, 20, 20 + p.hp * 2.6f, 40, 1, rgb(40, 210, 80, 100));
        gsKit_prim_sprite(gs, 620 - c.hp * 2.6f, 20, 620, 40, 1, rgb(230, 180, 30, 100));
        gsKit_queue_exec(gs);
        gsKit_sync_flip(gs);
    }
    return 0;
}
