// test_diff4: differential soundness test of the Phase 4 engine (seam split on and off) against the real compiled decomp
// (vectors from gen_vec4.py / cworld.so): singleton cells must give exactly the concrete result; widened cells that
// contain the concrete input must contain the concrete output.
#include "../../proof/inv.h"
#include <fstream>
#include <sstream>
#include <random>
extern bool gSeamSplit;
int main(int argc, char** argv) {
    load_world(argv[1]); std::ifstream in(argv[2]); std::string line; std::mt19937 rng(3);
    long n = 0, exact = 0, bad = 0, imp = 0, wok = 0, wbad = 0, wimp = 0; long every = argc > 3 ? atol(argv[3]) : 1;
    while (std::getline(in, line)) {
        std::istringstream ss(line); std::string k; ss >> k; Cell c; float cx, cz; void (*st)(F*, F*);
        std::string a[9]; for (auto& s : a) ss >> s; auto p = [&](int i) { return strtof(a[i].c_str(), nullptr); };
        if (k == "push2") { c.x = F(p(0)); c.y = F(p(1)); c.z = F(p(2)); c.airborne = atoi(a[3].c_str()); cx = p(4); cz = p(5); st = step_push2; }
        else { c.x = F(p(0)); c.y = F(p(1)); c.z = F(p(2)); c.airborne = atoi(a[3].c_str()); c.overlapsOff = atoi(a[4].c_str());
               c.yaw = F(p(5)); c.speed = F(p(6)); cx = p(7); cz = p(8); st = step_foot; }
        n++;
        for (int seam = 0; seam < 2; seam++) {
            gSeamSplit = seam; gCell = c; std::vector<PathOut> o; std::string why;
            if (!run_paths(st, o, &why)) { imp++; continue; }
            bool in = false; for (auto& q : o) if (q.x.lo <= cx && cx <= q.x.hi && q.z.lo <= cz && cz <= q.z.hi) in = true;
            if (!in) { bad++; if (bad < 10) printf("UNSOUND singleton seam %d: %s -> [%a %a] [%a %a]\n", seam, line.c_str(), o[0].x.lo, o[0].x.hi, o[0].z.lo, o[0].z.hi); }
            else if (o.size() == 1 && o[0].x.single() && o[0].z.single()) exact++;
        }
        if (n % every) continue;
        std::uniform_real_distribution<float> U(0, 0.3f);
        Cell w = c; auto wid = [&](F& f, float d) { f = F(f.lo - U(rng) * d, f.hi + U(rng) * d); };
        wid(w.x, 1); wid(w.z, 1); if (c.airborne) { wid(w.y, 1); if (w.y.lo < 25.0f) w.y.lo = 25.0f; }
        if (k == "foot") { wid(w.yaw, 3); wid(w.speed, 0.5f); if (w.speed.lo < 0) w.speed.lo = 0; }
        for (int seam = 0; seam < 2; seam++) {
            gSeamSplit = seam; gCell = w; std::vector<PathOut> o; std::string why;
            if (!run_paths(st, o, &why)) { wimp++; continue; }
            bool in = false; for (auto& q : o) if (q.x.lo <= cx && cx <= q.x.hi && q.z.lo <= cz && cz <= q.z.hi) in = true;
            if (in) wok++; else { wbad++; printf("UNSOUND widened seam %d: %s\n", seam, line.c_str()); }
        }
    }
    gSeamSplit = false;
    printf("vectors %ld (x2 engine modes): singleton unsound %ld, bit-exact %ld, imprecise %ld | widened: contained %ld, unsound %ld, imprecise %ld\n", n, bad, exact, imp, wok, wbad, wimp);
    return bad || wbad;
}
