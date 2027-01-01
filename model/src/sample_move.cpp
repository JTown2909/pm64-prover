// sample_move: point evaluations (exact = concrete, test_diff) of the moving on-foot frame split at the final push:
// candidate = collision_main_lateral with enableCollisionOverlapsCheck = 1 (skips only the final push), then push2.
// Reports the minimum margin (uniform, and per-face normalised) of the candidate and of the final position.
#include "../../proof/lemma.h"
#include "../../proof/inv_steps.h"
#include <random>
int main(int argc, char** argv) {
    load_world(argv[1]); long N = atol(argv[2]); int air = atoi(argv[3]); unsigned seed = argc > 4 ? atoi(argv[4]) : 1;
    Region R0 = ring_region(0.0), P = ring_region_pf(2.0);
    std::mt19937 rng(seed); std::uniform_real_distribution<float> UX(-386, -249), UZ(-81, 21), UY(25, 70), UYAW(0, 360), US(0, air ? 4.0f : 8.6f);
    auto margin = [&](float x, float z) { double m = 1e9; for (auto& h : R0.h) { double l = std::sqrt(h.a*h.a+h.b*h.b); m = std::min(m, (h.a*x+h.b*z-h.c)/l); } return m; };
    double minC = 1e9, minF = 1e9; float wc[5] = {0}, wf[5] = {0}; long n = 0, imp = 0;
    while (n < N) {
        float x = UX(rng), z = UZ(rng); if (!box_in(P, F(x), F(z))) continue;
        Cell c; c.x = F(x); c.z = F(z); c.y = F(air ? UY(rng) : 25.0f); c.yaw = F(UYAW(rng)); c.speed = F(US(rng)); c.yaw2 = F(0.0f);
        c.airborne = air; c.overlapsOff = 1; gCell = c;
        std::vector<PathOut> o; std::string why;
        if (!run_paths(step_foot, o, &why) || o.size() != 1) { imp++; continue; }
        float cx = o[0].x.lo, cz = o[0].z.lo; double mc = margin(cx, cz);
        Cell d = c; d.x = F(cx); d.z = F(cz); gCell = d;
        if (!run_paths(step_push2, o, &why) || o.size() != 1) { imp++; continue; }
        double mf = margin(o[0].x.lo, o[0].z.lo);
        bool inP = box_in(P, o[0].x, o[0].z);
        if (mc < minC) { minC = mc; wc[0] = x; wc[1] = z; wc[2] = c.yaw.lo; wc[3] = c.speed.lo; wc[4] = c.y.lo; }
        if (mf < minF) { minF = mf; wf[0] = x; wf[1] = z; wf[2] = c.yaw.lo; wf[3] = c.speed.lo; }
        if (!inP) printf("FINAL OUTSIDE I_pf(2): p (%a, %a) y %a yaw %a speed %a -> cand (%g %g) final (%g %g)\n", x, z, c.y.lo, c.yaw.lo, c.speed.lo, cx, cz, o[0].x.lo, o[0].z.lo);
        n++;
    }
    printf("air %d: %ld samples, %ld imprecise; min candidate margin %.4f at p (%.3f %.3f) yaw %.2f sp %.3f y %.2f; min final margin %.4f\n", air, n, imp, minC, wc[0], wc[1], wc[2], wc[3], wc[4], minF);
}
