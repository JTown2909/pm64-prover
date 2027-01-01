// pmcore: host-native lifted core of Paper Mario (JP 1.0) overworld frame step.
// The game logic is the decomp's C (compiled unmodified, see build/files.txt); this file provides
//   - the frame driver (pmc_step) in the game's own order (step_game_loop / state_step_world, JP),
//   - a minimal EVT runner for the partner scripts (Call/Return/End only),
//   - the state loader / comparator between emulator RDRAM images (big-endian) and the host structs,
//   - save/restore of the whole mutable state for search.
#include "common.h"
#include "npc.h"
#include "effects.h"
#include "pmc_fields.h"
#include "fields.h"
#include "sprite.h"
#include "entity.h"
#include "world/partners.h"

void* pmc_calloc(int n, int sz); void pmc_free(void* p);   // host/sys.c (no decomp headers there)
void* pmc_alloc32(int sz); void pmc_free32(void* p, int sz);
#define calloc pmc_calloc
#define free pmc_free
#define MEMCPY __builtin_memcpy
#define MEMSET __builtin_memset
static int pmc_strcmp(const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }

// ---------------------------------------------------------------- decomp symbols we drive / load
extern void _use_partner_ability(void);
extern void render_player_model(void);
extern void update_input(void);
extern void update_triggers(void);
extern TriggerList* gCurrentTriggerListPtr;
extern OSContPad ContPadData;
extern s16 StickExtremeX, StickExtremeY, StickRetriggerStateX, StickRetriggerStateY;
extern s32 gTimeFreezeMode;
extern u32 gRandSeed;
extern s16 gCurrentCamID;
extern s32 PartnerCommandState, gPlayerMoveHistoryIndex, D_8010CFBC, D_8010CFC4, wPartnerNpcIndex, wCurrentPartnerId,
    wPartnerCurrentScriptID, D_8010CFE0, NextPartnerID, NextPartnerCommand;
extern f32 wPartnerTetherDistance;
extern s16 wPartnerFollowState, D_8010CFCA, D_8010CFCC, D_8010CFCE;
extern PlayerPathElement gPlayerMoveHistory[40];
extern Evt* wPartnerCurrentScript;
extern WorldPartner* wPartner;
extern WorldPartner wPartners[];
extern u32 PartnerCommand_0 __asm__("PartnerCommand.0");
extern s32 D_800F8020, wPartnerMoveGoalX, wPartnerMoveGoalZ, wPartnerMoveTime;
extern f32 wPartnerMoveSpeed, D_800F8034, wSavedPartnerPosX, wSavedPartnerPosY, wSavedPartnerPosZ, D_800F84F8;
extern s16 D_800F8038, D_800F803A;
extern s32 PrevPlayerCamRelativeYaw, D_800F7B44, D_800F7B4C, D_800F7B84[3], D_8010CD20;
extern f32 D_800F7B48, LastMidairPlayerVelY;
extern s16 FootstepSoundSelector;
extern Npc* gWorldNpcList[MAX_NPCS];
extern NpcList* gCurrentNpcListPtr;
extern PlayerStatus* gPlayerStatusPtr;
extern Npc* wPartnerNpc;
extern Camera gCameras[4];
extern s32 gCurrentCameraID;
extern s32 gOverrideFlags;
extern PlayerSpinState gPlayerSpinState;
extern s32 gSpinHistoryPosX[6], gSpinHistoryPosY[6], gSpinHistoryPosZ[6], gSpinHistoryBufferPos, D_8010F284[3];
extern s16 gSpinHistoryPosAngle[5];
extern void STUB_npc_callback(Npc*);
extern void* D_8010C924;
// engine1_pre_bss (4-byte scalars, loaded raw)
extern s32 D_8010C928, D_8010C92C, D_8010C948, NpcHitQueryBehindRightY, D_8010C950, PrevPlayerDirection,
    JumpedOnSwitchX, D_8010C964, NpcHitQueryBehindCollider, PeachDisguiseNpcIndex, NpcHitQueryAheadY, NpcHitQueryBehindLeftY,
    NpcHitQueryColliderID, JumpedOnSwitchZ, PlayerRunStateTime, StepUpLastYaw, D_8010C988, NpcHitQueryAheadCollider,
    D_pmc_unused;
extern Entity* TweesterTouchingPlayer; extern Entity* TweesterTouchingPartner;
// lakilester overlay BSS
extern s32 world_lakilester_PutAwayState, world_lakilester_LockingPlayerInput, world_lakilester_PlayerCollisionDisabled,
    world_lakilester_MountState, world_lakilester_UpdatePushingWall, world_lakilester_AbilityState,
    world_lakilester_PlayerBounceOffset, world_lakilester_MoveSoundsTime, world_lakilester_MovePitchAdjustment,
    world_lakilester_MountingDeltaY, world_lakilester_CurrentGroundPitch, world_lakilester_D_802BFF2C;
extern TweesterPhysics world_lakilester_TweesterPhysicsData;
// collision.c scratch globals
extern f32 gCollisionRayStartX, gCollisionRayStartY, gCollisionRayStartZ, gCollisionRayDirX, gCollisionRayDirY,
    gCollisionRayDirZ, gCollisionPointX, gCollisionPointY, gCollisionPointZ, gCollisionRayLength, gCollisionNormalX,
    gCollisionNormalY, gCollisionNormalZ;
// sprite.c (player sprite animation interpreter, compiled unmodified)
extern SpriteAnimData* PlayerSprites[13];
extern s32 MaxPlayerSpriteComponents, CurPlayerSpriteIndex;
extern PlayerCurrentAnimInfo CurPlayerAnimInfo[3];
#define PMC_SPR_MAXC 16
static SpriteComponent pmc_sprc0[PMC_SPR_MAXC], pmc_sprc1[PMC_SPR_MAXC], pmc_sprc2[PMC_SPR_MAXC];
static SpriteComponent* pmc_spr_lists[3][PMC_SPR_MAXC + 1];
// surfaces.c
extern s32 PrevTimeInAir, LandedTimeInAir;
// action overlay BSS (phase 2: found missing by the save/restore determinism test) and engine1 BSS camera helpers
typedef struct HammerHitData {   // world/action/hammer.c:12 (file-local type; same layout, fields table from its DWARF)
    Vec3f hitPos; s32 unk_0C; s32 hitID; s32 unk_14; s32 timer; s32 unk_1C;
} HammerHitData;
extern HammerHitData D_802B6E90;
extern f32 D_802B6790, D_802B6794, D_802B6798, D_802B6770_E27C80; extern s32 D_802B679C;
extern s16 D_8010C9B0; extern s32 PlayerYInterpUpdateDelay;

// ---------------------------------------------------------------- stub bookkeeping
#define PMC_MAX_STUBS 512
const char* pmc_stub_names[PMC_MAX_STUBS];
int pmc_stub_hits[PMC_MAX_STUBS];
int pmc_stub_flagged[PMC_MAX_STUBS];
int pmc_flag_count;      // flagged (semantics-relevant) stub calls since last pmc_clear_flags
void pmc_stub_hit(int id, const char* name, int flagged) {
    if (id < 0 || id >= PMC_MAX_STUBS) return;
    pmc_stub_names[id] = name; pmc_stub_hits[id]++; pmc_stub_flagged[id] = flagged;
    if (flagged) pmc_flag_count++;
}
unsigned char pmc_dummy_buf[0x10000] __attribute__((aligned(16)));
EffectInstance pmc_dummy_effect;
void* pmc_dummy_effect_ptr(void) {
    void* p = pmc_dummy_buf; MEMCPY(&pmc_dummy_effect.data, &p, sizeof(p));
    return &pmc_dummy_effect;
}

// oracle inputs (from the emulator trace in validation mode)
s32 pmc_anim_notify;            // Phase 1 oracle (unused since sprite.c is compiled in; kept for the save layout)
s32 pmc_story = 0;              // GB_StoryProgress

// ---------------------------------------------------------------- functions the decomp calls that we implement for real
void nuContDataGet(OSContPad* contdata, u32 padno) { /* ContPadData already holds this frame's pad */ }
void* heap_malloc(s32 size) { return calloc(1, size); }
s32 heap_free(void* p) { free(p); return 0; }
void* general_heap_malloc(s32 size) { return calloc(1, size); }
s32 general_heap_free(void* p) { free(p); return 0; }
s32 evt_get_variable(Evt* script, Bytecode var) {
    if (var == GB_StoryProgress) return pmc_story;
    pmc_stub_hit(PMC_MAX_STUBS - 1, "evt_get_variable(other)", 1); return 0;
}
s32 is_ability_active(s32 ability) { return 0; }   // no badges equipped in the validated setups (checked by the loader)
s32 is_starting_conversation(void) { return 0; }
bool check_conversation_trigger(void) { return 0; }
// should_collider_allow_interact: trigger.c (compiled) over the loaded trigger list
Worker* get_worker(s32 id) { return 0; }
s32 create_worker_frontUI(void (*a)(void), void (*b)(void)) { return 0; }
s32 create_worker_scene(void (*a)(void), void (*b)(void)) { return 0; }
void func_80045AC0(void) {}
void check_input_open_menus(void) {}   // pause / item menus are outside the core (START, C-left/right, Z+... excluded inputs)
void check_input_status_bar(void) {}
void set_time_freeze_mode(s32 mode) { gTimeFreezeMode = mode; if (mode) pmc_stub_hit(PMC_MAX_STUBS - 2, "set_time_freeze_mode(!=0)", 1); }
Shadow pmc_dummy_shadow; EntityModel pmc_dummy_entity_model;
Shadow* get_shadow_by_index(s32 index) { return &pmc_dummy_shadow; }
s32 entity_raycast_down(f32* x, f32* y, f32* z, f32* hitYaw, f32* hitPitch, f32* hitLength) { return 0; } // shadows only
EntityModel* get_entity_model(s32 idx) { return &pmc_dummy_entity_model; }

