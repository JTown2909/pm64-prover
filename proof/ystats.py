"""Max / min Mario y per action state (and when riding) under random inputs from all box roots."""
import sys, os, random, json, math, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
ntraj, nfr, seed = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3])
c, R = start_from_rec('box', 90); L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
random.seed(seed); buf = (C.c_float * (16 * nfr))(); st = {}; imgs = {}
for t in range(ntraj):
    root, ins = gen_traj(nfr)
    if root not in imgs: imgs[root] = R.image(root)
    c.load(imgs[root], False); c.setup_partner(imgs[root]); L.traj((C.c_int * len(ins))(*ins), nfr, buf)
    px = pz = None
    for k in range(nfr):
        o = buf[16 * k:16 * k + 16]; a = int(o[3]); s = st.setdefault(a, [1e9, -1e9, 0, 0.0])
        s[0] = min(s[0], o[1]); s[1] = max(s[1], o[1]); s[2] += 1
        if px is not None: s[3] = max(s[3], math.hypot(o[0] - px, o[2] - pz))
        px, pz = o[0], o[2]
print('action: [y min, y max, frames, max lateral step]')
for a in sorted(st): print(a, [round(v, 3) for v in st[a]])
