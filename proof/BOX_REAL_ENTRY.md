# boxreal: the o434 escape from a real entry (JP 1.0)

## Answer

**The Phase 3 escape does not work after a real entry.** Every real way into o434 that was found rides Lakilester in.
Leaving the ride resets `gPlayerMoveHistory` to one point inside the box. After that, Laki's catch-up speed is bounded
below what the escape needs (36.32 vs 39.05).

## 0. Which room

- Box o434 (the lava-pit rim: x -385..-250, z -80..20, walls y 25-125) is in **kzn_18 Boss Antechamber**, on the lower
  level, not in kzn_19 Boss Room.
  - Decomp: `kzn_18_hit.h` has `COLLIDER_o434 = 0x14`.
  - The pwclip and pmcore collision dumps are both of kzn_18.
- At story 51 the lower level sits under the post-Ch5 lava sheet off1 (y 170, surface lava; `kzn_18/main.c`).
- The Peach Warp route crosses this level: clip 2, "jump down onto the edge of the room below", then deili1 to
  kzn_19 entry 1.
- No source (PMA, TAS 4587S/5515S, MarioWiki, glitchdb) describes how people enter this box.

## 1. Real entry (confirmed in the emulator, bit-exact)

**Setup.** Room warp to kzn_18 entry 2 (the lower door from kzn_19, (490, 25, -5)), story 51, Lakilester out. This is
the state you get by walking back from kzn_19's lower door on the Peach Warp route. Everything after the warp is
controller input.
1. The Putrid Piranha sentinel scene plays; A is mashed through it.
2. Walk west to (-219.879, 25, -29.8), east of the ring. Let Laki settle (40 frames).

**Entry inputs** (world yaw 0 = up on the stick; the camera yaw is 0 here):
1. 2 neutral frames.
2. Stick world yaw 225 (down-left) at full tilt (raw -57, -57) for 15 frames.
3. Stick yaw 0 (up) at full tilt (raw 0, 80) for 12 frames.
4. C-down.

**What happens.**
- Mario is at (-249.765, 25, 0.353), outside the ring's east faces (margin -10.4).
- Laki is in hop-follow. His moveSpeed at MOUNT_1 is 6.0.
- The N/E/S/W mount legs clip through the wall. Mario ends up riding inside at **(-281.833, 36.7, -8.674)**
  (margin 20.67).

**Verification.** Recording `entry1` (151 frames: entry, 60 riding, dismount, 60 on foot).
`validate.py entry1 free` gives 151/151 frames with 0 differing fields.

**Other entries found by the core** (from the same east-of-ring spot):
- Search space: stick yaw t1 for n1 frames, then yaw t2 for n2 frames, then C-down. 228,096 inputs tried.
- 10 families entered. In each, Mario lands riding at (-283.7..-279.2, -9.4..-7.9) or (-282.4..-280.3, -58.8..-56.1).
- The families, as (t1, n1, t2, n2): (225, 15, 0, 12), (225, 15, 15, 12), (265, 40, 225, 4), (275, 60, 150, 2),
  (275, 60, 165, 2), (285, 30, 165, 2), (290, 30, 165, 10), (295, 25, 165, 10), (310, 20, 150, 8), (315, 20, 150, 8).
- These are predicted only: just (225, 15, 0, 12) was replayed in the emulator.

