// pmcore: C transcriptions of the libultra float-matrix routines that exist only as MIPS asm in the decomp
// (src/os/guNormalize.s, guMtxIdentF.s, guMtxCatF.s, guTranslateF.s).  Same single-precision operation order as the
// asm (mul.s / add.s / sqrt.s / div.s, no fused ops); compiled with build/cc.sh flags.  Used by test_ray_entities
// (collision.c:1058, entity hit point transform) through guRotateF (src/os/guRotate.c, compiled from the decomp).
void guNormalize(float* x, float* y, float* z) {
    float a = *x, b = *y, c = *z;
    float s = a * a + b * b;          // f18 = f10 + f16
    s = c * c + s;                    // f10 = f16 + f18
    float r = 1.0f / __builtin_sqrtf(s);
    *x = a * r; *y = b * r; *z = c * r;
}
void guMtxIdentF(float mf[4][4]) {
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) mf[i][j] = i == j ? 1.0f : 0.0f;
}
void guMtxCatF(float m[4][4], float n[4][4], float r[4][4]) {
    float t[4][4];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) {
        float f = m[i][0] * n[0][j];
        f = f + m[i][1] * n[1][j];
        f = f + m[i][2] * n[2][j];
        f = f + m[i][3] * n[3][j];
        t[i][j] = f;
    }
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) r[i][j] = t[i][j];
}
void guTranslateF(float mf[4][4], float x, float y, float z) {
    guMtxIdentF(mf); mf[3][0] = x; mf[3][1] = y; mf[3][2] = z;
}
