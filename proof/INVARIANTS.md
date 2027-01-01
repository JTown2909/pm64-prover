# Phase 4: inductive invariants (kzn_18 Boss Antechamber box o434; sam_10 Shiver Mountain Peaks Ice Staircase Skip)

The model is model/MODEL.md. Everything here is relative to it, to pmcore.so and to the trust base (section 6).
Three kinds of statement are kept apart:
- **proved**: a certificate that the independent checker (checker4) re-walked and re-evaluated, printing PROVED;
- **confirmed**: evaluated bit-exact in pmcore.so itself (model/src/cworld.c), or replayed in the emulator;
- **predicted / argued**: from the decomp text, from point sampling or from dense concrete scans. Not a proof.

FINAL NUMBERS: see section 7 (filled at the end of the session from `model/glue.py` and the .check files).

## 1. Framework

- **Invariant form** (MODEL §5): per mode, a region for Mario's (x, z), intervals for the height and the live-in
  (yaw, speed), and discrete constraints. Regions are the o434 ring shrunk uniformly (`J(μ)`) or per face
  (`I_pf(δ)`), represented as exact unions of 1/32 grid squares (lemma.h).
- **Step lemmas**: `for every cell of the domain meeting the premise region, every abstract path of STEP ends inside
  the conclusion region`, over every binary32 value (no sampling). The table is proof/inv.h (Phase 3 table lemma.h
  plus the Phase 4 families). Tiles (6 x 4 of 25 x 30 units) and yaw parts (8 x 45°) partition the domain exactly as
  binary32 sets.
- **Prover** (proof/prover4.cpp, untrusted): adaptive split tree. Phase 4 changes: (a) a failing cell that straddles a
  ring vertex coordinate is split exactly there first; (b) a leaf that fails plain evaluation is retried with the
  engine's **seam split** and written as `M`; (c) every failed enumeration prints a `CANDIDATE` line (exact
  coordinates) for the counterexample loop; (d) the ray-enumeration threshold is written into the certificate.
- **Engine** (proof/engine.cpp): one addition, the **seam split** (off by default; Phase 3 certificates re-check
  unchanged: cert7/mount_v6g_w1 and cert8/mount_v6g_t53 PROVED with the new build). For an axis-aligned horizontal
  ray, every edge test of `test_ray_triangle_horizontal` depends only on the two cross coordinates. The horizontal
  cross coordinate is enumerated value by value (<= 2048 binary32 values), and the height interval is partitioned
  at the points where an edge expression of a reachable triangle changes sign (float replica of the expression,
  bisection; it is monotone in the height). A partition of the input is sound whatever the cut points are: the cuts
  only decide whether each piece decides every edge test. This removes the spurious "both triangles of a quad
  missed" outcome at diagonal seams, which Phase 3 could only handle by exhaustive leaves.
- **Checker** (proof/checker4.cpp, about 60 lines over lemma.h/inv.h and the engine): rebuilds each lemma's root
  domain from the table, re-walks the split tree, re-checks every exclusion `X`, re-runs every `L`, `M` (seam split
  on) and `E` leaf, checks that the conclusion polygon lies in the target grid, prints PROVED only if nothing fails.
- **Glue** (model/glue.py): exact containments between the regions of consecutive lemmas (convex polygons, vertex
  test) and the coverage of every family by PROVED certificates. It prints CHAIN CLOSED or OPEN.
