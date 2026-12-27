#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <sbv_patches.h>
#include <audsrv.h>
#include "sound.h"

#define RATE 22050
#define MAXLEN 26460
#define NV 8
#define CHUNK 512

extern unsigned char audsrv_irx[];
extern unsigned int size_audsrv_irx;

static short data[NS][MAXLEN];
static int len[NS];
static struct { int id, pos, on; } v[NV];
static unsigned int seed = 777;
static int ready = 0;

static float noise(void) {
    seed = seed * 1103515245 + 12345;
    return ((seed >> 16) & 0x7fff) / 16384.0f - 1.0f;
}

static float tri(float *ph, float hz) {
    *ph += hz / RATE;
    if (*ph >= 1.0f) *ph -= 1.0f;
    float a = *ph - 0.5f;
    return (a < 0 ? -a : a) * 4.0f - 1.0f;
}

static void make(void) {
    static const float dur[NS] = { 0.16f, 0.28f, 0.12f, 0.18f, 0.55f, 1.2f, 1.1f };
    int id, i;
    for (id = 0; id < NS; id++) {
        float lp = 0, p1 = 0, p2 = 0;
        len[id] = (int)(dur[id] * RATE);
        for (i = 0; i < len[id]; i++) {
            float t = (float)i / len[id], e = 1.0f - t, e2 = e * e, e4 = e2 * e2;
            float n = noise(), s = 0;
            switch (id) {
            case S_PUKUL:
                lp += 0.25f * (n - lp);
                s = lp * e4 * 1.6f + tri(&p1, 160 - 100 * t) * e2 * 0.7f;
                break;
            case S_TENDANG:
                lp += 0.12f * (n - lp);
                s = lp * e4 * 2.2f + tri(&p1, 110 - 70 * t) * e2 * 0.9f;
                break;
            case S_TANGKIS:
                lp += 0.3f * (n - lp);
                s = (n - lp) * e4 * 0.7f + tri(&p1, 900) * e4 * 0.4f;
                break;
            case S_ANGIN:
                lp += 0.08f * (n - lp);
                s = lp * t * e * 4.0f;
                break;
            case S_API:
                lp += 0.2f * (n - lp);
                s = lp * e * 1.2f + tri(&p1, 300 + 600 * t) * e2 * 0.35f;
                break;
            case S_KO:
                lp += 0.05f * (n - lp);
                s = tri(&p1, 90 - 60 * t) * e * 0.9f + lp * e2 * 2.0f;
                break;
            case S_BEL:
                s = tri(&p1, 880) * e2 * 0.5f + tri(&p2, 2217) * e4 * 0.3f;
                break;
            }
            if (s > 1) s = 1;
            if (s < -1) s = -1;
            data[id][i] = (short)(s * 28000);
        }
    }
}

void snd_init(void) {
    struct audsrv_fmt_t fmt;
    int ret;
    make();
    sbv_patch_enable_lmb();
    SifLoadModule("rom0:LIBSD", 0, NULL);
    SifExecModuleBuffer(audsrv_irx, size_audsrv_irx, 0, NULL, &ret);
    if (audsrv_init() != 0) return;
    fmt.freq = RATE;
    fmt.bits = 16;
    fmt.channels = 1;
    audsrv_set_format(&fmt);
    audsrv_set_volume(MAX_VOLUME);
    ready = 1;
}

void snd_play(int id) {
    int i, k = 0;
    for (i = 0; i < NV; i++)
        if (!v[i].on) { k = i; break; }
    v[k].id = id;
    v[k].pos = 0;
    v[k].on = 1;
}

#include "musik.h"
void snd_update(void) {
    static short out[CHUNK];
    int i, k;
    if (!ready) return;
    while (audsrv_queued() < 3000 && audsrv_available() >= (int)sizeof(out)) {
        for (i = 0; i < CHUNK; i++) {
            int mix = 0;
            for (k = 0; k < NV; k++) {
                if (!v[k].on) continue;
                mix += data[v[k].id][v[k].pos++];
                if (v[k].pos >= len[v[k].id]) v[k].on = 0;
            }
            mix += musik();
            if (mix > 32767) mix = 32767;
            if (mix < -32768) mix = -32768;
            out[i] = mix;
        }
        audsrv_play_audio((char *)out, sizeof(out));
    }
}
