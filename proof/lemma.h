// lemma.h -- lemma specifications shared by the prover (untrusted search for a certificate) and the checker.
// A lemma: for every cell in DOMAIN (a box in (x, z, y, yaw, speed, yaw2) x a discrete flag case) whose (x, z)
// meets the premise region P, every abstract path of STEP ends with (x', z') inside the conclusion region Q.
// Regions are convex polygons given as half-planes a*x + b*z >= c (a, b, c exact small integers / binary32 values,
// evaluated in binary64: products of a 11-bit integer and a binary32 value and their sums are exact in binary64).
#pragma once
#include "run.h"
#include <string>
#include <cstring>

struct HalfPlane { double a, b, c; };
struct Region { std::vector<HalfPlane> h; };

// the o434 ring (pwclip/box_o434.json, convex, counter-clockwise in (x, z)?) -> half-planes n.p >= c + margin*|n|
inline Region ring_region(double margin) {
    static const double R[14][2] = {{-331, -80}, {-357, -70}, {-380, -50}, {-385, -30}, {-380, -10}, {-357, 10}, {-331, 20},
                                    {-314, 20}, {-270, 10}, {-255, -10}, {-250, -30}, {-255, -50}, {-270, -70}, {-314, -80}};
    Region r;
    double cx = -317.5, cz = -30;   // an interior point, to orient the normals inward
    for (int i = 0; i < 14; i++) {
        const double* p = R[i]; const double* q = R[(i + 1) % 14];
        double a = -(q[1] - p[1]), b = (q[0] - p[0]);          // normal of edge p->q
        double c = a * p[0] + b * p[1];
        if (a * cx + b * cz < c) { a = -a; b = -b; c = -c; }
        double len = std::sqrt(a * a + b * b);
        double m = std::nextafter(margin * len, INFINITY);    // rounded up: the region is at least as small as stated
        r.h.push_back({a, b, c + m});
    }
    return r;
}
// per-face region I_pf(delta): distance to face i >= 13 * max(|n_x|, |n_z|) - delta (n = unit inward normal).  13 is
// Mario's collider radius (colliderDiameter 26 / 2); 13 * max(|n_x|, |n_z|) is where the best-aligned of the four
// cardinal pushes (collision_check_player_intersecting_world) leaves him (PROOFS.md).
inline Region ring_region_pf(double delta) {
    Region u = ring_region(0.0), r;
    for (auto h : u.h) {
        double len = std::sqrt(h.a * h.a + h.b * h.b);
        double m = 13.0 * std::max(h.a < 0 ? -h.a : h.a, h.b < 0 ? -h.b : h.b) / len - delta;
        r.h.push_back({h.a, h.b, h.c + std::nextafter(m * len, INFINITY)});
    }
    return r;
}
// box [x] x [z] entirely inside the region
inline bool box_in(const Region& r, const F& x, const F& z) {
    for (auto& h : r.h) {
        double xs[2] = {x.lo, x.hi}, zs[2] = {z.lo, z.hi};
        for (double X : xs) for (double Z : zs) if (!(h.a * X + h.b * Z >= h.c)) return false;
    }
    return true;
}
// box entirely outside the region (some half-plane violated at every corner)
inline bool box_out(const Region& r, const F& x, const F& z) {
    for (auto& h : r.h) {
        double xs[2] = {x.lo, x.hi}, zs[2] = {z.lo, z.hi}; bool all = true;
        for (double X : xs) for (double Z : zs) if (h.a * X + h.b * Z >= h.c) all = false;
        if (all) return true;
    }
    return false;
}

