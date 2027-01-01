// inv_steps.h -- Phase 4 step functions added on top of engine.cpp (the Phase 3 engine is unchanged).
// Each runs ONE abstract path (under gOracle) from gCell, like the Phase 3 steps.
#pragma once
#include "engine.h"
HitID collision_check_player_intersecting_world(s32 mode, s32 arg1, F yaw);
// The final 4-direction push of collision_main_lateral's moving branch (7BB60.c, default case, when
// enableCollisionOverlapsCheck == 0), copied verbatim:
//     if (collision_check_player_intersecting_world(PLAYER_COLLISION_0, 0, yaw2) <= NO_COLLIDER) {
//         collision_check_player_intersecting_world(PLAYER_COLLISION_1, playerStatus->colliderHeight * 0.75f, yaw2);
//     }
// yaw2 is not read by collision_check_player_intersecting_world (its pushes start at angle 0.0f), so it is 0 here.
inline void step_push2(F* ox, F* oz) {
    PlayerStatus* playerStatus = &gPlayerStatus; *playerStatus = PlayerStatus();
    playerStatus->colliderDiameter = gWorld.pDiam; playerStatus->colliderHeight = gWorld.pHeight; playerStatus->runSpeed = F(gWorld.runSpeed);
    playerStatus->flags = gCell.airborne ? PS_FLAG_JUMPING : 0;
    playerStatus->pos = {gCell.x, gCell.y, gCell.z};
    F yaw2 = F(0.0f);
    if (collision_check_player_intersecting_world(PLAYER_COLLISION_0, 0, yaw2) <= NO_COLLIDER) {
        collision_check_player_intersecting_world(PLAYER_COLLISION_1, playerStatus->colliderHeight * 0.75f, yaw2);
    }
    *ox = playerStatus->pos.x; *oz = playerStatus->pos.z;
}
