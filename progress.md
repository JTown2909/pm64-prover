# pmcore progress
- 22:20 started; exploring assets
- 22:55 core builds from decomp C (34 files), loads emulator RAM via DWARF field tables, ice route recorded (1060 frames). Fixed: s32=long on LP64, libm symbol interposition (-Bsymbolic). Lakilester BSS JP 0x802BFE90.. verified (AbilityState 40/41/100..104/1), PartnerCommand static at 0x8010CEF0.
- 23:02 ICE ROUTE BIT-EXACT frames 1..855 (whole in-room route incl. Laki mount/ride/forced dismount/OOB respawn); divergence at 856 = loading-zone trigger (PA_FLAG_CHANGING_MAP, update_triggers not modeled). Oracles: camera, animNotify. Excluded: RNG, render counter D_800F7B4C, script id.
- 23:08 kzn_comm exact to 282 (sentinel cutscene starts 283), kzn_leg exact to 59 (cutscene 60), kzn_clip2 236/236 exact, fuzz sam_10 611/611, fuzz kzn_18 e1 550 (loading zone), arn_07 39 (NPC talk prompt). Throughput 72.7k fps 1 core, 239k fps 4 procs. Next: canonical hash, docs.
- 23:22 re-recorded with heap window + script list; step mode now matches free mode. canon(core)==canon(emu) on all 856 ice frames.

## Validation results (bit-exact = every compared field, every frame; about 5,000 fields per frame)
| route | frames | bit-exact (free run from frame 0) | first divergence and cause |
|---|---|---|---|
| ice (icestair2 f1_inputlog, sam_10 e0) | 1060 | 1..855 (whole in-room route: walk, step down, C-down, mount, ride, forced dismount, seam fall-up) | 856: loading-zone trigger (PA_FLAG_CHANGING_MAP; update_triggers not modeled) |
| kzn_comm (Peach Warp clip 1, community: walk, spin, hammer-left, C-down, corner clip, fall) | 305 | 1..282 | 283: Putrid Piranha sentinel script disables input (y<=100) |
| kzn_leg (clip 1, leg clip from entry 1) | 82 | 1..59 | 60: same sentinel script |
| kzn_clip2 (clip 2 after the cutscene, hold left, fall, OOB respawn, forced dismount) | 236 | all 236 | none |
| fz_sam10 (seeded random input: stick incl. deadzone, A, Z, B, C-down) | 611 | all 611 | none |
| fz_kzn18 (random, entry 0) | 608 | 1..65 | 66: loading zone |
| fz_kzn18b (random, entry 1) | 607 | 1..550 | 551: loading zone |
| fz_arn07 (random, Gusty Gulch) | 605 | 1..38 | 39: NPC talk prompt (interactingWithID; other NPCs not modeled) |
| rp_pos / rp_neg (BFS results replayed) | 278 | all 278 | none |
Step mode (reload from emulator before every frame) gives the same first divergences.
Oracles: animNotifyValue (sprite system; needed only when the hammer runs). The camera oracle is not needed (--nocam is
identical). Without animNotify: ice and kzn_leg are unchanged; kzn_comm diverges at 244 (hammer end), kzn_clip2 at 11.
Throughput: 63-73k frames/s single core, about 250k frames/s with 4 processes (pmc_run, ice workload). Save/restore
1.3M/s (12 KB state).
BFS demo (kzn_18 stand, depth 3, 18 inputs): 6,175 distinct states, 752 clipping, 1.3 s. The positive and negative
predictions were replayed in the emulator: same outcome, bit-exact.
- 23:23 Xvfb :270 stopped, /dev/shm/pmcore removed. Re-create the recordings with work/rerecord.sh (needs Xvfb :270).

# Phase 2
- 23:34 Xvfb :272, shm /dev/shm/pmcore2 (tools now take PMC_DISPLAY / PMC_SHM, defaults :272 / pmcore2). Routes re-recorded (seconds each).
- 23:42 sprite.c compiled in (player animation interpreter; PlayerSprites data lifted from RAM into MAP_32BIT host copies, component
  blocks as state). No animNotify oracle any more: kzn_comm exact 1..282 (through the hammer end at 244), kzn_clip2 236/236, ice 1..855.
  libultra guRotateF (C) + guNormalize/guMtxIdentF/guMtxCatF/guTranslateF (C transcriptions of the asm) for test_ray_entities hit points.
