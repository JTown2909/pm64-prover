"""Exact outcome analysis over the full transition DAG of the kzn C-down search (edges_*.bin + index.bin)."""
import sys, json, math, glob, numpy as np
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsresults import *
d = sys.argv[1]; res = json.load(open(d + '/result.json')); N = res['stats']['states']; MAXD = len(res['depths'])
idx = load_index(d, N)
depth = np.concatenate([[0], idx['depth'].astype(np.int64)]); flags = np.concatenate([[0], idx['flags'].astype(np.int64)])
E = np.concatenate([np.fromfile(f, dtype='<u4').reshape(-1, 3) for f in sorted(glob.glob(d + '/edges_*.bin'))])
pa, inp, ch = E[:, 0].astype(np.int64), E[:, 1], E[:, 2].astype(np.int64)
print('edges', len(E), 'states', N, 'max depth', MAXD)
layered = np.all(depth[ch] == depth[pa] + 1)
print('every edge goes from depth d to d+1 (layered DAG, no cross-depth merges):', bool(layered))
goal = (flags & F_GOAL) != 0; oom = (flags & (F_OOM_STUB | F_OOM_FPU | F_OOM_CAM)) != 0
# reach[s]: some continuation (within the searched depth) reaches the clip goal; avoid[s]: some continuation is still
# unclipped at depth MAXD (or ends out of model: counted separately)
reach = goal.copy(); avoid = (~goal) & (~oom) & (depth == MAXD); unk = oom.copy()
order = np.argsort(-depth[pa], kind='stable')
for dd in range(MAXD - 1, -1, -1):
    sel = depth[pa] == dd
    p, c_ = pa[sel], ch[sel]
    r = np.zeros(N + 1, bool); a = np.zeros(N + 1, bool); u = np.zeros(N + 1, bool)
    np.logical_or.at(r, p, reach[c_]); np.logical_or.at(a, p, avoid[c_]); np.logical_or.at(u, p, unk[c_])
    m = (depth == dd) & ~goal & ~oom
    reach[m] = r[m]; avoid[m] = a[m]; unk[m] = u[m]
d1 = np.where(depth == 1)[0]
# the C-down stick class of each depth-1 state (edges from the root)
root_edges = depth[pa] == 0
cls_of = {}
for p_, v, c_ in zip(pa[root_edges], inp[root_edges], ch[root_edges]): cls_of.setdefault(int(c_), []).append(decode(int(v)))
cat = {}
for s_ in d1:
    k = 'always clips' if reach[s_] and not avoid[s_] else 'never clips' if avoid[s_] and not reach[s_] else 'depends on later input' if reach[s_] and avoid[s_] else 'neither'
    cat.setdefault(k, []).extend(cls_of.get(int(s_), []))
print({k: len(v) for k, v in cat.items()}, '(stick classes on the C-down frame; total', sum(len(v) for v in cat.values()), ')')
def proc(r): return 0 if abs(r) <= 4 else (r - 4 if r > 0 else r + 4)
def polar(x, y): return (round(math.degrees(math.atan2(proc(x), proc(y))) % 360, 2), round(math.hypot(proc(x), proc(y)), 2))
summ = {}
for k, v in cat.items():
    pol = [polar(x, y) for (b, x, y) in v]
    nz = [p for p in pol if p[1] > 0]
    summ[k] = dict(n=len(v), neutral=(0, 0) in [(x, y) for (b, x, y) in v], mag_min=min(p[1] for p in pol), mag_max=max(p[1] for p in pol))
    # angular histogram in 10 degree bins (processed stick angle, 0 = up, 90 = right; camera yaw 0)
    h = np.histogram([p[0] for p in nz], bins=36, range=(0, 360))[0]
    summ[k]['angle_hist_10deg'] = h.tolist()
    print(k, summ[k])
gdepth = {}
for s_ in np.where(goal)[0]: gdepth[int(depth[s_])] = gdepth.get(int(depth[s_]), 0) + 1
print('clip goal states by depth', gdepth)
json.dump(dict(categories={k: [list(t) for t in v] for k, v in cat.items()}, summary=summ, goal_depths=gdepth, layered=bool(layered),
               edges=len(E)), open(d + '/../kzn_cdown_outcomes.json', 'w'))
