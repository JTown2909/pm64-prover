"""Random-input escape census on the full core from the 18 box roots: every trajectory that gets Mario outside the
o434 ring (margin < 0) is recorded with its root, first frame outside, Mario's action state, the Laki mount state and
Laki's largest moveSpeed in the 20 frames before."""
import sys, os, random, json, math, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
ntraj, nfr, seed, out = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
roots = [int(r) for r in sys.argv[5].split(',')] if len(sys.argv) > 5 else ROOTS
c, R = start_from_rec('box', roots[0])
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
random.seed(seed); buf = (C.c_float * (16 * nfr))()
res = dict(ntraj=ntraj, nfr=nfr, seed=seed, roots=roots, per_root={}, escapes=[])
imgs = {}
for t in range(ntraj):
    root0, ins = gen_traj(nfr); root = roots[t % len(roots)] if len(sys.argv) > 5 else root0
    if root not in imgs: imgs[root] = R.image(root)
    c.load(imgs[root], False); c.setup_partner(imgs[root])
    arr = (C.c_int * len(ins))(*ins); L.traj(arr, nfr, buf)
    pr = res['per_root'].setdefault(str(root), [0, 0]); pr[0] += 1
    for k in range(nfr):
        o = buf[16 * k:16 * k + 16]
        if margin(o[0], o[2]) < 0:
            pr[1] += 1
            sp = max(buf[16 * j + 13] for j in range(max(0, k - 20), k + 1))
            res['escapes'].append(dict(t=t, root=root, frame=k, mario=[o[0], o[1], o[2]], act=int(o[3]), mount=int(o[8]),
                                       abil=int(o[9]), laki_speed_max20=sp, inputs=ins[:3 * (k + 1)]))
            break
json.dump(res, open(out, 'w'))
print(json.dumps(dict(per_root=res['per_root'], n_esc=len(res['escapes']),
    mech=sorted(set((e['act'], e['mount'], round(e['laki_speed_max20'])) for e in res['escapes']))[:40])))
