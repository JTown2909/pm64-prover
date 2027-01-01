// engine.cpp -- abstract build of the verbatim decomp collision / movement functions (gen/verbatim.inc) over ia.h
// intervals, the abstract math, summarized wrappers, the world loader and the lemma step functions.
#include "engine.h"
#include <cstdlib>
#include <string>
#include <fstream>
#include <sstream>

Oracle* gOracle = nullptr;
bool gSignSplit = true;
long gPathsRun = 0;

CollisionData gCollisionData;
F gCollisionRayStartX, gCollisionRayStartY, gCollisionRayStartZ, gCollisionRayDirX, gCollisionRayDirY, gCollisionRayDirZ,
    gCollisionRayLength, gCollisionPointX, gCollisionPointY, gCollisionPointZ, gCollisionNormalX, gCollisionNormalY,
    gCollisionNormalZ;
PlayerStatus gPlayerStatus; PlayerStatus* gPlayerStatusPtr = &gPlayerStatus;
CollisionStatus gCollisionStatus; PartnerStatus gPartnerStatus;
Camera gCameras[4]; s32 gCurrentCameraID = 0;
s32 NpcHitQueryColliderID = -1;
s32 MoveSoundsTime, MovePitchAdjustment, UpdatePushingWall; F CurrentGroundPitch;
static std::vector<Vec3f> sVerts; static std::vector<Collider> sColl; static std::vector<ColliderTriangle> sTri;
static std::vector<ColliderBoundingBox> sBox;
Cell gCell;
std::map<SKey, std::vector<Outcome>> gSumCache;
bool gNoCache = false;

// ---------------------------------------------------------------------------------------------------- abstract math
extern "C" short sins(unsigned short); extern "C" short coss(unsigned short);   // os/sins.c, os/coss.c (decomp, linked)
static short sS[4096], sC[4096]; static bool sTrigInit = false;
static void trig_init() { for (int g = 0; g < 4096; g++) { sS[g] = sins((unsigned short)(g << 4)); sC[g] = coss((unsigned short)(g << 4)); } sTrigInit = true; }
// binang range of _wrap_trig_lookup_value(theta * (f32)(0x8000 / M_PI)): trunc is monotone, (u16) wraps mod 65536,
// sins/coss only use bits 4..15: group g = k >> 4 (floor), table index g & 0xFFF.
static void trig_range(F theta, long* g0, long* g1) {
    F t = theta * (float)(0x8000 / M_PI);
    if (!(t.lo > -1048576.0f && t.hi < 1048576.0f)) throw Imprecise("trig: argument outside the unwrapped range");
    long a = (long)(int)t.lo, b = (long)(int)t.hi;   // (s32) trunc
    *g0 = a >> 4; *g1 = b >> 4;
}
static F trig_eval(const short* T, long g0, long g1) {
    if (!sTrigInit) trig_init();
    int mn = 32767, mx = -32768;
    if (g1 - g0 >= 4095) { for (int g = 0; g < 4096; g++) { mn = std::min(mn, (int)T[g]); mx = std::max(mx, (int)T[g]); } }
    else for (long g = g0; g <= g1; g++) { int v = T[g & 0xFFF]; mn = std::min(mn, v); mx = std::max(mx, v); }
    volatile double l = mn * 3.051851e-05, h = mx * 3.051851e-05;   // s16 * SHT_MINV (double), then (f32)
    return F((float)l, (float)h);
}
void sin_cos_rad(F theta, F* outSin, F* outCos) { long a, b; trig_range(theta, &a, &b); *outSin = trig_eval(sS, a, b); *outCos = trig_eval(sC, a, b); }
F sin_rad(F theta) { long a, b; trig_range(theta, &a, &b); return trig_eval(sS, a, b); }
F cos_rad(F theta) { long a, b; trig_range(theta, &a, &b); return trig_eval(sC, a, b); }