**Leg-only prediction** (core's `npc_test_move_simple_with_slipping`, no end-of-flight test): clipping in from outside
needs moveSpeed 6.75..60, depending on the spot. The widest window is at (-253, 7): 7.0..60. Idle or trailing Laki
(0..4.6) does not reach that; hop-follow (6.0) and catch-up speeds do.

## 2. The follow path after the real entry (emulator = core)

| moment | `gPlayerMoveHistory` (40 entries) | index / read / follow state |
|---|---|---|
| just before the entry C-down | the walk path, all outside the ring (x -163..-269) | 39 / 20 / 1 |
| riding inside (60 frames later) | unchanged: all 40 points still outside | 0 / 21 / 5 |
| 60 frames after the dismount | only (-281.833, -10.531) and (-270.151, -19.797), both inside (margin 17.1 or more) | 2 / 0 / 5 |

**Why.** While riding, the path is not updated and cannot be used. On foot, C-down during a ride is a dismount.
- `RIDE_STATE_FINISH_2` calls `partner_clear_player_tracking` (lakilester.c:984). It sets all 40 entries to Laki's spot.
- The partner Update restarts with `partner_flying_enable(…, 1)`, which sets them to `wSavedPartnerPos`, the same spot.
- Every other way to end the ride also clears or re-enables the path:
  - HIT_FIRE (lakilester.c:961);
  - PutAway / partner switch (lakilester.c:1093, 1118, 1145; partners.c:848-992 put `wSavedPartnerPos` at Mario).

So when Mario first has on-foot control inside the box, no outside point is left.

## 3. Catch-up mount tests after the real entry (core; best case replayed in the emulator)

**Family sweep** (`tools/s4.py`, root = `entry1` frame 61, riding):
- Inputs: C-down (dismount), then stick at yaw 0..345 (15° steps) and magnitude 0/40/80 for N = 0..120 frames, then
  C-down with the stick neutral or held, then 70 neutral frames.
- 11,737 trajectories, 10,282 mounts, **0 escapes**.
- Highest Laki moveSpeed at a mount: **23.627** (yaw 285, full tilt, N = 33, C-down neutral).

**That case in the emulator** (recording `attempt1`, 195 frames; `validate.py` 195/195 frames, 0 differing fields):
- The mount runs at speed 23.627.
- Mario stays inside, riding at **(-360.122, 36.02, -27.658)**.

**Random real input** (`tools/s5.py`: 3,000 trajectories x 400 frames, roots `entry1` 61 and 150; A, B, Z, C-down,
any stick):
- 1.2M frames, 11,741 mounts, **0 escapes**.
- Laki follow moveSpeed max 25.48; mount speed max 22.17.
- Mario margin min 9.8099; Laki margin min 12.75.
- These match Phase 3's consistent roots (25.15 / 9.8099 / 12.95).

## 4. Why it cannot work: the speed bound (decomp reading + numbers)

**The bound from the follow code.**
- `partner_flying_follow_player` case 0 (partners.c:1836-1880) starts with speed0 = 3, or 0.25 x dist(Laki, Mario)
  when that distance is 50 or more, or 8 when Laki is below Mario.
- The loop changes the speed once against the current history target T. It ends as one of:
  - 0;
  - 0.25 d_T;
  - speed0 + 0.0625 d_T, and only when speed0 < 0.25 d_T;
  - 6 or 7 or less when Laki is below Mario.
- So **moveSpeed < 0.3125 x dist(Laki, T)**. The other states set small speeds: state 5 gives 0 or 2, state 15 gives
  distance/16, hop-follow at most 5 or 6.

**Applied to the box.**
- Laki never overshoots a target, so he stays in the convex hull of his start point and the history points.
- After a riding entry, all of these are Mario or Laki positions inside the ring at margin 9.1 or more:
  - Mario on foot: 9.8099 or more observed; I_pf(2.0) proved for the standing frame (Phase 3).
  - Laki riding: 9.11 or more (Phase 3 mount lemma); 12.75 or more observed.
- The ring shrunk by 9.1 has diameter **116.24**, which gives moveSpeed **< 36.32**.

**What the escape needs.** Leg scan (`tools/legmap_out.py`, prediction: every 0.5 grid spot at margin 9.8 or more,
speed 0..45 in 0.05 steps):
- The lowest speed that puts the mount point outside is **39.05** at every margin of 10.2 or more. This matches
  pwclip's 39.05.
- The only lower values are the known west-corner low-speed clip: x = -374.5, z -31.5..-28.5, margin 9.82..10.19,
  speeds 4.55..7.55.
  - This is Phase 3's exit B. It does not depend on the path.
  - It is still not reached: the beam search stops at x = -372.0.
  - It is not proved unreachable either (the moving-frame lemma is open).

**Conclusion.** 36.32 < 39.05, so the catch-up clip needs a history point (or a Laki position) outside the margin-9.1
hull. After a real entry there is none.

## 5. What would be needed

An entry that leaves Mario **on foot** inside o434 with history points or Laki far away. Getting 39.05 needs a target
roughly 125 or more from Laki, i.e. outside the box. In Phase 3, speed 153.7 came from points 800 units away at the
kzn_18 entry 1.

Candidates:
1. **A position jump that skips `partner_clear_player_tracking` and `partner_flying_enable`.**
   - The OOB respawn (77480.c:614-633) can do this, but it puts Mario at lastGoodPos, the last floor he stood on.
   - lastGoodPos could only be inside the box if he had already been inside.
   - The lava reset goes to o382 (50, 200, -185).
2. **Dropping in from above, on foot.**
   - Only the ring's west part (x -385..-345) is not under off1, and the walls are 100 tall (jump peak 62.96).
   - No real way to be above y 125 there was found.
   - Even then, the fall path would be above the ring in xz, so it would not give far points.
3. **A teleport by RAM write.** This is what the Phase 2 roots used.

None of these was found as a real route. Every real entry found goes through the mount, and the dismount removes the
stale path.

## 6. Files (boxreal/)

- `tools/brlib.py`: emulator helpers (display :284, shm /dev/shm/boxreal; copied from pmcore emulib/record).
- `tools/brconc.c` / `brconc.so`: per-frame core trace, history dump, mount-leg predictor; links to pmcore.so.
- `tools/brcore.py`: core trace and ring margin.
- Emulator scripts: `t1.py`..`t3.py` (entry 2, scene, walk), `mkrec.py` (recording `eor`), `rec_entry.py`
  (`entry1`), `rec_attempt.py` (`attempt1`).
- Core scripts: `s1.py`, `s2.py` (entry search), `s3.py` (history through the ride and dismount), `s4.py`
  (catch-up sweep), `s5.py` (random), `legmap.py` / `legmap_out.py` (leg predictions in / out).
- Results:
  - `work/s2.json`, `work/s4.json`, `work/s5_1.json`;
  - `work/legmap_in.json`, `work/legmap_out.json`;
  - `work/entry1_emu.json`, `work/attempt1_emu.json`;
  - `work/*.meta.json` (recorded inputs).
- The recordings and savestates were in /dev/shm/boxreal and have been removed. To re-create them: run t1 to t3
  (they save `after_scene.st` and `east_of_ring.st`), then `mkrec.py east_of_ring.st eor`, `rec_entry.py`,
  `rec_attempt.py`, all on an Xvfb at :284.
- **RAM writes:** none for positioning. Setup is a room warp plus story, partner and item writes (pmcore/pwclip
  `boot`). Memory was only read, for measurement.
