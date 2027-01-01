"""Flags of Mario during the Laki dismount jump (MountState 2, AbilityState 3..5) under random inputs."""
import sys, os, random, json, math, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
c, R = start_from_rec('box', 90); L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
random.seed(int(sys.argv[3])); nfr = int(sys.argv[2]); buf = (C.c_float * (16 * nfr))(); imgs = {}
n = 0; jf = 0; acts = {}
for t in range(int(sys.argv[1])):
    root, ins = gen_traj(nfr)
    if root not in imgs: imgs[root] = R.image(root)
    c.load(imgs[root], False); c.setup_partner(imgs[root]); L.traj((C.c_int * len(ins))(*ins), nfr, buf)
    for k in range(nfr):
        o = buf[16 * k:16 * k + 16]
        if int(o[8]) == 2 and int(o[9]) in (3, 4, 5):
            n += 1; acts[int(o[3])] = acts.get(int(o[3]), 0) + 1
            if int(o[4]) & 6: jf += 1
print('dismount frames', n, 'with JUMPING|FALLING', jf, 'action states', acts)
