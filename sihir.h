static float lamaX, lamaY, lamaZ;

static void hexa(float cx, float cy, float r, int putar, u64 col) {
    static const float t[12][2] = {
        {1,0},{.87f,.5f},{.5f,.87f},{0,1},{-.5f,.87f},{-.87f,.5f},
        {-1,0},{-.87f,-.5f},{-.5f,-.87f},{0,-1},{.5f,-.87f},{.87f,-.5f} };
    int k;
    for (k = 0; k < 12; k += 2) {
        int a = (k + putar) % 12, b = (a + 2) % 12, d = (a + 4) % 12;
        line(cx + t[a][0]*r, cy + t[a][1]*r, cx + t[b][0]*r, cy + t[b][1]*r, col);
        line(cx + t[a][0]*r, cy + t[a][1]*r, cx + t[d][0]*r, cy + t[d][1]*r, col);
    }
}

static void sihir(Fighter *p, Fighter *c, u32 tekan) {
    if (beku) beku--;
    if (frame % 12 == 0 && p->en < 100) p->en += 1;
    if (p->stun || p->hp <= 0) return;
    if ((tekan & PAD_L2) && p->en >= 30) {
        p->en -= 30;
        lamaX = p->x; lamaY = p->y + 1.2f; lamaZ = p->z;
        p->x = c->x - c->face * 0.9f;
        p->z = c->z;
        pfx = 30;
        snd_play(S_API);
    }
    if ((tekan & PAD_R2) && p->en >= 80 && !beku) {
        p->en -= 80;
        beku = 180;
        c->block = 0;
        snd_play(S_BEL);
    }
}

static void efek(Fighter *p, Fighter *c) {
    u64 ungu = rgb(190, 90, 255), biru = rgb(60, 240, 255);
    float x = SX(p->x, p->z), y = SY(p->y + 1.3f, p->z);
    if (p->block)
        hexa(SX(p->x + p->face * 0.65f, p->z), y, 55, frame / 4, ungu);
    if (pfx) {
        hexa(SX(lamaX, lamaZ), SY(lamaY, lamaZ), pfx * 3, frame / 2, ungu);
        hexa(x, y, pfx * 3, frame / 2, biru);
        pfx--;
    }
    if (beku) {
        hexa(x, y, 100, frame / 5, ungu);
        hexa(x, y, 70, 11 - (frame / 5) % 12, biru);
        hexa(SX(c->x, c->z), SY(c->y + 1.3f, c->z), 80, 0, biru);
        text("TIME STOP", 320, 370, 8, biru);
    }
}
