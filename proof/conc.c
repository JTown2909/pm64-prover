// Concrete side of the differential soundness test: the real decomp functions from pmcore.so (uses the loaded world).
#include "common.h"
#include "npc.h"
#include <dlfcn.h>
// pmcore's atan2 (43F0.c); a plain call from this .so could bind to libm's atan2 (symbol interposition)
static f32 pm_atan2(f32 a, f32 b, f32 c, f32 d) {
    static f32 (*fn)(f32, f32, f32, f32);
    if (!fn) { void* h = dlopen("@PM64_PROVER@/proof/../build/pmcore.so", RTLD_NOW | RTLD_NOLOAD); fn = dlsym(h, "atan2"); }
    return fn(a, b, c, d);
}
extern PlayerStatus gPlayerStatus; extern CollisionStatus gCollisionStatus;
void collision_main_lateral(void);
HitID collision_check_player_intersecting_world(s32 mode, s32 arg1, f32 yaw);
void world_lakilester_update_riding_physics(Npc* npc);
// on-foot lateral: prefix with stick 0, curSpeed S, targetYaw Y: returns the (yaw, speed) the prefix computes
void conc_foot(float x, float y, float z, float S, float Y, int airborne, int ovOff, float* yaw, float* speed, float* ox, float* oz) {
    PlayerStatus* p = &gPlayerStatus;
    p->flags = airborne ? PS_FLAG_JUMPING : 0; p->animFlags = 0;
    p->actionState = airborne ? ACTION_STATE_JUMP : ACTION_STATE_RUN;
    p->enableCollisionOverlapsCheck = ovOff; p->pos.x = x; p->pos.y = y; p->pos.z = z;
    p->pushVel.x = p->pushVel.y = p->pushVel.z = 0; p->curSpeed = S; p->targetYaw = Y; p->spriteFacingAngle = 0;
    p->stickAxis[0] = 0; p->stickAxis[1] = 0; p->timeInAir = 0;
    { f32 s, c; sin_cos_rad(DEG_TO_RAD(Y), &s, &c); f32 px = 0.0f + S * s, pz = 0.0f - S * c;
      *yaw = pm_atan2(0.0f, 0.0f, px, pz); *speed = sqrtf(SQ(px) + SQ(pz));
      if (airborne && *speed > p->runSpeed) *speed = p->runSpeed; }
    collision_main_lateral();
    *ox = p->pos.x; *oz = p->pos.z;
}
void conc_dismount(float x, float y, float z, float step, float yaw, int airborne, float* ox, float* oz) {
    PlayerStatus* p = &gPlayerStatus;
    p->flags = airborne ? PS_FLAG_JUMPING : 0; p->pos.x = x; p->pos.y = y; p->pos.z = z;
    add_vec2D_polar(&p->pos.x, &p->pos.z, step, yaw);
    collision_check_player_intersecting_world(0, 0, p->spriteFacingAngle - 90.0f);
    *ox = p->pos.x; *oz = p->pos.z;
}

void conc_ride(float x, float y, float z, int stickX, int stickY, float prevYaw, float* ang, float* spd, float* ox, float* oz) {
    Npc* n = get_npc_unsafe(NPC_PARTNER);
    gPartnerStatus.stickX = stickX; gPartnerStatus.stickY = stickY; gPartnerStatus.pressedButtons = 0;
    n->pos.x = x; n->pos.z = z; n->moveToPos.y = y; n->yaw = prevYaw; n->curFloor = -1;
    gPlayerStatus.pos.x = x; gPlayerStatus.pos.z = z - 2.0f; gPlayerStatus.pos.y = y + 12;
    { f32 a = clamp_angle(pm_atan2(0.0f, 0.0f, stickX, -stickY) + 0.0f); f32 s = 0.0f;
      if (dist2D(0.0f, 0.0f, stickX, -stickY) >= 1.0) { s = 3.0f; if (SQ((f32)stickX) + SQ((f32)stickY) > SQ(55)) s = 6.0f; }
      *ang = a; *spd = s; }
    world_lakilester_update_riding_physics(n);
    *ox = n->pos.x; *oz = n->pos.z;
}
HitID player_test_move_with_slipping(PlayerStatus* playerStatus, f32* x, f32* y, f32* z, f32 length, f32 yaw);
HitID player_test_lateral_overlap(s32 mode, PlayerStatus* playerStatus, f32* x, f32* y, f32* z, f32 length, f32 yaw);
int conc_tmws(float x, float y, float z, float len, float yaw, int airborne, float* ox, float* oz) {
    gPlayerStatus.flags = airborne ? PS_FLAG_JUMPING : 0;
    f32 a = x, b = y, c = z; int r = player_test_move_with_slipping(&gPlayerStatus, &a, &b, &c, len, yaw); *ox = a; *oz = c; return r; }
