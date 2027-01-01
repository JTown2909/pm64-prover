// sample_push: point evaluations of push2 (the final two 4-direction pushes) from the ring shrunk by margin m
#include "../../proof/lemma.h"
#include "../../proof/inv_steps.h"
#include <random>
int main(int argc, char** argv) {
    load_world(argv[1]); long N = atol(argv[2]); int air = atoi(argv[3]); double m = atof(argv[4]);
    Region J = ring_region(m), P = ring_region_pf(2.0), R0 = ring_region(0.0);
    auto margin = [&](float x, float z) { double mm = 1e9; for (auto& h : R0.h) { double l = std::sqrt(h.a*h.a+h.b*h.b); mm = std::min(mm, (h.a*x+h.b*z-h.c)/l); } return mm; };
    std::mt19937 rng(5); std::uniform_real_distribution<float> UX(-386, -249), UZ(-81, 21), UY(25, 70);
    long n = 0, bad = 0; double worst = 1e9;
    while (n < N) {
        float x = UX(rng), z = UZ(rng); if (!box_in(J, F(x), F(z)) || margin(x, z) > 14) continue;
        Cell c; c.x = F(x); c.z = F(z); c.y = F(air ? UY(rng) : 25.0f); c.airborne = air; gCell = c;
        std::vector<PathOut> o; std::string why; if (!run_paths(step_push2, o, &why)) { printf("imprecise %s\n", why.c_str()); continue; }
        n++;
        if (!box_in(P, o[0].x, o[0].z)) { bad++; if (bad < 10) printf("OUT: (%a %a) y %g -> (%g %g) margin %g\n", x, z, c.y.lo, o[0].x.lo, o[0].z.lo, margin(o[0].x.lo, o[0].z.lo)); }
        worst = std::min(worst, margin(o[0].x.lo, o[0].z.lo));
    }
    printf("air %d m %g: %ld samples in the shell, %ld leave I_pf(2); min final margin %.4f\n", air, m, n, bad, worst);
}