- 23:46 camera: curYaw is 0.0 on every frame of every route; zone settings read from RAM: all sam_10 / kzn_18 zones are
  CONSTRAIN_BETWEEN_POINTS / CONSTRAIN_TO_LINE with boomYaw 0 except kzn_18 zone 6 (invalid settings pointer). pmc_cam_check
  (checked invariant, per step) + load-time preconditions.
- 23:48 trigger.c compiled in; trigger list read from RAM; activation = goal (terminal). ice: trigger 2 (deilie -> pra_01) fires
  at frame 856 = the emulator divergence frame. kzn_18 Piranha sentinel predicate ((s32)y <= 100 && (s32)x >= 100) true on
  the state after 282 (kzn_comm) / 59 (kzn_leg) = one frame before the emulator's input disable, as the script runs first.
- 23:55 search driver (search/pmsearch.c + pms_game.c, tools/pmsearch.py). Canonical state liveness pass (input copies,
  stick retrigger state, buffers, prevButtons masked to live buttons, frame-counter parity while blinking).
  canon(core) == canon(emulator) on all 856 ice frames after excluding gGameStatus.backgroundXOffset (render).
- 00:20 stick-insensitivity: hardware watchpoints (perf_event, sigtrap) on the per-frame stick copies + exact fast path when
  both copies are zeroed (input locked). kzn stand: depth 1 full grid = 112,928 distinct states of 140,454 inputs.
- 00:35 kzn C-down subtree (frame 1 = C-down x 23,409 classes, frames 2..20 every input): 2.17M states; the clip (Laki past
  x 440) is reached at frame 18 exactly from 3,778 C-down stick classes, never (by 20) from 19,631; later input never matters.
  6 replays in the emulator agree (bit-exact to the sentinel at 283 or to the end).
- 00:45 ice windows: all 65,536 raw sticks x {both, f120}: windows identical to icemenu t8 cell by cell (OOB / in / loop);
  8 emulator replays from the same start agree and are bit-exact over 406 frames.
- 01:05 BUG found by the new save/restore determinism test: HammerHit (hammer.c BSS, JP 0x802B6E90) and the slide/misc
  action BSS were not in the state registry (free runs were exact; restore-then-step after a hammer was not). Added;
  dead-field perturbation test (tools/test_canon.py) 0 mismatches on 5 routes; all routes re-validated. Searches from
  before 01:10 discarded and re-run (search/run_all.sh).
- 01:35 re-runs after the HammerHit fix: kzn C-down subtree and F2 unchanged (same counts). Ice extension 'both' (hold on
  120-121, every raw stick, then every input 122-135): 43,087 roots, 3.66M states, every state lands on frame 135; OOB
  on-foot landings 18,708 states, all at z -7.0, x -192.80..-191.57 (380 distinct positions); no earlier landing, no
  other OOB spot. 'f120' full: stick-sensitive states appear at frame 129 (air control in the forced-dismount fall) and
  the layer explodes (store full at depth 8): exhaustive to frame 128 only; re-run without the 4,173 loop raw sticks.
- step mode re-checked: kzn_comm (only the sentinel frame), box, kzn_clip2 exact.
- 02:00-02:40 box o434: 18 roots (position set only to create them; recording bit-exact), full alphabet depth 1 per root
  (1,777,721 states), C-down subtrees: foot roots complete to 19 / 20 / 20 frames, riding roots (dismount) to 15; no escape,
  no out-of-model state. (The cd result JSONs were deleted by a cleanup glob; search/box_cd_summary.json is rebuilt from
  the run logs.)
- Disk: pmcore/ is 30 MB after cleanup (run stores up to ~1.5 GB each were deleted after analysis); /dev/shm/pmcore2 69 MB
  (removed at the end). Xvfb :272 stopped.

## Phase 2 summary
| item | result |
|---|---|
| sprite animation compiled in | hammer end internal; kzn_comm exact 1..282 (to the sentinel), kzn_clip2 236/236, free and step mode |
| camera | checked invariant (zone yaw types + per-step zone check); curYaw exactly 0 on every recorded frame |
| triggers / scripted goals | live trigger list; detection frames = emulator divergence frames (ice 856, kzn sentinel 282 / 59) |
| missing state found | HammerHit + slide/misc action BSS (save/restore determinism test); fixed, all routes re-validated |
| canonical state | liveness pass; perturbation test 0 mismatches (5 routes); canon(core) == canon(emu) on all ice frames |
| search | exact BFS, 4 workers, watchpoint stick-use detection, edge log; see SEARCH.md for results |

