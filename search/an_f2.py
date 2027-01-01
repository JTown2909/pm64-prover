import sys, json, math, glob, numpy as np
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsresults import *
d = sys.argv[1]; res = json.load(open(d + '/result.json')); N = res['stats']['states']
idx = load_index(d, N)
depth = np.concatenate([[0], idx['depth'].astype(np.int64)]); flags = np.concatenate([[0], idx['flags'].astype(np.int64)])
E = np.concatenate([np.fromfile(f, dtype='<u4').reshape(-1, 3) for f in sorted(glob.glob(d + '/edges_*.bin'))])
pa, inp, ch = E[:, 0].astype(np.int64), E[:, 1], E[:, 2].astype(np.int64)
goal = (flags & F_GOAL) != 0
# deterministic continuation after depth 1 (custom single input, then neutral): follow each depth-1 state's chain
nxt = {}
for p_, c_ in zip(pa[depth[pa] >= 1], ch[depth[pa] >= 1]): nxt[int(p_)] = int(c_)
root = depth[pa] == 0
outcome = {}
for p_, v, c_ in zip(pa[root], inp[root], ch[root]):
    s = int(c_); k = None
    while True:
        if goal[s]: k = ('clip', int(depth[s])); break
        if s not in nxt: k = ('noclip', int(depth[s])); break
        s = nxt[s]
    outcome[decode(int(v))] = k
from collections import Counter
print('frame-1 inputs', len(outcome), Counter((o[0], b) for (b, x, y), o in outcome.items()))
print('clip depths', Counter(o[1] for o in outcome.values() if o[0] == 'clip'))
def proc(r): return 0 if abs(r) <= 4 else (r - 4 if r > 0 else r + 4)
summ = {}
for b in sorted(set(b for (b, x, y) in outcome)):
    cl = [(x, y) for (bb, x, y), o in outcome.items() if bb == b and o[0] == 'clip']
    ang = [math.degrees(math.atan2(proc(x), proc(y))) % 360 for (x, y) in cl if (proc(x), proc(y)) != (0, 0)]
    summ[b] = dict(clip=len(cl), neutral_clips=(0, 0) in cl, angle_hist_30deg=np.histogram(ang, bins=12, range=(0, 360))[0].tolist())
    print(hex(b), summ[b])
json.dump(dict(outcome={'%d,%d,%d' % k: v for k, v in outcome.items()}, summary={hex(k): v for k, v in summ.items()}), open(d + '/../kzn_f2_outcomes.json', 'w'))
