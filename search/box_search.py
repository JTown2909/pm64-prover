"""Phase 2 question: kzn_18 lower-room lava-pit rim box o434 (ring from pwclip/box_o434.json, walls y 25..125).
Start states: emulator frames of the 'box' recording (created by a POSITION SET of Mario / Laki inside the box, then
real inputs only; the recording is bit-exact against the core over all 915 frames).
mode 'd1'  : all roots, full alphabet, depth N (default 1)
mode 'cd'  : given roots, frame 1 = C-down x every stick class, frames 2..N every input (mount / dismount subtree)
Goal (terminal): player outside the ring or y outside [0, 170]; second goal: Laki outside (reported)."""
import sys, os, json, time
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
import ctypes as C
mode, N, out = sys.argv[1], int(sys.argv[2]), sys.argv[3]
frames = [int(x) for x in sys.argv[4].split(',')]
ring = json.load(open('@PM64_SCRATCH@/pwclip/box_o434.json'))['ring']
c, R = start_from_rec('box', frames[0])
GOALS = [('player_outside_box_o434', 5, [0, 0, 0, 170]), ('laki_outside_box_o434', 6, [0, 0, 0, 170])]
kw = dict(goals=GOALS, time_limit=4000, max_states=5_000_000, max_arena=900_000_000, max_blob=250_000_000)
if mode == 'cd': kw.update(depth_btnmask=[16], log_edges=0)
s = Search(c, out, N, **kw)
xs = (C.c_float * len(ring))(*[p[0] for p in ring]); zs = (C.c_float * len(ring))(*[p[1] for p in ring])
s.L.pms_set_polygon(len(ring), xs, zs)
roots = []
for k in frames:
    im = R.image(k); c.load(im, False); c.setup_partner(im)
    s.add_root(); roots.append(k)
s.L.pms_restore_id.argtypes = [C.c_long]
r = s.run()
res = dict(mode=mode, depth_limit=N, roots=roots, run=r, secs=round(s.secs, 1), stats=s.stats(), depths=s.depth_stats(),
           goals={k: dict(id=i, path=s.path(i), summary=s.summary(i)) for k, i in s.goal_firsts().items()})
# summary of the roots
res['root_summary'] = {}
for i, k in enumerate(roots): res['root_summary'][k] = s.summary(i + 1)
json.dump(res, open(out + '.json', 'w'))
print(json.dumps({k: v for k, v in res.items() if k != 'depths'})[:2500])
