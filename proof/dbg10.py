import sys, os, ctypes as C, math, json
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
f = C.c_float; yw, sp, ox, oz = f(), f(), f(), f()
for z in (-30.0, -29.999, -30.001):
    for x in (-373.0, -373.5, -374.0, -374.5, -375.0, -376.0):
        L.conc_foot(f(x), f(25.0), f(z), f(0), f(0), 0, 0, C.byref(yw), C.byref(sp), C.byref(ox), C.byref(oz))
        a = (ox.value, oz.value)
        L.conc_foot(f(x), f(25.0), f(z), f(4.0), f(270.0), 0, 0, C.byref(yw), C.byref(sp), C.byref(ox), C.byref(oz))
        print('z %.3f x %.1f idle -> (%.3f, %.3f)  run west(yaw %.2f sp %.2f) -> (%.3f, %.3f) margin %.2f' % (z, x, a[0], a[1], yw.value, sp.value, ox.value, oz.value, margin(ox.value, oz.value)))
