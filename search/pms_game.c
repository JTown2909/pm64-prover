// pmsearch, game side (compiled with build/cc.sh: decomp headers, host layout).  Field addresses for the stick
// watchpoints and the goal predicates over the core state.
#include "common.h"
#include "npc.h"
extern Npc* wPartnerNpc;
void* pms_stickaxis_addr(void) { return &gPlayerStatus.stickAxis[0]; }
int pms_stickaxis_len(void) { return sizeof(gPlayerStatus.stickAxis); }
void* pms_pstick_addr(void) { return &gPartnerStatus.stickX; }
int pms_pstick_len(void) { return (int)((char*)&gPartnerStatus.stickY - (char*)&gPartnerStatus.stickX) + sizeof(gPartnerStatus.stickY); }
// summary of a state for reports: player pos, partner pos, action state, partner action state, riding, flags
void pms_summary(float* f, int* i) {
    f[0] = gPlayerStatus.pos.x; f[1] = gPlayerStatus.pos.y; f[2] = gPlayerStatus.pos.z;
    if (wPartnerNpc) { f[3] = wPartnerNpc->pos.x; f[4] = wPartnerNpc->pos.y; f[5] = wPartnerNpc->pos.z; } else f[3] = f[4] = f[5] = 0;
    f[6] = gPlayerStatus.curYaw;
    i[0] = gPlayerStatus.actionState; i[1] = gPartnerStatus.partnerActionState;
    i[2] = (gPlayerStatus.animFlags & PA_FLAG_RIDING_PARTNER) != 0; i[3] = gPlayerStatus.flags; i[4] = gPlayerStatus.animFlags;
    i[5] = gCollisionStatus.curFloor; i[6] = gPlayerStatus.timeInAir; i[7] = gGameStatusPtr->frameCounter;
}
// Goal predicates.  type: 1 = player box, 2 = partner box, 3 = player-or-partner box, 4 = kzn_18 Putrid Piranha sentinel
// (kzn_18/npc.c:98-107: GetPlayerPos truncates to int; fires when (s32)y <= 100 and (s32)x >= 100, checked by the idle
// script at the start of the next frame's update_scripts).  p = {xmin, xmax, ymin, ymax, zmin, zmax, inside(1)/outside(0),
// extra}.  extra for box goals: 0 any, 1 only while riding, 2 only on foot, 3 only on foot and standing on a floor
// (action idle/walk/run).
// polygon (x, z ring) for goal types 5 (player) / 6 (partner): "outside the ring, or y outside [p[2], p[3]]"
static int NPOLY; static float PX_[64], PZ_[64];
void pms_set_polygon(int n, const float* xs, const float* zs) { NPOLY = n < 64 ? n : 64; for (int i = 0; i < NPOLY; i++) { PX_[i] = xs[i]; PZ_[i] = zs[i]; } }
static int inpoly(float x, float z) {   // even-odd rule; points on an edge count as inside (conservative for "outside")
    int in = 0;
    for (int i = 0, j = NPOLY - 1; i < NPOLY; j = i++) {
        float xi = PX_[i], zi = PZ_[i], xj = PX_[j], zj = PZ_[j];
        if (((zi > z) != (zj > z)) && (x < (xj - xi) * (z - zi) / (zj - zi) + xi)) in = !in;
    }
    return in;
}
static int inbox(float x, float y, float z, const float* p) {
    return x >= p[0] && x <= p[1] && y >= p[2] && y <= p[3] && z >= p[4] && z <= p[5];
}
int pms_goal(int type, const float* p) {
    float px = gPlayerStatus.pos.x, py = gPlayerStatus.pos.y, pz = gPlayerStatus.pos.z;
    int riding = (gPlayerStatus.animFlags & PA_FLAG_RIDING_PARTNER) != 0;
    int extra = (int)p[7];
    if (extra == 1 && !riding) return 0;
    if (extra == 2 && riding) return 0;
    if (extra == 3 && (riding || !(gPlayerStatus.actionState == ACTION_STATE_IDLE || gPlayerStatus.actionState == ACTION_STATE_WALK
                                  || gPlayerStatus.actionState == ACTION_STATE_RUN) || gPartnerStatus.partnerActionState != 0)) return 0;
    // extra 4: icemenu's landing rule (first frame with action LAND, or idle/walk/run with no partner action), on foot
    if (extra == 4 && (riding || !(gPlayerStatus.actionState == ACTION_STATE_LAND || ((gPlayerStatus.actionState == ACTION_STATE_IDLE
        || gPlayerStatus.actionState == ACTION_STATE_WALK || gPlayerStatus.actionState == ACTION_STATE_RUN) && gPartnerStatus.partnerActionState == 0)))) return 0;
    int want = p[6] != 0.0f;
    switch (type) {
        case 1: return inbox(px, py, pz, p) == want;
        case 2: return wPartnerNpc && inbox(wPartnerNpc->pos.x, wPartnerNpc->pos.y, wPartnerNpc->pos.z, p) == want;
        case 3: return inbox(px, py, pz, p) == want || (wPartnerNpc && inbox(wPartnerNpc->pos.x, wPartnerNpc->pos.y, wPartnerNpc->pos.z, p) == want);
        case 4: return (s32)py <= 100 && (s32)px >= 100;
        case 5: return !inpoly(px, pz) || py < p[2] || py > p[3];
        case 6: return wPartnerNpc && (!inpoly(wPartnerNpc->pos.x, wPartnerNpc->pos.z) || wPartnerNpc->pos.y < p[2] || wPartnerNpc->pos.y > p[3]);
    }
    return 0;
}
