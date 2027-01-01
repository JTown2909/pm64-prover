import sys, os, json, time
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
D = int(sys.argv[1]); R = int(sys.argv[2]) if len(sys.argv) > 2 else 80
c, Rr = start_from_rec('kzn_comm', 244)
GOALS = [('kzn18_sentinel', 4, []), ('clip_laki_past_o379', 2, [440, 1e9, -1e9, 245, -1e9, 1e9, 1, 0])]
s = Search(c, '@PM64_PROVER@/search/run_t', D, R=R, goals=GOALS)
s.add_root()
if '--verify' in sys.argv: t = time.time(); print('verify_raw', s.verify_raw(), time.time() - t)
r = s.run(); print('run', r, round(s.secs, 1)); print(s.stats()); print(s.depth_stats()); print(s.goal_firsts())
for name, i in s.goal_firsts().items(): print(name, s.path(i), s.summary(i))
