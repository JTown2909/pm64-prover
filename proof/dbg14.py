import sys, os, ctypes as C, math, json
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
f = C.c_float; ox, oz = f(), f()
for (x, z) in [(-267.0615, -52.0264), (-267.06, -52.025), (-262.5, -28.6), (-262.2, -28.5)]:
    for sp in (0.0, 1.5, 3.0, 5.99, 5.998, 6.0):
        L.conc_mount(f(x), f(25.0), f(z), f(sp), C.byref(ox), C.byref(oz))
        print((x, z), 'start margin %.3f' % margin(x, z), 'speed', sp, '-> laki (%.3f, %.3f) margin %.3f' % (ox.value, oz.value, margin(ox.value, oz.value)))