// ---------------------------------------------------------------- minimal EVT runner (partner scripts only)
// Faithful to evt_execute_next_command / update_scripts for scripts made only of Call, Return, End.
typedef struct { int exists; Evt evt; } pmc_script_t;
static pmc_script_t pmc_script;          // the single tracked script (partner)
s32 pmc_unique_script_counter = 1;
s32 pmc_other_scripts;                   // number of start_script calls for anything else (flag)
static int pmc_updating_scripts;
Evt* start_script(EvtScript* source, s32 priority, s32 flags) {
    Evt* s = &pmc_script.evt;
    if (pmc_script.exists) pmc_other_scripts++;
    MEMSET(s, 0, sizeof(*s));
    pmc_script.exists = 1;
    s->stateFlags = flags | EVT_FLAG_ACTIVE;
    s->curOpcode = EVT_OP_INTERNAL_FETCH;
    s->priority = priority;
    s->ptrNextLine = s->ptrFirstLine = s->ptrCurLine = (Bytecode*)source;
    s->id = pmc_unique_script_counter++;
    s->owner1.actorID = -1; s->owner2.npcID = -1;
    s->loopDepth = -1; s->switchDepth = -1;
    s->groupFlags = EVT_GROUP_NOT_BATTLE;
    s->frameCounter = 0.0f; s->timeScale = 1.0f;   // GlobalTimeRate
    if (pmc_updating_scripts && (flags & EVT_FLAG_RUN_IMMEDIATELY)) pmc_other_scripts++;  // would run this frame: not modeled
    if (gTimeFreezeMode != 0) pmc_stub_hit(PMC_MAX_STUBS - 3, "start_script while time frozen", 1);
    if (pmc_unique_script_counter == 0) pmc_unique_script_counter = 1;
    return s;
}
void kill_script_by_ID(s32 id) { if (pmc_script.exists && pmc_script.evt.id == id) pmc_script.exists = 0; }
s32 does_script_exist(s32 id) { return pmc_script.exists && pmc_script.evt.id == id; }
#define CMD_CONTINUE 0
#define CMD_YIELD 1
#define CMD_ERROR (-1)
static s32 pmc_evt_next(Evt* s) {
    while (1) {
        s32 status = ApiStatus_DONE2;
        Bytecode* lines;
        switch (s->curOpcode) {
            case EVT_OP_INTERNAL_FETCH: {
                s32 nargs;
                s->ptrCurLine = s->ptrNextLine; lines = s->ptrNextLine;
                s->curOpcode = *lines++; nargs = *lines++;
                s->ptrReadPos = lines; s->blocked = false; s->curArgc = nargs;
                s->ptrNextLine = &lines[nargs];
                status = ApiStatus_REPEAT; break;
            }
            case EVT_OP_CALL: {
                ApiFunc func;
                if (s->blocked) { func = s->callFunction; status = func(s, false); }
                else {
                    Bytecode* args = s->ptrReadPos;
                    s->callFunction = (ApiFunc)(*args++); s->ptrReadPos = args; s->curArgc--;
                    s->blocked = true; func = s->callFunction; status = func(s, true);
                }
                break;
            }
            case EVT_OP_RETURN: pmc_script.exists = 0; status = ApiStatus_FINISH; break;
            case EVT_OP_END: break;
            default: pmc_stub_hit(PMC_MAX_STUBS - 4, "evt opcode not modeled", 1); return CMD_ERROR;
        }
        if (status == ApiStatus_REPEAT) continue;
        if (status == ApiStatus_FINISH) return CMD_YIELD;
        if (status < 0) return CMD_ERROR;
        if (status == ApiStatus_BLOCK) {
        } else if (status == ApiStatus_DONE1) { s->curOpcode = EVT_OP_INTERNAL_FETCH;
        } else if (status == ApiStatus_DONE2) { s->curOpcode = EVT_OP_INTERNAL_FETCH; continue;
        } else continue;
        return CMD_CONTINUE;
    }
}
static void pmc_update_scripts(void) {
    pmc_updating_scripts = 1;
    if (pmc_script.exists) {
        Evt* s = &pmc_script.evt;
        if (s->stateFlags != 0 && !(s->stateFlags & (EVT_FLAG_SUSPENDED | EVT_FLAG_BLOCKED_BY_CHILD | EVT_FLAG_PAUSED))) {
            s32 status;
            s->frameCounter += s->timeScale;
            do {
                if (s->frameCounter < 1.0) break;
                s->frameCounter -= 1.0;
                status = pmc_evt_next(s);
                if (status == CMD_ERROR) break;
            } while (status != CMD_YIELD);
        }
    }
    pmc_updating_scripts = 0;
}

// ---------------------------------------------------------------- camera
// The camera system (update_cameras) is not compiled into the core yet.  Mode 0: camera state is held constant.
// Mode 1 (validation): python writes the emulator's camera fields each frame before pmc_step (oracle).
s32 pmc_camera_mode;

// ---------------------------------------------------------------- frame step
// per-frame stick-copy facts for the search (exact): update_player_input (7B440.c:16-41) zeroes gPlayerStatus.stickAxis
// when PS_FLAG_INPUT_DISABLED | PS_FLAG_NO_STATIC_COLLISION is set at that point; _use_partner_ability
// (partners.c:604-617) zeroes gPartnerStatus.stickX/Y when inputDisabledCount != 0 at its start.
extern void pmc_real_update_player_input(void);
int pmc_upi_zeroed, pmc_pab_zeroed, pmc_upi_calls;
void update_player_input(void) {
    pmc_upi_zeroed = (gPlayerStatus.flags & (PS_FLAG_INPUT_DISABLED | PS_FLAG_NO_STATIC_COLLISION)) != 0; pmc_upi_calls++;
    pmc_real_update_player_input();
}
s32 pmc_frames;
void pmc_step(u32 buttons, s32 stickX, s32 stickY) {
    PlayerData* playerData = &gPlayerData;
    const int MAX_GAME_TIME = 1000 * 60 * 60 * 60 - 1;
    // render pass of the PREVIOUS frame: its side effects on NPC state (render_npcs -> appendGfx_npc -> npc_get_render_yaw): renderYaw,
    // isFacingAway, yawCamOffset, turnAroundYawAdjustment.  Same visibility tests as render_npcs.
    // The emulator snapshot of frame k is taken after update(k) and before render(k), so render(k-1) belongs to step k.
    // render_player (77480.c): clears PS_FLAG_SPRITE_REDRAW, updates renderMode / prevAlpha, func_800F0C9C
    if (gGameStatusPtr->debugScripts == DEBUG_SCRIPTS_NONE) render_player_model();
    {
        Camera* cam = &gCameras[gCurrentCamID];
        for (int i = 0; i < MAX_NPCS; i++) {
            Npc* npc = (*gCurrentNpcListPtr)[i];
            f32 x, y, z, w;
            if (npc == 0 || npc->flags == 0
                || (npc->flags & (NPC_FLAG_SUSPENDED | NPC_FLAG_HAS_NO_SPRITE | NPC_FLAG_INACTIVE | NPC_FLAG_INVISIBLE))) continue;
            transform_point(cam->mtxPerspective, npc->pos.x, npc->pos.y, npc->pos.z, 1.0f, &x, &y, &z, &w);
            if (!(!(w < 0.01) || !(w > -0.01))) continue;
            if (npc->flags & NPC_FLAG_HIDING) { pmc_stub_hit(PMC_MAX_STUBS - 5, "npc hiding (shroud tint)", 1); continue; }
            npc->hideAlpha = 255;
            npc_get_render_yaw(npc);
        }
    }
    // step_game_loop (JP order)
    gGameStatusPtr->frameCounter++;
    playerData->frameCounter += 2;
    if (playerData->frameCounter > MAX_GAME_TIME) playerData->frameCounter = MAX_GAME_TIME;
    ContPadData.button = buttons; ContPadData.stick_x = stickX; ContPadData.stick_y = stickY;
    update_input();
    // update_workers: the partner worker created by partner_reset_data
    pmc_pab_zeroed = gPartnerStatus.inputDisabledCount != 0; pmc_upi_calls = 0; pmc_upi_zeroed = 0;
    _use_partner_ability();
    // update_triggers (trigger.c): an activation is a goal (pmc_goal_trigger), the bound script is not run
    if (gCurrentTriggerListPtr) update_triggers();
    pmc_update_scripts();
    // step_game_mode -> state_step_world
    //   update_encounters: not modeled (no enemies in the validated rooms)
    update_npcs();          // only the partner is in the NPC list
    update_player();
    //   update_item_entities, update_effects, iterate_models: not modeled
    //   update_cameras: see pmc_camera_mode
    pmc_frames++;
}

