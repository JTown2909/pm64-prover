# pmcore roadmap

Phase 1 is done: the core, the validation harness and the throughput numbers. Its results are in progress.md and the
design is in DESIGN.md. The phases below build on it.

## Trust base: what any result rests on

1. **Core ≡ game (testing, not proof).** The core is the decomp's matching C compiled for x86-64 with four documented
   header patches, a frame driver and a minimal EVT runner. Its equivalence to the game is established by bit-exact
   validation on recorded routes, not by proof. This is the main difference from ratnes, whose R1 lifting is proved.
   The decomp being "matching" guarantees that the C compiles to the same MIPS code with KMC GCC. It does not
   guarantee that host GCC gives the same semantics. Undefined behavior, integer widths (one bug was found and fixed:
   s32 = long), float evaluation order, uninitialized reads and libm interposition (one bug found and fixed) are the
   risks. Mitigations:
   - every search result is replayed in the emulator;
   - validation coverage grows with every route;
   - a planned differential fuzzer: random inputs in many rooms, core vs emulator, step mode;
   - UBSan/ASan builds of the core for the fuzzer.
2. **Emulator ≡ console.** mupen64plus is the reference. Known gap: FCSR flush-to-zero (DESIGN §5). Anything that
   depends on denormals or on out-of-range float→int conversion is marked "outside the model" and not claimed.
3. **Model scope.** Every result is stated *relative to the lifted model*: no triggers, scripts, NPCs other than the
   partner, moving colliders, entity updates or menus. The validity conditions for a room are in DESIGN §4. Flagged
   stubs mark states that leave the model.
4. **Search code is untrusted.** Only the checker (Phase 3) and emulator replays are trusted.

## Phase 2: exhaustive search (done: see SEARCH.md, progress.md)

Status: the C driver (search/pmsearch.c) does exact BFS with the full stick grid and six buttons, exact dedup
(128-bit hash + byte compare), disk-backed storage, goals from the live trigger list and per-room scripted watchers,
out-of-model marking, and an edge log for "for every continuation" analysis. What was learned:
- **The full stick grid explodes on free movement.** From a standing or riding state nearly every stick class gives a
  distinct successor (kzn stand: 112,928 distinct states from 140,454 inputs at depth 1). Depth 2 from such a layer
  is about 10^10 steps. Exhaustive full-grid search is therefore deep only where input is locked or ignored (mount,
  dismount, forced dismount, falls), where the stick-use detection collapses each (state, button) to one step and the
  layers stay at (states x buttons). The useful results so far have this shape: all inputs on the decisive frame(s),
  all inputs afterwards through a locked phase.
- The remaining multiplicity in locked phases is the live `prevButtons` bits (x6 per layer): real state.
- Free-movement questions (the o434 box) need Phase 3 (interval bounds on displacement, or a proven per-frame
  movement bound) to go beyond one or two frames with the full grid.
The original plan text follows.

**Input space.** One N64 frame of input is (stick_x, stick_y, buttons). `update_input` subtracts the 4-unit deadzone
on each axis, and the partner and ability code reads only the processed values. The player code reads
`player_input_to_move_vector`: magnitude `dist2D(0,0,x,-y)` clamped at 70, and angle `atan2(...) + camera yaw`.
- *Exact stick classes.* Two raw sticks are equivalent for one frame if they give the same processed (x, y) *and* the
  same digital stick bits (|v| > 32) and retrigger state. The processed values are integers in [-76, 76]
  (raw ±80 minus 4). At most 153² = 23,409 distinct processed pairs exist. The pairs reachable from a physical stick
  (|raw| ≤ 80ish, octagonal gate) are the alphabet. This is exact, not a sample.
- *Exact quotient per state.* Many pairs give identical next states, for example any magnitude when the action ignores
  magnitude, or angle differences below the atan2 table resolution. The search quotients the alphabet per state by
  the canonical next state. This is still exact, because classes are merged only when the successor canon bytes are
  equal.
