import sys, os, json, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
import math
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
d = json.load(open(sys.argv[1])); root, ins = d['root'], d['inputs']; a, b, step = int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
c, R = start_from_rec('box', root); im = R.image(root); c.load(im, False); c.setup_partner(im)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
n = len(ins) // 3; buf = (C.c_float * (16 * n))(); arr = (C.c_int * len(ins))(*ins); L.traj(arr, n, buf)
for k in range(a, b, step):
    o = buf[16 * k:16 * k + 16]
    print(k, ins[3*k:3*k+3], 'mario %.1f %.1f %.1f act %d' % (o[0], o[1], o[2], o[3]), 'laki %.1f %.1f moveY %.1f mount %d abil %d spd %.2f' % (o[5], o[6], o[7], o[8], o[9], o[13]))
print('stubs fired:', [s for s in c.stubs() if s[1]][:10])