static const float sAtanFactors[] = {
    1.0f, 1.273187f, 1.27303f, 1.272768f, 1.272402f, 1.271932f, 1.271358f, 1.270681f, 1.269902f, 1.269021f, 1.268038f,
    1.266956f, 1.265774f, 1.264494f, 1.263116f, 1.261643f, 1.260075f, 1.258413f, 1.256659f, 1.254815f, 1.252881f,
    1.250859f, 1.248752f, 1.24656f, 1.244285f, 1.241929f, 1.239494f, 1.236981f, 1.234393f, 1.231731f, 1.228997f,
    1.226192f, 1.22332f, 1.220382f, 1.217379f, 1.214315f, 1.211189f, 1.208006f, 1.204766f, 1.201471f, 1.198124f,
    1.194727f, 1.191281f, 1.187787f, 1.18425f, 1.180669f, 1.177047f, 1.173386f, 1.169687f, 1.165952f, 1.162184f,
    1.158384f, 1.154553f, 1.150693f, 1.146806f, 1.142893f, 1.138957f, 1.134998f, 1.131018f, 1.127019f, 1.123002f,
    1.118969f, 1.11492f, 1.110858f, 1.106783f, 1.102697f, 1.098601f, 1.094496f, 1.090384f, 1.086266f, 1.082142f,
    1.078014f, 1.073883f, 1.06975f, 1.065616f, 1.061482f, 1.057348f, 1.053216f, 1.049087f, 1.04496f, 1.040838f,
    1.036721f, 1.03261f, 1.028504f, 1.024406f, 1.020316f, 1.016234f, 1.01216f, 1.008097f, 1.004043f, 1.0f };
// sAtanFactors[round(2.0f * ret)] for ret >= 0: round(x) = (s32)(0.5 + x) (double add, trunc), monotone
static F atan_factor(F x2) {
    if (x2.lo < 0.0f) throw Imprecise("atan: negative ratio");
    volatile double l = 0.5 + (double)x2.lo, h = 0.5 + (double)x2.hi;
    int a = (int)l, b = (int)h;
    if (a < 0 || b > 90) throw Imprecise("atan: index");
    float mn = 10, mx = 0; for (int i = a; i <= b; i++) { mn = std::min(mn, sAtanFactors[i]); mx = std::max(mx, sAtanFactors[i]); }
    return F(mn, mx);
}
// 43F0.c atan2, same operation order; branches through the oracle
F atan2(F startX, F startZ, F endX, F endZ) {
    F dx = endX - startX;
    F dz = endZ - startZ;
    F absXDiff = fabsf_a(dx);
    F absZDiff = fabsf_a(dz);
    F ret;
    if (absZDiff < absXDiff) {
        ret = (absZDiff / absXDiff) * 45.0f;
        ret *= atan_factor(2.0f * ret);
        if (dx >= 0.0f) {
            if (dz >= 0.0f) return ret + 90.0f; else return 90.0f - ret;
        }
        if (dz >= 0.0f) return 270.0f - ret; else return ret + 270.0f;
    } else {
        if (absZDiff == 0.0f) return F(0.0f);
        ret = (absXDiff / absZDiff) * 45.0f;
        ret *= atan_factor(2.0f * ret);
        if (dz >= 0.0f) {
            if (dx >= 0.0f) return 180.0f - ret; else return ret + 180.0f;
        } else if (!(dx >= 0.0f)) {
            return 360.0f - ret;
        }
    }
    return ret;
}
// 43F0.c clamp_angle for |theta| <= 3600; every comparison that the oracle decides also narrows theta to the values
// that take that branch (exact for binary32: x < 0 <=> x <= -min_subnormal; x >= 360 <=> x >= 360).
static bool refine_lt(F& t, float c) {   // branch on (t < c)
    Tri r = t < c;
    if (r.v == T_TRUE) return true; if (r.v == T_FALSE) return false;
    if (gOracle->choose(2)) { t = F(t.lo, std::min(t.hi, std::nextafter(c, -INFINITY))); return true; }
    t = F(std::max(t.lo, c), t.hi); return false;
}
F clamp_angle(F theta) {
    if ((fabsf_a(theta) > 3600.0f)) throw Imprecise("clamp_angle: |theta| > 3600 branch");
    for (int it = 0; it < 24; it++) {
        if (refine_lt(theta, 0.0f)) theta += 360.0f;
        if (!refine_lt(theta, 360.0f)) theta -= 360.0f;
        bool ge0 = !refine_lt(theta, 0.0f);
        if (ge0 && refine_lt(theta, 360.0f)) return theta;
    }
    throw Imprecise("clamp_angle: iterations");
}

