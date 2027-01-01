# pmcore Phase 3: sound proofs over the decomp's own collision code

## 0. Results

### kzn_18 lava-pit rim box o434 (target a)

**A. An escape exists from the Phase 2 start states. It was replayed in the emulator, bit-exact.**
- Start: box root 160, then 132 frames of input (`data/escape_t1361.json`: N64 buttons and raw stick). The inputs
  were found by random full-core trajectories (`traj_check.py`, seed 7, trajectory 1361).
- Core result: Mario riding Laki at (-426.08, 35.0, 39.68), outside the ring.
- Emulator replay (`replay_box.py`, recording `box_esc`): the same position, later (-426.08, 53.0, 38.96).
  `validate.py box_esc free` gives 300/300 frames, 0 differing fields.
- Mechanism:
  1. The roots 90..280 were created by a position set. `gPlayerMoveHistory` still holds 10..39 entries from the room
     entrance (x 470..495, z -350).
  2. Laki follows those entries out of the box.
  3. He comes back at flying-follow catch-up speed (moveSpeed up to 0.25 * distance: 108..222).
  4. C-down during the catch-up starts the mount. Its four cardinal `npc_test_move_simple_with_slipping` pushes use
     length = moveSpeed = 153.7. This is the mount clip (pwclip: 39.05 or more). Laki lands outside, and Mario rides
     out with him.
- Roots 320..711 have all 40 history entries inside the ring. This escape needs a stale history, or a Laki that is
  far away.

**B. Two more real exits exist in the core, from positions next to the walls.** No observed trajectory reaches either.
- *Corner ejection.* Mario standing within about 1.6 of the (-385, -30) corner is pushed out by the 4-direction
  push. Example: (-383.406, 25, -30.375) goes to (-396.34, -23.38).
- *Low-speed mount clip.* With Laki moveSpeed 0..6, `mount_scan.py` (0.25 grid, y 25..60) found 455,270 clipping
  points, all within 10.13 of a face. Those at margin 9 or more lie at x -375.5..-374.5, z -33.8..-28.3 (the west
  corner).

**C. The invariant I_pf, which separates the reachable states from the B exits.**
- Definition: I_pf(delta) = "the distance to each face i is at least 13 max(|n_x|, |n_z|) - delta". 13 is Mario's
  collider radius; n is the face's inward normal.
- Why this bound: it is where the best-aligned of the four cardinal pushes leaves Mario. That is 9.81 on the two
  41-degree faces (the observed minimum margin in 1.2M random frames is 9.8099) and 12.61 on the west faces.
- Every one of the 455,270 mount-clip points lies outside I_pf(2.0). The beam search (`beam_zone.py`) cannot get
  Mario past x = -372.000 in the west corner (I_pf(2.0) allows x >= -374.4, the clip needs -374.5 or less).
- The prover's exact enumeration found real float cracks: a push ray exactly on a quad's diagonal seam misses, for
  example airborne Mario at y 25.0 near (-374, -29.8). delta = 2.0 leaves room for them.

**D. Machine-checked** (section 5a). Each lemma below is a statement over every binary32 value in its ranges, with
no sampling:
1. *Standing frame* (on foot, live-in speed 0, grounded or airborne flags, any facing, y in [25, 70]): from every
   position in I_pf(2.0) Mario ends in I_pf(2.0). It also holds for I_pf(0.3) (grounded).
2. *Low-speed ground mount* (Laki moveSpeed in [0, 6], Mario on the ground, y = 25.0): from every position in
   I_pf(2.0), Laki ends at least 9.11 from every face. This is proved on the whole box except a strip near the east
   vertices: at most 95 square units inside x [-272, -257], z [-52, -22]. It is also proved on the whole west-corner window, where the low-speed mount clip
   exists.

**E. Not proved: "never leaves the box" from a consistent state** (section 6). Missing:
- the moving on-foot frame;
- riding and dismount (they did not finish: the cost is at triangle seams);
- the rest of the mount (airborne mount; moveSpeed above 6; the east-vertex area);
- the partner-follow speed bound, which item A shows is necessary.

### Ice Staircase (target b)

No new result (section 7).

## 1. Method

Exhaustive BFS stops at about 2 frames of free movement (about 23k stick classes per frame). The engine here is an
interval abstract interpreter of the *same decomp C* that the core compiles.

