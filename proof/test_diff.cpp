// Differential soundness test: concrete decomp results (gen_vectors.py) must lie inside the abstract results, for
// singleton cells and for cells widened around the concrete input.
#include "run.h"
#include <fstream>
#include <sstream>
#include <random>
static float pf(const std::string& s) { return (float)strtod(s.c_str(), nullptr); }
int main(int argc, char** argv) {
    load_world(argv[1]);
    std::ifstream in(argv[2]); std::string line; long vmis = 0, n = 0, bad = 0, imp = 0, exact = 0, wide_ok = 0, wide_imp = 0, wide_bad = 0;
    std::mt19937 rng(7);
    while (std::getline(in, line)) {
        std::istringstream ss(line); std::string k; ss >> k; std::vector<std::string> t; std::string w; while (ss >> w) t.push_back(w);
        void (*st)(F*, F*); float cx, cz; float v[6];
        Cell c;
        if (k == "foot") { for (int i = 0; i < 5; i++) v[i] = pf(t[i]); c.x = v[0]; c.y = v[1]; c.z = v[2]; c.yaw = v[3]; c.speed = v[4];
            c.airborne = atoi(t[5].c_str()); c.overlapsOff = atoi(t[6].c_str()); cx = pf(t[7]); cz = pf(t[8]); st = step_foot; }
        else if (k == "dis") { for (int i = 0; i < 5; i++) v[i] = pf(t[i]); c.x = v[0]; c.y = v[1]; c.z = v[2]; c.yaw = v[3]; c.speed = v[4];
            c.airborne = atoi(t[5].c_str()); cx = pf(t[6]); cz = pf(t[7]); st = step_dismount; }
        else { for (int i = 0; i < 6; i++) v[i] = pf(t[i]); c.x = v[0]; c.y = v[1]; c.z = v[2]; c.yaw = v[3]; c.speed = v[4]; c.yaw2 = v[5];
            cx = pf(t[6]); cz = pf(t[7]); st = step_ride; }
        n++;
        gCell = c; std::vector<PathOut> outs; std::string why;
        if (!run_paths(st, outs, &why)) { imp++; if (imp < 5) printf("imprecise singleton %s: %s\n", k.c_str(), why.c_str()); continue; }
        { extern bool gUseVerbatimRayColliders; std::vector<PathOut> o2; gUseVerbatimRayColliders = true;
          bool ok2 = run_paths(st, o2, &why); gUseVerbatimRayColliders = false;
          if (ok2 && (o2.size() != outs.size() || o2[0].x.lo != outs[0].x.lo || o2[0].z.lo != outs[0].z.lo || o2[0].x.hi != outs[0].x.hi)) { vmis++; if (vmis < 5) printf("verbatim-vs-set mismatch: %s\n", line.c_str()); } }
        bool in = false; for (auto& o : outs) if (o.x.lo <= cx && cx <= o.x.hi && o.z.lo <= cz && cz <= o.z.hi) in = true;
        if (!in) { bad++; if (bad < 10) printf("UNSOUND %s: %s -> conc %a %a, abs paths %zu first [%a %a]x[%a %a]\n", k.c_str(), line.c_str(), cx, cz, outs.size(), outs[0].x.lo, outs[0].x.hi, outs[0].z.lo, outs[0].z.hi); }
        if (outs.size() == 1 && outs[0].x.single() && outs[0].z.single() && outs[0].x.lo == cx && outs[0].z.lo == cz) exact++;
        // widened cell (the concrete input is inside it); WIDE_EVERY=k: only every k-th vector
        { static long every = getenv("WIDE_EVERY") ? atol(getenv("WIDE_EVERY")) : 1; if (n % every) continue; }
        std::uniform_real_distribution<float> U(0, 0.3f);
        Cell c2 = c; auto wid = [&](F& f, float d) { f = F(f.lo - U(rng) * d, f.hi + U(rng) * d); };
        wid(c2.x, 1); wid(c2.z, 1); wid(c2.y, 1); if (k != "ride") { wid(c2.yaw, 3); wid(c2.speed, 0.5f); if (c2.speed.lo < 0) c2.speed.lo = 0; } else { wid(c2.yaw, 3); wid(c2.yaw2, 3); }
        gCell = c2;
        if (!run_paths(st, outs, &why)) { wide_imp++; printf("W %ld %s imprecise\n", n, k.c_str()); fflush(stdout); continue; }
        in = false; for (auto& o : outs) if (o.x.lo <= cx && cx <= o.x.hi && o.z.lo <= cz && cz <= o.z.hi) in = true;
        if (in) wide_ok++; else { wide_bad++; if (wide_bad < 10) printf("UNSOUND-wide %s: %s\n", k.c_str(), line.c_str()); }
        printf("W %ld %s %s paths %zu\n", n, k.c_str(), in ? "contained" : "UNSOUND", outs.size()); fflush(stdout);
    }
    printf("verbatim-vs-set ray mismatches %ld\n", vmis); printf("vectors %ld: singleton unsound %ld, imprecise %ld, exact-equal %ld | widened: contained %ld, unsound %ld, imprecise %ld | paths run %ld\n",
        n, bad, imp, exact, wide_ok, wide_bad, wide_imp, gPathsRun);
    return bad || wide_bad;
}