// ---------------------------------------------------------------- state registry for load / compare
typedef struct {
    const char* name; void* host; const pmc_field* f; int n64_size; int host_size; int count;
    u32 addr;      // JP address (0 = not loaded)
    int nocompare;
    int cap;       // host capacity (elements) for save/restore when count is set at load (0 = count)
} pmc_var;
static const pmc_field F_U32[] = {{"", 0, 0, 4, PMC_SCALAR}, {0}};
static const pmc_field F_F32[] = {{"", 0, 0, 4, PMC_FLOAT}, {0}};
static const pmc_field F_U16[] = {{"", 0, 0, 2, PMC_SCALAR}, {0}};
static const pmc_field F_U8[] = {{"", 0, 0, 1, PMC_SCALAR}, {0}};
static const pmc_field F_PTR[] = {{"", 0, 0, 4, PMC_PTR}, {0}};
#define VS(sym, ftab, n64sz, cnt) {#sym, &sym, ftab, n64sz, sizeof(sym) / (cnt), cnt, 0, 0}
#define VT(sym, T, cnt) {#sym, &sym, PMC_FIELDS_##T, PMC_N64SIZE_##T, sizeof(T), cnt, 0, 0}
static pmc_var VARS[] = {
    VT(gPlayerStatus, PlayerStatus, 1), VT(gCollisionStatus, CollisionStatus, 1), VT(gPartnerStatus, PartnerStatus, 1),
    VT(gPlayerData, PlayerData, 1), VT(gPlayerSpinState, PlayerSpinState, 1), VT(gGameStatus, GameStatus, 1),
    VT(gCameras, Camera, 4), VT(ContPadData, OSContPad, 1), VT(gPlayerMoveHistory, PlayerPathElement, 40),
    VT(world_lakilester_TweesterPhysicsData, TweesterPhysics, 1),
    VS(gCurrentCameraID, F_U32, 4, 1), VS(gCurrentCamID, F_U16, 2, 1), VS(gOverrideFlags, F_U32, 4, 1),
    VS(gTimeFreezeMode, F_U32, 4, 1), VS(gRandSeed, F_U32, 4, 1),
    VS(StickExtremeX, F_U16, 2, 1), VS(StickExtremeY, F_U16, 2, 1), VS(StickRetriggerStateX, F_U16, 2, 1), VS(StickRetriggerStateY, F_U16, 2, 1),
    VS(D_8010C928, F_U32, 4, 1), VS(D_8010C92C, F_U32, 4, 1), VS(PlayerNormalYaw, F_F32, 4, 1), VS(gSpinHistoryBufferPos, F_U32, 4, 1),
    VS(D_8010C948, F_U32, 4, 1), VS(NpcHitQueryBehindRightY, F_U32, 4, 1), VS(D_8010C950, F_U32, 4, 1), VS(PrevPlayerDirection, F_U32, 4, 1),
    VS(JumpedOnSwitchX, F_F32, 4, 1), VS(D_8010C964, F_U32, 4, 1), VS(NpcHitQueryBehindCollider, F_U32, 4, 1),
    VS(PeachDisguiseNpcIndex, F_U32, 4, 1), VS(NpcHitQueryAheadY, F_U32, 4, 1), VS(NpcHitQueryBehindLeftY, F_U32, 4, 1),
    VS(NpcHitQueryColliderID, F_U32, 4, 1), VS(JumpedOnSwitchZ, F_F32, 4, 1), VS(PlayerRunStateTime, F_U32, 4, 1),
    VS(StepUpLastYaw, F_F32, 4, 1), VS(D_8010C988, F_U32, 4, 1), VS(NpcHitQueryAheadCollider, F_U32, 4, 1), VS(PlayerNormalPitch, F_F32, 4, 1),
    VS(gSpinHistoryPosX, F_U32, 4, 6), VS(gSpinHistoryPosY, F_U32, 4, 6), VS(gSpinHistoryPosZ, F_U32, 4, 6),
    VS(gSpinHistoryPosAngle, F_U16, 2, 5), VS(D_8010F284, F_U32, 4, 3),
    VS(PartnerCommandState, F_U32, 4, 1), VS(gPlayerMoveHistoryIndex, F_U32, 4, 1), VS(D_8010CFBC, F_U32, 4, 1),
    VS(wPartnerTetherDistance, F_F32, 4, 1), VS(D_8010CFC4, F_U32, 4, 1), VS(wPartnerFollowState, F_U16, 2, 1),
    VS(D_8010CFCA, F_U16, 2, 1), VS(D_8010CFCC, F_U16, 2, 1), VS(D_8010CFCE, F_U16, 2, 1), VS(wPartnerNpcIndex, F_U32, 4, 1),
    VS(wCurrentPartnerId, F_U32, 4, 1), VS(wPartnerCurrentScriptID, F_U32, 4, 1), VS(D_8010CFE0, F_U32, 4, 1),
    VS(NextPartnerID, F_U32, 4, 1), VS(NextPartnerCommand, F_U32, 4, 1), {"PartnerCommand.0", &PartnerCommand_0, F_U32, 4, 4, 1, 0, 0},
    VS(D_800F8020, F_U32, 4, 1), VS(wPartnerMoveGoalX, F_U32, 4, 1), VS(wPartnerMoveGoalZ, F_U32, 4, 1), VS(wPartnerMoveTime, F_U32, 4, 1),
    VS(wPartnerMoveSpeed, F_F32, 4, 1), VS(D_800F8034, F_F32, 4, 1), VS(D_800F8038, F_U16, 2, 1), VS(D_800F803A, F_U16, 2, 1),
    VS(wSavedPartnerPosX, F_F32, 4, 1), VS(wSavedPartnerPosY, F_F32, 4, 1), VS(wSavedPartnerPosZ, F_F32, 4, 1), VS(D_800F84F8, F_F32, 4, 1),
    VS(PrevPlayerCamRelativeYaw, F_U32, 4, 1), VS(D_800F7B44, F_U32, 4, 1), VS(D_800F7B48, F_F32, 4, 1), VS(D_800F7B4C, F_U32, 4, 1),
    VS(FootstepSoundSelector, F_U16, 2, 1), VS(D_800F7B84, F_U32, 4, 3), VS(LastMidairPlayerVelY, F_F32, 4, 1), VS(D_8010CD20, F_U32, 4, 1),
    VS(world_lakilester_PutAwayState, F_U32, 4, 1), VS(world_lakilester_LockingPlayerInput, F_U32, 4, 1),
    VS(world_lakilester_PlayerCollisionDisabled, F_U32, 4, 1), VS(world_lakilester_MountState, F_U32, 4, 1),
    VS(world_lakilester_UpdatePushingWall, F_U32, 4, 1), VS(world_lakilester_AbilityState, F_U32, 4, 1),
    VS(world_lakilester_PlayerBounceOffset, F_U32, 4, 1), VS(world_lakilester_MoveSoundsTime, F_U32, 4, 1),
    VS(world_lakilester_MovePitchAdjustment, F_U32, 4, 1), VS(world_lakilester_MountingDeltaY, F_U32, 4, 1),
    VS(world_lakilester_CurrentGroundPitch, F_F32, 4, 1), VS(world_lakilester_D_802BFF2C, F_U32, 4, 1),
    VS(gCollisionRayStartX, F_F32, 4, 1), VS(gCollisionRayStartY, F_F32, 4, 1), VS(gCollisionRayStartZ, F_F32, 4, 1),
    VS(gCollisionRayDirX, F_F32, 4, 1), VS(gCollisionRayDirY, F_F32, 4, 1), VS(gCollisionRayDirZ, F_F32, 4, 1),
    VS(gCollisionPointX, F_F32, 4, 1), VS(gCollisionPointY, F_F32, 4, 1), VS(gCollisionPointZ, F_F32, 4, 1),
    VS(gCollisionRayLength, F_F32, 4, 1), VS(gCollisionNormalX, F_F32, 4, 1), VS(gCollisionNormalY, F_F32, 4, 1),
    VS(gCollisionNormalZ, F_F32, 4, 1), VS(PrevTimeInAir, F_U32, 4, 1), VS(LandedTimeInAir, F_U32, 4, 1),
    // action overlays (hammer.c HammerHit, slide.c, misc.c BSS; overlays share VRAM 0x802B6000: loaded from RAM, not compared)
    VT(D_802B6E90, HammerHitData, 1), VS(D_802B6790, F_F32, 4, 1), VS(D_802B6794, F_F32, 4, 1), VS(D_802B6798, F_F32, 4, 1),
    VS(D_802B679C, F_U32, 4, 1), VS(D_802B6770_E27C80, F_F32, 4, 1),
    // camera-only helpers (dead for the core's own state: they feed only gCameras writes); saved, not canonical
    VS(D_8010C9B0, F_U16, 2, 1), VS(PlayerYInterpUpdateDelay, F_U32, 4, 1),
    // sprite.c BSS (JP 0x801130CC..: PlayerSprites[13] at 0x80113098 is static data, loaded by load_sprites)
    VS(MaxPlayerSpriteComponents, F_U32, 4, 1), VS(CurPlayerSpriteIndex, F_U32, 4, 1),
    VT(CurPlayerAnimInfo, PlayerCurrentAnimInfo, 3),
    // the component blocks of CurPlayerAnimInfo[k].componentList (heap; address and count set by pmc_load)
    {"sprComp0", pmc_sprc0, PMC_FIELDS_SpriteComponent, PMC_N64SIZE_SpriteComponent, sizeof(SpriteComponent), 0, 0, 0, PMC_SPR_MAXC},
    {"sprComp1", pmc_sprc1, PMC_FIELDS_SpriteComponent, PMC_N64SIZE_SpriteComponent, sizeof(SpriteComponent), 0, 0, 0, PMC_SPR_MAXC},
    {"sprComp2", pmc_sprc2, PMC_FIELDS_SpriteComponent, PMC_N64SIZE_SpriteComponent, sizeof(SpriteComponent), 0, 0, 0, PMC_SPR_MAXC},
};
#define NVARS ((int)(sizeof(VARS) / sizeof(VARS[0])))
static Npc pmc_partner_npc;
static pmc_var NPCVAR = {"partnerNpc", &pmc_partner_npc, PMC_FIELDS_Npc, PMC_N64SIZE_Npc, sizeof(Npc), 1, 0, 0};

