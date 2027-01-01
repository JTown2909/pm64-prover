"""Regenerate trajectory t of traj_check.py (same seed) and print the frames around the first exit from the box."""
import sys, os, random, json, math, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
seed, T, nfr = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3])
random.seed(seed)
for t in range(T + 1):
    root, ins = gen_traj(nfr)
print('root', root)
c, R = start_from_rec('box', root); im = R.image(root); c.load(im, False); c.setup_partner(im)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
buf = (C.c_float * (16 * nfr))(); arr = (C.c_int * len(ins))(*ins); L.traj(arr, nfr, buf)
first = None
for k in range(nfr):
    o = buf[16 * k:16 * k + 16]
    if margin(o[0], o[2]) < 0 and first is None: first = k
s = max(0, (first or 0) - 25)
for k in range(s, min(nfr, (first or 0) + 8)):
    o = buf[16 * k:16 * k + 16]
    print(k, 'in', ins[3 * k:3 * k + 3], 'mario %.3f %.3f %.3f act %d flags %x' % (o[0], o[1], o[2], o[3], int(o[4])), 'laki %.2f %.2f moveY %.1f mount %d abil %d spd %.2f' % (o[5], o[6], o[7], o[8], o[9], o[13]), 'margin %.2f' % margin(o[0], o[2]))
json.dump(dict(root=root, inputs=ins, first_out=first), open('data/escape_t%d.json' % T, 'w'))