- **Counterexample loop**: a failing exact point is re-evaluated in pmcore.so through cworld.so (the static world
  file loaded into pmcore's own `gCollisionData`; no emulator recording needed). Real: the lemma is false there; it is
  reported, and the invariant is changed (section 3). Spurious (interval imprecision): split, or change the
  decomposition.
- **Manifest** (model/manifest.py): re-extracts the 20 verbatim decomp functions from the decomp source into a temp
  directory: byte-identical to proof/gen/verbatim.inc, every SHA-256 of gen/verbatim_manifest.json matches; prints the
  SHA-256 of every trusted file (ia.h, absw.h, engine.h, engine.cpp, run.h, lemma.h, inv.h, inv_steps.h, checker4.cpp,
  verbatim.inc, consts.h, the world file, glue.py, cworld.c).
- **Differential test** (model/gen_vec4.py, model/src/test_diff4.cpp): random on-foot inputs near the o434 walls
  (margin 2.5..16, grounded y = 25.0 and airborne y in [25, 70]), run through the REAL pmcore.so functions and through
  the engine with the seam split off and on: **20,000 vectors: 40,000 singleton cells bit-exact, 19,995 widened cells
  contain the concrete result, 5 imprecise, 0 unsound** (plus a first run of 4,000 vectors: 8,000 exact, 2,000
  contained, 0 unsound).

## 2. Target 1: box o434 (kzn_18 Boss Antechamber), on foot

### 2.1 Decomposition of the on-foot frame

`collision_main_lateral`'s default branch = **move** (steps 1-6 of MODEL §4.2) + **push2** (the final pushes). Setting
`enableCollisionOverlapsCheck = 1` skips exactly the final pushes (it is read nowhere else in the function), so the
lemma `mvJ` is `collision_main_lateral` itself with that flag, and `push2` is the two verbatim lines
(proof/inv_steps.h). The standing branch (speed 0) of a grounded frame is one mode-0 push = push2 (mode 1 only tests
entities). HAMMER, RIDE, LAND, TORNADO_JUMP, ... do not move Mario laterally (MODEL §4.2 table).

Why the split: Phase 3's monolithic moving-foot lemma `I_pf(2) -> I_pf(2)` has zero slack for motion parallel to a
wall at the region boundary; every cell there had to be refined to nothing. With the split, move goes from the
premise into a looser region J, and the push brings J back.

### 2.2 The invariant (what was attempted, and what survived the counterexamples)

First attempt (refuted, section 2.3 items 1 and 4):

    I_foot = { on foot: (x, z) in J(3.0), y = 25.0 if grounded, y in [25, 70] if airborne }
    grounded:  J --mvJ_a0--> J --push2_a0--> I_pf(2.0);   airborne:  J --mvJ_a1--> J --push2_a1--> J

`mvJ_a1 : J -> J` is false (a grazing airborne move from margin 3.01 ends at 2.66 before the pushes, concrete), and
`push2 : J -> I_pf(2)` is false in the air (seam crack), so no airborne region of this form closes with the pushes
cracked. What remains, and is the statement certified here:

    GROUNDED on-foot invariant:  (x, z) in I_pf(2.0), y = 25.0
    moving frame:    I_pf(2.0) --move_a0--> J(3.0) --push2_a0--> I_pf(2.0)
    standing frame:  I_pf(2.0) ⊆ J(3.0) --push2_a0--> I_pf(2.0)

(glue.py checks `I_pf(2.0) ⊆ J(3.0)` exactly and the family coverage.) The airborne frames from I_pf(2.0) are covered
for one frame only (push2_a1 J -> J proved; move from I_pf(2.0) into J sampled, min candidate margin 6.46) and the
landing back into the grounded invariant is open. I_pf(2.0) is what the mount needs (Phase 3: the low-speed mount clip
points all lie outside I_pf(2.0)).

### 2.3 Counterexamples found (the loop at work)

1. **Airborne push crack (REAL, confirmed in pmcore.so).** Airborne Mario at
   `(-330.8298034667969, 25.001155853271484, 14.0)` (hex x `-0x1.4ad46ep+8`, y `0x1.9004bcp+4`) is **not moved** by the
   final pushes although face (-331, 20)-(-314, 20) is 6.0 away (pushes normally restore 13). The +z push ray runs at
   height y + 1 = 26.00116, where the face's quad diagonal (from (-331, 25) to (-314, 125)) is at x = -330.8298; both
   triangle tests fail for this binary32 pair. The crack depends only on (x, y) (z enters only the depth), so it holds
   for every z from which the ray reaches the face (checked: z = 8.96875 and 14.0 unmoved; at z = 16 another push
   moves x). Consequences:
   - `push2 J -> I_pf(2.0)` is **false** for airborne Mario. This is why the airborne part of the invariant is J, not
     I_pf: an unmoved point of J stays in J, so `push2_a1 : J -> J` holds (proved, section 7).
   - Reachability of this crack point as the end of a real airborne frame from the entry states is **not
     established**: the point is pinned in (x, y) to one binary32 pair; the move's ±35° overlap tests push a candidate
     back to about 7.46 from a face it approaches, so candidates at margin 6 need both tests to hit (then Mario does not
     move at all). Not replayed.
   - Grounded pushes (y = 25.0): no crack found by the prover on any proved tile (the height is a single value and
     the cross coordinate is enumerated exactly there).
2. **West-corner tip, grounded push (spurious as far as tested).** The grounded push tile t01 (x [-392, -367),
   z [-58, -28)) did not finish: at x ≈ -381.75..-381.9, z ≈ -30.6..-30.5 (the tip of J(3.0) at the (-385, -30)
   vertex), the two z-pushes pin Mario's z near -30 independently of the starting z, and the engine's interval for the
   pinned z (about 40 x the input width) straddles the vertex z = -30 where the -x ray meets the vertical edge between
   the two west faces. Concrete scan in pmcore.so: **90,112,000 points** (every binary32 x in [-381.95, -381.70],
   every 64th binary32 z in [-30.7, -29.36], y = 25.0): **0 end outside I_pf(2.0)**. Not a proof.
4. **Airborne grazing move loses margin (REAL, pmcore.so).** From `(-373.6875, 25.0, -51.5)` airborne (margin 3.01 to
   face (-357,-70)-(-380,-50)), curSpeed 4 along 44°: the candidate before the final pushes is
   `(-370.90948486328125, -54.37787628173828)`, margin 2.66. The move ray (length 17) does not reach the face at this
   grazing angle, and the ±35° overlap tests do not push (MODEL §4.2 step 6: the code keeps the copy of the test that
   did not hit). So `mvJ_a1 : J(3) -> J(3)` is false; the prover aborted that family (mvJ_a1_p1_t01, 301 failed leaves).
5. **Spurious: grounded move near the south-west vertex** (move_a0_p6_t01, candidates at (-368.75, -49.40), yaw ~273°,
   speed ~8.58): concrete scan of 21 x 21 start points x 5 speeds x 30 yaws around it in pmcore.so: minimum candidate
   margin 8.78 (>= 3), every final position in I_pf(2.0). The tile is left open (timeout).
3. **Phase 3's corner ejection** `(-383.406, 25, -30.375) -> (-396.344, -23.376)` reproduced bit-exact by cworld.so and by
   the engine: it lies outside J(3.0) (margin about 1.6), which is why J's margin is 3.

### 2.4 Side conditions of the on-foot chain (MODEL §6)

| | statement | status |
|---|---|---|
| W | on foot, only collision_main_lateral writes pos.x / pos.z | argued (decomp write sites; Phase 3 §4); pushVel, overlapPush, step-up, slide, hazard, cutscene movement and OOB never active in o434 (Phase 3 traj_check, 1.2M frames) |
| G1 | grounded frame => y = 25.0 exactly | observed on every frame of every box trajectory (Phase 3 ystats); not proved |
| Y | airborne => y in [25, 70] | observed (apex 62.96); not proved (vertical physics not extracted) |
| V | live-in speed <= 8.6 ground, <= 4.0 air | argued from the prefix expressions (MODEL §4.2) |
| K | a frame that can start the mount (actionState IDLE/WALK/RUN at its start) follows a frame that ended with a grounded push | argued from the JP frame order (IDLE/WALK/RUN are set in phys_update_action_state, phys_player_land or the partner worker, all before the lateral; LAND etc. have actionState > RUN, and check_input_use_partner requires <= RUN, so no mount from FALLING/JUMP) |

## 3. Target 1: the Laki side (mount, ride, dismount, follow)

- **Mount** (Phase 3, still the state of the art): ground mount with Laki moveSpeed in [0, 6] from I_pf(2.0) leaves
  Laki at margin >= 9.11: 257 certificates PROVED, whole box except a strip of at most 95 square units near the east
  vertices. Not extended in Phase 4 (no CPU left after the on-foot families).
- **Follow-speed bound** (MODEL §4.3): the state-0 rule gives `moveSpeed < max(0.3125 max_T d(L, T), 7)`. With Laki
  and every history point in the ring shrunk by μ, model/laki_bound.py computes the diameter exactly (rational
  vertices of the shifted polygon): μ = 9.1: 116.2399 → **36.325**; μ = 7.1: 37.613; μ = 3.0: 128.8153 → **40.255**;
  μ = 0: 42.19. The catch-up mount clip needs >= 39.05 (boxreal leg scan). So:
  - if every history point and Laki stay at margin >= 9.1 (boxreal's hypothesis), the bound 36.32 < 39.05 rules the
    catch-up clip out;
  - with the on-foot invariant of Phase 4 (history points are Mario positions, in J(3.0) when airborne), the pure
    diameter bound is 40.25 > 39.05 and does **not** rule it out. A tighter, relational invariant is needed: e.g.
    "the pending history target is within D of Laki" (Laki closes at 0.25 d per frame while Mario moves <= 8.6 per
    frame); observed follow speeds stay <= 25.48 (boxreal, 1.2M frames). Open.
- **Ride, dismount**: Phase 3 partial runs only; not re-run in Phase 4. The dismount's push is axis-aligned, so the
  seam split applies to it; the ride's wall tests are not axis-aligned.
- **Init**: the real entry (boxreal) was re-created in the emulator on :290 (model/emu/, controller input only after
  the room warp): recording `entry1`, 151 frames, `validate.py entry1 free`: 151/151 frames, 0 differing fields.
  Entry states: riding at (-281.833, 36.7, -8.674) (Laki margin 20.67), then after the dismount Mario on foot at
  (-281.833, 25, -10.531), all 40 history entries inside (boxreal §2). These are inside every region above.

**Status for o434 as a whole: not proved, and no escape found.** Proved: the grounded on-foot frame keeps I_pf(2.0)
on the tiles listed in section 7 (the rest timed out at the vertex tips, no failure). Refuted by real counterexamples:
the simple airborne invariants (section 2.3). The Laki side has the Phase 3 mount lemma and an exact diameter bound
whose hypothesis is open; ride, dismount, the follow invariant and side conditions G1, Y, K are open. No escape from the
real entry was found; the airborne crack is a real lemma counterexample whose reachability from the entry is not
established.

## 4. Target 2: Ice Staircase Skip (sam_10 Shiver Mountain Peaks) as an invariant statement

Start: ice_resp recording (re-recorded in Phase 4 on :290, 406 frames, 406/406 bit-exact), frame f counted from the
clip C-down. Phase 2's exhaustive results restated as exact reachability facts over the stated input families
(SEARCH.md):

- **W1 (hold on 120 and 121, every s8 stick, then every input on 122-135)**: 43,087 distinct states after 121;
  3,662,395 states to 135; every one lands on frame 135; the on-foot out-of-bounds landings (18,708 states) are all at
  z = -7.00, x in [-192.80, -191.57]. Stick windows (held, magnitude 70 / 40, angle 0 = up): OOB 32-49 and 54-55 /
  34-42 and 342-346; loops none / 348-352.
- **W2 (stick on 120 only, neutral 121)**: 37,327 distinct states after 121; OOB windows (mag 70) 32-46, 74-80,
  344-350; loops 0-4, 81-94, 351-359. Without the 4,173 loop sticks every state lands on 135, OOB at z = -7.00,
  x in [-191.90, -187.24].
- **W3**: in W1 and W2 no sequence reaches the Save Block platform by frame 135; the landing frame is fixed at 135.

New in Phase 4 (exact facts along the recorded path, model/ice_probe.py, model/ice_d120.py):
- The stick is **read from frame 20 on** (Laki riding control during the fall) through frame 121, and **not read on
  122-125** (as Phase 2 found for 122-135); every button changes the canonical state on every frame 1-125 (at least
  through prevButtons). So "inputs before frame 120" is a 100-frame free-riding problem, not a locked phase.
- Frame 120 alone, every s8 stick: **43,087 distinct states** (33,780 reached by a single raw stick; the largest
  class has 621). Closing "different sticks on 120 and 121" exactly needs 43,087 x 23,409 ≈ 1.0·10^9 core steps (the
  frame-121 classes per state): a few hours on 4 cores with pmsearch; not run.

Open (unchanged from Phase 3): different sticks on 120 / 121 (cost above), the loop sticks after frame 128 (air
control in the forced-dismount fall; needs the vertical/landing code in the abstract build), inputs before 120
(frames 20-119 are stick-sensitive), the earliest Save Block arrival.

## 5. How the same framework applies elsewhere (not started)

- Goomba King effects overflow (kmr_11 Goomba King's Castle, the Goomba King fight): state = counts of live effects and
  matrix slots plus the battle script position; inputs = battle actions and their frame timings; invariant "the
  effect list never exceeds capacity" or a concrete overflowing trace. Integer counters instead of binary32 boxes;
  the certificate is again a finite split plus per-step lemmas.
- Crooked Cartridge: a transition system over the PI / flash command state with the bus timing as the input; an
  invariant would bound which byte patterns a torn read can produce inside each timing window.

## 6. Trust base (Phase 4)

1. pmcore ≡ emulator: bit-exact on every validation route; Phase 4 adds entry1 (151/151) and ice_resp (406/406)
   re-recordings. Emulator ≡ console except the denormal flush.
2. Abstract semantics: ia.h, absw.h, engine.cpp (including the seam split), tested against pmcore.so (section 1).
3. Verbatim text = compiled text: manifest.py (identical re-extraction, SHA-256).
4. World file = room collision: dumped from pmcore at a validated box frame (Phase 3); cworld.so loads the same file
   into pmcore.so, and the Phase 3 corner ejection is reproduced bit-exact through it.
5. Checker: checker4.cpp + lemma.h + inv.h + inv_steps.h; glue.py for the composition.
6. Side conditions W, G1, Y, V, K (section 2.4) and the follow hypothesis (section 3): argued or observed, not proved.

## 7. Results table (from the .check files, model/status.py and model/glue.py at the end of the session)

Every certificate below was re-checked by checker4: **169 PROVED, 0 rejected** (368,530 leaves; 8,068 of them
seam-split leaves). Four corrupted certificates were rejected (an `M` turned into `L`, an `L` into `X`, END removed,
a certificate renamed to another lemma).

| family | statement (every binary32 value of the tile) | PROVED (checker4) | open |
|---|---|---|---|
| push2_a0 | grounded (y = 25.0) final pushes: J(3.0) → I_pf(2.0) | 22 of 24 tiles | t01 (west tip), t51 (east tip): prover timeouts, no failure |
| move_a0 | grounded lateral without the final pushes, speed (0, 8.6], yaw part k of 8: I_pf(2.0) → J(3.0) | 124 of 192 | 13 timeouts, 1 abort from imprecision at denormal speeds (t41 p0: interval overflow "nan/inf", concrete pmcore.so gives finite results on 6,144 nearby points), 54 not run (tiles t42, t43, t50, t51, t52, t53 and the rest of t01, t41; stopped at the end of the session) |
| push2_a1 | airborne (y in [25, 70]) final pushes: J(3.0) → J(3.0) | 23 of 24 | t01 (timeout) |
| mvJ_a1 | airborne move J(3.0) → J(3.0) | — | **false** (real counterexample, section 2.3 item 4); abandoned |
| glue | I_pf(2.0) ⊆ J(3.0) (exact) | yes | |

Tiles where the whole grounded frame (all 8 move parts and the push) is proved: **9 of 24** (t00 t02 t03 t13 t21 t22
t31 t32 t33). Per tile (m = move parts proved of 8; p = push2_a0, push2_a1):

    t03 m8 pYY  t13 m8 pYY  t23 m6 pYY  t33 m8 pYY  t43 m0 pYY  t53 m0 pYY
    t02 m8 pYY  t12 m5 pYY  t22 m8 pYY  t32 m8 pYY  t42 m0 pYY  t52 m0 pYY
    t01 m6 p--  t11 m7 pYY  t21 m8 pYY  t31 m8 pYY  t41 m1 pYY  t51 m0 p-Y
    t00 m8 pYY  t10 m7 pYY  t20 m7 pYY  t30 m6 pYY  t40 m7 pYY  t50 m0 pYY
    (tile tij: x in [-392 + 25i, -367 + 25i), z in [-88 + 30j, -58 + 30j))

**GROUNDED CHAIN: OPEN** (70 certificates missing: 2 push tiles, 68 move parts; none failed). Where it is proved, the
statement is: from any grounded on-foot state with (x, z) in I_pf(2.0) in that tile and any live-in (yaw, speed), the
frame's lateral update ends in I_pf(2.0), within the model and side conditions W, G1, V.

Confirmed (pmcore.so, not proofs): the airborne push crack and the airborne grazing move (section 2.3); 90,112,000
concrete grounded pushes at the west tip all end in I_pf(2.0); the Phase 3 corner ejection reproduced bit-exact.
Predicted (sampling, engine point evaluations = concrete): 200,000 pushes each grounded/airborne from the margin-3
shell end in I_pf(2.0) (cracks are measure-zero and were not hit); 100,000 moving frames each from I_pf(2.0): candidate
margin >= 5.36 ground, 6.46 air; final margin >= 9.8099.

## 8. Files

- model/MODEL.md (the model), proof/INVARIANTS.md (this file).
- Lemma table and steps: proof/inv.h, proof/inv_steps.h (on top of lemma.h / engine.cpp). Prover proof/prover4.cpp,
  checker proof/checker4.cpp. Binaries (rebuild: `g++ -O2 -std=gnu++17 -msse2 -mfpmath=sse -ffp-contract=off
  -fno-fast-math` of proof/engine.cpp, then prover4.cpp / checker4.cpp with build/os_sins.o build/os_coss.o) in
  model/bin/.
- Jobs: model/job4.sh (one prover run), model/check4.sh (checker on every finished certificate), model/status.py
  (per-family state), model/glue.py (composition), model/manifest.py (verbatim + SHA-256).
- Certificates and logs: model/cert/ (`*.cert`, `*.cert.check`, `*.log`).
- Concrete side: model/src/cworld.c → model/bin/cworld.so (world loader, push2, lateral, prefix, dense push scan),
  model/crackscan.py / crackscan2.py (crack scans), model/gen_vec4.py + model/src/test_diff4.cpp (differential test),
  model/laki_bound.py (exact follow bound), model/ice_probe.py, model/ice_d120.py.
- Diagnostics (untrusted): model/src/sample_move.cpp, sample_push.cpp, dbg_cell.cpp, model/leafmap.py.
- Emulator (replays only): model/emu/brlib4.py, t1.py, t2.py, t3.py, rec_entry.py (copies of boxreal's scripts with
  display :290 and shm /dev/shm/pmcore4). Re-create the recordings: start Xvfb :290, then
  `python3 t1.py; python3 t2.py; python3 t3.py; python3 rec_entry.py` in model/emu (entry1), and
  `PMC_SHM=/dev/shm/pmcore4/ PMC_DISPLAY=:290 python3 ../../tools/record.py ice_resp ice_resp` (ice_resp).
  The recordings and savestates in /dev/shm/pmcore4 were removed at the end of the session.
