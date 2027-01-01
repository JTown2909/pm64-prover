import sys, os, ctypes as C, math, json
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
exec(open(os.path.dirname(os.path.abspath(__file__)) + '/traj_common.py').read())
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
f = C.c_float; ox, oz = f(), f()
H = float.fromhex
for (x, y, z) in [(H('-0x1.754004p+8'), H('0x1.90870ep+5'), H('-0x1.734p+5')), (H('-0x1.722802p+8'), H('0x1.24eafcp+5'), H('-0x1.6bcp+5'))]:
    for st in (0.142, 0.1425, 0.1429):
        L.conc_dismount(f(x), f(y), f(z), f(st), f(0.0), 0, C.byref(ox), C.byref(oz))
        print((x, y, z), st, '->', ox.value, oz.value, 'margin %.3f' % margin(ox.value, oz.value))
