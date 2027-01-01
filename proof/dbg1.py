import sys, os, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
f = C.c_float
x, y, z = -340.4207458496094, 57.00362777709961, -7.408590316772461
for air in (0, 1):
  for (ln, yw) in ((4.0, 0.0), (2.0, 0.0), (13.0, 0.0), (0.0, 0.0), (0.0, 90.0), (0.0, 180.0), (0.0, 270.0), (0.0, 325.0), (0.0, 35.0)):
    ox, oz = f(), f()
    r = L.conc_tmws(f(x), f(y), f(z), f(ln), f(yw), air, C.byref(ox), C.byref(oz))
    r2 = L.conc_tlo(f(x), f(y), f(z), f(ln), f(yw), air, C.byref(ox), C.byref(oz))
    print(air, ln, yw, 'tmws', r, 'tlo', r2, ox.value, oz.value)
hd = f(); print('entity ray', L.conc_tre(f(x), f(y), f(z), f(0), f(-1), f(30), C.byref(hd)), hd.value)
print('collider ray', L.conc_trc(f(x), f(y), f(z), f(0), f(-1), f(30), C.byref(hd)), hd.value)