// Grid region: union of the grid squares S(i,j) = [X0+i*g, X0+(i+1)*g) x [Z0+j*g, Z0+(j+1)*g) (half-open; as binary32
// sets: [a, prev(b)]) that lie entirely inside the polygon.  g = 1/32 and the origin are exact in binary32, so square
// indices are exact.  box_in: every square the box touches is a member.  touches: some square the box touches is.
struct Grid {
    static constexpr double X0 = -392.0, Z0 = -88.0, g = 0.03125; int nx = 4800, nz = 3840; std::vector<unsigned char> m;
    void build(const Region& r) {
        m.assign((size_t)nx * nz, 0);
        for (int i = 0; i < nx; i++) for (int j = 0; j < nz; j++) {
            double x0 = X0 + i * g, z0 = Z0 + j * g; bool ok = true;
            for (auto& h : r.h) for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) if (!(h.a * (x0 + a * g) + h.b * (z0 + b * g) >= h.c)) ok = false;
            m[(size_t)i * nz + j] = ok;
        }
    }
    // exact square index of a binary32 value: the double quotient can round up across a grid line for values just
    // below it (e.g. -1.4e-45 - Z0), so it is corrected against the exact grid lines (o + k*g is exact in binary64).
    static int sq(double v, double o) {
        int k = (int)std::floor((v - o) / g);
        while (o + k * g > v) k--;
        while (o + (k + 1) * g <= v) k++;
        return k;
    }
    bool idx(const F& x, const F& z, int* i0, int* i1, int* j0, int* j1) const {
        *i0 = sq(x.lo, X0); *i1 = sq(x.hi, X0); *j0 = sq(z.lo, Z0); *j1 = sq(z.hi, Z0);
        return *i0 >= 0 && *j0 >= 0 && *i1 < nx && *j1 < nz;
    }
    bool box_in(const F& x, const F& z) const {
        int i0, i1, j0, j1; if (!idx(x, z, &i0, &i1, &j0, &j1)) return false;
        for (int i = i0; i <= i1; i++) for (int j = j0; j <= j1; j++) if (!m[(size_t)i * nz + j]) return false;
        return true;
    }
    bool touches(const F& x, const F& z) const {
        int i0, i1, j0, j1; if (!idx(x, z, &i0, &i1, &j0, &j1)) { i0 = std::max(i0, 0); j0 = std::max(j0, 0); i1 = std::min(i1, nx - 1); j1 = std::min(j1, nz - 1); }
        for (int i = i0; i <= i1; i++) for (int j = j0; j <= j1; j++) if (m[(size_t)i * nz + j]) return true;
        return false;
    }
    long count() const { long c = 0; for (auto v : m) c += v; return c; }
};
// split convention (prover and checker): left = [lo, prev(v)], right = [v, hi] (disjoint binary32 sets)
inline void split_cell(const F& f, float v, F* a, F* b) { *a = F(f.lo, std::nextafter(v, -INFINITY)); *b = F(v, f.hi); }

struct LemmaSpec {
    std::string name;
    void (*step)(F*, F*);
    double premise_margin, concl_margin;   // >= 0: uniform margin; < 0: per-face region I_pf(delta = -value)
    int airborne, overlapsOff;
    F x, z, y, yaw, speed, yaw2;        // domain (root cell)
    double res[6];                      // split resolution per dimension (prover heuristic only)
};
// premise region P and conclusion region Q
inline Region region_of(double m) { return m >= 0 ? ring_region(m) : ring_region_pf(-m); }
inline void premise(const LemmaSpec& L, Grid& G) { G.build(region_of(L.premise_margin)); }
// The conclusion is checked against the POLYGON of the target region shrunk by sqrt(2) g (QPoly), not against its
// grid: an output box inside QPoly is inside the grid region (every square that meets QPoly lies inside the target
// polygon).  The checker verifies QPoly subset grid(target) square by square (qpoly_in_grid).
inline Region conclusion_poly(const LemmaSpec& L) {
    Region r = region_of(L.concl_margin);
    for (auto& h : r.h) { double len = std::sqrt(h.a * h.a + h.b * h.b); h.c += std::nextafter(std::sqrt(2.0) * Grid::g * len, INFINITY) * (1 + 1e-12); }
    return r;
}
inline void conclusion(const LemmaSpec& L, Grid& G) { G.build(region_of(L.concl_margin)); }
// every grid square NOT in G is disjoint from the polygon Q (some half-plane of Q violated at all four corners)
inline bool qpoly_in_grid(const Region& Q, const Grid& G) {
    for (int i = 0; i < G.nx; i++) for (int j = 0; j < G.nz; j++) {
        if (G.m[(size_t)i * G.nz + j]) continue;
        double x0 = Grid::X0 + i * Grid::g, z0 = Grid::Z0 + j * Grid::g; bool sep = false;
        for (auto& h : Q.h) {
            bool all = true;
            for (int a = 0; a < 2 && all; a++) for (int b = 0; b < 2; b++) if (h.a * (x0 + a * Grid::g) + h.b * (z0 + b * Grid::g) >= h.c) { all = false; break; }
            if (all) { sep = true; break; }
        }
        if (!sep) return false;
    }
    return true;
}
inline F* cdim(Cell& c, int d) { F* p[6] = {&c.x, &c.z, &c.y, &c.yaw, &c.speed, &c.yaw2}; return p[d]; }

