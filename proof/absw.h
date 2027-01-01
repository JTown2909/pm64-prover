// absw.h -- abstract world for the verbatim decomp functions (gen/verbatim.inc).
// Types: f32 -> interval F; world geometry (vertices, triangles, AABBs) stays concrete binary32 (it is static data
// loaded from the core).  Callees that are not in verbatim.inc get abstract versions here; each is either
//   (a) a sound over-approximation of the decomp function (atan2, sin_cos_rad, sin_rad, cos_rad, clamp_angle), tested
//       against the concrete functions in test_absmath, or
//   (b) a function without effect on the quantities the lemmas are about (sound effects, fx), or
//   (c) an input of the lemma (player_input_to_move_vector, get_movement_from_input: values from the current cell).
#pragma once
#include "ia.h"
#include "gen/consts.h"
#include <cstdio>
#include <cstring>
#include <map>

typedef F f32;
typedef int s32;
typedef short s16;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed char s8;
typedef unsigned char u8;
typedef int HitID;
typedef int ApiStatus;
#define N(x) x
#define SQ(x) ((x) * (x))
#define TAU 6.28318f
#define DEG_TO_RAD(deg) (((deg) * TAU) / 360.0f)
#define fabsf fabsf_a
#define fabs fabs_a
#define sqrtf sqrtf_a
#define PARTNER_LAKILESTER 8

struct Vec3f { float x, y, z; };
struct AVec3 { F x, y, z; };
struct ColliderTriangle { Vec3f* v1; Vec3f* v2; Vec3f* v3; Vec3f e13, e21, e32, normal; s16 oneSided; };
struct ColliderBoundingBox { Vec3f min, max; };
struct Collider { s32 flags; s16 numTriangles; ColliderTriangle* triangleTable; ColliderBoundingBox* aabb; };
struct CollisionData { Vec3f* vertices; Collider* colliderList; s16 numColliders; };
struct CollisionStatus { s16 pushingAgainstWall, curFloor, lastTouchedFloor, floorBelow, curCeiling, curInspect, curWall; };
struct Camera { F curYaw; AVec3 targetPos; };
struct PlayerStatus {
    s32 flags = 0, animFlags = 0; s16 actionState = 0; AVec3 pos, pushVel; F curSpeed, heading, targetYaw, spriteFacingAngle;
    s16 colliderDiameter = 26, colliderHeight = 37; F runSpeed; s16 timeInAir = 0; s8 enableCollisionOverlapsCheck = 0;
    u8 curAlpha = 255;
};
struct PartnerStatus { s32 pressedButtons = 0; };
struct Npc {
    s32 flags = 0; AVec3 pos, moveToPos; F yaw, moveSpeed, jumpScale; s16 curWall = -1; s32 collisionChannel = 0;
    s16 collisionDiameter = 36, collisionHeight = 38; s16 curFloor = -1;
};

extern CollisionData gCollisionData;
extern F gCollisionRayStartX, gCollisionRayStartY, gCollisionRayStartZ, gCollisionRayDirX, gCollisionRayDirY,
    gCollisionRayDirZ, gCollisionRayLength, gCollisionPointX, gCollisionPointY, gCollisionPointZ, gCollisionNormalX,
    gCollisionNormalY, gCollisionNormalZ;
extern PlayerStatus gPlayerStatus; extern PlayerStatus* gPlayerStatusPtr;
extern CollisionStatus gCollisionStatus; extern PartnerStatus gPartnerStatus;
extern Camera gCameras[4]; extern s32 gCurrentCameraID;
extern s32 NpcHitQueryColliderID;
extern s32 MoveSoundsTime, MovePitchAdjustment, UpdatePushingWall; extern F CurrentGroundPitch;

// ---- abstract math (sound over-approximations of 43F0.c / os/sins.c; tested by test_absmath)
F atan2(F startX, F startZ, F endX, F endZ);
void sin_cos_rad(F theta, F* outSin, F* outCos);
F sin_rad(F theta);
F cos_rad(F theta);
F clamp_angle(F theta);
// ---- world queries not in verbatim.inc
s32 test_ray_entities(F, F, F, F, F, F, F*, F*, F*, F*, F*, F*, F*);   // no entity near the regions (checked at load)
s32 get_collider_flags(s32 colliderID);
inline s8 get_current_partner_id(void) { return PARTNER_LAKILESTER; }
struct Entity { s32 alpha, collisionTimer, flags; };
Entity* get_entity_by_index(s32);
#define ENTITY_FLAG_CONTINUOUS_COLLISION 0
// ---- lemma inputs
void player_input_to_move_vector(F* outAngle, F* outMagnitude);
void get_movement_from_input(F* outAngle, F* outSpeed);
void PMC_HOOK_LATERAL(F& yaw, F& speed);
// ---- no effect on the lemma quantities
inline void sfx_play_sound_with_params(s32, s32, s32, s32) {}
inline s32 update_lerp(s32, F, F, s32, s32) { return 0; }
inline void npc_surface_spawn_fx(Npc*, s32) {}

// ---- summarized (joined) calls: every outcome of the callee over all of its internal paths, joined by the
// integer results; the caller's oracle then picks one outcome.  Sound: each concrete run of the callee follows one
// internal path, whose outputs are inside the joined outcome with the same integer results.
struct Outcome { std::vector<long> key; std::vector<F> val; };
struct OracleScope { Oracle* save; Oracle inner; OracleScope() { save = gOracle; gOracle = &inner; } ~OracleScope() { gOracle = save; } };
// Cache of summaries within one cell (cleared by run_paths): the same call with the same abstract inputs recurs on
// many outer paths.  The key holds every input the callee reads (arguments, flags, globals it reads).
typedef std::vector<uint32_t> SKey;
extern std::map<SKey, std::vector<Outcome>> gSumCache;
inline void key_f(SKey& k, const F& f) { uint32_t a, b; memcpy(&a, &f.lo, 4); memcpy(&b, &f.hi, 4); k.push_back(a); k.push_back(b); }
extern bool gNoCache;   // point evaluations (exhaustive leaves): no reuse across outer paths, skip the cache
template <class Body>
Outcome summarize(const SKey& key, Body body) {
    if (gNoCache) {
        std::vector<Outcome> outs;
        {
            OracleScope sc;
            do {
                sc.inner.begin(); Outcome o = body(); gPathsRun++; bool merged = false;
                for (auto& q : outs) if (q.key == o.key) { for (size_t i = 0; i < o.val.size(); i++) q.val[i] = hull(q.val[i], o.val[i]); merged = true; break; }
                if (!merged) outs.push_back(o);
            } while (sc.inner.next());
        }
        int k = gOracle->choose((int)outs.size());
        return outs[k];
    }
    auto it = gSumCache.find(key);
    if (it == gSumCache.end()) {
        std::vector<Outcome> outs;
        {
            OracleScope sc;
            do {
                sc.inner.begin();
                Outcome o = body();
                gPathsRun++;
                bool merged = false;
                for (auto& q : outs) if (q.key == o.key) {
                    for (size_t i = 0; i < o.val.size(); i++) q.val[i] = hull(q.val[i], o.val[i]);
                    merged = true; break;
                }
                if (!merged) outs.push_back(o);
            } while (sc.inner.next());
        }
        it = gSumCache.emplace(key, std::move(outs)).first;
    }
    int k = gOracle->choose((int)it->second.size());
    return it->second[k];
}