- *Buttons.* A, B, Z, C-down, R (and L, if it is ever used in the overworld). START, C-left and C-right open menus,
  which are excluded from the model. A menu-buffering extension needs the menu state machine
  (check_input_open_menus, pause), which is not in the core yet.
- *Practical alphabets.* For quick scans, use the 4-unit grid of processed values or N angle classes × magnitudes
  {walk, run}. These are stated as restricted results: "no input in class C".

**BFS with exact dedup.** Key = the full canonical bytes (DESIGN §6), not only the 64-bit hash. Store a 128-bit hash
for membership, and canon bytes for collisions if needed. The state is about 12 KB of host state and a 4.5 KB canonical
encoding. Throughput is about 63-73k frames/s per core and about 250k frames/s on 4 processes (Python-free
`pmc_run`), and about 150k frames/s in the Python BFS demo. Work items:
- C-side BFS driver: a frontier in a memory-mapped file, a canonical-byte hash set, workers per core, a successor
  cache;
- incremental canon (hash only the fields that changed: dirty bits on the few structs);
- run the camera system (cam_main.c, cam_mode_zone_interp.c) in the core, so that searches over many frames stay exact
  in rooms where the camera turns;
- sprite animation: compile the player sprite animation interpreter (`spr_update_player_sprite`, sprite.c) with the
  player sprite data lifted from RAM, replacing the animNotifyValue oracle (needed for hammer, slide, parasol).

**Pruning that is provably safe:**
1. *Exact dedup.* Equal canonical state means equal futures. This is safe by construction: every included field is
   one the core reads, and every excluded field is never read before being written (DESIGN §4/§6).
2. *Dominance only when it is proven monotone.* An example is "timers only increase". Use this only after the claim
   is proved by inspecting the code paths involved. The default is none.
3. *Goal-region abstraction.* An interval bound (Phase 3) that shows a state cannot reach region R within the
   remaining depth prunes it. This is sound if the interval semantics is sound.
4. *Out-of-model states* (a flagged stub fired, a denormal, an out-of-range conversion, a script kind not modeled) are
   not expanded. They are reported as "unknown", never as unreachable. Results then say "reachable within the
   model, or unknown".

The Phase 2 preview is `tools/bfs_demo.py`. From the kzn_18 community stand it runs depth 3 over 18 inputs
(9 stick classes × {none, C-down}): 6,175 distinct states, 752 clipping, 1.3 s. The search predicted that "up 1 frame,
then C-down" clips and "right 1 frame, then C-down" does not. Both were replayed in the emulator, the outcomes matched,
and both replays were bit-exact for all 278 frames. Laki's final position was identical to the core's:
(447.929, 142.2, -251.220).

## Phase 3: sound impossibility proofs

Statement form, relative to the model and the alphabet:

