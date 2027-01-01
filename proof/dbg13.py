import sys, os, ctypes as C, math, json
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
f = C.c_float; ox, oz = f(), f()
H = float.fromhex
x, y, z = H('-0x1.654002p+8'), H('0x1.9164b6p+4'), H('-0x1.e2cp+5')
for st in (0.142855, 0.142857, 0.142859):
    for air in (0, 1):
        L.conc_dismount(f(x), f(y), f(z), f(st), f(0.0), air, C.byref(ox), C.byref(oz))
        print(st, air, '->', ox.value, oz.value, 'margin %.3f' % margin(ox.value, oz.value))
print('start margin %.3f' % margin(x, z))
