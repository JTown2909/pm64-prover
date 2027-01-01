#include "lemma.h"
extern HitID player_test_lateral_overlap(s32 mode, PlayerStatus* ps, F* x, F* y, F* z, F length, F yaw);
int main(int argc, char** argv) {
    load_world(argv[1]);
    float v[12]; for (int i = 0; i < 12; i++) v[i] = atof(argv[2 + i]);
    int air = atoi(argv[14]);
    gPlayerStatus = PlayerStatus(); gPlayerStatus.flags = air ? PS_FLAG_JUMPING : 0;
    for (int ang = 0; ang < 360; ang += 90) {
        Oracle o; gOracle = &o; gSumCache.clear();
        do { o.begin(); F x(v[0], v[1]), y(v[4], v[5]), z(v[2], v[3]);
             int r = player_test_lateral_overlap(0, &gPlayerStatus, &x, &y, &z, F(0.0f), F((float)ang));
             printf("ang %d ret %d -> x[%.4f %.4f] z[%.4f %.4f]\n", ang, r, x.lo, x.hi, z.lo, z.hi);
        } while (o.next());
    }
}
