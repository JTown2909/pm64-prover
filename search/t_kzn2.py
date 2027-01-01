import sys, os, json, time
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
D = int(sys.argv[1]); mask1 = int(sys.argv[2])
c, Rr = start_from_rec('kzn_comm', 244)
GOALS = [('kzn18_sentinel', 4, []), ('clip_laki_past_o379_plane_x440', 2, [440, 1e9, -1e9, 1e9, -1e9, 1e9, 1, 0])]
s = Search(c, '@PM64_PROVER@/search/run_t', D, goals=GOALS, depth_btnmask=[mask1], time_limit=600)
s.add_root()
r = s.run(); print('run', r, round(s.secs, 1)); print(s.stats())
g = s.goal_firsts(); print(g)
for name, i in g.items(): print(name, s.path(i), s.summary(i))