int pmc_nvars(void) { return NVARS; }
int pmc_var_host_size(int i) { return i < NVARS ? VARS[i].host_size : NPCVAR.host_size; }
const char* pmc_var_name(int i) { return i < NVARS ? VARS[i].name : 0; }
int pmc_set_addr(const char* name, u32 addr) {
    for (int i = 0; i < NVARS; i++) if (!pmc_strcmp(VARS[i].name, name)) { VARS[i].addr = addr; return i; }
    return -1;
}
int pmc_set_nocompare(const char* name, int v) {
    for (int i = 0; i < NVARS; i++) if (!pmc_strcmp(VARS[i].name, name)) { VARS[i].nocompare = v; return i; }
    return -1;
}
void* pmc_var_ptr(const char* name) {
    for (int i = 0; i < NVARS; i++) if (!pmc_strcmp(VARS[i].name, name)) return VARS[i].host;
    if (!pmc_strcmp(name, "partnerNpc")) return &pmc_partner_npc;
    return 0;
}

// ---- pointer regions (N64 address range -> host objects)
typedef struct { u32 lo, hi, n64_stride; char* host; int host_stride; const char* what; } pmc_region;
static pmc_region REG[4096]; static int NREG;
static void reg_add(u32 lo, int count, int n64_stride, void* host, int host_stride, const char* what) {
    if (NREG < 4096 && lo) REG[NREG++] = (pmc_region){lo, lo + count * n64_stride, n64_stride, host, host_stride, what};
}
int pmc_unmapped_ptrs; const char* pmc_last_unmapped; const char* pmc_unmapped_what[64]; u32 pmc_unmapped_val[64];
static void* ptr_from_n64(u32 v, const char* what) {
    if (v == 0) return 0;
    for (int i = 0; i < NREG; i++) if (v >= REG[i].lo && v < REG[i].hi) {
        u32 k = (v - REG[i].lo) / REG[i].n64_stride, r = (v - REG[i].lo) % REG[i].n64_stride;
        return REG[i].host + k * REG[i].host_stride + r;   // r != 0 only for same-layout element types
    }
    if (pmc_unmapped_ptrs < 64) { pmc_unmapped_what[pmc_unmapped_ptrs] = what; pmc_unmapped_val[pmc_unmapped_ptrs] = v; }
    pmc_unmapped_ptrs++; pmc_last_unmapped = what;
    return 0;
}
// host -> N64 pointer translation: binary search over the regions sorted by host address (built lazily after each
// load; falls back to the first-match linear scan if two host ranges overlap)
static int pmc_rs_n = -1, pmc_rs_ok; static int pmc_rs_idx[4096]; static int pmc_rs_nreg_built = -1;
static char* rs_lo(int i) { return REG[i].host; }
static char* rs_hi(int i) { return REG[i].host + (long)((REG[i].hi - REG[i].lo) / REG[i].n64_stride) * REG[i].host_stride; }
static void rs_build(void) {
    int n = 0;
    for (int i = 0; i < NREG; i++) if (REG[i].host && rs_hi(i) > rs_lo(i)) pmc_rs_idx[n++] = i;
    for (int a = 1; a < n; a++) { int v = pmc_rs_idx[a], b = a - 1; while (b >= 0 && rs_lo(pmc_rs_idx[b]) > rs_lo(v)) { pmc_rs_idx[b + 1] = pmc_rs_idx[b]; b--; } pmc_rs_idx[b + 1] = v; }
    pmc_rs_ok = 1;
    for (int a = 1; a < n; a++) if (rs_lo(pmc_rs_idx[a]) < rs_hi(pmc_rs_idx[a - 1])) pmc_rs_ok = 0;
    pmc_rs_n = n; pmc_rs_nreg_built = NREG;
}
static u32 ptr_to_n64(void* p) {
    if (!p) return 0;
    if (pmc_rs_nreg_built != NREG || pmc_rs_n < 0) rs_build();
    if (pmc_rs_ok) {
        int lo = 0, hi = pmc_rs_n - 1;
        while (lo <= hi) {
            int m = (lo + hi) >> 1, i = pmc_rs_idx[m];
            if ((char*)p < rs_lo(i)) hi = m - 1; else if ((char*)p >= rs_hi(i)) lo = m + 1;
            else { long d = (char*)p - REG[i].host; return REG[i].lo + (d / REG[i].host_stride) * REG[i].n64_stride + d % REG[i].host_stride; }
        }
        return 0xFFFFFFFF;
    }
    for (int i = 0; i < NREG; i++) {
        char* h = REG[i].host; int n = (REG[i].hi - REG[i].lo) / REG[i].n64_stride;
        if ((char*)p >= h && (char*)p < h + n * REG[i].host_stride) {
            long d = (char*)p - h; return REG[i].lo + (d / REG[i].host_stride) * REG[i].n64_stride + d % REG[i].host_stride;
        }
    }
    return 0xFFFFFFFF;
}
static const u8* IMG;   // 8 MB big-endian RDRAM image
static u32 rd32(u32 a) { const u8* p = IMG + (a & 0x7FFFFF); return ((u32)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static u16 rd16(u32 a) { const u8* p = IMG + (a & 0x7FFFFF); return (p[0] << 8) | p[1]; }
static void load_fields(void* host, const pmc_field* f, u32 a, const char* what) {
    for (; f->name; f++) {
        char* h = (char*)host + f->host_off; const u8* s = IMG + ((a + f->n64_off) & 0x7FFFFF);
        if (f->kind == PMC_SCALAR || f->kind == PMC_FLOAT) {
            for (int i = 0; i < f->size; i++) h[i] = s[f->size - 1 - i];
        } else if (f->kind == PMC_PTR) {
            void* p = ptr_from_n64(rd32(a + f->n64_off), what); MEMCPY(h, &p, sizeof(p));
        }
    }
}
static void load_var(pmc_var* v) {
    for (int k = 0; k < v->count; k++) load_fields((char*)v->host + k * v->host_size, v->f, v->addr + k * v->n64_size, v->name);
}

// ---- collision world (static geometry: loaded once, never compared)
static Collider* pmc_colliders; static ColliderTriangle* pmc_tris; static Vec3f* pmc_verts; static ColliderBoundingBox* pmc_aabbs;
int pmc_num_colliders, pmc_num_tris, pmc_num_verts;
static void load_collision(u32 cd) {
    u32 verts = rd32(cd), clist = rd32(cd + 4), aabbs = rd32(cd + 8); s32 n = (s16)rd16(cd + 12);
    u32 vlo = 0xFFFFFFFF, vhi = 0, ntri = 0;
    free(pmc_colliders); free(pmc_tris); free(pmc_verts); free(pmc_aabbs);
    pmc_colliders = calloc(n ? n : 1, sizeof(Collider)); pmc_aabbs = calloc(n ? n : 1, sizeof(ColliderBoundingBox));
    for (int i = 0; i < n; i++) {
        u32 c = clist + i * 0x1C; s32 nt = (s16)rd16(c + 0xA); u32 tt = rd32(c + 0xC);
        if (nt <= 0) continue;
        ntri += nt;
        for (int t = 0; t < nt; t++) for (int k = 0; k < 3; k++) {
            u32 v = rd32(tt + t * 0x40 + 4 * k); if (v < vlo) vlo = v; if (v + 12 > vhi) vhi = v + 12;
        }
    }
    if (vhi < vlo) { vlo = verts; vhi = verts + 12; }
    if (verts && verts < vlo) vlo = verts;
    pmc_num_verts = (vhi - vlo) / 12; pmc_verts = calloc(pmc_num_verts + 1, sizeof(Vec3f));
    for (int i = 0; i < pmc_num_verts; i++) load_fields(&pmc_verts[i], PMC_FIELDS_Vec3f, vlo + 12 * i, "vertex");
    pmc_tris = calloc(ntri ? ntri : 1, sizeof(ColliderTriangle)); pmc_num_tris = ntri;
    reg_add(clist, n, 0x1C, pmc_colliders, sizeof(Collider), "colliders");
    if (aabbs) reg_add(aabbs, n, 0x1C, pmc_aabbs, sizeof(ColliderBoundingBox), "aabbs");
    for (int i = 0, t0 = 0; i < n; i++) {
        u32 c = clist + i * 0x1C; s32 nt = (s16)rd16(c + 0xA); u32 tt = rd32(c + 0xC);
        reg_add(tt, nt, 0x40, &pmc_tris[t0], sizeof(ColliderTriangle), "triangles");
        t0 += nt;
    }
    // the vertex range overlaps the collider/triangle arrays in the collision heap: register it last (lookup is first-match)
    reg_add(vlo, pmc_num_verts, 12, pmc_verts, sizeof(Vec3f), "vertices");
    for (int i = 0, t0 = 0; i < n; i++) {
        u32 c = clist + i * 0x1C; s32 nt = (s16)rd16(c + 0xA); u32 tt = rd32(c + 0xC);
        load_fields(&pmc_colliders[i], PMC_FIELDS_Collider, c, "collider");
        pmc_colliders[i].aabb = ptr_from_n64(rd32(c + 0x10), "collider.aabb");
        for (int t = 0; t < nt; t++) load_fields(&pmc_tris[t0 + t], PMC_FIELDS_ColliderTriangle, tt + t * 0x40, "triangle");
        pmc_colliders[i].vertexTable = 0;   // local/global vertex copies are only used to move colliders (not modeled)
        if (nt > 0) t0 += nt;
    }
    for (int i = 0; aabbs && i < n; i++) load_fields(&pmc_aabbs[i], PMC_FIELDS_ColliderBoundingBox, aabbs + i * 0x1C, "aabb");
    gCollisionData.vertices = ptr_from_n64(verts, "cd.vertices");
    gCollisionData.colliderList = pmc_colliders; gCollisionData.aabbs = aabbs ? pmc_aabbs : 0;
    gCollisionData.numColliders = n;
    pmc_num_colliders = n;
}
// ---- camera zones (gZoneCollisionData, JP 0x800D91B0): static, loaded once.  Used only by the camera-yaw invariant
// check pmc_cam_check (the camera system itself is not run: gCameras is held constant).
extern CollisionData gZoneCollisionData;
extern s32 test_ray_zones(f32, f32, f32, f32, f32, f32, f32*, f32*, f32*, f32*, f32*, f32*, f32*);
static Collider* pmc_zcol; static ColliderTriangle* pmc_ztri; static Vec3f* pmc_zvert; static CameraControlSettings* pmc_zcs;
int pmc_num_zones; u32 pmc_zone_cs_n64[256]; int pmc_zone_ok[256]; f32 pmc_zone_yaw[256]; s32 pmc_zone_type[256];
extern f32 atan2(f32, f32, f32, f32);
static void load_zones(void) {
    u32 cd = 0x800D91B0;
    u32 verts = rd32(cd), clist = rd32(cd + 4); s32 n = (s16)rd16(cd + 12);
    if (n < 0 || n > 256) n = 0;
    free(pmc_zcol); free(pmc_ztri); free(pmc_zvert); free(pmc_zcs);
    u32 vlo = 0xFFFFFFFF, vhi = 0; int ntri = 0;
    for (int i = 0; i < n; i++) {
        u32 c = clist + i * 0x1C; s32 nt = (s16)rd16(c + 0xA); u32 tt = rd32(c + 0xC);
        for (int t = 0; t < nt; t++) for (int k = 0; k < 3; k++) { u32 v = rd32(tt + t * 0x40 + 4 * k); if (v < vlo) vlo = v; if (v + 12 > vhi) vhi = v + 12; }
        if (nt > 0) ntri += nt;
    }
    if (vhi < vlo) vlo = vhi = verts;
    int nv = (vhi - vlo) / 12;
    pmc_zcol = calloc(n + 1, sizeof(Collider)); pmc_ztri = calloc(ntri + 1, sizeof(ColliderTriangle));
    pmc_zvert = calloc(nv + 1, sizeof(Vec3f)); pmc_zcs = calloc(n + 1, sizeof(CameraControlSettings));
    for (int i = 0; i < nv; i++) load_fields(&pmc_zvert[i], PMC_FIELDS_Vec3f, vlo + 12 * i, "zvertex");
    for (int i = 0, t0 = 0; i < n; i++) {
        u32 c = clist + i * 0x1C; s32 nt = (s16)rd16(c + 0xA); u32 tt = rd32(c + 0xC), cs = rd32(c + 0x10);
        Collider* C = &pmc_zcol[i];
        C->flags = rd32(c); C->numTriangles = nt > 0 ? nt : 0; C->triangleTable = &pmc_ztri[t0];
        for (int t = 0; t < nt; t++) {
            ColliderTriangle* T = &pmc_ztri[t0 + t]; u32 ta = tt + t * 0x40;
            Vec3f* vv[3]; for (int k = 0; k < 3; k++) vv[k] = &pmc_zvert[(rd32(ta + 4 * k) - vlo) / 12];
            T->v1 = vv[0]; T->v2 = vv[1]; T->v3 = vv[2];
            // scalar fields (edges, normal, oneSided) through the field table, pointers kept
            for (const pmc_field* f = PMC_FIELDS_ColliderTriangle; f->name; f++) if (f->kind != PMC_PTR) {
                char* h = (char*)T + f->host_off; const u8* src = IMG + ((ta + f->n64_off) & 0x7FFFFF);
                for (int b = 0; b < f->size; b++) h[b] = src[f->size - 1 - b];
            }
        }
        if (nt > 0) t0 += nt;
        pmc_zone_cs_n64[i] = cs; pmc_zone_ok[i] = 0; pmc_zone_yaw[i] = 0; pmc_zone_type[i] = -1;
        if (cs == 0) { C->camSettings = 0; pmc_zone_ok[i] = 1; continue; }   // never hit (test_ray_zones skips aabb == NULL)
        C->camSettings = &pmc_zcs[i];
        if (cs < 0x80000000 || cs >= 0x80800000) continue;
        s32 type = rd32(cs); pmc_zone_type[i] = type;
        f32 p[6]; for (int k = 0; k < 6; k++) { u32 b = rd32(cs + 12 + 4 * k); MEMCPY(&p[k], &b, 4); }
        f32 dx = p[3] - p[0], dz = p[5] - p[2];
        // cam_mode_zone_interp.c: boomYaw is set from the settings' points only (types 0, 4, 6), or not at all
        // outside map changes (2 CONSTRAIN_TO_LINE, 3 FOLLOW_PLAYER).  Types 1 and 5 depend on the target position.
        if (type == 0 || type == 4) { pmc_zone_yaw[i] = atan2(0.0f, 0.0f, dx, dz); pmc_zone_ok[i] = pmc_zone_yaw[i] == 0.0f; }
        else if (type == 6) { pmc_zone_yaw[i] = atan2(0.0f, 0.0f, dz, -dx); pmc_zone_ok[i] = pmc_zone_yaw[i] == 0.0f; }
        else if (type == 2 || type == 3) pmc_zone_ok[i] = 1;
    }
    gZoneCollisionData.colliderList = pmc_zcol; gZoneCollisionData.vertices = pmc_zvert; gZoneCollisionData.numColliders = n;
    gZoneCollisionData.aabbs = 0;
    pmc_num_zones = n;
}
// Camera-yaw invariant (checked after every search step).  Preconditions checked at load (pmc_cam_pre): camera 0 in
// CAM_UPDATE_FROM_ZONE, not following a script target / pan, curYaw == prevRig.boomYaw == nextRig.boomYaw == 0.
// Then curYaw = prevRig.boomYaw*(1-a) + nextRig.boomYaw*a + D_800A08E0 stays exactly 0 as long as every zone the
// camera samples (below targetPos + 10, cam_mode_zone_interp.c:690) has a constant boomYaw of 0 (or none).
// Returns 0 = invariant holds, 1 + zone id = the camera would sample a zone that could change the yaw.
int pmc_cam_pre;
int pmc_cam_check(void) {
    Camera* cam = &gCameras[0];
    f32 hx, hy, hz, nx, ny, nz, depth = 32767.0f;
    f32 save[13] = {gCollisionRayStartX, gCollisionRayStartY, gCollisionRayStartZ, gCollisionRayDirX, gCollisionRayDirY,
                    gCollisionRayDirZ, gCollisionPointX, gCollisionPointY, gCollisionPointZ, gCollisionRayLength,
                    gCollisionNormalX, gCollisionNormalY, gCollisionNormalZ};
    s32 z = test_ray_zones(cam->targetPos.x, cam->targetPos.y + 10.0f, cam->targetPos.z, 0.0f, -1.0f, 0.0f, &hx, &hy, &hz, &depth, &nx, &ny, &nz);
    gCollisionRayStartX = save[0]; gCollisionRayStartY = save[1]; gCollisionRayStartZ = save[2]; gCollisionRayDirX = save[3];
    gCollisionRayDirY = save[4]; gCollisionRayDirZ = save[5]; gCollisionPointX = save[6]; gCollisionPointY = save[7];
    gCollisionPointZ = save[8]; gCollisionRayLength = save[9]; gCollisionNormalX = save[10]; gCollisionNormalY = save[11];
    gCollisionNormalZ = save[12];
    if (!pmc_cam_pre) return 999;
    if (z < 0) return 0;
    return pmc_zone_ok[z] ? 0 : 1 + z;
}

// ---- triggers (trigger.c compiled unmodified; the list is read from RAM: gCurrentTriggerListPtr, JP 0x8015E310)
// Every bound trigger of the start state (loading zones, floor/wall scripts, ...).  Activation (update_triggers calling
// onActivateFunc) starts a map script, which the core does not run: it is recorded as a GOAL and the step is terminal.
extern TriggerList* gCurrentTriggerListPtr;
static Trigger pmc_trig[64]; static TriggerList pmc_trig_list; static BombTrigger pmc_trig_bomb[64];
u32 pmc_trig_n64[64], pmc_trig_evt[64]; int pmc_num_triggers;
int pmc_goal_trigger;          // 1 + index of the first trigger activated since pmc_clear_flags (0 = none)
int pmc_goal_trigger_frame;
static s32 pmc_trigger_fired(Trigger* t) {
    int i = (int)(t - pmc_trig);
    if (!pmc_goal_trigger) { pmc_goal_trigger = 1 + i; pmc_goal_trigger_frame = pmc_frames; }
    return 1;
}
static void load_triggers(void) {
    u32 lp = rd32(0x8015E310);
    pmc_num_triggers = 0;
    for (int i = 0; i < 64; i++) {
        u32 t = lp ? rd32(lp + 4 * i) : 0;
        pmc_trig_n64[i] = t; pmc_trig_evt[i] = 0; pmc_trig_list[i] = 0;
        if (!t) continue;
        Trigger* T = &pmc_trig[i]; MEMSET(T, 0, sizeof(*T));
        T->flags = rd32(t); T->varIndex = rd32(t + 4); T->location.colliderID = rd32(t + 8);
        if (T->flags & TRIGGER_POINT_BOMB) {
            u32 b = rd32(t + 8); load_fields(&pmc_trig_bomb[i], PMC_FIELDS_Vec3f, b, "bombpos");
            { u32 d = rd32(b + 12); MEMCPY(&pmc_trig_bomb[i].diameter, &d, 4); }
            T->location.blast = &pmc_trig_bomb[i];
        }
        T->onActivateFunc = pmc_trigger_fired;
        pmc_trig_evt[i] = rd32(t + 0x10); T->priority = rd32(t + 0x18);
        T->hasPlayerInteractPrompt = IMG[(t + 0x30) & 0x7FFFFF];
        pmc_trig_list[i] = T; pmc_num_triggers++;
    }
    gCurrentTriggerListPtr = &pmc_trig_list;
}

// ---- entities: static (loaded, used by test_ray_entities, never updated)
int pmc_num_entities;
static Entity* pmc_entities[MAX_ENTITIES];
Entity* get_entity_by_index(s32 index) { return (index >= 0 && index < MAX_ENTITIES) ? pmc_entities[index] : 0; }
static void load_entities(void) {
    u32 lst = rd32(0x801564B0);  // gCurrentEntityListPtr
    pmc_num_entities = 0;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        u32 e = lst ? rd32(lst + 4 * i) : 0;
        if (pmc_entities[i]) { free(pmc_entities[i]); pmc_entities[i] = 0; }
        if (!e) continue;
        pmc_entities[i] = calloc(1, sizeof(Entity));
        load_fields(pmc_entities[i], PMC_FIELDS_Entity, e, "entity");
        pmc_num_entities++;
    }
}

// ---- player sprite animation data (static: loaded once with the collision world)
// Host form of each PlayerSprites[i] (SpriteAnimData, accessed by sprite.c as a u32 array): u32 header words whose
// pointer entries hold 32-bit host addresses (MAP_32BIT memory); animation lists are host pointer arrays; command lists
// are u16 copies (byte-swapped) of the sprite's whole command-list range, registered as one pointer region so that
// SpriteComponent.readPos translates.
int pmc_sprite_err, pmc_spr_nreg; static pmc_region pmc_spr_reg[16];
static void* pmc_spr_mem[16]; static int pmc_spr_memsz[16];
static char* spr_bump(int i, int* used, int n) { char* p = (char*)pmc_spr_mem[i] + *used; *used += (n + 15) & ~15; return *used <= pmc_spr_memsz[i] ? p : 0; }
static void load_sprites(void) {
    pmc_spr_nreg = 0;
    for (int i = 0; i < 13; i++) {
        u32 B = rd32(0x80113098 + 4 * i);
        if (pmc_spr_mem[i]) { pmc_free32(pmc_spr_mem[i], pmc_spr_memsz[i]); pmc_spr_mem[i] = 0; }
        PlayerSprites[i] = 0;
        if (!B) continue;
        int nanim = 0; while (rd32(B + 16 + 4 * nanim) != 0xFFFFFFFF && nanim < 4096) nanim++;
        u32 R = rd32(B); int nr = 0; while (R && rd32(R + 4 * nr) != 0xFFFFFFFF && nr < 4096) nr++;
        u32 lo = 0xFFFFFFFF, hi = 0; int ncomp = 0;
        for (int a = 0; a < nanim; a++) {
            u32 L = rd32(B + 16 + 4 * a);
            for (int c = 0; rd32(L + 4 * c) != 0xFFFFFFFF && c < 64; c++) {
                u32 C = rd32(L + 4 * c), cl = rd32(C); s32 sz = (s16)rd16(C + 4);
                if (cl < lo) lo = cl; if (cl + sz > hi) hi = cl + sz; ncomp++;
            }
        }
        if (hi < lo) lo = hi = 0;
        int need = 16 * (4 + nanim + 1) + 16 * nanim + (nanim + ncomp) * (sizeof(void*) + 16) + 16 * nr + nr * 16 + (hi - lo) + 4096;
        pmc_spr_memsz[i] = need; pmc_spr_mem[i] = pmc_alloc32(need);
        if (!pmc_spr_mem[i]) { pmc_sprite_err = 10; continue; }
        int used = 0;
        u16* cmd = (u16*)spr_bump(i, &used, hi - lo + 2);
        for (u32 o = 0; o + 1 < hi - lo; o += 2) cmd[o / 2] = rd16(lo + o);
        if (pmc_spr_nreg < 16 && hi > lo) pmc_spr_reg[pmc_spr_nreg++] = (pmc_region){lo, hi, 2, (char*)cmd, 2, "sprCmd"};
        u32* hdr = (u32*)spr_bump(i, &used, 4 * (4 + nanim + 1));
        SpriteRasterCacheEntry** rl = (SpriteRasterCacheEntry**)spr_bump(i, &used, sizeof(void*) * (nr + 1));
        SpriteRasterCacheEntry* re = (SpriteRasterCacheEntry*)spr_bump(i, &used, sizeof(SpriteRasterCacheEntry) * (nr + 1));
        for (int r = 0; r < nr; r++) { load_fields(&re[r], PMC_FIELDS_SpriteRasterCacheEntry, rd32(R + 4 * r), "raster"); re[r].image = 0; rl[r] = &re[r]; }
        rl[nr] = PTR_LIST_END;
        hdr[0] = (u32)(unsigned long)rl; hdr[1] = 0; hdr[2] = rd32(B + 8); hdr[3] = rd32(B + 12);
        for (int a = 0; a < nanim; a++) {
            u32 L = rd32(B + 16 + 4 * a); int nc = 0; while (rd32(L + 4 * nc) != 0xFFFFFFFF && nc < 64) nc++;
            SpriteAnimComponent** al = (SpriteAnimComponent**)spr_bump(i, &used, sizeof(void*) * (nc + 1));
            SpriteAnimComponent* ac = (SpriteAnimComponent*)spr_bump(i, &used, sizeof(SpriteAnimComponent) * (nc + 1));
            if (!al || !ac) { pmc_sprite_err = 11; break; }
            for (int c = 0; c < nc; c++) {
                u32 C = rd32(L + 4 * c);
                ac[c].cmdList = cmd + (rd32(C) - lo) / 2; ac[c].cmdListSize = (s16)rd16(C + 4);
                ac[c].compOffset.x = (s16)rd16(C + 6); ac[c].compOffset.y = (s16)rd16(C + 8); ac[c].compOffset.z = (s16)rd16(C + 10);
                al[c] = &ac[c];
            }
            al[nc] = PTR_LIST_END;
            hdr[4 + a] = (u32)(unsigned long)al;
        }
        hdr[4 + nanim] = 0xFFFFFFFF;
        if (used > pmc_spr_memsz[i]) pmc_sprite_err = 12;
        PlayerSprites[i] = (SpriteAnimData*)hdr;
    }
    for (int i = 0; i < pmc_spr_nreg; i++) REG[NREG++] = pmc_spr_reg[i];
}

// Load the whole core state from an emulator RDRAM image (8 MB, big-endian bytes).
// collision != 0: also (re)load the static collision world.
static u32 pmc_partner_n64;
int pmc_load(const u8* img, int collision) {
    IMG = img;
    NREG = 0; pmc_unmapped_ptrs = 0; pmc_rs_n = -1;
    pmc_sprite_err = 0;
    { // player sprite component blocks: (n+1) pointer list (-1 terminated) followed by n SpriteComponents (101b90_len_8f0.c:355)
        s32 n = rd32(0x801130D0);
        SpriteComponent* host[3] = {pmc_sprc0, pmc_sprc1, pmc_sprc2};
        for (int k = 0; k < 3; k++) {
            pmc_var* v = 0; for (int i = 0; i < NVARS; i++) if (VARS[i].host == host[k]) v = &VARS[i];
            u32 lst = rd32(0x801130D8 + 12 * k);
            v->addr = 0; v->count = 0;
            if (!lst) continue;
            if (n <= 0 || n > PMC_SPR_MAXC) { pmc_sprite_err = 1; continue; }
            for (int i = 0; i < n; i++) if (rd32(lst + 4 * i) != lst + 4 * (n + 1) + PMC_N64SIZE_SpriteComponent * i) pmc_sprite_err = 2;
            if (rd32(lst + 4 * n) != 0xFFFFFFFF) pmc_sprite_err = 3;
            for (int i = 0; i < n; i++) pmc_spr_lists[k][i] = &host[k][i];
            pmc_spr_lists[k][n] = PTR_LIST_END;
            reg_add(lst, n + 1, 4, pmc_spr_lists[k], sizeof(void*), "sprList");
            v->addr = lst + 4 * (n + 1); v->count = n;
        }
    }
    // fixed host objects that N64 pointers may point at
    for (int i = 0; i < NVARS; i++) if (VARS[i].addr) reg_add(VARS[i].addr, VARS[i].count, VARS[i].n64_size, VARS[i].host, VARS[i].host_size, VARS[i].name);
    u32 wpart = 0x800F81CC; // wPartners (JP)
    reg_add(wpart, 12, PMC_N64SIZE_WorldPartner, wPartners, sizeof(WorldPartner), "wPartners");
    // partner npc
    pmc_partner_n64 = rd32(0x8010CAF0); // wPartnerNpc
    if (pmc_partner_n64) reg_add(pmc_partner_n64, 1, PMC_N64SIZE_Npc, &pmc_partner_npc, sizeof(Npc), "partnerNpc");
    if (collision) { load_collision(0x800B42C0); load_entities(); load_sprites(); load_zones(); load_triggers(); }
    else { reg_add(0x80000001, 0, 1, 0, 0, ""); for (int i = 0; i < pmc_spr_nreg; i++) REG[NREG++] = pmc_spr_reg[i]; }
    // gGameStatus lives where gGameStatusPtr points
    for (int i = 0; i < NVARS; i++) if (VARS[i].host == &gGameStatus) VARS[i].addr = rd32(0x8007417C);
    for (int i = 0; i < NVARS; i++) if (VARS[i].addr) load_var(&VARS[i]);
    if (pmc_partner_n64) { NPCVAR.addr = pmc_partner_n64; load_var(&NPCVAR); }
    // pointers with fixed host meaning
    gGameStatusPtr = &gGameStatus;
    gPlayerStatusPtr = &gPlayerStatus;
    gCurrentNpcListPtr = &gWorldNpcList;
    for (int i = 0; i < MAX_NPCS; i++) gWorldNpcList[i] = 0;
    wPartnerNpc = 0;
    if (pmc_partner_n64) {
        Npc* npc = &pmc_partner_npc;
        npc->onUpdate = STUB_npc_callback; npc->onRender = STUB_npc_callback;
        npc->blur.any = 0; npc->extraAnimList = 0;
        for (int i = 0; i < MAX_NPCS; i++) if (rd32(rd32(0x8009E9A0) + 4 * i) == pmc_partner_n64) gWorldNpcList[i] = npc;
        wPartnerNpc = npc;
    }
    pmc_story = (s8)IMG[(0x800DACA0 + 0x10B0) & 0x7FFFFF];
    { Camera* cam = &gCameras[0]; u32 d8e0 = rd32(0x8009E6F0);   // D_800A08E0 (US name); JP 0x8009E6F0 (JP symbol_addrs: D_800A08E4 = 0x8009E6F4)
      pmc_cam_pre = cam->updateMode == CAM_UPDATE_FROM_ZONE && !cam->followPlayer && !cam->panActive && cam->curYaw == 0.0f
          && cam->prevRig.boomYaw == 0.0f && cam->nextRig.boomYaw == 0.0f && d8e0 == 0; }
    pmc_frames = 0;
    return pmc_unmapped_ptrs;
}
// load a single registered variable from an image (camera oracle)
int pmc_load_var(const char* name, const u8* img) {
    IMG = img;
    for (int i = 0; i < NVARS; i++) if (!pmc_strcmp(VARS[i].name, name) && VARS[i].addr) { load_var(&VARS[i]); return 0; }
    return -1;
}
// wPartner and the partner script are set from python (they need the JP addresses of the partners.c BSS)
void pmc_set_partner(int partnerIndex, int scriptKind, int blocked, f32 frameCounter) {
    // scriptKind: 0 none, 1 update, 2 useAbility
    wPartner = partnerIndex >= 0 ? &wPartners[partnerIndex] : 0;
    pmc_script.exists = 0;
    if (wPartner && scriptKind) {
        Evt* s = start_script(scriptKind == 1 ? wPartner->update : wPartner->useAbility, EVT_PRIORITY_14, EVT_FLAG_RUN_IMMEDIATELY);
        s->owner2.npc = wPartnerNpc; s->groupFlags = EVT_GROUP_PASSIVE_NPC;
        if (blocked) {   // the Call has already been entered (isInitialCall done)
            s->curOpcode = EVT_OP_CALL; s->blocked = true;
            s->ptrCurLine = s->ptrFirstLine; s->ptrReadPos = s->ptrFirstLine + 3; s->ptrNextLine = s->ptrFirstLine + 3;
            s->callFunction = (ApiFunc)s->ptrFirstLine[2];
        }
        s->frameCounter = frameCounter;
        s->id = wPartnerCurrentScriptID;
        wPartnerCurrentScript = s;
    }
}
// Load the partner script from the Evt at N64 address evt in the last loaded image.  kind: 1 update, 2 useAbility
// (identified by python from Evt.ptrFirstLine).  Scalar fields, functionTemp[], varTable[], varFlags[] are copied;
// line pointers are translated to the host bytecode (8-byte Bytecode on host vs 4 on N64).
void pmc_set_partner_evt(int partnerIndex, int kind, u32 evt) {
    wPartner = partnerIndex >= 0 ? &wPartners[partnerIndex] : 0;
    pmc_script.exists = 0;
    if (!wPartner || !kind || !evt) return;
    Evt* s = &pmc_script.evt;
    MEMSET(s, 0, sizeof(*s));
    load_fields(s, PMC_FIELDS_Evt, evt, "evt");
    for (int k = 0; k < 4; k++) s->functionTemp[k] = rd32(evt + 0x70 + 4 * k);
    for (int k = 0; k < 16; k++) s->varTable[k] = rd32(evt + 0x84 + 4 * k);
    Bytecode* first = (Bytecode*)(kind == 1 ? wPartner->update : wPartner->useAbility);
    u32 n64first = rd32(evt + 348);
#define LINE(off) (first + ((s32)(rd32(evt + (off)) - n64first)) / 4)
    s->ptrFirstLine = first; s->ptrNextLine = LINE(8); s->ptrReadPos = LINE(12); s->ptrCurLine = LINE(356);
#undef LINE
    s->callFunction = s->blocked ? (ApiFunc)first[2] : 0;
    s->owner2.npc = wPartnerNpc;
    s->id = wPartnerCurrentScriptID;
    pmc_script.exists = 1;
    wPartnerCurrentScript = s;
}
int pmc_script_state(void) { return pmc_script.exists ? (pmc_script.evt.ptrFirstLine == (Bytecode*)wPartner->update ? 1 : 2) : 0; }

// ---- compare: host state vs an emulator image.  Writes "name.field host emu" lines into rep.
static void w_fields(char* out_img, void* host, const pmc_field* f, u32 a) {
    for (; f->name; f++) {
        u8* d = (u8*)out_img + ((a + f->n64_off) & 0x7FFFFF); const char* h = (const char*)host + f->host_off;
        if (f->kind == PMC_SCALAR || f->kind == PMC_FLOAT) for (int i = 0; i < f->size; i++) d[i] = h[f->size - 1 - i];
        else if (f->kind == PMC_PTR) { void* p; MEMCPY(&p, h, sizeof(p)); u32 v = ptr_to_n64(p);
            // NULL on host = pointer the core does not model (or a real NULL): left as the emulator has it
            if (p && v != 0xFFFFFFFF) { d[0] = v >> 24; d[1] = v >> 16; d[2] = v >> 8; d[3] = v; } }
    }
}
// Write the core state into an N64 image (the caller passes a copy of the emulator image so untouched bytes match)
void pmc_store(u8* out) {
    for (int i = 0; i < NVARS; i++) if (VARS[i].addr)
        for (int k = 0; k < VARS[i].count; k++) w_fields((char*)out, (char*)VARS[i].host + k * VARS[i].host_size, VARS[i].f, VARS[i].addr + k * VARS[i].n64_size);
    if (NPCVAR.addr) w_fields((char*)out, &pmc_partner_npc, PMC_FIELDS_Npc, NPCVAR.addr);
}
// list of compared fields: (var index, field index) flattened; python walks them with these accessors
int pmc_field_count(int var) {
    const pmc_field* f = var < NVARS ? VARS[var].f : NPCVAR.f; int n = 0; while (f[n].name) n++; return n;
}
const pmc_field* pmc_fields(int var) { return var < NVARS ? VARS[var].f : NPCVAR.f; }
void pmc_var_info(int var, u32* addr, int* count, int* n64_size, int* nocompare) {
    pmc_var* v = var < NVARS ? &VARS[var] : &NPCVAR;
    *addr = v->addr; *count = v->count; *n64_size = v->n64_size; *nocompare = v->nocompare;
}

// ---- save / restore of the mutable core state (search). Static collision is shared and not copied.
typedef struct { pmc_var* v; } pmc_dummy_t;
long pmc_state_size(void) {
    long n = 0;
    for (int i = 0; i < NVARS; i++) n += (long)VARS[i].host_size * (VARS[i].cap ? VARS[i].cap : VARS[i].count);
    return n + sizeof(Npc) + sizeof(pmc_script) + sizeof(gWorldNpcList) + 6 * sizeof(void*) + 64;
}
#define SAVEBLK(p, n) do { if (save) MEMCPY(b, (p), (n)); else MEMCPY((p), b, (n)); b += (n); } while (0)
static void pmc_xfer(char* b, int save) {
    for (int i = 0; i < NVARS; i++) SAVEBLK(VARS[i].host, (long)VARS[i].host_size * (VARS[i].cap ? VARS[i].cap : VARS[i].count));
    SAVEBLK(&pmc_partner_npc, sizeof(Npc));
    SAVEBLK(&pmc_script, sizeof(pmc_script));
    SAVEBLK(gWorldNpcList, sizeof(gWorldNpcList));
    SAVEBLK(&wPartner, sizeof(void*)); SAVEBLK(&wPartnerNpc, sizeof(void*)); SAVEBLK(&wPartnerCurrentScript, sizeof(void*));
    SAVEBLK(&D_8010C924, sizeof(void*)); SAVEBLK(&TweesterTouchingPartner, sizeof(void*)); SAVEBLK(&TweesterTouchingPlayer, sizeof(void*));
    SAVEBLK(&pmc_unique_script_counter, 4); SAVEBLK(&pmc_frames, 4); SAVEBLK(&pmc_anim_notify, 4);
}
void pmc_save(char* buf) { pmc_xfer(buf, 1); }
void pmc_restore(char* buf) { pmc_xfer(buf, 0); }
int pmc_flags(void) { return pmc_flag_count; }
void pmc_clear_flags(void) { pmc_flag_count = 0; pmc_goal_trigger = 0; }
int pmc_stub_info(int i, const char** name, int* hits, int* flagged) {
    if (i < 0 || i >= PMC_MAX_STUBS) return -1;
    *name = pmc_stub_names[i]; *hits = pmc_stub_hits[i]; *flagged = pmc_stub_flagged[i]; return 0;
}

// run n frames; inputs[i] = buttons | (u8)stickX << 16 | (u8)stickY << 24
void pmc_run(const u32* inputs, int n) {
    for (int i = 0; i < n; i++) pmc_step(inputs[i] & 0xFFFF, (s8)(inputs[i] >> 16), (s8)(inputs[i] >> 24));
}

// ---------------------------------------------------------------- canonical state + hash (search dedup)
// The canonical state is the N64 big-endian encoding of every included field, concatenated in table order.
// Pointers are encoded as the N64 address they correspond to (stable across processes), unmapped host pointers as 0.
// Excluded: fields whose "var.field" name starts with a prefix given to pmc_canon_exclude (oracle inputs, scratch,
// render-only state, global ids).  The partner script is encoded as (exists, kind, curOpcode, blocked, frameCounter).
#define PMC_MAX_EXCL 96
#define PMC_LIVE_BUTTONS (BUTTON_A | BUTTON_B | BUTTON_Z | BUTTON_C_DOWN | BUTTON_C_LEFT | BUTTON_R | D_CBUTTONS | Z_TRIG)
static char pmc_excl[PMC_MAX_EXCL][64]; static int pmc_nexcl;
static u8* pmc_mask[1024]; // per var (and NPCVAR at NVARS): one byte per field per element
void pmc_canon_exclude(const char* prefix) {
    if (pmc_nexcl < PMC_MAX_EXCL) { int i = 0; for (; prefix[i] && i < 63; i++) pmc_excl[pmc_nexcl][i] = prefix[i]; pmc_excl[pmc_nexcl][i] = 0; pmc_nexcl++; }
    for (int v = 0; v <= NVARS; v++) { if (pmc_mask[v]) free(pmc_mask[v]); pmc_mask[v] = 0; }
}
static int starts(const char* s, const char* p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static void build_mask(int v) {
    pmc_var* var = v < NVARS ? &VARS[v] : &NPCVAR;
    int nf = 0; while (var->f[nf].name) nf++;
    pmc_mask[v] = calloc(nf * var->count + 1, 1);
    char name[256];
    for (int k = 0; k < var->count; k++) for (int i = 0; i < nf; i++) {
        int n = 0; const char* a = var->name; while (*a && n < 200) name[n++] = *a++;
        if (var->count > 1) { name[n++] = '['; int kk = k; char d[8]; int nd = 0; do { d[nd++] = '0' + kk % 10; kk /= 10; } while (kk); while (nd) name[n++] = d[--nd]; name[n++] = ']'; }
        if (var->f[i].name[0]) { name[n++] = '.'; a = var->f[i].name; while (*a && n < 254) name[n++] = *a++; }
        name[n] = 0;
        int ex = var->f[i].kind == PMC_OPAQUE;
        for (int e = 0; e < pmc_nexcl && !ex; e++) {
            const char* star = pmc_excl[e]; while (*star && *star != '*') star++;
            if (!*star) { if (starts(name, pmc_excl[e])) ex = 1; continue; }
            // "VARPREFIX*FIELDPREFIX": every element of vars whose name starts with VARPREFIX, fields starting with FIELDPREFIX
            char vp[64]; int m = (int)(star - pmc_excl[e]); for (int j = 0; j < m; j++) vp[j] = pmc_excl[e][j]; vp[m] = 0;
            if (starts(var->name, vp) && starts(var->f[i].name, star + 1)) ex = 1;
        }
        pmc_mask[v][k * nf + i] = ex;
    }
}
static long canon_var(u8* out, int v) {
    pmc_var* var = v < NVARS ? &VARS[v] : &NPCVAR;
    if (!var->addr) return 0;
    if (!pmc_mask[v]) build_mask(v);
    int nf = 0; while (var->f[nf].name) nf++;
    long n = 0;
    for (int k = 0; k < var->count; k++) {
        const char* base = (const char*)var->host + k * var->host_size;
        for (int i = 0; i < nf; i++) {
            const pmc_field* f = &var->f[i];
            if (pmc_mask[v][k * nf + i]) continue;
            const char* h = base + f->host_off;
            if (f->kind == PMC_PTR) { void* p; MEMCPY(&p, h, sizeof(p)); u32 a = p ? ptr_to_n64(p) : 0;
                out[n++] = a >> 24; out[n++] = a >> 16; out[n++] = a >> 8; out[n++] = a; }
            else for (int j = 0; j < f->size; j++) out[n++] = h[f->size - 1 - j];
        }
    }
    return n;
}
long pmc_canon(u8* out) {
    long n = 0;
    for (int v = 0; v < NVARS; v++) n += canon_var(out + n, v);
    n += canon_var(out + n, NVARS);
    out[n++] = pmc_script.exists; out[n++] = pmc_script.exists ? pmc_script_state() : 0;
    // Script: only live fields.  The game's Evt is reused heap memory and start_script leaves blocked, functionTemp and
    // varTable stale; FETCH clears blocked, and the Lakilester APIs only read functionTemp[1..2] after writing them in
    // the same Call (lakilester.c 687-723) and never use varTable.  So: blocked/functionTemp[1..2] only once the Call
    // has been entered (curOpcode == CALL).
    if (pmc_script.exists) {
        Evt* e = &pmc_script.evt; int incall = e->curOpcode == EVT_OP_CALL;
        u32 w[6]; int nw = 0;
        w[nw++] = e->curOpcode | (incall ? e->blocked << 8 : 0) | (e->curArgc << 16);
        { u32 b; MEMCPY(&b, &e->frameCounter, 4); w[nw++] = b; }
        w[nw++] = (u32)(e->ptrNextLine - e->ptrFirstLine);
        int ua = incall && pmc_script_state() == 2;   // only UseAbility uses functionTemp
        w[nw++] = ua ? e->functionTemp[1] : 0; w[nw++] = ua ? e->functionTemp[2] : 0;
        for (int k = 0; k < nw; k++) { out[n++] = w[k] >> 24; out[n++] = w[k] >> 16; out[n++] = w[k] >> 8; out[n++] = w[k]; }
    }
    out[n++] = wPartner ? (u8)(wPartner - wPartners) : 0xFF;
    // gGameStatus.prevButtons[0] is the only cross-frame input state that is live (update_input: pressed = cur ^ prev);
    // only the button bits that compiled code tests are kept (stick bits feed StickExtreme* / heldButtons only, which
    // are dead: see DESIGN.md "Canonical state").
    { u32 pb = gGameStatus.prevButtons[0] & PMC_LIVE_BUTTONS; out[n++] = pb >> 24; out[n++] = pb >> 16; out[n++] = pb >> 8; out[n++] = pb; }
    // gGameStatus.frameCounter is read only by footstep sounds and by update_player_blink while blinkTimer > 0
    // (77480.c:905, curAlpha, which collision_check_player_intersecting_world reads): keep its parity then.
    out[n++] = gPlayerStatus.blinkTimer > 0 ? 1 + (gGameStatus.frameCounter & 1) : 0;
    return n;
}
static u8 pmc_canon_buf[1 << 16];
u64 pmc_hash(void) {
    long n = pmc_canon(pmc_canon_buf);
    u64 h = 1469598103934665603ULL;
    for (long i = 0; i < n; i++) { h ^= pmc_canon_buf[i]; h *= 1099511628211ULL; }
    return h;
}
long pmc_canon_size(void) { return pmc_canon(pmc_canon_buf); }
// debugging: which (var, element, field) produced canonical byte offset off (-1 if past the variable fields)
int pmc_canon_locate(long off, int* var, int* elem, int* field) {
    long n = 0;
    for (int v = 0; v <= NVARS; v++) {
        pmc_var* x = v < NVARS ? &VARS[v] : &NPCVAR;
        if (!x->addr) continue;
        if (!pmc_mask[v]) build_mask(v);
        int nf = 0; while (x->f[nf].name) nf++;
        for (int k = 0; k < x->count; k++) for (int i = 0; i < nf; i++) {
            if (pmc_mask[v][k * nf + i]) continue;
            int sz = x->f[i].kind == PMC_PTR ? 4 : x->f[i].size;
            if (off < n + sz) { *var = v; *elem = k; *field = i; return 0; }
            n += sz;
        }
    }
    return -1;
}