- **Verbatim code.** `extract.py` copies 20 decomp functions byte for byte into `gen/verbatim.inc`. A SHA-256 per
  function goes to `gen/verbatim_manifest.json`. The functions:
  - collision.c: the ray/triangle tests and `test_ray_colliders`;
  - 77480.c: the player ray and move tests;
  - 7BB60.c: `collision_main_lateral`, `collision_check_player_intersecting_world`, `func_800E4AD8`;
  - npc_collision.c: the npc ray and move tests;
  - npc.c: `npc_move_heading`;
  - lakilester.c: `apply_riding_static_collisions` and `update_riding_physics`.

  They are compiled as C++ with `f32` = interval. Three documented mechanical changes:
  1. four definitions are renamed and wrapped by summaries;
  2. `update_riding_physics` is cut after `apply_riding_static_collisions` (the tail writes no Laki x or z);
  3. one hook line sets the live-in move yaw and speed.

  The mount push loop (lakilester.c:742-757) and `add_vec2D_polar` are copied verbatim into engine.cpp.
- **Float semantics (ia.h).** binary32 and binary64 operations are evaluated on the interval corners with the host's
  identical IEEE round-to-nearest operations (no FMA). Rounding is monotone, so this is sound with no widening.
  Division by an interval containing 0, NaN or inf, a negative sqrt, or a multi-valued int cast throws, and the cell
  is split.
- **Branches.** An undecidable comparison is enumerated by a depth-first path oracle (re-execution). Two refinements:
  - `clamp_angle` narrows theta on each branch;
  - the right operand of `*` is sign-split when its interval meets 0. This keeps the correlation in the triangle
    tests' `(edge) * distToTrianglePlane < 0`.
- **Summaries.** The ray and move tests run over all their internal paths. Outcomes are joined per integer result
  (collider; for rays also the hit triangle).
  - `test_ray_colliders` carries a state set joined per (collider, triangle) after each verbatim triangle test. An
    undecided AABB test takes both branches.
  - For an axis-aligned horizontal ray whose two cross coordinates take at most 1024 binary32 values, those values
    are enumerated. This gives exact decisions at shared triangle edges.
- **Math.**
  - `atan2` follows 43F0.c's operation order, with the sAtanFactors range.
  - `sin_cos_rad` takes the min and max of the libultra `sins`/`coss` tables over the binang range.
  - `test_ray_entities` returns "none" (there is no entity in the box).
- **Certificates.**
  - A lemma says: for every cell of the root domain (x, z, y, yaw, speed, yaw2, plus flags) that touches the premise
    region P, every path ends with (x', z') in the target region T.
  - Regions are unions of half-open 1/32 grid squares inside a polygon (the ring shrunk uniformly or per face).
    Square indices are exact.
  - An output is accepted if it lies inside T's polygon shrunk by sqrt(2) g, or inside T's grid. The checker
    verifies square by square that the shrunk polygon lies inside the grid.
  - The **prover** (`prover.cpp`, untrusted) writes a split tree:
    - `S dim v`: a split, left child [lo, prev(v)], right child [v, hi];
    - `L`: an interval-verified leaf;
    - `X`: a cell that does not touch P;
    - `E mask`: every binary32 value of the masked coordinates among x, z, y, speed, the rest as intervals;
    - `F`: a failed leaf.

    It prints COUNTEREXAMPLE when an all-point evaluation fails.
  - The **checker** (`checker.cpp`) rebuilds the root domain from the lemma table and re-walks the tree, so coverage
    holds by construction. It re-checks every `X`, re-runs every `L` and `E`, and checks polygon ⊆ grid. It prints
    PROVED only if nothing fails.
  - Negative tests: three corrupted certificates are all rejected (a leaf turned into an exclusion, a missing END,
    a claim of a stronger lemma).
- **Tiles.** Large lemmas are split into a tiling of their domain:
  - 6 x 4 tiles of 25 x 30 units;
  - each tile into 5 x 5 sub-tiles, and each sub-tile into 5 x 5 sub-sub-tiles.

  The pieces partition the domain exactly as binary32 sets; the boundaries are in the lemma table. `check_family.py`
  checks every piece's certificate and decides coverage: a tile counts as covered if its certificate is PROVED, or if
  all 25 of its children are covered.

## 2. Trust base

1. **Core = game.** Tested: bit-exact on every Phase 1/2 route and on `box_esc`. Emulator = console, except the
   denormal flush.
2. **Abstract semantics.** ia.h, absw.h, and the math, loop skeleton and wrappers in engine.cpp.
   - Checked by `test_diff` against the real functions in pmcore.so, on 20,000 random on-foot, dismount and riding
     inputs over the box (world from the emulator recording).
   - Final engine: all 20,000 point cells are bit-exact to pmcore.so; verbatim vs state-set ray test gives 0
     mismatches. Widened cells on the final build: 19 evaluated, 19 contained, 0 unsound
     (`data/test_diff17b.log`; the run was stopped, because widened cells are slow with per-triangle states).
   - Earlier build: the concrete result is contained in all 15,880 widened cells.
