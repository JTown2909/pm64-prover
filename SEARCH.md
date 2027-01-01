# pmsearch: exact breadth-first search over the pmcore lifted core

pmsearch enumerates every input sequence from one or more start states, frame by frame, merges states only when their
canonical bytes are identical, and stops at goal states (loading zones, scripted triggers, region predicates). Everything
it claims is relative to the core's model (DESIGN.md §4) and to the stated alphabet and depth. Nothing it finds is trusted
until it has been replayed in the emulator.

## Files

| file | what |
|---|---|
| `search/pmsearch.c` | driver: forked workers, disk-backed store, alphabet, watchpoints, goals, edge log |
| `search/pms_game.c` | game side (decomp headers): watched field addresses, goal predicates, state summary |
| `search/build.sh` | builds `search/pmsearch.so` (links `build/pmcore.so`; both rebuild by rename, so running searches are unaffected) |
| `tools/pmsearch.py` | Python API (`Search`, `start_from_rec`, `movie`) |
| `tools/pmsresults.py` | reads a run's `index.bin` / edges without the library (paths, ancestors) |
| `tools/goalcheck.py` | runs a recorded route and prints, per frame, the checks the search uses (triggers, sentinel, camera, FPU, stubs) |
| `tools/test_canon.py` | dead-field perturbation and save/restore determinism test |
| `search/kzn_search.py`, `kzn_f2.py`, `ice_windows.py`, `ice_ext.py`, `box_search.py` | the Phase 2 runs (below) |
| `search/an_kzn2.py`, `an_f2.py` | exact outcome analysis over the full transition graph (edge log) |
| `search/chk_replay.py`, `chk_ice.py` | emulator replay checks (bit-exactness + outcome) |

## How to run

```python
from pmsearch import *                       # tools/
c, R = start_from_rec('kzn_comm', 244)       # core loaded from emulator frame 244 (world, triggers, sprites, zones from that image)
s = Search(c, '/path/to/rundir', depth=20,
           buttons=('none', 'A', 'B', 'Z', 'CD', 'R'), R=80,      # raw stick range [-R, R] on both axes
           goals=[('clip', 2, [440, 1e9, -1e9, 1e9, -1e9, 1e9, 1, 0])],   # (name, type, params)
           depth_btnmask=[16],                # optional per-depth button restriction (bit i = buttons[i]); 0 = all
           depth_alpha=None,                  # optional per depth: 0 full alphabet, 1 neutral only, 2 custom list
           log_edges=1)                       # keep every transition (needed for exact "for all continuations" analysis)
s.add_root()                                  # current core state becomes a root (any number of roots)
print(s.verify_raw())                         # every raw stick in [-R,R]^2 x buttons vs its class representative, from the root
s.run(); s.stats(); s.depth_stats(); s.goal_firsts(); s.path(id); movie(s.path(id))
```

Goal types (`pms_game.c`): 1 player in/out of an axis box, 2 partner, 3 either, 4 kzn_18 Putrid Piranha sentinel,
5 / 6 player / partner outside a polygon set with `pms_set_polygon` (or outside a y range). Param 7 filters:
1 riding only, 2 on foot only, 3 on foot and idle/walk/run, 4 icemenu's landing rule. Trigger activations are always
goals (index + 1). Goals are terminal.

Big run files are sparse and deleted after analysis (`search/run_all.sh`). Peak disk use of one run is about 1.5 GB
(arena + table + one blob layer); RAM use is the page cache of those files.

## What one frame of search does

For each frontier state (restored from its layer blob) and each button b of the alphabet:

1. **Probe**: step with the probe stick class (raw (41, -37), processed (37, -33)).
2. **Stick use.** The stick reaches the game only through `update_input` (the 4-unit deadzone map, input.c:84-113) and
   two per-frame copies: `gPlayerStatus.stickAxis` (update_player_input, 7B440.c:18) and `gPartnerStatus.stickX/Y`
   (_use_partner_ability, partners.c:606). `gGameStatus.stickX/Y` is read elsewhere only by game_input_to_move_vector,
   which only the spinning-flower action calls (not in the core). So:
   - *fast path*: if both copies were zeroed this frame (input disabled: the wrapper around update_player_input and the
     check before _use_partner_ability record it), no stick value was read;
   - otherwise the step is redone under x86 debug-register watchpoints (perf_event, sigtrap) on the copy words. An
     access from any instruction outside the two copy functions that sees a non-zero word is a use of the stick.
     Reads of 0 are the same for every class, because the zeroing decision is made from state before the copy.
3. If the stick was not used, all classes give the same successor. This is also checked by result: a second class
   (full-tilt corner, which also sets the stick "button" bits) is stepped and its canonical bytes must be equal
   (`merge_mismatch` counts failures; it has been 0 in every run). Otherwise every class is stepped.
4. Each successor is checked for out-of-model events, goals, canonicalised, hashed and inserted.

