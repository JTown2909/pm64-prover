"""kzn corner family F2: every frame-1 input (full stick grid x 6 buttons, exhaustive), then C-down with neutral stick on
frame 2, then neutral: which frame-1 inputs still give the clip (Laki past x 440 by frame 20)."""
import sys, os, json
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
out = sys.argv[1]
c, Rr = start_from_rec('kzn_comm', 244)
GOALS = [('kzn18_sentinel', 4, []), ('clip_laki_past_o379_plane_x440', 2, [440, 1e9, -1e9, 1e9, -1e9, 1e9, 1, 0])]
s = Search(c, out, 20, goals=GOALS, depth_alpha=[0, 2] + [1] * 18, custom=[(4, 0, 0)], log_edges=1, time_limit=3000)
s.add_root(); r = s.run()
json.dump(dict(run=r, stats=s.stats(), depths=s.depth_stats(), goal_first={k: s.path(i) for k, i in s.goal_firsts().items()}), open(out + '/result.json', 'w'))
print(s.stats(), s.goal_firsts())
