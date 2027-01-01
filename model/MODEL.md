# The Paper Mario overworld frame as a transition system (Phase 4)

This is the mathematical model that the Phase 4 invariants are stated against. It says what a *state* is, what an
*input* is, what one frame does to a state, and which parts are abstracted. The object of study is always
`pmcore.so`, the lifted core (DESIGN.md), and through it the game. The model is a **projection** of pmcore: every
statement proved here is a statement about pmcore's frame function restricted to the fields named below, and it holds
for the game only as far as the trust base (section 7) does.

Game: Paper Mario (N64), JP 1.0. Rooms: kzn_18 Boss Antechamber (Mt. Lavalava, lower level, box o434), sam_10 Shiver
Mountain Peaks (Ice Staircase Skip).

## 1. The transition system

    M = (S, Σ, δ, Init)      δ : S × Σ → S ∪ {⊤_goal, ⊤_out}

- `S`: the pmcore state (section 2), about 12 KB of host state; its canonical encoding (DESIGN §6, 4,474 bytes) is the
  state identity. Two states with the same canonical bytes have the same future under every input sequence.
- `Σ`: one frame of controller input (section 3).
- `δ`: `pmc_step` (host/pmcore.c), one game frame in JP order (section 4).
- `⊤_goal`: a trigger activation or a scripted watcher fired (loading zone, Putrid Piranha sentinel): the state leaves
  the overworld model and the search stops there.
- `⊤_out`: out of the model: a flagged stub fired, an FPU invalid operation, the camera invariant failed (SEARCH.md).
- `Init`: a set of states lifted from emulator RAM (recordings) or derived from them by real input.

An **invariant** is a set `I ⊆ S` with `Init ⊆ I` and `δ(I × Σ) ⊆ I ∪ {⊤_goal}` (inductive) that excludes the bad
states. Section 5 gives the form of the invariants, section 6 the projection that makes them checkable.

## 2. State vector

The state is everything the compiled code reads that an earlier frame wrote (DESIGN §4; checked by
tools/test_canon.py). For the overworld step the fields that matter, grouped:

**Player** (`gPlayerStatus`, `gCollisionStatus`, the 7B440/7BB60/77480 statics):
- position `pos = (x, y, z)` (binary32), `lastGoodPos`, `pushVel` (always 0 in the rooms used: it is zeroed at the end
  of every `update_player` and only set by map scripts), `overlapPushAmount` / `overlapPushYaw`;
- `actionState` (0..38, `ACTION_STATE_*`), `prevActionState`, `actionSubstate`, `flags` (PS_FLAG_JUMPING / FALLING /
  FLYING / INPUT_DISABLED / NO_STATIC_COLLISION / MOVEMENT_LOCKED / CUTSCENE_MOVEMENT ...), `animFlags`
  (PA_FLAG_SPINNING, RIDING_PARTNER, ...);
- speed state: `curSpeed`, `runSpeed` (4.0), `walkSpeed`, `targetYaw`, `heading`, `curYaw`, `spriteFacingAngle`;
- vertical state: `gravityIntegrator[4]`, `timeInAir`, `peakJumpTime`, `jumpFromPos/Height`, `LastMidairPlayerVelY`;
- timers: `blinkTimer`, `moveFrames`, `inputDisabledCount`, the spin state `gPlayerSpinState` (speed, rate, timers);
- `enableCollisionOverlapsCheck`, `colliderDiameter` (26), `colliderHeight` (37);
- collision results written every frame and read later in the same or next frame: `curFloor`, `lastTouchedFloor`,
  `curWall`, `pushingAgainstWall`, `floorBelow`;
- the player sprite animation state (sprite.c: `CurPlayerAnimInfo`, component blocks), because the hammer and a few
  other actions end on the animation's "finished" signal;
- `HammerHit` (hammer.c BSS) and the slide/misc action BSS.

**Partner (Lakilester)**:
- the partner `Npc`: `pos`, `moveToPos`, `yaw`, `moveSpeed`, `jumpVel`, `jumpScale`, `duration`, `planarFlyDist`,
  `flags` (collision, flying, gravity), `collisionChannel`, `curFloor`;