> For the core M (pmcore commit H, validated on routes V), start state S (canonical bytes, recorded from the emulator
> at frame f of route r), alphabet Σ, and goal predicate R (e.g. "Lakilester.pos ∉ room interior polygon P and the
> partner action state is riding"): no input sequence w ∈ Σ^≤N has M(S, w) ∈ R, except for out-of-model states,
> which are listed.

Two proof techniques:
1. **Bounded exhaustive enumeration**, for small N or small quotiented alphabets. The certificate is the set of
   reached canonical states per depth, plus, for each state and input class, the successor hash. The checker
   re-executes the core on every (state, class) pair: that is the trusted step. It checks closure (every successor is
   in the next layer or is out-of-model) and checks R on every state. The checker is small: it loads the core, reads
   the certificate stream and recomputes everything. It does not need the search's data structures. Cost is the same
   as the search, so the checker is about as fast as the search.
2. **Abstract interpretation** (interval or affine arithmetic) of the same C code. This is used when the input space
   or the depth is too large. Compile the core a second time with every `f32` operation replaced by a sound interval
   operation: outward rounding, using the game's own rounding as the center. Atan2 and the sin table become sound
   bounds over their table lookups, and branches split the abstract state, or join it with widening.
   - Partition the start set into boxes. Propagate each box through k frames for the whole input class at once; the
     stick enters as an interval and buttons as a finite split. Prove that R ∩ reach = ∅.
   - The certificate is the box partition and the per-frame abstract states. The checker recomputes each abstract
     step with the interval build and checks containment.
   - The difficulty is collision: triangle tests branch on signs. Unresolved signs split the box. Expect this to work
     for "Laki cannot reach the wall's far side from region X with speed ≤ v" style claims (the nudge-clip windows) and
     not for long input sequences.
   - Use clang/LLVM instrumentation (a pass that replaces fadd/fmul/fdiv/fsqrt/fcmp) so the interval build comes from
     the same decomp sources.

What can and cannot be claimed:
- Results hold for the model, the alphabet and the depth. "Impossible in the game" additionally needs the room's
  validity conditions (DESIGN §4) to hold along every path. The search must check them: no flagged stub fired.
  Coverage must be argued per room. For example, kzn_18's sentinel trigger is a script, so claims there stop at
  y > 100.
- Lower bounds on frame counts follow ratnes' pattern: enumeration of a prefix plus per-segment contracts. The
  contracts would be invariants proved by interval checks on regions of state space.
- The equivalence of core and game is empirical. A claim is only as strong as the validation coverage of the code
  paths it relies on. Plan: record per-function and per-branch coverage of the core during validation (gcov), and
  require that every branch a certificate's paths take was exercised by some bit-exact validation route. Otherwise,
  add a route.

## Phase 4 (this session): the model and inductive invariants (model/MODEL.md, proof/INVARIANTS.md)

Done:
- **Model** (model/MODEL.md): the overworld frame as a transition system over pmcore's state; input alphabet (exact
  stick classes); the one-frame function in JP order with the lateral branch table; the projection onto the
  invariant's fields and its side conditions (W, G1, Y, V, K, L); binary32 semantics and the soundness chain.
- **Framework**: invariant = per-mode regions (exact 1/32 grid unions of shrunk o434 polygons) + intervals; step lemmas
  over every binary32 value; prover4 (untrusted; vertex-first splits, seam-split leaves, exact CANDIDATE output),
  checker4 (independent re-walk; new leaf token M), glue.py (exact region containments + family coverage),
  counterexample loop through pmcore.so itself (model/src/cworld.c loads the world file into pmcore's gCollisionData,
  no recording needed), manifest.py (verbatim re-extraction identical, SHA-256 of the trusted files).
- **Engine**: optional seam split for axis-aligned horizontal rays (partition of the height at edge-expression sign
  changes, horizontal cross coordinate enumerated). Default off: Phase 3 certificates re-check unchanged.
  Differential test against pmcore.so: 20,000 vectors, 40,000 singleton cells bit-exact, 19,995 widened contained,
  0 unsound.
- **o434, on foot**: frame split into move + push2; the grounded chain I_pf(2) -> J(3) -> I_pf(2) (results and open
  tiles: INVARIANTS.md section 7). Two REAL counterexamples found and confirmed in pmcore.so: an airborne push crack at a
  quad diagonal seam (push2 J -> I_pf(2) false in the air) and an airborne grazing move that loses margin (J(3) -> J(3)
  false for the move alone, because the yaw +-35 deg overlap tests never push: MODEL §4.2 step 6). So the airborne
  on-foot invariant is open; the obstacle is exactly the set of float cracks of the push rays.
- **Init**: the real entry re-created in the emulator (entry1, 151/151 bit-exact); ice_resp re-recorded (406/406).
- **Laki**: exact follow-speed bound from the state-0 rule (laki_bound.py): 36.325 if Laki and the history stay at
  margin 9.1, 40.255 at margin 3.0 (the catch-up clip needs 39.05): the history-region hypothesis decides it. Open.
