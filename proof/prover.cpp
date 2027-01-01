// prover.cpp -- UNTRUSTED certificate generator: adaptive splitting of a lemma's domain until every leaf verifies.
// usage: prover world.txt lemma_name mf mr out.cert [maxdepth]
#include "lemma.h"
#include <cstdio>
#include <chrono>
#include <algorithm>
static FILE* out; static long nL, nX, nF, nPaths, nE, nEpts; static const long ENUM_LIMIT = 1000000; static int maxDepth = 48; static Grid P; static Concl Q; static const LemmaSpec* Lp;
static double t0;
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void rec(Cell c, int depth) {
    if (!P.touches(c.x, c.z)) { fprintf(out, "X\n"); nX++; return; }
    std::string why; long np = 0;
    bool big = (c.x.hi - c.x.lo) > 4.0f || (c.z.hi - c.z.lo) > 4.0f || (Lp->res[3] < 1e8 && c.yaw.hi - c.yaw.lo > 6.0f) || (Lp->res[5] < 100 && c.yaw2.hi - c.yaw2.lo > 6.0f);   // heuristic: do not try huge cells
    if (!big && verify_leaf(*Lp, Q, c, &why, &np)) { fprintf(out, "L\n"); nL++; nPaths += np; if ((nL & 4095) == 0) { fprintf(stderr, "  %s: L %ld X %ld F %ld  %.0fs\n", Lp->name.c_str(), nL, nX, nF, now() - t0); } return; }
    // choose a dimension: largest width relative to the resolution
    int best = -1; double bw = 0;
    static const double MINW[6] = {1.0 / 2048, 1.0 / 2048, 2e-5, 1e-4, 2e-8, 1e-4};   // stop splitting below these widths
    for (int d = 0; d < 6; d++) { F* f = cdim(c, d); double wd = (double)f->hi - f->lo; double w = wd / Lp->res[d];
        if (wd < MINW[d]) continue; if (w > bw && f->hi > f->lo) { bw = w; best = d; } }
    if (big) {
        if ((c.x.hi - c.x.lo) > 4.0f || (c.z.hi - c.z.lo) > 4.0f) best = (c.x.hi - c.x.lo) >= (c.z.hi - c.z.lo) ? 0 : 1;
        else best = (Lp->res[3] < 1e8 && c.yaw.hi - c.yaw.lo > 6.0f) ? 3 : 5;
        bw = 1e9;
    }
    if (depth >= maxDepth || best < 0 || bw < 1.0 / 4096) {
        // exhaustive fallback: try every coordinate mask (x = 1, z = 2, y = 4) whose value count is within the limit,
        // cheapest first; enumerated coordinates take every binary32 value, the others stay intervals
        {
            int masks[15] = {1, 2, 4, 3, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
            std::sort(masks, masks + 15, [&](int a, int b) { return enum_count(c, a) < enum_count(c, b); });
            for (int mask : masks) {
                long ne = enum_count(c, mask); if (ne > ENUM_LIMIT) continue;
                float bad[3]; std::string w2;
                if (verify_enum(*Lp, Q, c, &w2, bad, mask)) { fprintf(out, "E %d\n", mask); nE++; nEpts += ne; return; }
                if (mask == 7 && fcount(c.speed) == 1 || mask == 15) { fprintf(stderr, "COUNTEREXAMPLE (exact point) x %a y %a z %a (%.6f %.6f %.6f): %s\n", bad[0], bad[1], bad[2], bad[0], bad[1], bad[2], w2.c_str()); why = "exact counterexample: " + w2; break; }
                why = "enumeration (mask " + std::to_string(mask) + ") fails: " + w2;
            }
        }
        fprintf(out, "F\n"); nF++;
        if (nF > 300) { fprintf(stderr, "too many failed leaves: giving up\n"); fprintf(out, "ABORT\n"); fclose(out); printf("%s: ABORTED after %ld failed leaves (L %ld X %ld)\n", Lp->name.c_str(), nF, nL, nX); exit(1); }
        if (nF <= 20) fprintf(stderr, "FAIL leaf depth %d best %d bw %g x[%.5f %.5f] z[%.5f %.5f] y[%.3f %.3f] yaw[%.4f %.4f] sp[%.4f %.4f] yaw2[%.3f %.3f]: %s\n",
            depth, best, bw, c.x.lo, c.x.hi, c.z.lo, c.z.hi, c.y.lo, c.y.hi, c.yaw.lo, c.yaw.hi, c.speed.lo, c.speed.hi, c.yaw2.lo, c.yaw2.hi, why.c_str()); (void)0;
        return;
    }
    F* f = cdim(c, best); float mid = (float)(((double)f->lo + f->hi) * 0.5);
    if (best < 2) {   // x, z: split on grid lines while the cell spans more than one square
        double g = Grid::g, o = best == 0 ? Grid::X0 : Grid::Z0;
        double a0 = Grid::sq(f->lo, o), a1 = Grid::sq(f->hi, o);
        if (a1 > a0) mid = (float)(o + g * (a0 + std::floor((a1 - a0 + 1) / 2)));
    }
    if (!(mid > f->lo && mid <= f->hi)) mid = std::nextafter(f->lo, INFINITY);
    fprintf(out, "S %d %a\n", best, mid);
    Cell a = c, b = c;
    try { split_cell(*f, mid, cdim(a, best), cdim(b, best)); }
    catch (Imprecise&) { fprintf(stderr, "split error dim %d [%a %a] mid %a\n", best, f->lo, f->hi, mid); exit(3); }
    rec(a, depth + 1); rec(b, depth + 1);
}
int main(int argc, char** argv) {
    load_world(argv[1]);
    std::string name = argv[2]; double mf = atof(argv[3]), mr = atof(argv[4]);
    if (argc > 6) maxDepth = atoi(argv[6]);
    for (auto& L : lemmas(mf, mr)) if (L.name == name) {
        Lp = &L; premise(L, P); Q.poly = conclusion_poly(L); conclusion(L, Q.grid); fprintf(stderr, "%s: premise margin %g, conclusion margin %g\n", L.name.c_str(), L.premise_margin, L.concl_margin); out = fopen(argv[5], "w"); t0 = now();
        fprintf(out, "PMCORE-PROOF-CERT 1\nlemma %s mf %a mr %a\n", name.c_str(), mf, mr);
        Cell c; c.x = L.x; c.z = L.z; c.y = L.y; c.yaw = L.yaw; c.speed = L.speed; c.yaw2 = L.yaw2;
        rec(c, 0);
        fprintf(out, "END\n"); fclose(out);
        printf("%s: leaves verified %ld, enumerated %ld (%ld points), excluded %ld, FAILED %ld, paths %ld, %.1fs\n", name.c_str(), nL, nE, nEpts, nX, nF, nPaths, now() - t0);
        return nF ? 1 : 0;
    }
    fprintf(stderr, "no lemma %s\n", name.c_str()); return 2;
}