3. **Step decomposition and side conditions** (section 4). Argued from the source and checked empirically.
4. **The checker**: checker.cpp + lemma.h (about 300 lines on top of the engine) and check_family.py (coverage).
   - Checks were run with checker.cpp builds over the engine with ray-enumeration threshold 256 (`cert7/CHECK_s0.txt`
     and the first family pass) or 1024 (`checker17`, the rest). The threshold only changes precision; both builds
     are sound.
   - The lemma statements (domains, regions) in lemma.h were only ever added to, never changed, during the session.

## 3. Regions

- I_pf(2.0), the on-foot region. Per-face minimum distances from face 0 ((-331,-80)-(-357,-70)) around the ring:
  10.13, 7.81, 10.61, 10.61, 7.81, 10.13, 11.00, 10.68, 8.40, 10.61, 10.61, 8.40, 10.68, 11.00.
- The Laki riding target: the ring shrunk by 9.1 (9.11 for the mount's conclusion). Mario while riding =
  Laki + (0, -2).

## 4. Step decomposition and side conditions (argued; checked empirically)

- **On foot.** x and z change only in `collision_main_lateral`, which ends with the four cardinal pushes
  (enableCollisionOverlapsCheck == 0). The other write sites are unreachable in the box:
  - pushVel is only ever zeroed;
  - overlapPushAmount is never raised;
  - step_up needs a floor 6 or more above;
  - hazard and slide actions need hazard or slide surfaces;
  - the lastGoodPos restore needs 100 frames in the air.
- **Live-in values.** speed at most 8.6 on the ground (stick 70 * 0.03125 * 0.25 + runSpeed 4 * spin 2.0, no badges),
  at most 4 in the air; yaw in [0, 360]. The standing-frame lemma is the `speed == 0` branch, where yaw is irrelevant.
- **Vertical.** Laterally moving states have y in [25, 70] (observed maximum 62.96). The tornado jump reaches 101,
  but TORNADO_JUMP and TORNADO_POUND do not move laterally (observed step 0.0). On the ground y = 25.0 exactly.
- **Mount.**
  - Laki ends at moveToPos = Mario's position pushed by the four cardinal `npc_test_move_simple_with_slipping` calls
    of length Laki.moveSpeed (lakilester.c:742-757). The -2 offset at duration 1 is undone by the last
    interpolation step, so Laki lands within an ulp of moveToPos (MOUNT_EPS 0.01).
  - Mount is possible from IDLE, WALK, RUN, FALLING and RIDE. The ground lemma covers the first three.
- **Partner-follow bound.**
  - Code (`partner_flying_follow_player` case 0): moveSpeed <= max(0.25 d(Laki, Mario), 8) + 0.0625 d(Laki, entry),
    or = 0.25 d(Laki, entry).
  - If Laki, Mario and all 40 history entries are in the ring (diameter 135), this gives 42.2 or less.
  - Observed from the consistent roots: 25.15 at most. Not proved; the other follow states are not analysed.
- **Dismount.**
  - Frames: `add_vec2D_polar(moveSpeed, 0)`, then `func_800E4AD8`, with moveSpeed in [0.142855, 0.142859]
    (2cos0 = 2.0f).
  - Flags: never JUMPING or FALLING (25,122 frames observed). The airborne variant has real counterexamples.

## 5. Results

### 5a. Machine-checked (checker PROVED)

| lemma | statement | certificates |
|---|---|---|
| foot_a0_s0, delta 2.0 | standing frame, grounded flags: I_pf(2.0) → I_pf(2.0), all y in [25, 70], any facing | cert6/foot_a0_s0.cert (87,562 leaves) |
| foot_a1_s0, delta 2.0 | same, airborne flags | cert7/foot_a1_s0.cert (87,143 leaves + 33 exhaustive) |
| foot_a0_s0, delta 0.3 | standing frame, grounded flags: I_pf(0.3) → I_pf(0.3) | cert_d03/foot_a0_s0.cert (1,247,328 leaves) |
| mount_v6g_w0..2 | ground mount, moveSpeed [0, 6], west-corner window x [-386, -360), z [-50, -10): I_pf(2.0) → Laki at margin 9.11 or more | cert7/mount_v6g_w*.cert |
| mount_v6g (tiled) | the same lemma over the whole box domain, except the strip below | 257 certificates (tiles, 5 x 6 sub-tiles, 1 x 1.2 sub-sub-tiles), 629,071 leaves, all PROVED, 0 rejected (`cert8/*.check`, `cert8/family_mount_v6g.txt`) |

Coverage of mount_v6g (`check_family.py`):
- 21 of the 24 tiles are fully covered: 18 by their own certificate, 3 (t11, t20, t30) by all 25 sub-tiles.
- Tiles t41, t51 and t52 each miss 2 of 25 sub-tiles, some of them partly covered at sub-sub-tile level: t41_s41
  (q40..q44), t41_s42, t51_s04 (q34, q44), t51_s14 (q03, q04), t52_s00 (20 of 25), t52_s10.
- Together that is at most 95 square units inside x [-272, -257], z [-52, -22], near the east vertices (-255, -50),
  (-250, -30), (-255, -10). Those runs timed out; none failed.
- The concrete core at sample points there lands Laki at margin 15..23.

### 5b. Started but not finished in this session (no failure in the explored parts; no proof)

- The moving on-foot frame (foot_*_s1). About 37 ms per leaf, because the wide-yaw rays reach the large colliders.
  2,700 leaves per 100 s with 0 failures; a full part needs hours.
- Dismount (dismount_a0_first, dismount_a0_next): 84k leaves each and 0 failures before they were stopped.
- Mount with moveSpeed up to 24 (mount_v24, mount_v24g): 93k-300k leaves per part, 0 failures.
- Mount at y in [25, 70] (the airborne mount).
- Ride (ride_s0, ride_s1).
- Partial logs are in `cert6/partial*/`.

### 5c. Empirical checks on the full core (not proofs)

- `traj_check.py` (2,000 x 600 frames): the escape. pushVel, overlapPushAmount and enableCollisionOverlapsCheck
  (outside RIDE) are never non-zero.
- `escape_census.py` (1,800 x 600): 0 escapes.
- `laki_speed.py` (consistent roots): Laki moveSpeed at most 25.15, Laki margin at least 12.95, Mario margin at
  least 9.81.
- `mount_probe.py`: 481 C-down branches taken within 11.5 of a wall, 0 escapes.
- `ystats.py`: y and lateral step per action state. `dis_flags.py`: flags during dismounts.

## 6. What is and is not proved

- **Proved:** the lemmas of 5a, within the model, trust base items 1-4.
- **Induction for "never leaves the box" from a consistent state:**
  - foot: I_pf → I_pf;
  - mount (moveSpeed <= V): I_pf → Laki margin 9.1 or more;
  - ride: preserves that;
  - dismount: Mario margin 7.1 → I_pf → I_pf.
- **Missing:**
  - the foot frame with speed > 0;
  - ride and dismount;
  - the mount for moveSpeed > 6, the airborne mount, and the east-vertex area;
  - the partner-follow bound;
  - the section 4 side conditions.

  Every exit found so far (section 0, A and B) starts outside I_pf(2.0), or needs a partner speed that a consistent
  history does not produce.
- **Next steps:**
  - precompute each seam's float crack set once;
  - give the engine relational (affine) forms, so it stops splitting at seams;
  - add per-triangle AABB prefilters with an error bound;
  - extract the partner-follow code;
  - tile the remaining families and run them for longer (about 1 CPU-day).

## 7. Ice Staircase (target b): not done

The Phase 2 results (SEARCH.md) stand: complete for "stick held on 120 and 121 (every s8 pair) or on 120 only, then
every input on 122-135". Still open:
- different sticks on 120 and 121;
- the loop sticks after frame 128;
- inputs before frame 120;
- the earliest Save Block arrival.

The forced-dismount fall (air control from frame 129) needs the vertical and landing code in the abstract build,
which is not extracted yet.

## 8. Files (pmcore/proof/)

- Engine and lemma table: `ia.h`, `absw.h`, `engine.h`, `engine.cpp`, `run.h`, `lemma.h`.
- Abstract-build sources: `extract.py` → `gen/verbatim.inc`, `gen/verbatim_manifest.json`; `gen_consts.c` →
  `gen/consts.h`.
- Proof tools: `prover.cpp` / `prover17.cpp` (untrusted), `checker.cpp` (trusted), `check_family.py`, `pending.py`,
  `job*.sh`, `run_*.sh`.
- Certificates: `cert6/`, `cert7/`, `cert8/`, `cert_d03/` (checker outputs in `*.check`, `cert7/CHECK_s0.txt`,
  `cert8/family_mount_v6g.txt`); unfinished runs in `cert6/partial*/`.
- World file: `dumpworld.c`, `dump.py` → `data/kzn18_world.txt` (48 colliders, 306 triangles, 261 vertices; core at
  box frame 90).
- Differential test: `conc.c`, `gen_vectors.py`, `test_diff.cpp`.
- Empirical checks: `traj_check.py`, `escape_census.py`, `laki_speed.py`, `mount_scan.py`, `mount_probe.py`,
  `beam_zone.py`, `ystats.py`, `dis_flags.py`, `traj_*.py`.
- Emulator replay: `replay_box.py`; escape inputs `data/escape_t1361.json`.
