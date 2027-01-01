#pragma once
#include "absw.h"
#include <array>
// One abstract cell: position box, input intervals and discrete flags.
struct Cell {
    F x, y, z;        // player (or partner, for ride) position; y = ray base height (pos.y, or moveToPos.y for ride)
    F yaw, speed;     // lateral: combined move yaw / speed; ride: stick angle / Laki move speed; dismount: yaw / step
    F yaw2;           // ride: previous Laki yaw (used by apply_riding_static_collisions when moveSpeed == 0)
    int airborne = 0, overlapsOff = 0;
};
extern Cell gCell;
struct WorldInfo { int pDiam = 26, pHeight = 37, nDiam = 36, nHeight = 38, nChannel = 0x10000, floorId = -1; float runSpeed = 4.0f; };
extern WorldInfo gWorld;
void load_world(const char* path);
void step_foot(F* ox, F* oz);
void step_dismount(F* ox, F* oz);
void step_ride(F* ox, F* oz);
void step_mount(F* ox, F* oz);
F atan2(F, F, F, F); F clamp_angle(F); void sin_cos_rad(F, F*, F*);
