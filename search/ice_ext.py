"""Validation 3b extension: Ice Staircase respawn.  Roots = every distinct core state after frame 121 reached from the
frame-119 state by the two stick families over ALL raw sticks (x, y in -128..127): 'both' (same stick on 120 and 121)
or 'f120' (stick on 120, neutral on 121).  Then EVERY input (full stick grid x {none, A, B, Z, C-down, R}) on frames
122..L, exhaustive BFS with exact dedup.  Goals (terminal): on foot out of bounds inside the staircase footprint
(y within 0.5 of -20, x -200..-187, z -20..0, standing idle/walk/run), the Save Block platform o80 (y 805..815), triggers."""
import sys, os, json, time
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
fam, L, out = sys.argv[1], int(sys.argv[2]), sys.argv[3]
c, R = start_from_rec('ice_resp', 225 + 119)
s119 = c.save()
roots = {}
skip = set()
if len(sys.argv) > 4 and sys.argv[4] == 'noloop':   # restriction: drop raw sticks whose neutral continuation never lands
    g = json.load(open(PM + 'work/ice_windows.json'))['grid'][fam]
    skip = set(tuple(map(int, k.split(','))) for k, o in g.items() if o == 'no landing')
    print('skipping', len(skip), 'raw sticks whose neutral continuation loops', flush=True)
for x in range(-128, 128):
    for y in range(-128, 128):
        if (x, y) in skip: continue
        c.restore(s119); c.step(0, x, y); c.step(0, x, y) if fam == 'both' else c.step(0, 0, 0)
        k = c.canon()
        if k not in roots: roots[k] = [c.save(), []]
        roots[k][1].append((x, y))
print(fam, 'distinct roots after frame 121:', len(roots), flush=True)
GOALS = [('oob_on_foot_footprint', 1, [-200, -187, -20.5, -19.5, -20, 0, 1, 4]), ('landed_in_bounds', 1, [-1e9, 1e9, -1e9, 1e9, -1e9, 1e9, 1, 4]), ('save_block_platform_o80', 1, [-1e9, 1e9, 805, 815, -1e9, 1e9, 1, 0])]
s = Search(c, out, L - 121, goals=GOALS, time_limit=3000, max_states=8_000_000, max_arena=1_300_000_000, log_edges=0)
rl = []
for k, (blob, raws) in roots.items():
    c.restore(blob); s.add_root(); rl.append(raws)
r = s.run()
import numpy as np
sys.path.insert(0, PM + 'tools'); from pmsresults import *
st = s.stats(); idx = load_index(out, st['states'])
goal = (idx['flags'] & F_GOAL) != 0
# per goal: earliest frame, distinct landing positions, and which root families reach it
res = dict(family=fam, roots=len(roots), run=r, secs=round(s.secs, 1), stats=st, depths=s.depth_stats(), goals={})
for gi, (name, t, p) in enumerate(GOALS):
    ids = np.where(goal & (idx['goal'] == 100 + gi))[0] + 1
    if not len(ids): res['goals'][name] = dict(n=0); continue
    dep = idx['depth'][ids - 1]
    first = int(ids[np.argmin(dep)])
    pos = {}
    for i in ids[:20000]:
        sm = s.summary(int(i)); pos.setdefault((sm['pos'][0], sm['pos'][2]), int(idx['depth'][i - 1]) + 121)
    # root (frames 120-121 stick) of the earliest
    seq = s.path(first); j = first
    while not (idx['flags'][j - 1] & F_ROOT): j = int(idx['parent'][j - 1])
    rr = rl[int(idx['input'][j - 1])]
    res['goals'][name] = dict(n=int(len(ids)), earliest_frame=int(dep.min()) + 121, frames=sorted(set(int(d) + 121 for d in dep)),
                              distinct_positions=len(pos), x_range=[min(k[0] for k in pos), max(k[0] for k in pos)],
                              z_values=sorted(set(k[1] for k in pos))[:10],
                              earliest=dict(raw_sticks_120_121=rr[:8], n_raw=len(rr), frames_122_on=seq, summary=s.summary(first)))
json.dump(res, open(out + '/../ice_ext_%s%s.json' % (fam, '_noloop' if skip else ''), 'w'))
print(json.dumps({k: v for k, v in res.items() if k != 'depths'})[:3000])