// ---------------------------------------------------------------------------------------------------- world
s32 test_ray_entities(F, F, F, F, F, F, F*, F*, F*, F*, F*, F*, F*) { return NO_COLLIDER; }
Entity* get_entity_by_index(s32) { throw Imprecise("entity"); }
s32 get_collider_flags(s32 id) { if (id & COLLISION_WITH_ENTITY_BIT) return 0; return gCollisionData.colliderList[id].flags; }
void player_input_to_move_vector(F* a, F* m) { *a = F(0.0f); *m = F(0.0f); }   // prefix dummy (the hook sets the cell)
void PMC_HOOK_LATERAL(F& yaw, F& speed) { yaw = gCell.yaw; speed = gCell.speed; }
void get_movement_from_input(F* a, F* s) { *a = gCell.yaw; *s = gCell.speed; }

static float hexf(const std::string& s) { return strtof(s.c_str(), nullptr); }
WorldInfo gWorld;
void load_world(const char* path) {
    std::ifstream in(path); std::string tag; int nc = 0;
    in >> tag >> nc;
    std::vector<std::vector<std::array<int,3>>> tv(nc); std::vector<std::vector<ColliderTriangle>> tt(nc);
    sColl.resize(nc); sBox.resize(nc);
    int cur = -1;
    while (in >> tag) {
        if (tag == "C") {
            int i, fl, nt; std::string a[6]; in >> i >> fl >> nt >> a[0] >> a[1] >> a[2] >> a[3] >> a[4] >> a[5];
            sColl[i].flags = fl; sColl[i].numTriangles = nt;
            sBox[i].min = {hexf(a[0]), hexf(a[1]), hexf(a[2])}; sBox[i].max = {hexf(a[3]), hexf(a[4]), hexf(a[5])};
            cur = i;
        } else if (tag == "T") {
            int a, b, c; std::string v[12]; int os; in >> a >> b >> c; for (auto& s : v) in >> s; in >> os;
            ColliderTriangle t; t.e13 = {hexf(v[0]), hexf(v[1]), hexf(v[2])}; t.e21 = {hexf(v[3]), hexf(v[4]), hexf(v[5])};
            t.e32 = {hexf(v[6]), hexf(v[7]), hexf(v[8])}; t.normal = {hexf(v[9]), hexf(v[10]), hexf(v[11])}; t.oneSided = os;
            tt[cur].push_back(t); tv[cur].push_back({a, b, c});
        } else if (tag == "vertices") {
            int nv; in >> nv; sVerts.resize(nv);
            for (int i = 0; i < nv; i++) { std::string t, x, y, z; in >> t >> x >> y >> z; sVerts[i] = {hexf(x), hexf(y), hexf(z)}; }
        } else if (tag == "player") {
            std::string w, r, j, p, x, y, z; in >> gWorld.pDiam >> gWorld.pHeight >> w >> r >> j >> p >> x >> y >> z;
            gWorld.runSpeed = hexf(r);
        } else if (tag == "partner") {
            std::string x, y, z; in >> gWorld.nDiam >> gWorld.nHeight >> gWorld.nChannel >> x >> y >> z;
        } else { std::string rest; std::getline(in, rest); }
    }
    sTri.clear(); for (int i = 0; i < nc; i++) for (auto& t : tt[i]) sTri.push_back(t);
    size_t k = 0;
    for (int i = 0; i < nc; i++) {
        sColl[i].triangleTable = sTri.data() + k; sColl[i].aabb = &sBox[i];
        for (size_t j = 0; j < tt[i].size(); j++, k++) {
            sTri[k].v1 = &sVerts[tv[i][j][0]]; sTri[k].v2 = &sVerts[tv[i][j][1]]; sTri[k].v3 = &sVerts[tv[i][j][2]];
        }
    }
    gCollisionData.vertices = sVerts.data(); gCollisionData.colliderList = sColl.data(); gCollisionData.numColliders = nc;
}