Stick classes: all processed pairs reachable from raw [-R, R]^2 (R = 80: 153 x 153 = 23,409 classes). Raw values are
merged only by result: `pms_verify_raw` steps every raw pair (R = 80: 25,921 per button) and compares the canonical
successor with its class representative's (kzn stand: 155,526 raw inputs, 0 differ). The Ice Staircase windows were
run over the full s8 range (65,536 raw sticks) directly.

## Dedup and storage

- Key: the canonical bytes (DESIGN.md §6, about 4.6 KB). A 128-bit hash selects a slot in one of 256 locked sub-tables;
  equal hashes are confirmed by a full byte compare of the stored canonical state. A hash collision with different
  bytes is kept as a distinct state and counted (`hash128_collisions`; 0 so far).
- Store: `arena.bin` holds every state's canonical bytes (XOR against the first root, zero-run encoded: about 250-300
  bytes per state); `index.bin` holds 40 bytes per state (parent, input, depth, flags, goal); `table.bin` 16 bytes per
  slot; core save blobs (about 700 bytes encoded) live in `blob0/1.bin` only while the state is in the frontier (the
  recycled layer is hole-punched). Roots, goals and out-of-model states keep their blobs in `keep.bin`.
- All capacities are fixed per run (`max_states`, `max_arena`, `max_blob`). If one is hit, the run stops with
  `store_full` and the last complete depth is the result.

## Out of the model (reported, never expanded, never counted as impossible)

- a flagged stub fired during the step (unmodeled engine function with effect on state: DESIGN.md §4);
- MXCSR invalid-operation (NaN, out-of-range float->int: the console raises an exception there);
- camera invariant (DESIGN.md §4, camera) broken: the camera would sample a zone whose yaw is not constant 0;
- (goal states are terminal too: a trigger starts a map script the core does not run).

Counted but kept in the model: denormal operands / underflow / division by zero (`console_gap_denormal_states`). The
core and the emulator agree on them (both IEEE without flush-to-zero); the console flushes denormals. They are common:
Laki's `planarFlyDist` decays into denormals while he hovers.

## Outputs

`depth_stats()`: per depth frontier, expanded states, new states (goal / out-of-model), core steps, stick-sensitive and
-insensitive (state, button) items, duplicates, seconds. `stats()`: states, arena bytes, collisions, merge mismatches,
out-of-model counts, console-gap count. `goal_firsts()`: the first state id found per goal (BFS order: shortest), with
`path()` and `movie()` (N64 buttons, plugin buttons, raw stick per frame). With `log_edges=1`, `edges_<depth>_<w>.bin`
holds every transition (parent, input, child); `an_kzn2.py` shows how to derive "for every continuation" statements.

## Throughput (4 workers, this VM)

- stick-sensitive expansion: 33-38k steps/s per worker with inserts of new states;
- stick-insensitive layers: 140-180k steps/s total (3-4 core steps per (state, button) item: probe, watched redo,
  verification);
- a watchpoint trap costs about 27 us here (VM); a probe step with ~10 traps costs about 20 ordinary steps.

## Guarantees and exclusions

A statement "no input sequence of length <= N from S reaches G" produced here means: every sequence over the stated
alphabet (buttons x all stick classes of raw [-R, R]^2, or the stated restriction), from the stated roots, was either
expanded to depth N or ended in a goal or an out-of-model state (those are listed), under the core's model. It relies on:

1. core = emulator (bit-exact on the validation routes, DESIGN.md §7; not a proof);
2. canonical-state completeness: every field read before written in a later frame is in the canonical bytes. Argued from
   the code (DESIGN.md §6) and checked by result (tools/test_canon.py: random values in all excluded fields, then 4
   frames: 0 differences on 5 routes; save/restore determinism);
3. the stick-use detection above (static argument + watchpoints + a verification class);
4. room validity (DESIGN.md §4): no NPC, entity, moving-collider or map-script effect except the modeled goals.

Not covered: menus (START, C-left, C-right), L, button combinations (the alphabet presses at most one button per frame;
holding is covered, chords are not), raw sticks outside [-R, R] unless R = 128, and console-only behavior (denormal
flush).

## Phase 2 runs (results files in search/)

### kzn_18 corner clip (validation 3a)

Root: kzn_comm emulator frame 244 (community stand: Mario wedged after the hammer, Laki idle). Clip goal: Laki past the
o379 wall plane (x > 440). Also goals: the Piranha sentinel, triggers.
- Raw-stick check at the root: 155,526 raw inputs (161^2 x 6 buttons), 0 differ from their class representative.
- Full alphabet, depth 1: 140,454 inputs -> 112,928 distinct states (the stick class almost always matters).
- **C-down subtree** (`kzn_search.py`, `kzn_cdown_outcomes.json`): frame 1 = C-down with every one of the 23,409 stick
  classes, frames 2-20 every input. 2,173,464 states, 11.8M logged transitions, all layered (no cross-depth merges).
  Complete through depth 20 (riding control starts at 21 and the full grid explodes there). Exact outcome over the
  whole transition graph: the clip happens on frame 18 for 3,778 C-down stick classes, for every continuation; for the
  other 19,631 classes no continuation clips by frame 20. No class depends on later input. Clipping classes
  (processed stick, 0 = up, 90 = right, camera yaw 0): neutral; about 0-5 deg and 175-179 deg at any magnitude; 249-359
  deg at walking magnitude (<= 55); 341-359 deg at running magnitude. Magnitude 1 (raw 5) does not clip.
