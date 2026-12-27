#define STEP 2545
static int musik(void) {
    static int t = 0, step = 0;
    static float ph = 0;
    static const float nada[16] = { 55,55,110,55,65,65,130,65,82,82,164,82,73,73,49,49 };
    int k = (step % 4) * STEP + t;
    int s = (int)(tri(&ph, nada[step]) * 3500 * (1.0f - (float)t / STEP));
    if (k < len[S_TENDANG]) s += data[S_TENDANG][k] / 3;
    if (step % 8 == 4 && t < len[S_TANGKIS]) s += data[S_TANGKIS][t] / 3;
    if (step % 2 && t < len[S_ANGIN]) s += data[S_ANGIN][t] / 4;
    if (++t >= STEP) { t = 0; step = (step + 1) % 16; }
    return s;
}
