import sys, os, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
import math, json
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc2.so')
b = (C.c_float * 120)()
for k in [90, 120, 160, 200, 240, 280, 320, 360, 400, 471, 561, 711]:
    im = R.image(k); c.load(im, False); c.setup_partner(im); i = L.hist(b)
    ms = [margin(b[3*j], b[3*j+2]) for j in range(40)]
    print(k, 'idx', i, 'history entries outside ring:', sum(1 for m in ms if m < 0), 'min margin %.1f' % min(ms), 'e.g.', ['(%.0f,%.0f)' % (b[3*j], b[3*j+2]) for j in range(40) if ms[j] < 0][:3])
