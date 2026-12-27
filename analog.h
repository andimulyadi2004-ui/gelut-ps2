static void analog(int state, struct padButtonStatus *b, u32 *pad) {
    static int siap = 0;
    if (state != PAD_STATE_STABLE) return;
    if (!siap) {
        padSetMainMode(0, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
        siap = 1;
        return;
    }
    if ((b->mode >> 4) != 7) return;
    if (b->ljoy_h < 80) *pad |= PAD_LEFT;
    if (b->ljoy_h > 176) *pad |= PAD_RIGHT;
    if (b->ljoy_v < 80) *pad |= PAD_UP;
    if (b->ljoy_v > 176) *pad |= PAD_DOWN;
}
