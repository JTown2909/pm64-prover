// pmcore: definitions of decomp globals that live in translation units the core does not compile.
// Values that matter are loaded from emulator RAM by the loader (pmcore.c); initializers here are only defaults.
#include "common.h"
#include "npc.h"

GameStatus gGameStatus;
GameStatus* gGameStatusPtr = &gGameStatus;
s32 gCurrentCameraID = CAM_DEFAULT;

// world/world.c (constant tables used by entity collision)
Vec3s gEntityColliderFaces[] = {
    { 4, 6, 5 }, { 4, 7, 6 },
    { 0, 3, 4 }, { 3, 7, 4 },
    { 3, 2, 7 }, { 2, 6, 7 },
    { 2, 1, 6 }, { 1, 5, 6 },
    { 1, 0, 5 }, { 0, 4, 5 },
    { 0, 1, 2 }, { 0, 2, 3 },
};
Vec3f gEntityColliderNormals[] = {
    {  0.0f,  1.0f,  0.0f }, {  0.0f,  1.0f,  0.0f },
    {  1.0f,  0.0f,  0.0f }, {  1.0f,  0.0f,  0.0f },
    {  0.0f,  0.0f, -1.0f }, {  0.0f,  0.0f, -1.0f },
    { -1.0f,  0.0f,  0.0f }, { -1.0f,  0.0f,  0.0f },
    {  0.0f,  0.0f,  1.0f }, {  0.0f,  0.0f,  1.0f },
    {  0.0f, -1.0f,  0.0f }, {  0.0f, -1.0f,  0.0f },
};
char wMapHitName[0x14];
s32 WorldTattleInteractionID;