# Phase 3 (sound proofs; proof/)
- 02:40 Xvfb :280, shm /dev/shm/pmcore3; box + ice_resp re-recorded.
- 03:05 abstract engine: 20 decomp functions extracted verbatim (proof/extract.py -> gen/verbatim.inc) and compiled as C++
  over interval f32 (proof/ia.h); path oracle for undecided branches; summaries joined per integer result; state-set
  test_ray_colliders. Differential test vs pmcore.so: 20,000 random inputs, singleton cells bit-exact = concrete
  on all 20,000; widened cells contain the concrete result in all 15,880 evaluated (4,120 imprecise); verbatim vs
  state-set ray test 0 mismatches.
- 03:20 prover (untrusted, split tree) + checker (re-walks the tree, re-runs every leaf). Regions = half-open 1/32 grid
  squares inside the ring shrunk by a margin. Sign-split refinement for "(edge) * dist < 0" (spurious hits on planes
  through the ray origin), exhaustive float-enumeration leaves for seam coincidences (exact: point cells = concrete).
- 03:35 REAL corner ejection (concrete core): Mario idle at (-383.406, 25, -30.375) (1.6 from the (-385,-30) corner)
  is pushed to (-396.34, -23.38), outside the ring, by the 4-direction push sequence (the first push crosses the
  adjacent face, the +x ray then hits it from outside). Not reachable from the observed states (min foot margin 9.8),
  but it is why the invariant margin must be > about 2.
- 03:40 ESCAPE FOUND in random full-core trajectories from the Phase 2 box roots, REPLAYED IN THE EMULATOR, bit-exact
  (recording box_esc, validate.py free: 300/300 frames, 0 bad): root 160 + 132 frames of inputs -> Mario at
  (-426.08, 35, 39.68), riding Laki, outside the o434 ring (emulator final (-426.08, 53.0, 38.96) = core).
  Mechanism: Laki follows stale gPlayerMoveHistory entries from the room entrance (x 470..495, z -350: the Phase 2
  roots 90..280 were made by a POSITION SET, the history still holds pre-teleport points), flies away, comes back
  with flying-follow catch-up speed (moveSpeed = distance * 0.25: 108..222), C-down during the catch-up: the mount's
  four npc_test_move_simple pushes use length = moveSpeed = 153.7 -> the mount clip (pwclip: >= 39.05) puts Laki at
  (-426.08, 41.68) and Mario rides out. Roots 320..711 have all 40 history entries inside the ring.
- 03:46 census (seed 11, 1,800 x 600 frames, all 18 roots): 0 escapes (the escape is rare under random input).
- 03:50 low-speed MOUNT CLIP inside the box (concrete core, grid scan 0.25, y 25..60, Laki moveSpeed 0..6): 455,270
  points eject Laki (and Mario, riding); all within 10.13 of a face; those at margin >= 9 lie at x -375.5..-374.5,
  z -33.8..-28.3 (west corner).  None reached: beam search stalls at x = -372.000 (margin 12.61); 481 C-down branches
  near walls from consistent roots: 0 escapes; Laki follow speed from consistent roots <= 25.15.
- 04:00 per-face invariant I_pf(delta): distance to face i >= 13 max(|nx|,|nz|) - delta (where the best-aligned cardinal
  push leaves Mario: 9.81 on the 41-degree faces = the observed minimum margin 9.8099).  All 455,270 mount-clip points
  are outside I_pf(2.0).  Real float cracks found by the prover's exact enumeration: e.g. a push ray exactly on a
  quad diagonal seam misses (airborne Mario at y 25.0 near (-374, -29.8)); delta 2.0 absorbs them.
- 04:10-04:35 prover/checker: polygon conclusions (target shrunk by sqrt2 g, containment in the target grid checked by
  the checker) or target-grid membership; exhaustive leaves over any subset of x, z, y, speed; exact grid indices.
  checker6: foot_a0_s0 and foot_a1_s0 PROVED for I_pf(2.0) (87,562 / 87,193 leaves; 18 exhaustive leaves, 856 points).