// ---------------------------------------------------------------------------------------------------- prototypes
s32 test_ray_triangle_general(ColliderTriangle* triangle, Vec3f* vertices);
s32 test_ray_triangle_down(ColliderTriangle* triangle, Vec3f* vertices);
s32 test_ray_triangle_horizontal(ColliderTriangle* triangle, Vec3f* vertices);
s32 test_ray_colliders(s32, F, F, F, F, F, F, F*, F*, F*, F*, F*, F*, F*);
s32 test_ray_colliders__v(s32, F, F, F, F, F, F, F*, F*, F*, F*, F*, F*, F*);
HitID player_raycast_general(s32, F, F, F, F, F, F, F*, F*, F*, F*, F*, F*, F*);
HitID player_test_lateral_overlap(s32 mode, PlayerStatus* ps, F* x, F* y, F* z, F length, F yaw);
HitID player_test_lateral_overlap__v(s32 mode, PlayerStatus* ps, F* x, F* y, F* z, F length, F yaw);
void player_get_slip_vector(F* outX, F* outY, F x, F y, F nX, F nY);
HitID player_test_move_with_slipping(PlayerStatus* ps, F* x, F* y, F* z, F length, F yaw);
HitID player_test_move_with_slipping__v(PlayerStatus* ps, F* x, F* y, F* z, F length, F yaw);
HitID collision_check_player_intersecting_world(s32 mode, s32 arg1, F yaw);
HitID npc_raycast_general(s32, F, F, F, F, F, F, F*, F*, F*, F*, F*, F*, F*);
void npc_get_slip_vector(F* outX, F* outZ, F aX, F aZ, F bX, F bZ);
HitID npc_test_move_with_slipping(s32 ignoreFlags, F* x, F* y, F* z, F length, F yaw, F radius);
HitID npc_test_move_with_slipping__v(s32 ignoreFlags, F* x, F* y, F* z, F length, F yaw, F radius);
bool npc_test_move_taller_with_slipping(s32, F*, F*, F*, F, F, F, F);
bool npc_test_move_simple_with_slipping(s32, F*, F*, F*, F, F, F, F);
s32 npc_test_move_complex_with_slipping(s32, F*, F*, F*, F, F, F, F);
void npc_move_heading(Npc* npc, F speed, F yaw);
void apply_riding_static_collisions(Npc* lakilester);
void add_vec2D_polar(F* x, F* y, F r, F theta);

#include "gen/verbatim.inc"

