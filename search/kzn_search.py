"""Validation 3a: kzn_18 corner clip from the community stand state (kzn_comm emulator frame 244: Mario wedged after the
hammer, Laki idle; the recorded route presses C-down on frame 245).  Exhaustive BFS, full stick grid (raw -80..80) x
{none, A, B, Z, C-down, R}, frame 1 restricted to C-down (all 23,409 stick classes), frames 2..D all inputs.
Goals: Laki past the o379 wall plane (x > 440) = clip; kzn_18 sentinel; triggers."""
import sys, os, json, time
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
D = int(sys.argv[1]); out = sys.argv[2]
c, Rr = start_from_rec('kzn_comm', 244)
GOALS = [('kzn18_sentinel', 4, []), ('clip_laki_past_o379_plane_x440', 2, [440, 1e9, -1e9, 1e9, -1e9, 1e9, 1, 0])]
s = Search(c, out, D, goals=GOALS, depth_btnmask=[16], time_limit=3000, log_edges=1)
s.add_root()
bad, n = s.verify_raw(); print('raw-stick check at the root: %d raw inputs, %d differ from their class representative' % (n, bad), flush=True)
r = s.run()
res = dict(run=r, secs=round(s.secs, 1), stats=s.stats(), depths=s.depth_stats(), goal_first={k: dict(id=i, path=s.path(i), movie=movie(s.path(i)), summary=s.summary(i)) for k, i in s.goal_firsts().items()},
           raw_check=dict(raw=n, mismatch=bad), nclasses=s.L.pms_nclasses())
json.dump(res, open(out + '/result.json', 'w'))
print(json.dumps({k: v for k, v in res.items() if k != 'depths'})[:1500])
