# pmcore: a lifted core of Paper Mario (N64, JP 1.0) overworld physics

The goal is the same one ratnes has for the NES: settle questions like "can this clip happen" by exhaustive search
and machine-checked bounds instead of guess and check. We do **not** formalize the console. pmcore is a host-native,
bit-exact **lifted core**: the decomp's own matching C for one overworld frame, compiled for x86-64. It runs on a state
lifted from the game's RAM, and we validate it frame by frame against the emulator.

Rough correspondence with ratnes:

| ratnes | pmcore |
|---|---|
| full machine `Nes::cycle` (proved total) | the game in mupen64plus (the reference, untrusted but authoritative) |
| R1: lifted "game program without PPU" machine, *proved* equivalent | `pmcore.so`: decomp C for the overworld step, *tested* equivalent (bit-exact on every compared field, every frame of the validation routes) |
| search: untrusted, results replayed on the full machine | Phase 2 search: untrusted, every result replayed in the emulator |
| R3 `liftcheck` + `.rlft` certificates | Phase 3: small independent checker for enumeration / interval certificates against pmcore |

The big difference is the trust base. ratnes proves R1 equivalent to the console. Our equivalence is established by
testing against an emulator, which is itself only tested against hardware. See ROADMAP.md, "Trust base".

## 1. Layout

```
pmcore/
  DESIGN.md ROADMAP.md progress.md
  decomp_include/   copy of decomp include/ with 4 host patches (below)
  host/             prelude.h, pmcore.c (frame driver, mini EVT runner, loader/comparator, save/restore, canon/hash),
                    globals.c, sys.c, stubs.c (generated), fields.h (generated), inc/ (generated id headers)
  build/            build.sh, cc.sh (host), cc32.sh (o32-layout build used only for DWARF), files.txt, objects, pmcore.so
  tools/            emulib.py (emulator side), record.py (route recorder), pmcore.py (ctypes binding + recording reader),
                    validate.py, test_determinism.py, bench.py, layout.py, gen_fields.py, gen_stubs.py, gen_sprite_ids.py
  work/             jp_addrs.json, route metadata (*.meta.json). Raw RAM recordings live only in /dev/shm/pmcore.
```

## 2. What is compiled (unmodified decomp sources)

`build/files.txt`: `7BB60.c 77480.c 7E9D0.c 7B440.c collision.c npc.c npc_collision.c world/partners.c
world/partner/lakilester.c 43F0.c world/actions.c world/action/{idle,walk,jump,land,misc,spin,hammer,step_up,slide,
spin_jump,tornado_jump,knockback,hit_fire,hit_lava}.c world/surfaces.c input.c os/guMtxXFMF.c os/guRotate.c sprite.c
trigger.c os/{sins,coss,sqrtf}.c`, plus the six `bss/*.c` ordering files and `host/ultra_asm.c` (C transcriptions of the
asm-only libultra `guNormalize`, `guMtxIdentF`, `guMtxCatF`, `guTranslateF`, same single-precision operation order).
Phase 2 added sprite.c (player animation interpreter: hammer end timing is internal now), trigger.c (goal detection),
guRotate/ultra_asm (entity hit points in `test_ray_entities` were garbage before: the gu functions were flagged stubs).
These cover:

- the player: `update_player`, input, `phys_update_standard` / action-state dispatch, every listed action, the
  floor/wall/ceiling raycasts (`player_raycast_*`, `collision_main_*`), `player_update_sprite` (facing, flip yaw),
  `handle_floor_behavior`, and the OOB fall/respawn (`timeInAir > 100 || y < -2000`, 77480.c);
- collision: `test_ray_colliders`, the triangle tests, entity boxes (`test_ray_entities`), and every `npc_test_move_*`
  / `npc_raycast_*`;