- 04:40-04:55 dismount domain tightened to the exact moveSpeed range [0.142855, 0.142859] (2cos0 = 2.0f); the a1
  (airborne) dismount lemmas dropped: 25,122 dismount frames observed, never JUMPING/FALLING (action RIDE) -- and the
  a1 lemma has REAL exact counterexamples near the (-357,-70) corner (airborne ray height y+1 on a seam), so the
  JUMPING-flag case genuinely differs.  Enumeration with speed as a 4th coordinate.  Moving on-foot lemmas
  (foot_*_s1) cost about 37 ms per leaf (wide-yaw rays touch the big colliders): about 2,700 leaves per 100 s, 0
  failures in the part explored; a full part would need hours -> not completed in this session.
- 05:30 engine: axis-aligned rays enumerate their two cross coordinates when they take <= 256 binary32 values (exact
  seam decisions, the along-ray coordinate stays an interval).  Full-domain mount/dismount/foot-moving runs are
  slow only in a few regions -> lemma families are TILED (6 x 4 tiles of 25 x 30 units, hard tiles into 5 x 5
  sub-tiles); check_family.py checks every certificate and the coverage of the domain by tiles / sub-tiles.
- 05:46 checked: mount_v6g_w0..2 (west-corner window, ground mount, Laki moveSpeed <= 6) PROVED; foot_a0_s0 (delta
  2.0 and 0.3), foot_a1_s0 (delta 2.0) PROVED with the final checker.
- 06:13 mount_v6g tiles: 18 of 24 tiles proved directly in seconds; the other 6 are being done as sub-tiles.
- 07:15 stopped all provers.  mount_v6g (ground mount, Laki moveSpeed <= 6, I_pf(2.0) -> Laki margin >= 9.11): 256
  certificates checked PROVED (tiles, sub-tiles, sub-sub-tiles), 0 rejected; coverage: the whole box domain except
  pieces around the east vertices (x -272..-257, z -52..-22: t41_s41 q4x, t41_s42, t51_s04 q34/q44, t51_s14 q03/q04,
  t52_s00 (20 q), t52_s10), which did not finish.  Final engine: 20,000 point vectors bit-exact vs pmcore.so.
- cleanup: Xvfb :280 stopped (own PID 28531), /dev/shm/pmcore3 removed (recordings box, ice_resp, box_esc:
  re-create with work/rerecord2.sh box ice_resp and proof/replay_box.py data/escape_t1361.json box_esc 140, needs
  Xvfb + PMC_DISPLAY/PMC_SHM), obsolete binaries and partial certificates removed.  proof/ is about 100 MB.
- 07:45 final: mount_v6g family, 257 certificates PROVED (629,071 leaves): 21 of 24 tiles fully covered; tiles
  t41 / t51 / t52 each miss 2 of 25 sub-tiles (a strip of at most 95 square units inside x [-272, -257],
  z [-52, -22] near the east vertices; runs timed out, none failed).  Final-engine differential test: 20,000 point
  vectors bit-exact, 19 widened cells contained (run stopped).  PROOFS.md written.  No own processes left running.

## Phase 3 summary
| item | result |
|---|---|
| abstract engine | 20 decomp functions verbatim over binary32 intervals; path oracle; summaries; exact seam enumeration |
| checker | independent split-tree walk + leaf re-evaluation; 3 corrupted certificates rejected |
| box escape | FOUND from the Phase 2 roots and replayed in the emulator bit-exact (stale partner history -> mount clip) |
| other exits (core) | corner ejection (within 1.6 of (-385,-30)); low-speed mount clip (margin <= 10.13); none reached |
| proved | standing frame keeps I_pf(2.0) (grounded + airborne) and I_pf(0.3); low-speed ground mount from I_pf(2.0) keeps Laki >= 9.11 inside, whole box except an east strip of <= 95 sq units |
| not proved | moving on-foot frame, ride, dismount, airborne / fast mount, partner-follow bound; Ice Staircase questions |