int conc_tlo(float x, float y, float z, float len, float yaw, int airborne, float* ox, float* oz) {
    gPlayerStatus.flags = airborne ? PS_FLAG_JUMPING : 0;
    f32 a = x, b = y, c = z; int r = player_test_lateral_overlap(0, &gPlayerStatus, &a, &b, &c, len, yaw); *ox = a; *oz = c; return r; }
int conc_trc(float x, float y, float z, float dx, float dz, float len, float* hd) {
    f32 hx, hy, hz, d = len, nx, ny, nz; int r = test_ray_colliders(0x10000, x, y, z, dx, 0, dz, &hx, &hy, &hz, &d, &nx, &ny, &nz); *hd = d; return r; }
int conc_tre(float x, float y, float z, float dx, float dz, float len, float* hd) {
    f32 hx, hy, hz, d = len, nx, ny, nz; int r = test_ray_entities(x, y, z, dx, 0, dz, &hx, &hy, &hz, &d, &nx, &ny, &nz); *hd = d; return r; }
void pmc_step(u32 buttons, s32 stickX, s32 stickY);
extern s32 world_lakilester_MountState, world_lakilester_AbilityState;
// run n frames (inputs: buttons, x, y triples) and record per frame 16 floats
void traj(const int* in, int n, float* out) {
    for (int k = 0; k < n; k++) {
        pmc_step((u32)in[3 * k], in[3 * k + 1], in[3 * k + 2]);
        PlayerStatus* p = &gPlayerStatus; Npc* l = get_npc_unsafe(NPC_PARTNER); float* o = out + 16 * k;
        o[0] = p->pos.x; o[1] = p->pos.y; o[2] = p->pos.z; o[3] = p->actionState; o[4] = (float)(p->flags & 0xFFFFFF);
        o[5] = l ? l->pos.x : 0; o[6] = l ? l->pos.z : 0; o[7] = l ? l->moveToPos.y : 0; o[8] = world_lakilester_MountState;
        o[9] = world_lakilester_AbilityState; o[10] = p->enableCollisionOverlapsCheck; o[11] = p->pushVel.x + p->pushVel.z;
        o[12] = p->overlapPushAmount; o[13] = l ? l->moveSpeed : 0; o[14] = p->curSpeed; o[15] = p->animFlags & 0x10000 ? 1 : 0;
    }
}
bool npc_test_move_simple_with_slipping(s32, f32*, f32*, f32*, f32, f32, f32, f32);
void conc_mount(float x, float y, float z, float speed, float* ox, float* oz) {
    Npc* l = get_npc_unsafe(NPC_PARTNER); f32 X = x, Y = y, Z = z, yaw = 0.0f;
    for (int i = 0; i < 4; i++) { f32 a = X, b = Y, c = Z;
        npc_test_move_simple_with_slipping(COLLIDER_FLAG_IGNORE_PLAYER, &a, &b, &c, speed, yaw, l->collisionHeight, l->collisionDiameter);
        X = a; Y = b; Z = c; yaw += 90.0f; }
    *ox = X; *oz = Z;
}
extern PlayerPathElement gPlayerMoveHistory[40]; extern s32 gPlayerMoveHistoryIndex;
int hist(float* out) { for (int i = 0; i < 40; i++) { out[3*i] = gPlayerMoveHistory[i].pos.x; out[3*i+1] = gPlayerMoveHistory[i].pos.y; out[3*i+2] = gPlayerMoveHistory[i].pos.z; } return gPlayerMoveHistoryIndex; }