- the partner: `_use_partner_ability` (the command state machine, run as the frame's worker), `partner_flying_*`
  following, `update_npcs` (world collision, gravity, snap for the partner Npc), and all of lakilester.c (Update,
  UseAbility: mount, ride, dismount, forced end; `update_riding_physics`, `apply_riding_static_collisions`);
- the game's own math: `atan2` with `sAtanFactors`, `sin_cos_rad` via libultra `sins`/`coss` tables, `clamp_angle`,
  `dist2D`, `rand_int`/`advance_rng`, and `sqrtf`, which is IEEE `sqrt.s` on the VR4300 and `sqrtss` on the host
  (both correctly rounded).

Patches to the decomp headers. They are all in `decomp_include/` and all marked `pmcore`:
1. `PR/ultratypes.h`: `s32`/`u32` are `int`/`unsigned int` under `PMCORE_HOST`. They are `long` in the decomp, which
   is 8 bytes on LP64 and would silently change integer overflow semantics.
2. `evt.h`: `Bytecode` is `long` on the host, so that EVT script arrays can hold host pointers. They are never
   interpreted as N64 bytecode.
3. `include_asm.h`: no MIPS asm on the host. Asm-only functions stay undefined and would be link errors if used.
4. `npc.h`: the anonymous `EnemyDetectVolume` struct gets a tag, so that the host can forward-declare it.

Generated headers that the asset build would normally produce:
- Sprite and animation ids come from the decomp's own `tools/splat_ext/{player,npc}_sprite_names.yaml`. Player
  `ANIM = sprite<<16 | index`, and a sprite with `has_back` takes the next index. NPC `ANIM = sprite<<16 | palette<<8 |
  index`. These were checked against RAM: `Mario1_Idle/Walk/Run/BeforeJump/Jump/Fall` = 0x10002/4/5/6/7/8,
  `MarioW2_RideLaki` = 0x8000E, `WorldLakilester_Still/Idle/Walk` = 0x80000/1/5. Anim ids matter: `get_player_back_anim`
  and the facing code compare sprite indices.
- `ld_addrs.h`: ROM and VRAM symbols get dummy storage. `dma_copy` and overlay loading are stubbed.

Linking: `-Wl,-Bsymbolic` is required. Without it, the decomp's `atan2(f32,f32,f32,f32)`, `sqrtf` and so on are
interposed by libm's versions once the library is loaded into Python. That was the first bug found by validation.

## 3. The frame (`pmc_step`, host/pmcore.c), in the game's JP order

```
render(k-1) side effects   render_player_model (SPRITE_REDRAW clear, renderMode, prevAlpha),
                           npc_get_render_yaw for each visible NPC (renderYaw, isFacingAway, turnAround...)
step_game_loop (JP):       gGameStatus.frameCounter++, gPlayerData.frameCounter += 2, update_input (ContPadData)
update_workers:            _use_partner_ability
update_triggers:           trigger.c over the loaded trigger list; an activation is a goal (the bound script is not run)
update_scripts:            mini EVT runner for the partner script (Call/Return/End semantics of evt.c / script_list.c,
                           including isInitialCall, BLOCK/DONE1/DONE2/FINISH and frameCounter/timeScale)
state_step_world:          update_npcs (partner only) -> update_player
```

The render side effects are applied at the *start* of step k. The emulator snapshot for frame k is taken after
update(k) and before render(k), so render(k-1) falls between the two snapshots.

## 4. State

The state is everything the compiled code reads that another frame wrote. It is loaded from an emulator RDRAM image
by a generic DWARF-driven converter. The host layout comes from the x86-64 build. The N64 layout comes from a 32-bit
o32-like build of the same files (`-m32 -malign-double -malign-data=abi -fno-toplevel-reorder`). Members are matched
by name path. `tools/gen_fields.py` writes `host/fields.h`, with one flattened field table per struct.

Pointers go through a region map from N64 address ranges to host objects. Unmapped pointers become NULL, and a NULL
host pointer is never written back. For example, the vertex range overlaps the collider and triangle arrays in the
collision heap, so it is registered last.

Included (`VARS[]` in pmcore.c, about 12 KB of host state):
- `gPlayerStatus`, `gCollisionStatus`, `gPartnerStatus`, `gPlayerData`, `gPlayerSpinState`, the spin history, and the
  `gGameStatus` input and player-mirror fields;
- the partner Npc (heap) and the partner's EVT script. The script carries `functionTemp[]`, `varTable[]`, line
  position, `blocked` and frameCounter; UseAbility keeps state in `functionTemp[1..2]`;
- partners.c BSS: the command state machine including the function-static `PartnerCommand`, `gPlayerMoveHistory[40]`
  and its index, follow state, tether distance, `wSavedPartnerPos*`, move goals;
- lakilester.c overlay BSS (MountState, AbilityState, LockingPlayerInput, ...), the engine1_pre_bss scalars
  (PrevPlayerDirection, PlayerRunStateTime, PlayerNormalYaw/Pitch, JumpedOnSwitch*, StepUpLastYaw, ...), and the
  actions.c data (PrevPlayerCamRelativeYaw, LastMidairPlayerVelY, ...);
- input.c statics (StickExtreme*, StickRetrigger*), `ContPadData`;
- camera: `gCameras[4]`, `gCurrentCameraID`, `gCurrentCamID`. These are held constant in the core; see oracles;
- static world: `gCollisionData` (colliders, triangles, vertices, AABBs) and the entity list (pos, effectiveSize, aabb,
  inverseTransformMatrix, flags), loaded once.

**JP addresses** (`tools/layout.py` → `work/jp_addrs.json`). The JP symbol_addrs.txt names only a few of these
variables. The others are placed by per-file data/BSS layout from the o32 build, anchored per (file, section) by one
of three things: a JP symbol_addrs name; a byte-pattern match of the file's initialized data in RAM
(`GravityParamsStartJump`, `sAtanFactors`, `StatusBarSPIncrementOffsets`, ...); or a US-address name `D_XXXXXXXX`
plus the US→JP delta of the region. The deltas come from sections that have both: engine1 data +0x190, engine1 BSS
+0x1C0, main -0x20.

Rules confirmed on RAM:
- KMC GCC places function-local statics *before* the file's BSS. Example: `PartnerCommand` is at 0x8010CEF0, just below
  `PartnerCommandState`.
- The lakilester overlay is at 0x802BD100 with ROM size 0x2D90. Its .data (EVS_ TakeOut/Update/UseAbility/PutAway =
  0x802BFDF0/E10/E2C/E48) is followed by BSS at 0x802BFE90. Checked by watching AbilityState go 40, 41, 100..104, 1 and
  MountState go 0, 1, 2 at C-down.

**Excluded**, and why that is safe for the questions we ask:
- rendering, audio, effects, sprite rasters, HUD and menus. Their only effects on game state are the render side
  effects above, which are modeled. `check_input_open_menus` is not modeled, so START, C-left and C-right are not in
  the input space (see ROADMAP);
- RNG (`gRandSeed`, `gGameStatus.nextRNG`): advanced by unmodeled systems every frame. Inside the core it only feeds
  flower-trail effects (npc.c, surfaces.c), never physics state. Not compared, not canonical;
- surfaces.c statics: effect selection only; surfaces.c writes no player or partner state;
- scratch globals that are written before every read: `NpcHitQuery*`, which is read only right after a hit, and
  `gCollisionRay*`/`Point*`/`Normal*`;
- `D_800F7B4C`, a render-only counter in `appendGfx_player`;
- `wPartnerCurrentScriptID`: a global counter shared with map scripts. Only equality with the script's id is used;
- all scripts other than the partner's, and triggers, encounters, other NPCs, item entities and moving models.

**Interactions that invalidate the core in a room.** These must be checked per room before trusting a search result
there. Each is flagged by a counted stub or shows up as a validation divergence:
1. loading zones and other `update_triggers` (bound floor/wall scripts, e.g. the sam_10 exit at frame 856, which sets
   PA_FLAG_CHANGING_MAP);
2. map scripts that watch the player and freeze input or move Mario: the kzn_18 Putrid Piranha sentinel cutscene
   (y ≤ 100, x ≥ 100) disables input at ice/kzn frame 283 / leg 60;
3. NPCs: talk/interact prompts (arn_07 frame 39: `interactingWithID`), enemy encounters and battles, NPC-player
   collision pushes (`npc_do_player_collision` of non-partner NPCs), NPC raycasts that would change
   `NpcHitQueryColliderID` before a stale read;
4. moving or scripted colliders: `update_collider_transform`, parented models, platforms, falling floors. The
   collision world is loaded once, so `get_model_from_list_index` / `guMtx*` stubs are flagged;
5. entities that change: blocks hit, switches, springs, item boxes, hidden panels. Entity update is not run;
6. hazards whose reset lists are not loaded: lava/spikes `get_lava_reset_pos`, `subtract_hp`;
7. tweesters, spinning flowers, munchlesia, parasol (flagged stubs), and Peach;
8. camera behavior that changes `curYaw` (zones, scripted pans). The stick-to-world mapping uses
   `gCameras[0].curYaw`, and the camera is held constant;
9. partner switching or put-away (`set_time_freeze_mode`, other partners' init are flagged stubs), badges
   (`is_ability_active` returns 0: the loader assumes nothing is equipped).

A flagged stub firing during a search marks the state as **outside the model**. Such states must not be expanded
or counted as reachable or unreachable, only reported.

**Phase 2 additions to the state and the frame** (details in the sections below):
- *sprite animation* (sprite.c, unmodified): `CurPlayerAnimInfo[3]`, `MaxPlayerSpriteComponents`, the component blocks
  (heap, `(n+1)` pointer list + `n` SpriteComponents, state), and the static `PlayerSprites[13]` data (lifted once: header
  words with 32-bit host pointers in `MAP_32BIT` memory because sprite.c casts u32 words to pointers; anim lists as host
  pointer arrays; all command lists of a sprite as one byte-swapped u16 block registered as a pointer region, so
  `readPos` translates). JP addresses found in RAM: `PlayerSprites` 0x80113098, `CurPlayerAnimInfo` 0x801130D8 (same
  order as US). NPC sprite and render entry points of sprite.c are made local (objcopy), so NPC sprites stay stubs.
- *triggers* (trigger.c, unmodified): the trigger list is read from RAM (`gCurrentTriggerListPtr`, JP 0x8015E310), every
  trigger gets the host `onActivateFunc` that records a goal. `update_triggers` runs between the partner worker and the
  scripts (JP order). `should_collider_allow_interact` is trigger.c's own now.
- *camera* (not run; checked invariant): zone collision (`gZoneCollisionData`, JP 0x800D91B0) and every zone's
  `CameraControlSettings` are loaded. In CAM_UPDATE_FROM_ZONE the yaw is `curYaw = prevRig.boomYaw*(1-a) +
  nextRig.boomYaw*a + D_800A08E0` (cam_mode_zone_interp.c:902-941); boomYaw is set from the settings' points only for
  control types 0, 4, 6, not at all outside map changes for 2 and 3, and from the target position for 1 and 5.
  Preconditions at load (`pmc_cam_pre`): update mode 3, no followPlayer / pan, curYaw = prevRig = nextRig boomYaw = 0,
  D_800A08E0 (JP 0x8009E6F0) = 0. Per step (`pmc_cam_check`): the zone the camera would sample (below targetPos + 10,
  cam_mode_zone_interp.c:690) must have constant boomYaw 0 or no settings. sam_10: all 23 zones pass (type 6, yaw 0).
  kzn_18: zones 0-5 pass; zone 6 has an invalid settings pointer and is out of the model. On every recorded frame of
  every route the emulator's curYaw is exactly 0.0. The other camera reads of the core (mtxPerspective in the partner
  visibility test, targetScreenCoords in a camera-rate helper) feed only render or camera-only state.
  Camera shake (exec_ShakeCam1/X) only writes `mtxViewShaking` and a flag: not flagged any more.
- *action overlay BSS*: `HammerHit` (hammer.c, JP 0x802B6E90, found by pattern search during a hammer), slide.c and
  misc.c BSS (same VRAM, JP = US address). Loaded from RAM, saved, canonical, not compared (the overlays share VRAM).
  These were missing in Phase 1: free runs were exact, but restore-then-step after a hammer was not.
- camera-only helpers `D_8010C9B0` (JP 0x8010CB70) and `PlayerYInterpUpdateDelay`: saved, not canonical.

**Goals (terminal states of a search):** a trigger activation (from the live list, so exits bound by `Ref()`, by name
or by number are all covered: cf. exitfix/missed_exits.json), and per-room scripted watchers from the map source. The
only one in the rooms used: kzn_18 Putrid Piranha sentinel (npc.c:98-107; bound while GF_KZN18_IntruderAlert is
false): `GetPlayerPos` truncates to int, the idle script fires when (s32)y <= 100 and (s32)x >= 100, checked at the
start of the next frame's scripts, so the goal is the state after the frame in which the predicate first holds. Checked
on the routes: ice trigger 2 (deilie, pra_01) fires at frame 856 = the emulator's divergence frame; the sentinel
predicate first holds after frame 282 (kzn_comm) / 59 (kzn_leg), one frame before the emulator disables input. (kzn_18
Kolorado's watchers exist only below story 34.)

**Oracles in Phase 1 validation** (Phase 2: neither is used any more; the animNotify oracle is gone, the camera is
held constant under the checked invariant above):
- *animNotifyValue*: the sprite animation system's "animation finished" signal is taken from the emulator for the
  current frame. Only the hammer (and Peach, slide, parasol, munchlesia) actions read it. Without the oracle the ice
  and leg-clip routes are still exact (no hammer). The community setup diverges where the hammer ends (frame 244).
  The Phase 2 fix is to compile the decomp's player-sprite animation interpreter against sprite data lifted from RAM.
- *camera*: `gCameras` can be copied from the emulator before each step. None of the routes needs it: they are
  bit-exact with the camera held at its frame-0 value (`--nocam`).

## 5. Float semantics

- VR4300 FPU single precision, IEEE 754, round-to-nearest-even (the game never changes FCSR rounding), no FMA (MIPS III
  has no fused multiply-add; `madd.s` is MIPS IV). Host: SSE2 scalar (`-msse2 -mfpmath=sse` on x86-64 is the default),
  `-ffp-contract=off` (no FMA contraction), `-fno-fast-math`, `-fno-builtin` (libm builtins could constant-fold
  differently or interpose), and `-O2` (allowed: GCC does not reassociate float ops without fast-math).
  Double-precision literals (`0.5 - x` in `round`, `3.051851e-05` in sin/cos, `0.8` in Tweester) are evaluated in double
  on both. GCC may narrow `(float)((double)a op (double)b)` to a float op for + - * / sqrt, which is exact because
  53 ≥ 2·24+2.
- Denormals: libultra boots the FPU with FCSR FS (flush to zero). mupen64plus executes COP1 on the host FPU and, as far
  as we know, does not emulate FS. The core matches the emulator: no FTZ/DAZ. This is **one known emulator-vs-console
  gap**. Phase 2 measured it with the MXCSR flags per step: denormal operands are common (Laki's
  `partnerNpc.planarFlyDist` decays into denormals while he hovers; e.g. ice frames 231+, kzn_comm 251+), and the
  emulator holds the same denormals (those frames are bit-exact). The search counts such states
  (`console_gap_denormal_states`) and keeps them in the model, since the model is the emulator; invalid operations
  (MXCSR IE) mark a state out of the model.
- float → int: C casts become `trunc.w.s` on MIPS and `cvttss2si` on x86, which agree for in-range values. Out of range,
  the VR4300 raises an unimplemented-operation exception (the game would crash) and x86 returns 0x80000000. Treat any
  out-of-range conversion as outside the model (Phase 2 check).
- Integer: two's complement wrap on both, with s32 forced to 32 bits (patch 1). Integer division by zero traps on x86
  but not on MIPS. No division in the compiled paths has a zero divisor in the validated states.
- The game's own tables and functions are used: `sAtanFactors` atan2, the libultra `sins`/`coss` table, `sqrtf`, and
  `rand_int`. Nothing is replaced by host libm.

## 6. Canonical state and hashing (dedup)

`pmc_canon()` writes the N64 big-endian encoding of every included field, in field-table order. Excluded fields are
listed in `pmcore.py: CANON_EXCLUDE` (oracle and external state, scratch, render-only, global ids, RNG, play-time
counters). Pointers are encoded as the N64 address they stand for, so the encoding is stable across processes and
runs. The partner script is encoded as (exists, kind, opcode, blocked, frameCounter, functionTemp[4], varTable[16],
line index, argc/loop/switch depth). `pmc_hash()` is 64-bit FNV-1a over those 4,474 bytes. Equal canon bytes mean
equal futures under the model: every field the core reads that some frame wrote is included, and everything excluded
is never read before being written.

**Phase 2 liveness pass.** Excluded as dead, with the reason (the search depends on these being right, and
tools/test_canon.py checks them by result: random values in all of them, 4 more frames, canonical bytes unchanged):
- raw pad `ContPadData` (rewritten before update_input reads it);
- `StickExtreme*`, `StickRetriggerState*` (they only decide the stick "button" bits; no compiled code tests
  BUTTON_STICK_*, and whole-word button reads exist only in update_input's hold logic and in copies);
- the per-frame copies `gGameStatus.stickX/Y/cur/pressed/heldButtons`, `gPlayerStatus.stickAxis/cur/pressed/held`,
  `gPartnerStatus.stickX/Y/cur/pressed/held` (rewritten unconditionally at the start of update_input,
  update_player_input and _use_partner_ability, before any read in the frame);
- the input history buffers and `inputBufPos` (written, never read), `heldButtons`, `holdRepeat/DelayCounter`;
- render-only sprite outputs (`curRaster`, `curPalette`, positions, rotations, scales, imgfx index), `CurPlayerSpriteIndex`,
  `gGameStatus.backgroundXOffset`;
- `gGameStatus.prevButtons[0]` is kept, masked to the buttons compiled code tests (A, B, Z, C-down, C-left, R);
- `gGameStatus.frameCounter` is read only by footstep sounds and by the blink (curAlpha, which a push-collision check
  reads): its parity is kept while `blinkTimer > 0`;
- the rest of `gGameStatus` is now included (it was excluded wholesale in Phase 1); fields the core never writes are
  constant during a search and cost nothing.
With these, `canon(core) == canon(emulator)` on all 856 ice frames.

`test_determinism.py` checks three things:
- two runs give the same hash sequence;
- 856 distinct states on the ice route;
- canon(core after free run) == canon(core loaded from the emulator) on every frame of the ice route (see
  progress.md).

For the search, use the full canon bytes (or a 128-bit hash) as the set key, not the 64-bit hash. A collision could
merge different states and make an impossibility claim unsound.

## 7. Validation harness

- `tools/record.py <route>`: replays a real-input route in the emulator (:270, /dev/shm/pmcore). For every game frame
  (a `gGameStatus.frameCounter` change) it stores the controller input that was active and the RAM regions: main,
  engine1 and engine2 data/BSS, the action and partner overlays, the script list, and a heap window. The format is
  xor-delta + zlib. Frame 0 is a full 8 MB image. Buttons are converted from the mupen64plus plugin layout to
  `OSContPad.button` by swapping the two bytes.
- `tools/validate.py <route> free|step [--nocam] [--noanim]`.
  - `free`: load frame 0, run the core on the recorded inputs, and compare every frame field by field, bit for bit.
    The fields are all fields of all included variables (about 5,000) except the documented exclusions.
  - `step`: reload from emulator frame k-1 before each step. This tests the loader and the completeness of the lifted
    state.
- Results are in progress.md and the final report.