// ---------------------------------------------------------------------------------------------------- wrappers
// test_ray_colliders: the loop of collision.c:753 with the per-triangle tests (verbatim test_ray_triangle_*) run
// over all their internal paths, and the loop state joined per colliderID after every triangle ("state set").  The
// loop skeleton below mirrors collision.c line by line (same tests, same order, same globals); an AABB test that the
// intervals cannot decide takes both branches (union of the two resulting state sets).  test_ray_colliders__v (the
// verbatim text) is kept for the differential test (test_diff compares the two on singleton inputs).
static long gLastTri = -1;
struct RSt { long id, tri; F len, px, py, pz, nx, ny, nz; };   // tri: index of the last hit triangle (keeps normals apart)
static void rs_join(std::vector<RSt>& v, const RSt& s) {
    for (auto& q : v) if (q.id == s.id && q.tri == s.tri) {
        q.len = hull(q.len, s.len); q.px = hull(q.px, s.px); q.py = hull(q.py, s.py); q.pz = hull(q.pz, s.pz);
        q.nx = hull(q.nx, s.nx); q.ny = hull(q.ny, s.ny); q.nz = hull(q.nz, s.nz); return;
    }
    v.push_back(s);
}
static s32 test_ray_colliders_set(s32 ignoreFlags, F startX, F startY, F startZ, F dirX, F dirY, F dirZ, F* hitX, F* hitY,
                                  F* hitZ, F* hitDepth, F* hitNx, F* hitNy, F* hitNz) {
    F min_x, min_y, min_z, max_x, max_y, max_z;
    if (dirX == 0 && dirY == 0 && dirZ == 0) return 0;
    gCollisionRayDirX = dirX; gCollisionRayDirY = dirY; gCollisionRayDirZ = dirZ;
    gCollisionRayStartX = startX; gCollisionRayStartY = startY; gCollisionRayStartZ = startZ;
    gCollisionRayLength = *hitDepth;
    if (dirX < 0) { min_x = startX + dirX * gCollisionRayLength; max_x = startX; } else { min_x = startX; max_x = startX + dirX * gCollisionRayLength; }
    if (dirY < 0) { min_y = startY + dirY * gCollisionRayLength; max_y = startY; } else { min_y = startY; max_y = startY + dirY * gCollisionRayLength; }
    if (dirZ < 0) { min_z = startZ + dirZ * gCollisionRayLength; max_z = startZ; } else { min_z = startZ; max_z = startZ + dirZ * gCollisionRayLength; }
    std::vector<RSt> S{{(long)NO_COLLIDER, -1L, gCollisionRayLength, gCollisionPointX, gCollisionPointY, gCollisionPointZ,
                        gCollisionNormalX, gCollisionNormalY, gCollisionNormalZ}};
    CollisionData* collisionData = &gCollisionData;
    for (int i = 0; i < collisionData->numColliders; i++) {
        Collider* collider = &collisionData->colliderList[i];
        if ((collider->flags & ignoreFlags) || collider->numTriangles == 0) continue;
        Tri cull[6] = { max_x < collider->aabb->min.x, min_x > collider->aabb->max.x, max_z < collider->aabb->min.z,
                        min_z > collider->aabb->max.z, max_y < collider->aabb->min.y, min_y > collider->aabb->max.y };
        bool mustSkip = false, maySkip = false;
        for (auto& c : cull) { if (c.v == T_TRUE) mustSkip = true; if (c.v == T_UNK) maySkip = true; }
        if (mustSkip) continue;
        std::vector<RSt> skipped; if (maySkip) skipped = S;
        int kind;   // same dispatch as collision.c (decided on the ray direction, oracle if not)
        if (gCollisionRayDirX == 0 && gCollisionRayDirZ == 0 && gCollisionRayDirY == -1.0) kind = 0;
        else if (gCollisionRayDirY == 0) kind = 1; else kind = 2;
        ColliderTriangle* triangle = collider->triangleTable;
        for (int j = 0; j < collider->numTriangles; j++, triangle++) {
            std::vector<RSt> N2;
            for (auto& s : S) {
                OracleScope sc;
                do {
                    sc.inner.begin();
                    gCollisionRayLength = s.len; gCollisionPointX = s.px; gCollisionPointY = s.py; gCollisionPointZ = s.pz;
                    gCollisionNormalX = s.nx; gCollisionNormalY = s.ny; gCollisionNormalZ = s.nz;
                    s32 hit = kind == 0 ? test_ray_triangle_down(triangle, collisionData->vertices)
                            : kind == 1 ? test_ray_triangle_horizontal(triangle, collisionData->vertices)
                                        : test_ray_triangle_general(triangle, collisionData->vertices);
                    gPathsRun++;
                    if (hit && getenv("PMDBG")) fprintf(stderr, "hit col %d tri %ld len [%g %g] start x[%g %g] dir x[%g %g] z[%g %g]\n", i, (long)(triangle - collisionData->colliderList[0].triangleTable), gCollisionRayLength.lo, gCollisionRayLength.hi, gCollisionRayStartX.lo, gCollisionRayStartX.hi, gCollisionRayDirX.lo, gCollisionRayDirX.hi, gCollisionRayDirZ.lo, gCollisionRayDirZ.hi);
                    RSt t{hit ? (long)i : s.id, hit ? (long)(triangle - collisionData->colliderList[0].triangleTable) : s.tri, gCollisionRayLength, gCollisionPointX, gCollisionPointY, gCollisionPointZ,
                          gCollisionNormalX, gCollisionNormalY, gCollisionNormalZ};
                    rs_join(N2, t);
                } while (sc.inner.next());
            }
            S = N2;
        }
        for (auto& s : skipped) rs_join(S, s);
    }
    int k = gOracle->choose((int)S.size());
    RSt& r = S[k];
    gCollisionRayLength = r.len; gCollisionPointX = r.px; gCollisionPointY = r.py; gCollisionPointZ = r.pz;
    gCollisionNormalX = r.nx; gCollisionNormalY = r.ny; gCollisionNormalZ = r.nz;
    if (r.id > NO_COLLIDER) {
        *hitX = r.px; *hitY = r.py; *hitZ = r.pz; *hitDepth = r.len; *hitNx = r.nx; *hitNy = r.ny; *hitNz = r.nz;
    }
    gLastTri = r.tri;
    return (s32)r.id;
}
bool gUseVerbatimRayColliders = false;
bool gRayEnum = true; long gRayEnumMax = 1024;
static long fkey(float v) { int32_t i; memcpy(&i, &v, 4); return i < 0 ? -(long)(i & 0x7FFFFFFF) : (long)i; }
static long fcount_f(const F& f) { if (f.lo < 0.0f && f.hi >= 0.0f) return 0; return fkey(f.hi) - fkey(f.lo) + 1; }   // 0: crosses zero (not enumerated)
static float fnth(const F& f, long k) { long b = fkey(f.lo) + k; int32_t i = b < 0 ? (int32_t)((-b) | 0x80000000L) : (int32_t)b; float v; memcpy(&v, &i, 4); return v; }
s32 test_ray_colliders(s32 ig, F sx, F sy, F sz, F dx, F dy, F dz, F* hX, F* hY, F* hZ, F* hD, F* nX, F* nY, F* nZ) {
    F in[7] = {*hX, *hY, *hZ, *hD, *nX, *nY, *nZ};
    SKey key{1u, (uint32_t)ig}; for (F* f : {&sx, &sy, &sz, &dx, &dy, &dz}) key_f(key, *f); for (auto& f : in) key_f(key, f);
    Outcome o = summarize(key, [&] {
        F v[7]; for (int i = 0; i < 7; i++) v[i] = in[i];
        // Axis-aligned horizontal ray (dirY == 0 and dirZ or dirX == +-0): the per-triangle edge tests depend only on the
        // two coordinates across the ray (collision.c test_ray_triangle_horizontal: the along-ray coordinate only enters
        // multiplied by the zero direction component).  When those two take few binary32 values, the oracle enumerates
        // them one by one (the along-ray coordinate stays an interval): exact edge decisions, so a ray on a shared
        // triangle edge cannot produce a spurious "both triangles missed" outcome.  Sound: a partition of the input box.
        F ex = sx, ey = sy, ez = sz;
        if (gRayEnum && dy.lo == 0.0f && dy.hi == 0.0f && ((dz.lo == 0.0f && dz.hi == 0.0f) || (dx.lo == 0.0f && dx.hi == 0.0f))) {
            bool alongX = dz.lo == 0.0f && dz.hi == 0.0f;
            F& c1 = ey; F& c2 = alongX ? ez : ex;
            long n1 = fcount_f(c1), n2 = fcount_f(c2);
            if (n1 > 0 && n2 > 0 && n1 * n2 > 1 && n1 * n2 <= gRayEnumMax) {
                long k = gOracle->choose((int)(n1 * n2));
                c1 = F(fnth(c1, k % n1)); c2 = F(fnth(c2, k / n1));
            }
        }
        s32 r = gUseVerbatimRayColliders ? test_ray_colliders__v(ig, ex, ey, ez, dx, dy, dz, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6])
                                         : test_ray_colliders_set(ig, ex, ey, ez, dx, dy, dz, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]);
        return Outcome{{(long)r, gUseVerbatimRayColliders ? 0L : gLastTri}, std::vector<F>(v, v + 7)};
    });
    *hX = o.val[0]; *hY = o.val[1]; *hZ = o.val[2]; *hD = o.val[3]; *nX = o.val[4]; *nY = o.val[5]; *nZ = o.val[6];
    return (s32)o.key[0];
}
HitID player_test_lateral_overlap(s32 mode, PlayerStatus* ps, F* x, F* y, F* z, F length, F yaw) {
    F x0 = *x, y0 = *y, z0 = *z;
    SKey key{2u, (uint32_t)mode, (uint32_t)ps->flags, (uint32_t)ps->colliderDiameter, (uint32_t)ps->colliderHeight};
    for (F* f : {&x0, &y0, &z0, &length, &yaw}) key_f(key, *f);
    Outcome o = summarize(key, [&] {
        F a = x0, b = y0, c = z0; s32 r = player_test_lateral_overlap__v(mode, ps, &a, &b, &c, length, yaw);
        return Outcome{{(long)r}, {a, b, c}};
    });
    if (getenv("PMDBG2")) fprintf(stderr, "tlo yaw [%g %g] in z[%a %a] -> ret %ld z[%a %a] x[%a %a]\n", yaw.lo, yaw.hi, z0.lo, z0.hi, o.key[0], o.val[2].lo, o.val[2].hi, o.val[0].lo, o.val[0].hi);
    *x = o.val[0]; *y = o.val[1]; *z = o.val[2]; return (s32)o.key[0];
}
HitID player_test_move_with_slipping(PlayerStatus* ps, F* x, F* y, F* z, F length, F yaw) {
    F x0 = *x, y0 = *y, z0 = *z;
    SKey key{3u, (uint32_t)ps->flags, (uint32_t)ps->colliderDiameter, (uint32_t)ps->colliderHeight};
    for (F* f : {&x0, &y0, &z0, &length, &yaw}) key_f(key, *f);
    Outcome o = summarize(key, [&] {
        F a = x0, b = y0, c = z0; s32 r = player_test_move_with_slipping__v(ps, &a, &b, &c, length, yaw);
        return Outcome{{(long)r}, {a, b, c}};
    });
    *x = o.val[0]; *y = o.val[1]; *z = o.val[2]; return (s32)o.key[0];
}
HitID npc_test_move_with_slipping(s32 ig, F* x, F* y, F* z, F length, F yaw, F radius) {
    F x0 = *x, y0 = *y, z0 = *z; s32 q0 = NpcHitQueryColliderID;
    SKey key{4u, (uint32_t)ig, (uint32_t)q0}; for (F* f : {&x0, &y0, &z0, &length, &yaw, &radius}) key_f(key, *f);
    Outcome o = summarize(key, [&] {
        NpcHitQueryColliderID = q0;
        F a = x0, b = y0, c = z0; s32 r = npc_test_move_with_slipping__v(ig, &a, &b, &c, length, yaw, radius);
        return Outcome{{(long)r, (long)NpcHitQueryColliderID}, {a, b, c}};
    });
    NpcHitQueryColliderID = (s32)o.key[1];
    *x = o.val[0]; *y = o.val[1]; *z = o.val[2]; return (s32)o.key[0];
}

