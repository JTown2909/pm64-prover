import sys, os, ctypes as C, random
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
f = C.c_float
ox, oz = f(), f()
for (x, z, y) in [(-359.53115, -61.8124, 25.995), (-359.5, -61.8, 25.0), (-355, -62, 25.0), (-359.53115, -61.8124, 25.0)]:
    for sp in (0.0, 3.0, 4.64):
        L.conc_mount(f(x), f(y), f(z), f(sp), C.byref(ox), C.byref(oz)); print('mount', (x, z, y), sp, '->', ox.value, oz.value)
L.conc_dismount(f(-269.9999), f(49.405), f(-58.1249), f(0.1428), f(0.0), 0, C.byref(ox), C.byref(oz)); print('dismount ->', ox.value, oz.value)
L.conc_dismount(f(-270.0), f(49.405), f(-58.1249), f(0.1428), f(0.0), 0, C.byref(ox), C.byref(oz)); print('dismount x=-270 ->', ox.value, oz.value)