- **Ice Staircase**: Phase 2 windows restated as exact reachability facts; along the recorded path the stick is read on
  frames 20-121 and not on 122-125; 43,087 distinct states after frame 120; cost of the different-sticks closure
  ~1.0e9 core steps. Open items unchanged.

Next (in order of value):
1. Crack sets: enumerate, per face seam and push direction, the binary32 (cross, height) pairs where both triangle
   tests fail (a few million concrete evaluations per seam), and state the airborne invariant as "J(3) except on
   crack points, with a bounded number of consecutive crack frames" -- or find a concrete escape through them.
2. Finish the open push/move tiles (vertex tips: the interval correlation loss of the pinned z; affine forms would
   remove it), then the mount for moveSpeed up to the follow bound, ride and dismount with the seam split.
3. Extract partners.c follow code (partner_flying_follow_player, update_player_tracking, npc_move_heading) into the
   engine and prove the relational follow invariant "pending target within D of Laki".
4. Extract the vertical code (phys_update_jump/falling, phys_main_collision_below) to discharge G1 and Y.
5. Ice: run the 1.0e9-step different-sticks closure; interval invariants for the riding fall (frames 20-119).

## Phase 4 plan (original text)

1. **kzn_18 box escape** (pwclip §7: lava-pit rim o434, 14 two-sided walls, y 25-125). Question: is any escape
   reachable from inside, on foot, by jump, spin, hammer or Laki? Steps:
   - record an entry into the box (position set, then a real-input settle), validate it;
   - BFS over the full alphabet with exact dedup until saturation. The box is small, so the state space may close:
     a finite reachable set with no escaping state is a complete proof within the model;
   - otherwise use interval proofs on the riding dynamics against each wall.
2. **Nudge-clip completeness.** For each predicted slope-shove site (slopeshove v3, 3,574 candidates; 47 confirmed by
   nv3confirm A), replace nv3.c with the core. Enumerate stand state × stick class × hold length exactly. Confirm
   every positive in the emulator, and certify negatives per site ("no class/hold in Σ works from stand S").
   Validate one route per room first. Rooms with NPCs or moving colliders near the site are excluded or modeled.
3. **Ice Staircase Skip window optimality.** The route is bit-exact through frame 855. Questions:
   - the full set of (stand position, C-down frame, stick-during-ride) giving the "fall up" through the seam;
   - the earliest frame the skip can be achieved from entry 0;
   - why the hold must be "pretty close to exact": the window width in stick classes.
   Method: BFS from the lined-up state over the riding alphabet, then backward over the walk-in. Lower bound on frames
   = enumeration of the first k frames + interval contracts.
4. **Peach Warp clips.** Exhaustive mount-speed and facing windows at the kzn_18 corner. The demo already enumerates
   depth 3. Extend to the hold-left continuation question (pwclip §4, "not reproduced"): BFS over the fall with the
   respawn, to settle whether any input during the fall reaches the lower room's floor.

## Next steps after Phase 2

- Phase 3 checker for the enumeration certificates (the edge log is already the certificate format: re-execute every
  (state, input) edge and compare canonical bytes).
- A sound per-frame displacement bound (from the physics code) so that box-style questions can prune states that
  cannot reach the boundary in the remaining depth; or interval propagation of whole stick-class ranges.
- Menus (START / C-left / C-right) and button chords in the alphabet.
- gcov branch coverage of the core during validation, to state which code paths a search result relies on.

## Immediate next steps (Phase 1.5, done in Phase 2 except the fuzz campaign)

- Camera system in the core (removes the camera oracle for rooms where the yaw changes) and a player-sprite
  animation interpreter (removes the animNotify oracle).
- Triggers: model `update_triggers` floor/wall bindings as *goal detectors*: entering a loading zone is a terminal
  state with the exit id. This is enough for routing questions.
- Differential fuzz in 20+ rooms (tools/record.py fuzz), step mode, with branch coverage.
- A C BFS driver and a certificate format, plus the small checker.
