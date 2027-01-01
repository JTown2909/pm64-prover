import sys, os, ctypes as C
sys.path.insert(0, '@PM64_PROVER@/tools')
from pmsearch import *
c, R = start_from_rec('box', 90)
L = C.CDLL(os.path.dirname(os.path.abspath(__file__)) + '/conc.so')
f = C.c_float; ox, oz = f(), f()
x, y, z = float.fromhex('-0x1.67811ap+8'), float.fromhex('0x1.9e0d66p+4'), float.fromhex('-0x1.ee7f8p+5')
for sp in (0.0, 0.0002, 3.0, 4.64, 25.0):
    L.conc_mount(f(x), f(y), f(z), f(sp), C.byref(ox), C.byref(oz)); print(sp, ox.value, oz.value)
