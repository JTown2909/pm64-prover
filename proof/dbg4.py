import sys, os, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
f = C.c_float
for (x, z) in [(-383.406, -30.375), (-383.0, -30.0), (-384.0, -30.0), (-382.0, -30.5), (-381.0, -30.0)]:
    yw, sp, ox, oz = f(), f(), f(), f()
    L.conc_foot(f(x), f(25.0), f(z), f(0), f(0), 0, 0, C.byref(yw), C.byref(sp), C.byref(ox), C.byref(oz))
    print((x, z), '-> idle frame ->', ox.value, oz.value)