// ---------------------------------------------------------------------------------------------------- lemma steps
// Each runs one abstract path (under gOracle) from gCell and returns the abstract final position.
void step_foot(F* ox, F* oz) {
    PlayerStatus& p = gPlayerStatus; p = PlayerStatus();
    p.colliderDiameter = gWorld.pDiam; p.colliderHeight = gWorld.pHeight; p.runSpeed = F(gWorld.runSpeed);
    p.flags = gCell.airborne ? PS_FLAG_JUMPING : 0;
    p.actionState = gCell.airborne ? ACTION_STATE_JUMP : ACTION_STATE_RUN;
    p.enableCollisionOverlapsCheck = gCell.overlapsOff;
    p.pos = {gCell.x, gCell.y, gCell.z}; p.pushVel = {F(0.0f), F(0.0f), F(0.0f)};
    p.curSpeed = F(0.0f); p.targetYaw = F(0.0f); p.spriteFacingAngle = F(0.0f);
    gCameras[0].curYaw = F(0.0f); gCurrentCameraID = 0;
    collision_main_lateral();
    *ox = p.pos.x; *oz = p.pos.z;
}
// dismount jump frame (lakilester.c RIDE_STATE_DISMOUNT_3 lateral part): add_vec2D_polar(pos, moveSpeed, yaw) with no
// wall test, then func_800E4AD8 = collision_check_player_intersecting_world(0, 0, ...).
void add_vec2D_polar(F* x, F* y, F r, F theta);
void step_dismount(F* ox, F* oz) {
    PlayerStatus& p = gPlayerStatus; p = PlayerStatus();
    p.colliderDiameter = gWorld.pDiam; p.colliderHeight = gWorld.pHeight; p.runSpeed = F(gWorld.runSpeed);
    p.flags = PS_FLAG_JUMPING * 0;   // the dismount does not set JUMPING/FALLING; both are covered by cell.airborne
    if (gCell.airborne) p.flags = PS_FLAG_JUMPING;
    p.pos = {gCell.x, gCell.y, gCell.z};
    add_vec2D_polar(&p.pos.x, &p.pos.z, gCell.speed, gCell.yaw);
    func_800E4AD8(PLAYER_COLLISION_0);
    *ox = p.pos.x; *oz = p.pos.z;
}
void add_vec2D_polar(F* x, F* y, F r, F theta) {   // 43F0.c, verbatim body
    f32 sinTheta;
    f32 cosTheta;

    sin_cos_rad(DEG_TO_RAD(theta), &sinTheta, &cosTheta);
    *x += r * sinTheta;
    *y -= r * cosTheta;
}
static Npc sLaki;
void step_ride(F* ox, F* oz) {
    Npc& n = sLaki; n = Npc();
    n.collisionDiameter = gWorld.nDiam; n.collisionHeight = gWorld.nHeight; n.collisionChannel = gWorld.nChannel;
    n.pos = {gCell.x, gCell.y, gCell.z}; n.moveToPos = {gCell.x, gCell.y, gCell.z}; n.yaw = gCell.yaw2;
    n.curFloor = gWorld.floorId;
    CurrentGroundPitch = F(0.0f); UpdatePushingWall = 1;
    gPlayerStatus = PlayerStatus(); gPlayerStatus.pos = {gCell.x, gCell.y, gCell.z};
    update_riding_physics(&n);
    *ox = n.pos.x; *oz = n.pos.z;
}