- partners.c BSS: `wPartnerFollowState` (0, 1/3, 2, 5, 15, 50), the circular **move history**
  `gPlayerMoveHistory[40]` (x, y, z, isJumping), its write index `gPlayerMoveHistoryIndex` and read index
  `D_8010CFBC`, `wPartnerTetherDistance`, `wSavedPartnerPos`, `D_8010CFC4`/`CA`/`CE`/`CC`, `wPartnerMoveTime`,
  the command state machine (`PartnerCommand`, `PartnerCommandState`);
- lakilester.c BSS: `AbilityState` (RIDE_STATE_BEGIN 40, DELAY 41, MOUNT_1..4 100..103, START_RIDING 104, RIDING 1,
  DISMOUNT_1..3 = 3..5, FINISH_1/2 = 10/11), `MountState`, `LockingPlayerInput`, `PlayerCollisionDisabled`,
  `MountingDeltaY`, `PlayerBounceOffset`;
- the partner's EVT script (Update, UseAbility, PutAway): line position, `functionTemp[]`, `varTable[]`, blocked flag.

**World** (read only inside a room): `gCollisionData` (colliders, triangles with precomputed edges `e13 e21 e32` and
normals, vertices, AABBs), the entity list, the trigger list, zone collision and camera settings. In kzn_18 the
relevant static world is 48 colliders / 306 triangles (`proof/data/kzn18_world.txt`); o434 (collider 20) is 14
vertical two-sided quads, y 25..125, each split into two triangles along the diagonal from the bottom of its first
vertex to the top of its second (this diagonal is "the seam" below).

**Camera**: `gCameras[0].curYaw` feeds the stick-to-world mapping. In both rooms it is held at 0.0 under a checked
invariant (DESIGN §4, camera; `pmc_cam_check` every step).

**RNG**: `gRandSeed` / `nextRNG` is advanced by unmodelled systems and in the core only feeds effect selection; no
physics field depends on it (DESIGN §4). It is not in the state.

**Counters**: `gGameStatus.frameCounter` (its parity only, while blinking), `gPlayerData.frameCounter` (play time, not
read by physics).

## 3. Input alphabet

One frame of input is `(stick_x, stick_y, buttons)`, `stick_x, stick_y ∈ [-128, 127]` (s8),
`buttons ⊆ {A, B, Z, C-down, R}` (START, C-left, C-right open menus, which are not modelled; L is unused in the field).
- `update_input` (input.c:84-113) removes a 4-unit deadzone per axis: `s' = s - 4·sign(s)` clamped at 0 across zero.
  All partner and ability code reads only these processed values. The processed pair is in [-124, 123]², and on a real
  controller in roughly [-76, 76]².