# Phase 4 (model + inductive invariants; model/, proof/inv*.h, proof/prover4.cpp, proof/checker4.cpp)
- 14:45 started.  Xvfb :290 (own), shm /dev/shm/pmcore4.
- 14:55 frame split for the on-foot invariant: collision_main_lateral = move (everything but the final pushes:
  enableCollisionOverlapsCheck = 1 skips exactly those) + push2 (the two verbatim lines).  Point sampling (engine =
  concrete): candidate margin >= 5.36 ground / 6.46 air from I_pf(2); final margin >= 9.8099.
- 15:10 cost diagnosis: the push lemmas chased vertical face edges (vertex x) and quad diagonal seams down to 1/32 x
  0.04 cells.  Fixes: prover splits first at ring-vertex coordinates (untrusted heuristic); engine gets an optional
  SEAM SPLIT for axis-aligned horizontal rays (enumerate the horizontal cross coordinate, partition the height at the
  sign changes of every edge expression; any partition is sound; default off, so Phase 3 certificates check unchanged,
  re-checked cert7/mount_v6g_w1 and cert8 t53 with the new engine: PROVED as before).  Leaf token M = seam-split leaf.
- 15:20 REAL CRACK (lemma counterexample, confirmed in pmcore.so itself via model/src/cworld.c, a world loader that
  needs no recording): airborne Mario at (-330.8298034667969, 25.001155853271484, 14.0) is not moved by the final
  pushes although face (-331,20)-(-314,20) is 6.0 away: the +z push ray at height y+1 = 26.00116 passes through the
  quad's diagonal seam (x = -331 + 17 (h-25)/100) and both triangle tests fail.  So push2 J -> I_pf(2) is FALSE in the
  air; the airborne invariant is J(3) -> J(3) (cracks leave Mario unmoved, inside J).  Grounded pushes (y = 25.0) show
  no crack (the height is one binary32 value, the cross coordinate is enumerated exactly).
- 15:30 real entry re-created in the emulator (boxreal t1..t3 + rec_entry, copies in model/emu/ on :290): entry1,
  151 frames, validate.py free 151/151 bit-exact; riding at (-281.833, 36.7, -8.674) as in boxreal.  ice_resp
  re-recorded: 406/406 bit-exact.
- 15:40 differential test of the Phase 4 engine vs pmcore.so (model/gen_vec4.py + src/test_diff4.cpp, no recording
  needed): 4,000 vectors, both engine modes: 8,000 singleton cells bit-exact, 2,000 widened cells contained, 0 unsound.
- 15:45 west-corner tip (x -381.95..-381.70, z -30.7..-29.36, grounded): the prover's push tile t01 timed out there
  (interval correlation loss: two z-pushes pin z near the vertex z = -30, where the -x ray meets the vertical edge);
  concrete scan of 90,112,000 points in pmcore.so: 0 outside I_pf(2) (evidence, not proof).
- 16:00 CEGAR: mvJ_a1 (airborne move J(3) -> J(3)) is FALSE, concrete in pmcore.so: from (-373.6875, 25, -51.5), margin
  3.01, curSpeed 4 at 44 deg -> candidate (-370.909, -54.378), margin 2.66.  Cause (decomp): the yaw +-35 overlap tests
  never push; the code keeps the copy of the test that did not hit (7BB60.c:720-731), so only both-hit vetoes the
  move.  MODEL.md corrected.  The airborne invariant is open (the final pushes are the only restoring step and they
  have real cracks in the air).  Switched to the grounded chain I_pf(2) -> J(3) -> I_pf(2) (families move_a0, push2_a0).
- 16:10 Ice: along the recorded path the stick is read on frames 20..121, not on 122..125; 43,087 distinct states after
  frame 120 (all s8 sticks); the different-sticks closure would be ~1.0e9 core steps (not run).  Follow bound
  (laki_bound.py, exact): 36.325 at margin 9.1, 40.255 at margin 3.0 (clip needs 39.05).
- 16:45 stopped.  checker4: 169 certificates PROVED, 0 rejected (push2_a0 22/24, move_a0 124/192, push2_a1 23/24);
  whole grounded frame proved on 9 of 24 tiles; grounded chain OPEN (70 missing, none failed: timeouts at the vertex
  tips, one abort from interval overflow at denormal speeds).  Differential test 20,000 vectors: 0 unsound.  Negative
  tests: 4 corrupted certificates rejected.  Manifest: verbatim.inc re-extracted identical.  Xvfb :290 (own PID 29068)
  stopped, /dev/shm/pmcore4 removed; model/ is 41 MB.