- **Family F2** (`kzn_f2.py`, `kzn_f2_outcomes.json`): every frame-1 input (140,454), then C-down with neutral stick,
  then neutral: clip (frame 19) iff the frame-1 button is none, C-down or R and the frame-1 stick is in the same 3,778
  classes; A, B, Z on frame 1 never clip. ("up 1 frame, then C-down" clips; "right 1 frame" does not, as in Phase 1.)
- Emulator replays (`kzn_replay_results.jsonl`, 8 runs: down mag 12, tiny right, up full, the BFS's first goal path,
  left run, left walk with B/A presses, R+up then C-down, Z+up then C-down): outcome agrees in all 8; core bit-exact
  to the sentinel frame 283 or to the end of the replay.

### Ice Staircase respawn (validation 3b)

Root: ice_resp frame 225 + 119 (frame f counted from the clip C-down; logged route to the C-down, neutral 1-119).
- `ice_windows.py`: every raw stick in [-128, 127]^2 for 'both' (held on 120 and 121) and 'f120' (120 only), merged by
  canonical state after 121 (43,087 / 37,327 distinct), classified with icemenu's rule. Category strings identical to
  icemenu t8 in every cell (1,080 cells). Windows: both mag 70: OOB 32-49, 54-55, no loops; f120 mag 70: OOB 32-46,
  74-80, 344-350, loops 0-4, 81-94, 351-359; both mag 40: OOB 34-42, 342-346, loops 348-352; f120 mag 40: OOB 34-44,
  72-76, 342-346, loops 0-6, 78-96, 348-358. Some in-bounds landing coordinates differ from t8 at 0.1: the t8 start
  state came from a VI-level log replay; replayed from this start the emulator gives the core's coordinates.
- 8 emulator replays (`ice_replay_results.jsonl`): all agree, all bit-exact over 406 frames.
- Extension (`ice_ext.py`): roots = the distinct states after 121, then every input on frames 122-135.
  Frames 122-135 are input-locked for the stick (player copy zeroed; Laki's copy unused); buttons still make distinct
  states (prevButtons). 'both': 43,087 roots, 3,662,395 states, complete: every state lands on frame 135; on-foot OOB
  landings: 18,708 states, all z = -7.00, x -192.80..-191.57. 'f120': the 4,173 raw sticks that loop forever reach air
  control on frame 129 and the full grid explodes; without them (36,061 roots, 3,065,185 states) every state lands on
  frame 135, OOB at z = -7.00, x -191.90..-187.24 (the 74-80 deg band lands at x -187.2). No sequence in these
  families lands anywhere else out of bounds or earlier; the Save Block platform cannot be reached by frame 135, so the
  frame-208 question is outside this horizon (the landing frame is fixed at 135, any gain must come after it).

### kzn_18 lava-pit rim box o434 (question 4)

Start states (`box_search.py`, recording `box`): Mario and Laki were **position-set** inside the box (to (-318, 25, -30)
and (-300, 40, -30), as pwclip t18) only to create the start states; everything after that is real input, and the
recording (915 frames: settle, running into the walls in 8 directions, mount, riding into the walls in 8 directions,
dismount, jump, spin, hammer) is bit-exact against the core in free and step mode. 18 roots: on foot standing at the
centre (frame 90) and running into the walls in 8 directions (frames 120-400), riding at the centre (471) and into
the walls in 8 directions (501-711). Escape goal: Mario outside the o434 ring (pwclip/box_o434.json) or y outside
[0, 170]; Laki outside is a second goal.
- Full alphabet, depth 1, every root: 18 x 140,460 inputs, 1,777,721 distinct states; no escape, no out-of-model state.
- C-down subtrees (frame 1 = C-down x every stick class, then every input): on foot at the centre (root 90) complete
  to depth 19; running into the east wall (200) and the west wall (360) complete to depth 20 (riding control starts
  on the next frame and the full grid explodes); riding roots 471, 561, 681 (C-down = dismount) complete to depth 15
  (on-foot control resumes at 16). 2.2-2.4M states per foot root, 1.65-1.68M per riding root. No escape, no Laki
  escape, no out-of-model state, 0 merge mismatches, 0 hash collisions.
- Statement: no input sequence of length <= 1 from these 18 start states leaves the box, and no input sequence that
  starts with C-down (any stick) leaves it within 19 frames (root 90), 20 frames (roots 200, 360) or 15 frames (roots
  471, 561, 681), within the core's model. Exclusions: menus, L, button chords, raw sticks outside [-80, 80], the
  console's denormal flush (console-gap states were reached and kept), NPCs / entities / scripts (none in the box), and
  any start state other than these 18. Longer free-movement sequences are out of reach of the full grid (ROADMAP).
