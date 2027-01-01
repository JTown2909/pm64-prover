import sys, json, math, numpy as np
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsresults import *
d = '@PM64_PROVER@/search/run_t'
N = int(sys.argv[1]); MAXD = int(sys.argv[2])     # number of states; last complete depth
idx = load_index(d, N)
depth = idx['depth'].astype(np.int64); par = idx['parent'].astype(np.int64)
anc = np.zeros(N + 1, dtype=np.int64)
ids = np.arange(1, N + 1)
for dd in range(1, depth.max() + 1):
    sel = ids[depth == dd]
    if dd == 1: anc[sel] = sel
    else: anc[sel] = anc[par[sel - 1]]
goal = (idx['flags'] & F_GOAL) != 0
oom = (idx['flags'] & (F_OOM_STUB | F_OOM_FPU | F_OOM_CAM)) != 0
d1 = ids[depth == 1]
inp = {int(i): decode(int(idx[i - 1]['input'])) for i in d1}
g_by = np.bincount(anc[ids[goal]], minlength=N + 1)
# non-goal states at the last complete depth (still "alive", not clipped) per ancestor
alive = ids[(depth == MAXD) & ~goal & ~oom]
a_by = np.bincount(anc[alive], minlength=N + 1)
gd = {}
for i in ids[goal]: gd.setdefault(int(depth[i - 1]), 0); gd[int(depth[i - 1])] += 1
print('goal states by depth', gd, 'oom states', int(oom.sum()))
cls = {'always': [], 'never': [], 'depends': []}
for i in d1:
    g, a = int(g_by[i]), int(a_by[i])
    k = 'always' if g and not a else ('never' if a and not g else ('depends' if g and a else 'none'))
    cls.setdefault(k, []).append(inp[int(i)])
print({k: len(v) for k, v in cls.items()})
def proc(r): return 0 if abs(r) <= 4 else (r - 4 if r > 0 else r + 4)
def ang(x, y): return round(math.degrees(math.atan2(proc(x), proc(y))) % 360, 1)
def mag(x, y): return round(math.hypot(proc(x), proc(y)), 1)
for k in ('always', 'never', 'depends'):
    v = cls.get(k, [])
    if not v: continue
    angs = sorted(set(ang(x, y) for (b, x, y) in v if (x, y) != (0, 0)))
    mags = [mag(x, y) for (b, x, y) in v]
    print(k, 'n', len(v), 'neutral included:', any((x, y) == (0, 0) for (b, x, y) in v), 'magnitude range', min(mags), max(mags),
          'angle range', angs[:3], '...', angs[-3:] if angs else None)
json.dump({k: [list(t) for t in v] for k, v in cls.items()}, open(d + '/../kzn_cdown_classes.json', 'w'))
# representative goal paths: earliest, and for a few distinct C-down sticks
gi = ids[goal]
print('example goal path', path(idx, int(gi[0])))
