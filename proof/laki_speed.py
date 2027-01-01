"""Laki (not ridden) moveSpeed and Laki-Mario distance under random inputs from the consistent-history box roots."""
import sys, os, random, json, math, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
ntraj, nfr, seed = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]); roots = [int(r) for r in sys.argv[4].split(',')]
c, R = start_from_rec('box', roots[0]); L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
random.seed(seed); buf = (C.c_float * (16 * nfr))(); imgs = {}
best = dict(speed=0, dist=0, laki_margin=1e9, mario_margin=1e9)
for t in range(ntraj):
    _, ins = gen_traj(nfr); root = roots[t % len(roots)]
    if root not in imgs: imgs[root] = R.image(root)
    c.load(imgs[root], False); c.setup_partner(imgs[root]); L.traj((C.c_int * len(ins))(*ins), nfr, buf)
    for k in range(nfr):
        o = buf[16 * k:16 * k + 16]
        if int(o[8]) == 0:
            best['speed'] = max(best['speed'], o[13]); best['dist'] = max(best['dist'], math.hypot(o[5] - o[0], o[6] - o[2]))
            best['laki_margin'] = min(best['laki_margin'], margin(o[5], o[6]))
        best['mario_margin'] = min(best['mario_margin'], margin(o[0], o[2]))
print(json.dumps(best))