// mount (lakilester.c:742-757, RIDE_STATE_MOUNT_1): the four cardinal simple tests from Mario's position.  The cell's
// speed is Laki's moveSpeed; y = Mario pos.y.  Returns moveToPos (x, z).
void step_mount(F* ox, F* oz) {
    Npc& lakilester = sLaki; lakilester = Npc();
    lakilester.collisionDiameter = gWorld.nDiam; lakilester.collisionHeight = gWorld.nHeight; lakilester.moveSpeed = gCell.speed;
    lakilester.moveToPos = {gCell.x, gCell.y, gCell.z};
    F x, y, z, yaw = F(0.0f);
    for (int i = 0; i < 4; i++) {   // verbatim loop body (lakilester.c:746-756)
        x = lakilester.moveToPos.x;
        y = lakilester.moveToPos.y;
        z = lakilester.moveToPos.z;
        npc_test_move_simple_with_slipping(COLLIDER_FLAG_IGNORE_PLAYER, &x, &y, &z, lakilester.moveSpeed,
                                            yaw, lakilester.collisionHeight, lakilester.collisionDiameter);
        lakilester.moveToPos.x = x;
        lakilester.moveToPos.y = y;
        lakilester.moveToPos.z = z;
        yaw += 90.0f;
    }
    *ox = lakilester.moveToPos.x; *oz = lakilester.moveToPos.z;
}