- `player_input_to_move_vector`: magnitude `m = dist2D(0, 0, x', -y')` clamped at 70 and angle
  `θ = atan2(0, 0, x', -y') + curYaw` (the game's table atan2, 43F0.c).
- **Exact stick classes** (Phase 2): two raw sticks are identified for a frame iff they give the same processed pair
  (and the same digital stick bits, which no compiled code reads). R = 80: 153² = 23,409 classes. Merging classes
  further is done only by result (identical canonical successor), so it is exact.
- In the interval lemmas the stick enters through its effect: the live-in move yaw `θ ∈ [0, 360]` and speed
  `v ∈ [0, v_max]` of `collision_main_lateral` (section 4.2) cover every class at once, with `v_max` = 8.6 on the ground
  and 4.0 in the air (below).
- Buttons are a finite split. The model alphabet presses at most one button per frame; chords are not covered.

## 4. One frame: δ = pmc_step

In the game's JP order (DESIGN §3):

    1. render(k-1) side effects      render_player_model, npc_get_render_yaw (renderYaw, facing flags)
    2. step_game_loop                 frameCounter++, update_input (deadzone, pressed/held, prevButtons)
    3. update_workers                 _use_partner_ability (partners.c): the partner command state machine
    4. update_triggers                trigger.c: an activation is ⊤_goal
    5. update_scripts                 the partner EVT script (Update: follow; UseAbility: mount / ride / dismount)
    6. state_step_world               update_npcs (the partner Npc: world collision, gravity, floor snap)
                                      update_player (77480.c)

### 4.1 update_player (77480.c:607)

    update_partner_timers
    OOB respawn      if timeInAir > 100 or y < -2000: pos := lastGoodPos (and the partner, if riding)
    update_player_input, update_player_blink
    if   flags & NO_STATIC_COLLISION:  phys_update_action_state; collision_main_lateral       (riding: set by the mount)
    elif actionState != HIT_LAVA:     phys_update_standard
    else                              phys_update_lava_reset
    handle_floor_behavior, player_update_sprite, mirror pos into gGameStatus
    (menus, prompts, pulse stone, i-spy: not modelled / no effect), pushVel := 0

    phys_update_standard (77480.c:714):
      check_input_use_partner        C-down, input enabled, actionState <= RUN  ->  partner_use_ability (mount)
      phys_update_action_state       the action's update function (world/action/*.c): state changes, speeds,
                                     jump start, spin, hammer, land -> idle, ...
      if JUMPING and not FLYING:     phys_update_jump       (vertical)
      if FALLING and not FLYING:     phys_update_falling    (vertical; may call phys_player_land)
      check_input_midair_jump
      if actionState != SLIDING:
          collision_main_lateral     (section 4.2: the only writer of pos.x / pos.z on foot in the rooms used)
          collision_check_player_overlaps   (only if overlapPushAmount != 0: never in these rooms)
          collision_main_above
          phys_main_collision_below  (floor snap, step down, falling)

### 4.2 collision_main_lateral (7BB60.c:496): the lateral transition

Branch structure, by action state (what happens to `(pos.x, pos.z)`):

| action state | lateral effect |
|---|---|
| CUTSCENE_MOVEMENT flag | `add_vec2D_polar(curSpeed, heading)`, no collision (scripts only) |
| STEP_UP | one 4-direction push (needs a floor step >= 6 above: none in o434) |
| RIDE (partner != Bow) | none: Mario's position is written by the Lakilester code |
| SPIN_POUND, TORNADO_POUND | `pos += pushVel` (= 0), push only if pushVel != 0: none |
| HAMMER | `pos += pushVel` (= 0); one wall test into locals; push only if pushVel != 0: none |
| LAND, STEP_DOWN_LAND, TORNADO_JUMP, SLIDING, HIT_FIRE, HIT_LAVA, PARASOL, SPRING, LANDING_ON_SWITCH | none |
| every other state (IDLE, WALK, RUN, JUMP, FALLING, SPIN, LAUNCH, ...) | the **default branch** below |

Default branch (not FLYING):
1. Live-in yaw and speed. If input is not disabled: stick vector `(θ_s, m)` from `player_input_to_move_vector`, scaled
   by 1/32 (and 1/4 on the ground, x1.5 for LAUNCH) unless spinning; plus the current velocity `curSpeed` along
   `targetYaw`; `yaw = atan2(0, 0, X, Z)`, `speed = sqrt(X² + Z²)`, clamped at runSpeed in the air. Bounds used:
   speed <= 70/32/4 + 4·2.0 < 8.6 on the ground (spin doubles curSpeed), <= runSpeed = 4 in the air.
2. `pos += pushVel` (= 0).
3. A wall test along `targetYaw` into locals (its result only feeds `curWall`).
4. If speed == 0: one 4-direction push `collision_check_player_intersecting_world(0, 0, ·)` (the standing frame), end.
5. Move: `player_test_move_with_slipping(speed, yaw)` (split 4 + (speed - 4) when speed > 4): two rays along yaw at
   heights y+10.01 and y+27.75 (ground) or y+0 and y+27.75 (air), length speed + 13; on a hit the move stops 13 short
   of the wall along the ray, plus half of the tangential part of the move.
6. Two length-0 lateral overlap tests along `yaw ± 35°` (one ray each, length 13, at y + 10.582 on the ground, y + 1 in
   the air), on copies of the moved point. The code then keeps the copy of a test that did **not** hit (7BB60.c:720-731),
   which equals the moved point (length 0 adds nothing when there is no hit). So: moved point if at most one test hits,
   the **unmoved** start position if both hit. These tests never push Mario away from a wall; they only veto the move
   in corners. (Phase 4 found this by a counterexample: an airborne frame from margin 3.01 ends at 2.66 before the final
   pushes, concrete in pmcore.so.)
7. If `enableCollisionOverlapsCheck == 0`: the final pushes `push2` = `collision_check_player_intersecting_world`
   mode 0 (four cardinal length-0 overlap tests, 0°, 90°, 180°, 270°, each pushing Mario back to 13 along the ray),
   then, if none hit, mode 1 at y + 27 (mode 1 tests **entities only**: `player_raycast_general` returns before the
   colliders), i.e. no effect in a room without entities.

In the certificates the frame is split at step 7: `move` (steps 1-6; lemma families move and mvJ) and `push2` (step 7).

### 4.3 The partner (Lakilester)

- On foot, the partner's Update script runs `partner_flying_update_player_tracking` (appends Mario's position to the
  move history when it changed) and `partner_flying_update_motion` → `partner_flying_follow_player`: a state machine
  (0: fly along the history with catch-up speed; 1/3 → 2: hop to the next history point, speed `planarFlyDist/duration`
  with `planarFlyDist <= 50`; 5: idle near Mario, or drift to a point 30 to Mario's side; 15, 50), moving with
  `npc_move_heading(speed, yaw)`; `yaw = atan2` toward the target.
- State 0 speed rule (partners.c:1836-1880): start `v0 ∈ {3, 0.25·d(L, Mario) if d >= 50 and L above Mario, 8 if
  below, 4 if tether < 20}`; walk the history from the read index until the first point T with `v0 < d(L, T)`; then
  `v = 0.25·d(L,T)` if `v0 >= 0.25·d(L,T)`, else `v0 + 0.0625·d(L,T)` (L above Mario), or `min(6, v0 + 1)`-like (below);
  if no such point, `v = 0`. Hence `v < max(0.3125·max_T d(L, T), 7)`.
- **Mount** (C-down from IDLE / WALK / RUN, lakilester.c:728-757): `moveToPos := Mario.pos`, then four
  `npc_test_move_simple_with_slipping` pushes along 0°, 90°, 180°, 270° with length **= Laki's current moveSpeed**;
  Laki flies to moveToPos in 12 frames; Mario rides at Laki + (0, 10, ...) (sync).
- **Ride** (RIDING): `update_riding_physics`: stick → speed 3 / 6, `npc_test_move_*` wall tests and
  `apply_riding_static_collisions` for Laki; Mario is synced to Laki.
- **Dismount** (C-down while riding): DISMOUNT_1..3: Mario jumps off along Laki's yaw with
  `add_vec2D_polar(moveSpeed, yaw)` per frame (no wall test) + `func_800E4AD8` (the 4-direction push); FINISH_2 calls
  `partner_clear_player_tracking`, and the Update restart `partner_flying_enable` resets **all 40 history entries** to
  Laki's position.

## 5. Form of the invariants

    I = ⋃_m  { s : mode(s) = m  ∧  (x_M, z_M) ∈ R_m  ∧  (x_L, z_L) ∈ Q_m  ∧  v_L ∈ V_m  ∧  H(s) ⊆ R^H_m  ∧  y ∈ Y_m ... }

- `mode(s)` is a finite abstraction of the discrete state: on foot grounded / on foot airborne / mounting / riding /
  dismounting, Laki follow state, and which lateral branch the next frame takes.
- `R_m, Q_m`: regions in the (x, z) plane: convex polygons (the o434 ring shrunk uniformly by a margin `J(μ)`, or per
  face `I_pf(δ)`: distance to face i >= 13·max(|n_x|, |n_z|) - δ), represented exactly as unions of half-open 1/32
  grid squares whose indices are computed exactly from binary32 values (lemma.h).
- `V_m`: an interval for Laki's moveSpeed; `H(s)`: the 40 history points, as a region (the **relational** fact "the
  history lies inside the box").
- Continuous fields not named are left free (any binary32 value in the stated interval); discrete fields not named
  are constrained by the mode.

A certificate for `δ(I_m × Σ) ⊆ I` is a set of **step lemmas** (section 6) whose composition covers every
(mode, branch) pair, plus the **glue**: the conclusion region of each lemma is contained in the premise region of
the next (checked by model/glue.py on the exact grid representation).

## 6. The projection that makes δ checkable

δ is about 30 decomp files. The lemmas evaluate only the functions that write the invariant's fields, **verbatim**
(proof/extract.py: SHA-256 manifest), over binary32 intervals (proof/ia.h):
- on foot: `collision_main_lateral` (steps 1-6 with the live-in (yaw, speed) as cell inputs) and the final pushes;
- mount: the four-push loop of lakilester.c:742-757 (verbatim copy, engine.cpp) with Laki moveSpeed as an input;
- ride: `update_riding_physics` up to `apply_riding_static_collisions` (the tail writes no x/z);
- dismount: `add_vec2D_polar` + `func_800E4AD8`.

The **side conditions** that justify the projection (each is either proved by a lemma, argued from the decomp text,
or checked on recorded/simulated frames; INVARIANTS.md lists the status of each):
- W (write sites): on foot in these rooms, `pos.x/pos.z` are written only by `collision_main_lateral` and its callees
  (every assignment in the compiled files was listed; others need pushVel, overlapPush, step-up floors, slide/hazard
  surfaces, cutscene movement or `timeInAir > 100`, none of which occur in o434);
- G1 (ground height): a grounded on-foot frame (flags without JUMPING/FALLING) has y = 25.0 exactly (the o444 floor);
- Y (height): airborne on-foot frames have y ∈ [25, 70] (jump apex 62.96 observed; TORNADO_JUMP does not move
  laterally);
- V (speed): the live-in speed bounds 8.6 / 4.0 (section 4.2);
- K (mount premise): at the start of a frame with actionState ∈ {IDLE, WALK, RUN}, the previous frame's lateral ended
  with a grounded final push (IDLE/WALK/RUN are entered only in phys_update_action_state, phys_player_land or the
  partner worker, all of which run before the lateral of the same frame);
- L (partner): Laki's moveSpeed at MOUNT_1 is bounded by the follow rule of section 4.3 applied to the partner and
  history regions.

## 7. Float semantics and soundness conditions

- **IEEE binary32**, round to nearest even, no FMA, no flush to zero in the emulator; binary64 where C promotes
  (`0.25` double literals, `3.051851e-05` in sin/cos); `(s32)` casts truncate; the game's own `sins`/`coss` tables,
  table `atan2` and `sqrtf` (correctly rounded). The console flushes denormals (FCSR FS), mupen64plus does not: the
  model is the emulator (DESIGN §5).
- **Abstract semantics** (ia.h): an `F` is a closed set of binary32 values `[lo, hi]`; `+ - * /` and `sqrt` are
  evaluated on the interval corners with the host's own binary32 operation (identical to the VR4300's), which is
  sound because rounding is monotone; an undecided comparison is enumerated by a depth-first path oracle; division by
  an interval containing 0, NaN, inf and multi-valued casts abort the cell (never an unsound answer).
