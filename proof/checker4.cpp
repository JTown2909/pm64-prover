// checker4.cpp (checker.cpp with the inv.h table) -- independent certificate checker.  It trusts only: the abstract semantics (engine.o: verbatim decomp
// functions over ia.h intervals), the lemma statement table (lemma.h: domain, regions) and the world file.  It does
// NOT use the prover's search: it re-walks the split tree from the lemma's root domain (so the leaves cover the domain
// by construction), re-checks every exclusion (box outside the premise region) and re-runs every leaf over all paths.
// usage: checker world.txt cert [cert ...]
#include "inv.h"
#include <cstdio>
#include <fstream>
#include <sstream>
struct Res { long L = 0, X = 0, bad = 0, E = 0, pts = 0, M = 0; };
static bool walk(std::istream& in, const LemmaSpec& Ls, const Grid& P, const Concl& Q, Cell c, Res& r, int depth) {
    std::string t; if (!(in >> t)) { fprintf(stderr, "truncated\n"); return false; }
    if (t == "S") {
        int d; std::string v; in >> d >> v; if (d < 0 || d > 5 || depth > 200) return false;
        float m = strtof(v.c_str(), nullptr); F* f = cdim(c, d);
        if (!(m > f->lo && m <= f->hi)) { fprintf(stderr, "split outside interval\n"); return false; }
        Cell a = c, b = c; split_cell(*f, m, cdim(a, d), cdim(b, d));
        return walk(in, Ls, P, Q, a, r, depth + 1) && walk(in, Ls, P, Q, b, r, depth + 1);
    }
    if (t == "X") { if (P.touches(c.x, c.z)) { r.bad++; fprintf(stderr, "bad exclusion\n"); } else r.X++; return true; }
    if (t == "L") { std::string why; long np;
        if (!verify_leaf(Ls, Q, c, &why, &np)) { r.bad++; fprintf(stderr, "leaf does not verify: %s\n", why.c_str()); } else r.L++; return true; }
    if (t == "M") { extern bool gSeamSplit; std::string why; long np; gSeamSplit = true;   // leaf verified with the seam split (engine.cpp)
        bool ok = verify_leaf(Ls, Q, c, &why, &np); gSeamSplit = false;
        if (!ok) { r.bad++; fprintf(stderr, "seam-split leaf does not verify: %s\n", why.c_str()); } else { r.L++; r.M++; } return true; }
    if (t == "E") { std::string why; float bad[3]; int mask; in >> mask; if (mask < 1 || mask > 15) return false;
        if (enum_count(c, mask) > 50000000L || !verify_enum(Ls, Q, c, &why, bad, mask)) { r.bad++; fprintf(stderr, "enumerated leaf fails: %s\n", why.c_str()); } else { r.E++; r.pts += enum_count(c, mask); } return true; }
    if (t == "F") { r.bad++; return true; }
    fprintf(stderr, "bad token %s\n", t.c_str()); return false;
}
int main(int argc, char** argv) {
    load_world(argv[1]); int rc = 0;
    for (int k = 2; k < argc; k++) {
        std::ifstream in(argv[k]); std::string magic, ver, kw, name, s1, s2, s3, s4;
        in >> magic >> ver >> kw >> name >> s1 >> s2 >> s3 >> s4;
        if (magic != "PMCORE-PROOF-CERT" || kw != "lemma") { printf("%s: not a certificate\n", argv[k]); rc = 1; continue; }
        double mf = strtod(s2.c_str(), nullptr), mr = strtod(s4.c_str(), nullptr);
        const LemmaSpec* Lp = nullptr; auto all = inv_lemmas(mf, mr); for (auto& L : all) if (L.name == name) Lp = &L;
        if (!Lp) { printf("%s: unknown lemma %s\n", argv[k], name.c_str()); rc = 1; continue; }
        Grid P; Concl Q; premise(*Lp, P); conclusion(*Lp, Q.grid); Q.poly = conclusion_poly(*Lp); Grid& QG = Q.grid;
        bool qok = qpoly_in_grid(Q.poly, QG);   // the conclusion polygon lies inside the target grid region
        Cell c; c.x = Lp->x; c.z = Lp->z; c.y = Lp->y; c.yaw = Lp->yaw; c.speed = Lp->speed; c.yaw2 = Lp->yaw2;
        // optional engine precision parameter (ray-enumeration threshold; affects precision only, never soundness)
        { extern long gRayEnumMax; std::streampos pos = in.tellg(); std::string kw2; long n; in >> kw2;
          if (kw2 == "rayenum") { in >> n; gRayEnumMax = n; } else { gRayEnumMax = 1024; in.seekg(pos); } }
        Res r; bool ok = walk(in, *Lp, P, Q, c, r, 0); std::string end; in >> end; ok = ok && end == "END";
        bool proved = ok && r.bad == 0 && qok;
        if (!qok) printf("    conclusion polygon NOT inside the target grid region\n");
        printf("%s: lemma %s (mf %g, mr %g): %s  leaves %ld, excluded %ld, rejected %ld; premise squares %ld, conclusion squares %ld\n", argv[k], name.c_str(), mf, mr,
               proved ? "PROVED" : "NOT PROVED", r.L, r.X, r.bad, P.count(), QG.count());
        { extern long gRayEnumMax; printf("    exhaustive leaves %ld (%ld points); seam-split leaves %ld; rayenum %ld\n", r.E, r.pts, r.M, gRayEnumMax); }
        if (!proved) rc = 1;
    }
    return rc;
}