// verify one leaf: true iff every path ends inside Q.  why: reason when false.
// an output box is accepted if it lies inside the conclusion polygon QPoly, or inside the target grid region itself
// (both are subsets of the target grid region; the grid test accepts e.g. unmoved positions at its boundary)
struct Concl { Region poly; Grid grid; };
inline bool concl_ok(const Concl& Q, const F& x, const F& z) { return box_in(Q.poly, x, z) || Q.grid.box_in(x, z); }
inline bool verify_leaf(const LemmaSpec& L, const Concl& Q, const Cell& c, std::string* why, long* npaths) {
    gCell = c; gCell.airborne = L.airborne; gCell.overlapsOff = L.overlapsOff;
    std::vector<PathOut> outs;
    if (!run_paths(L.step, outs, why)) return false;
    *npaths = (long)outs.size();
    for (auto& o : outs) if (!concl_ok(Q, o.x, o.z)) {
        if (why) { char b[256]; snprintf(b, sizeof b, "path ends outside Q: x [%.4f %.4f] z [%.4f %.4f]", o.x.lo, o.x.hi, o.z.lo, o.z.hi); *why = b; }
        return false;
    }
    return true;
}
// Exhaustive leaf ("E"): every binary32 value of x, y and z in the cell as a point cell (the other dimensions stay
// intervals).  For point inputs the interval evaluation is an exact evaluation of the verbatim code (validated bit
// for bit against pmcore.so, test_diff), so a failing point is a concrete counterexample.
inline long fcount(const F& f) {   // number of binary32 values in [lo, hi] (lo <= hi, finite)
    auto key = [](float v) { int32_t i; memcpy(&i, &v, 4); return i < 0 ? -(long)(i & 0x7FFFFFFF) : (long)i; };
    return key(f.hi) - key(f.lo) + 1 - ((f.lo < 0.0f && f.hi >= 0.0f) ? 1 : 0);   // -0 and +0 both counted once
}
// mask bits: 1 = x, 2 = z, 4 = y, 8 = speed: enumerate that coordinate value by value; the others stay intervals.
inline long enum_count(const Cell& c, int mask = 7) {
    long n = 1; if (mask & 1) n *= fcount(c.x); if (mask & 2) n *= fcount(c.z); if (mask & 4) n *= fcount(c.y);
    if (mask & 8) n *= fcount(c.speed); return n;
}
inline bool verify_enum(const LemmaSpec& L, const Concl& Q, const Cell& c, std::string* why, float* bad, int mask = 7) {
    struct NC { NC() { gNoCache = true; } ~NC() { gNoCache = false; } } nc;   // same semantics, no summary cache
    const F* dims[4] = {&c.x, &c.z, &c.y, &c.speed};
    float v[4]; for (int d = 0; d < 4; d++) v[d] = dims[d]->lo;
    while (true) {
        Cell p = c; F* pd[4] = {&p.x, &p.z, &p.y, &p.speed};
        for (int d = 0; d < 4; d++) if (mask & (1 << d)) *pd[d] = F(v[d]);
        long np;
        if (!verify_leaf(L, Q, p, why, &np)) { if (bad) { bad[0] = v[0]; bad[1] = v[2]; bad[2] = v[1]; } return false; }
        int d = 0;   // odometer over the enumerated coordinates
        for (; d < 4; d++) {
            if (!(mask & (1 << d))) continue;
            if (v[d] < dims[d]->hi) { v[d] = std::nextafter(v[d], INFINITY); break; }
            v[d] = dims[d]->lo;
        }
        if (d == 4) break;
    }
    return true;
}
// the lemma table
// yaw part k of n: [360k/n, prev(360(k+1)/n)], the last part closed at 360 (parts tile [0, 360] as binary32 sets)
inline F yaw_part(int k, int n) {
    float lo = 360.0f * k / n, hi = 360.0f * (k + 1) / n;
    return F(lo, k == n - 1 ? 360.0f : std::nextafter(hi, -INFINITY));
}
const int NPART = 8;
const float MOUNT_VMAX = 8.0f; const double MOUNT_EPS = 0.01;   // assumption on Laki.moveSpeed at the mount (PROOFS.md)
const double DIS_M0 = 7.1, DIS_D = 0.18;   // Mario riding margin = Laki margin (9.1) - 2
inline std::vector<LemmaSpec> lemmas(double mf, double mr) {
    // mf < 0: on-foot region I_pf(-mf); mr: Laki riding margin (uniform)
    const float SMAX_G = 8.6f, SMAX_A = 4.0f;   // PROOFS.md: speed bounds of collision_main_lateral's live-in speed
    std::vector<LemmaSpec> v;
    F X(-392.0f, std::nextafter(-242.0f, -INFINITY)), Z(-88.0f, std::nextafter(32.0f, -INFINITY)), YF(25.0f, 70.0f), YAW(0.0f, 360.0f);
    const int o = 0;   // enableCollisionOverlapsCheck == 0 on foot (PROOFS.md)
    for (int a = 0; a < 2; a++) {
        v.push_back({"foot_a" + std::to_string(a) + "_s0", step_foot, mf, mf, a, o, X, Z, YF, YAW, F(0.0f), F(0.0f), {1, 1, 1, 1e9, 1, 360}});
        for (int k = 0; k < NPART; k++)
            v.push_back({"foot_a" + std::to_string(a) + "_s1_p" + std::to_string(k), step_foot, mf, mf, a, o, X, Z, YF, yaw_part(k, NPART),
                         F(1.4e-45f, a ? SMAX_A : SMAX_G), F(0.0f), {1, 1, 1, 0.25, 0.5, 360}});
        // dismount jump frames: add_vec2D_polar(moveSpeed, yaw), yaw = 0, moveSpeed = dist/14 in [0.142855, 0.142859]
        // (dist = |fl(z - 2cos0) - z| with 2cos0 = 2.0f exactly and |z| <= 90: 2 +- ulp(90) = 2 +- 7.63e-6)
        // (PROOFS.md), then the 4-direction push.  first: from Mario riding (Laki margin mr - 2) into the on-foot
        // region; next: on-foot region into itself.
        v.push_back({"dismount_a" + std::to_string(a) + "_first", step_dismount, mr - 2.0, mf, a, 0, X, Z, YF, F(0.0f), F(0.142855f, 0.142859f), F(0.0f), {1, 1, 1, 1e9, 1e-6, 1e9}});
        v.push_back({"dismount_a" + std::to_string(a) + "_next", step_dismount, mf, mf, a, 0, X, Z, YF, F(0.0f), F(0.142855f, 0.142859f), F(0.0f), {1, 1, 1, 1e9, 1e-6, 1e9}});
    }
    // riding: Laki lateral update (update_riding_physics up to apply_riding_static_collisions); y = moveToPos.y
    F YR(23.0f, 25.0f);
    v.push_back({"ride_s0", step_ride, mr, mr, 0, 0, X, Z, YR, F(0.0f), F(0.0f), YAW, {1, 1, 45, 1e9, 1, 0.25}});
    for (int k = 0; k < NPART; k++)
        v.push_back({"ride_s1_p" + std::to_string(k), step_ride, mr, mr, 0, 0, X, Z, YR, yaw_part(k, NPART), F(1.5f, 6.0f), F(0.0f), {1, 1, 45, 0.25, 0.5, 360}});
    // mount (lakilester.c RIDE_STATE_MOUNT_1): moveToPos = Mario pos pushed by the four cardinal
    // npc_test_move_simple_with_slipping(length = Laki moveSpeed in [0, V]); Laki ends at moveToPos.
    // x-parts (parallel certificates): part k covers x in [X0 + 37.5k, prev(X0 + 37.5(k+1))], the last up to X's hi
    for (int k = 0; k < 4; k++) {
        float lo = -392.0f + 37.5f * k, hi = k == 3 ? X.hi : std::nextafter(-392.0f + 37.5f * (k + 1), -INFINITY);
        F Xk(lo, hi);
        v.push_back({"mount_v24_x" + std::to_string(k), step_mount, mf, mr + MOUNT_EPS, 0, 0, Xk, Z, YF, F(0.0f), F(0.0f, 24.0f), F(0.0f), {1, 1, 4, 1e9, 1, 1e9}});
        // mount from the ground (Mario pos.y = 25.0 exactly on o444: IDLE / WALK / RUN), Laki moveSpeed <= 6
        v.push_back({"mount_v6g_x" + std::to_string(k), step_mount, mf, mr + MOUNT_EPS, 0, 0, Xk, Z, F(25.0f), F(0.0f), F(0.0f, 6.0f), F(0.0f), {1, 1, 4, 1e9, 1, 1e9}});
        // mount from the ground (Mario pos.y = 25.0 exactly on o444: IDLE / WALK / RUN)
        v.push_back({"mount_v24g_x" + std::to_string(k), step_mount, mf, mr + MOUNT_EPS, 0, 0, Xk, Z, F(25.0f), F(0.0f), F(0.0f, 24.0f), F(0.0f), {1, 1, 4, 1e9, 1, 1e9}});
        for (int a = 0; a < 1; a++)
            v.push_back({"dismount_a0_next_x" + std::to_string(k), step_dismount, mf, mf, 0, 0, Xk, Z, YF, F(0.0f), F(0.142855f, 0.142859f), F(0.0f), {1, 1, 1, 1e9, 1e-6, 1e9}});
    }
    // west-corner window (where the low-speed mount clip exists): x in [-386, prev(-360)], z in three slices of
    // [-50, prev(-10)]; ground (y = 25.0), Laki moveSpeed in [0, 6]
    {
        const float zb[4] = {-50.0f, -36.5f, -23.0f, -10.0f};
        for (int k = 0; k < 3; k++)
            v.push_back({"mount_v6g_w" + std::to_string(k), step_mount, mf, mr + MOUNT_EPS, 0, 0, F(-386.0f, std::nextafter(-360.0f, -INFINITY)),
                         F(zb[k], std::nextafter(zb[k + 1], -INFINITY)), F(25.0f), F(0.0f), F(0.0f, 6.0f), F(0.0f), {1, 1, 4, 1e9, 1, 1e9}});
    }
    // tiles of the whole domain: x in [-392 + 25i, prev(-392 + 25(i+1))] (i = 0..5), z in [-88 + 30j, prev(-88 + 30(j+1))]
    // (j = 0..3); the tiles cover X x Z exactly (last tile ends at prev(-242) / prev(32) as X, Z do)
    for (int i = 0; i < 6; i++) for (int j = 0; j < 4; j++) {
        F Xt(-392.0f + 25.0f * i, std::nextafter(-392.0f + 25.0f * (i + 1), -INFINITY));
        F Zt(-88.0f + 30.0f * j, std::nextafter(-88.0f + 30.0f * (j + 1), -INFINITY));
        std::string t = "_t" + std::to_string(i) + std::to_string(j);
        v.push_back({"mount_v6g" + t, step_mount, mf, mr + MOUNT_EPS, 0, 0, Xt, Zt, F(25.0f), F(0.0f), F(0.0f, 6.0f), F(0.0f), {1, 1, 4, 1e9, 1, 1e9}});
        v.push_back({"mount_v24g" + t, step_mount, mf, mr + MOUNT_EPS, 0, 0, Xt, Zt, F(25.0f), F(0.0f), F(0.0f, 24.0f), F(0.0f), {1, 1, 4, 1e9, 1, 1e9}});
        v.push_back({"dismount_a0_next" + t, step_dismount, mf, mf, 0, 0, Xt, Zt, YF, F(0.0f), F(0.142855f, 0.142859f), F(0.0f), {1, 1, 1, 1e9, 1e-6, 1e9}});
        v.push_back({"dismount_a0_first" + t, step_dismount, mr - 2.0, mf, 0, 0, Xt, Zt, YF, F(0.0f), F(0.142855f, 0.142859f), F(0.0f), {1, 1, 1, 1e9, 1e-6, 1e9}});
        for (int a = 0; a < 2; a++) for (int k = 0; k < NPART; k++)
            v.push_back({"foot_a" + std::to_string(a) + "_s1_p" + std::to_string(k) + t, step_foot, mf, mf, a, 0, Xt, Zt, YF, yaw_part(k, NPART),
                         F(1.4e-45f, a ? 4.0f : 8.6f), F(0.0f), {1, 1, 1, 0.25, 0.5, 360}});
        v.push_back({"ride_s0" + t, step_ride, mr, mr, 0, 0, Xt, Zt, F(23.0f, 25.0f), F(0.0f), F(0.0f), YAW, {1, 1, 45, 1e9, 1, 0.25}});
        // sub-tiles (5 x 6 units) of the mount tiles: name mount_v6g_tij_sab, a, b = 0..4
        for (int a = 0; a < 5; a++) for (int b = 0; b < 5; b++) {
            F Xs(-392.0f + 25.0f * i + 5.0f * a, std::nextafter(-392.0f + 25.0f * i + 5.0f * (a + 1), -INFINITY));
            F Zs(-88.0f + 30.0f * j + 6.0f * b, std::nextafter(-88.0f + 30.0f * j + 6.0f * (b + 1), -INFINITY));
            std::string u = t + "_s" + std::to_string(a) + std::to_string(b);
            v.push_back({"mount_v6g" + u, step_mount, mf, mr + MOUNT_EPS, 0, 0, Xs, Zs, F(25.0f), F(0.0f), F(0.0f, 6.0f), F(0.0f), {1, 1, 4, 1e9, 1, 1e9}});
            v.push_back({"dismount_a0_next" + u, step_dismount, mf, mf, 0, 0, Xs, Zs, YF, F(0.0f), F(0.142855f, 0.142859f), F(0.0f), {1, 1, 1, 1e9, 1e-6, 1e9}});
            v.push_back({"dismount_a0_first" + u, step_dismount, mr - 2.0, mf, 0, 0, Xs, Zs, YF, F(0.0f), F(0.142855f, 0.142859f), F(0.0f), {1, 1, 1, 1e9, 1e-6, 1e9}});
            v.push_back({"ride_s0" + u, step_ride, mr, mr, 0, 0, Xs, Zs, F(23.0f, 25.0f), F(0.0f), F(0.0f), YAW, {1, 1, 45, 1e9, 1, 0.25}});
            // sub-sub-tiles (1 x 1.2 units): name <family>_tij_sab_qcd, c, d = 0..4 (the last ones end where the sub-tile ends)
            for (int c = 0; c < 5; c++) for (int d = 0; d < 5; d++) {
                float xl = -392.0f + 25.0f * i + 5.0f * a + 1.0f * c, zl = -88.0f + 30.0f * j + 6.0f * b + 1.2f * d;
                F Xq(xl, c == 4 ? Xs.hi : std::nextafter(xl + 1.0f, -INFINITY));
                F Zq(d == 0 ? Zs.lo : zl, d == 4 ? Zs.hi : std::nextafter(-88.0f + 30.0f * j + 6.0f * b + 1.2f * (d + 1), -INFINITY));
                std::string q = u + "_q" + std::to_string(c) + std::to_string(d);
                v.push_back({"mount_v6g" + q, step_mount, mf, mr + MOUNT_EPS, 0, 0, Xq, Zq, F(25.0f), F(0.0f), F(0.0f, 6.0f), F(0.0f), {1, 1, 4, 1e9, 1, 1e9}});
                v.push_back({"dismount_a0_next" + q, step_dismount, mf, mf, 0, 0, Xq, Zq, YF, F(0.0f), F(0.142855f, 0.142859f), F(0.0f), {1, 1, 1, 1e9, 1e-6, 1e9}});
            }
        }
    }
    for (int V : {6, 16, 24, 32, 40, 44})
        v.push_back({"mount_v" + std::to_string(V), step_mount, mf, mr + MOUNT_EPS, 0, 0, X, Z, YF, F(0.0f), F(0.0f, (float)V), F(0.0f), {1, 1, 4, 1e9, 1, 1e9}});
    return v;
}