- **Point exactness**: a cell with every input single-valued evaluates exactly the verbatim code (validated bit for
  bit against pmcore.so, 20,000 vectors; Phase 4 adds the concrete world loader model/src/cworld.c, so a lemma
  counterexample is re-evaluated in pmcore.so itself).
- **Soundness of a lemma** = (ia.h semantics) ∧ (the verbatim text equals the compiled text: SHA-256 manifest) ∧
  (the world file equals the room's collision data: dumped from pmcore at a validated frame) ∧ (the checker re-walks
  the split tree from the lemma's root domain and re-evaluates every leaf).
- **Link to the game**: pmcore ≡ emulator (bit-exact on every validation route, not proved), emulator ≡ console
  except the denormal flush. A claim "impossible in the game" additionally needs the room validity conditions
  (DESIGN §4: no trigger, script, NPC, entity, moving collider or menu effect) along every path.

## 8. What is abstracted

- Rendering, audio, effects, HUD, menus (START / C-left / C-right are not in Σ).
- All scripts except the partner's; triggers and the kzn_18 sentinel are terminal goals.
- RNG (no physics dependence in the core).
- In the interval lemmas: the stick is replaced by its effect (live-in yaw/speed intervals), the vertical motion by the
  height interval `Y`, the partner follow by the speed bound `L`; each replacement is a side condition of section 6.

## 9. Other questions in the same framework (not started)

- **Goomba King effect overflow** (kmr_11/kmr_20 area, the Goomba King fight; see gkace*): a transition system over
  the effect list and matrix pool counts: state = (number of live effects per type, free matrix slots, the battle
  event script position), input = the battle menu actions and timings. Invariant candidates: "live effects <=
  capacity" under every action sequence, or its negation by a concrete trace. The same certificate form (finite
  split + per-step lemma) applies, with integer counters instead of binary32 boxes.
- **Crooked Cartridge** (the flash/PI bus model, cct_*): a transition system over the PI/flash command state (command
  register, status, the address latch, the DMA in flight) with the bus timing as input; invariants would bound which
  byte patterns a torn read can produce within a given timing window.
