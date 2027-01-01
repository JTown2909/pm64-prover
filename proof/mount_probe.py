"""From consistent-history box roots, follow random trajectories; at every frame where Mario is within 11.5 of the ring
(on foot, Laki not mounted), branch: C-down, then 24 neutral frames, on the full core.  Report every branch in which
Mario (riding) or Laki ends outside the ring, with the exact input sequence (for the emulator replay)."""
import sys, os, random, json, math, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
ntraj, nfr, seed, out = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
roots = [int(r) for r in sys.argv[5].split(',')]
c, R = start_from_rec('box', roots[0]); L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
random.seed(seed); one = (C.c_float * 16)(); imgs = {}; found = []; probes = 0
CD = (C.c_int * 3)(4, 0, 0); NEU = (C.c_int * 72)(*([0] * 72)); buf = (C.c_float * (16 * 24))()
for t in range(ntraj):
    _, ins = gen_traj(nfr); root = roots[t % len(roots)]
    if root not in imgs: imgs[root] = R.image(root)
    c.load(imgs[root], False); c.setup_partner(imgs[root])
    for k in range(nfr):
        L.traj((C.c_int * 3)(*ins[3 * k:3 * k + 3]), 1, one)
        x, z, act, mnt = one[0], one[2], int(one[3]), int(one[8])
        if mnt == 0 and act in (0, 1, 2, 8, 3) and margin(x, z) < 11.5 and k % 2 == 0:
            s = c.save(); probes += 1
            L.traj(CD, 1, one); L.traj(NEU, 24, buf)
            worst = min(margin(buf[16 * j], buf[16 * j + 2]) for j in range(24))
            lworst = min(margin(buf[16 * j + 5], buf[16 * j + 6]) for j in range(24))
            if worst < 0 or lworst < 0:
                found.append(dict(t=t, root=root, frame=k, mario_before=[x, one[1], z], mario_min_margin=worst, laki_min_margin=lworst,
                                  final=[buf[16 * 23], buf[16 * 23 + 1], buf[16 * 23 + 2]], inputs=ins[:3 * (k + 1)] + [4, 0, 0] + [0] * 72))
                print('FOUND', json.dumps({kk: v for kk, v in found[-1].items() if kk != 'inputs'})); sys.stdout.flush()
            c.restore(s)
json.dump(dict(probes=probes, found=found), open(out, 'w')); print('probes', probes, 'found', len(found))
