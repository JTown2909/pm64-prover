import sys, os, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
f = C.c_float
for (x, z, y) in [(-269.995, -0.03, 65.0), (-269.995, -0.03, 64.5), (-269.995, -0.03, 25.0), (-270.0, 0.0, 65.0)]:
    for yw in (0.0, 90.0, 180.0, 270.0):
        ox, oz = f(), f()
        r2 = L.conc_tlo(f(x), f(y), f(z), f(0), f(yw), 0, C.byref(ox), C.byref(oz))
        print((x, z, y), yw, 'tlo', r2, ox.value, oz.value)
    yw_, sp, ox, oz = f(), f(), f(), f()
    L.conc_foot(f(x), f(y), f(z), f(0), f(0), 0, 0, C.byref(yw_), C.byref(sp), C.byref(ox), C.byref(oz)); print(' foot', ox.value, oz.value)
